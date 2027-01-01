// LocalMember: makes the local membership queries of the supported title
// build report an active membership, and reports the local account linking
// reward and both add-on packs as owned. Only the supported build is accepted.

#include <vise.hpp>

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>

namespace {

using MembershipFn = std::uint8_t(std::uint32_t user, std::uint32_t kind);
using ProductStatusFn = std::uint8_t(std::uintptr_t context, const std::uint8_t *product);
using RewardCheckFn = std::uint8_t(std::uintptr_t context, const std::uint8_t *product);
using RewardRefreshFn = std::uint8_t(std::uintptr_t context);
using AddonStatusFn = std::uint8_t(std::uintptr_t context, const std::uint8_t *product);
using AddonQueryFn = void(std::uintptr_t context, const std::uint8_t *product, std::uint8_t *request);
using AddonCallbackFn = void (*)(void *state, std::uint8_t status);
using AddonCompleteFn = void (*)(void *state);

constexpr std::uint64_t kMembershipRva = 0x19CF6B0;
constexpr std::uint64_t kProductStatusRva = 0x19CF670;
constexpr std::uint64_t kRewardCheckRva = 0x292AA70;
constexpr std::uint64_t kRewardRefreshRva = 0x292A9C0;
constexpr std::uint64_t kAddonStatusRva = 0x1AB98E0;
constexpr std::uint64_t kAddonQueryRva = 0x2929C20;
constexpr std::uint32_t kMembershipKind = 0;
constexpr std::uint32_t kProductKey = 0x24FBBFB7;
constexpr std::uint32_t kRewardProductKey = 0x2C25C211;
constexpr std::uint32_t kAddonProductKeyA = 0x69E0B8DF;
constexpr std::uint32_t kAddonProductKeyB = 0x2451F726;
constexpr std::size_t kProductKeyAt = 0x10;

// Prologue bytes of the supported build, used to reject any other image.
constexpr std::array<std::uint8_t, 7> kMembershipEntry{
    0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20,
};
constexpr std::array<std::uint8_t, 5> kProductStatusEntry{
    0x56, 0x48, 0x83, 0xEC, 0x20,
};
constexpr std::array<std::uint8_t, 29> kRewardCheckEntry{
    0x83, 0x79, 0x78, 0x01, 0xB1, 0x02, 0x0F, 0x94, 0xC0, 0x45, 0x31, 0xC0, 0x28, 0xC1, 0x81,
    0x7A, 0x10, 0x11, 0xC2, 0x25, 0x2C, 0x0F, 0xB6, 0xC1, 0x41, 0x0F, 0x45, 0xC0, 0xC3,
};
constexpr std::array<std::uint8_t, 7> kRewardRefreshEntry{
    0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20,
};
constexpr std::array<std::uint8_t, 9> kAddonStatusEntry{
    0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28,
};
constexpr std::array<std::uint8_t, 9> kAddonQueryEntry{
    0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28,
};

vise::Host session(nullptr);
vise_handle_t membership_hook{};
vise_handle_t product_status_hook{};
vise_handle_t reward_check_hook{};
vise_handle_t reward_refresh_hook{};
vise_handle_t addon_status_hook{};
vise_handle_t addon_query_hook{};
MembershipFn *original_membership = nullptr;
ProductStatusFn *original_product_status = nullptr;
RewardCheckFn *original_reward_check = nullptr;
RewardRefreshFn *original_reward_refresh = nullptr;
AddonStatusFn *original_addon_status = nullptr;
AddonQueryFn *original_addon_query = nullptr;

bool product_key_is(const std::uint8_t *product, std::uint32_t key)
{
    if (product == nullptr)
        return false;
    std::uint32_t found = 0;
    std::memcpy(&found, product + kProductKeyAt, sizeof(found));
    return found == key;
}

bool addon_product_is(const std::uint8_t *product)
{
    if (product == nullptr)
        return false;
    std::uint32_t found = 0;
    std::memcpy(&found, product + kProductKeyAt, sizeof(found));
    return found == kAddonProductKeyA || found == kAddonProductKeyB;
}

std::uint8_t detour_membership(std::uint32_t user, std::uint32_t kind)
{
    if (kind == kMembershipKind)
        return 1;
    const auto original = original_membership;
    return original ? original(user, kind) : 0;
}

std::uint8_t detour_product_status(std::uintptr_t context, const std::uint8_t *product)
{
    if (product_key_is(product, kProductKey))
        return 1;
    const auto original = original_product_status;
    return original ? original(context, product) : 0;
}

std::uint8_t detour_reward_check(std::uintptr_t context, const std::uint8_t *product)
{
    if (product_key_is(product, kRewardProductKey))
        return 1;
    const auto original = original_reward_check;
    return original ? original(context, product) : 0;
}

// The reward refresh answers whether the reward is active. Answering active
// makes the reward query store the owned state and send its change notice.
std::uint8_t detour_reward_refresh(std::uintptr_t)
{
    return 1;
}

// The add-on status check returns 1 for owned, 2 for recognized but not owned,
// and 0 for a different product.
std::uint8_t detour_addon_status(std::uintptr_t context, const std::uint8_t *product)
{
    if (addon_product_is(product))
        return 1;
    const auto original = original_addon_status;
    return original ? original(context, product) : 0;
}

// The add-on query resolves the product state and reports it through the
// request block: status callback at +0x20, completion callback at +0x30.
// Report status 1 (owned) for both add-on product keys.
void detour_addon_query(std::uintptr_t context, const std::uint8_t *product, std::uint8_t *request)
{
    if (addon_product_is(product) && request != nullptr) {
        AddonCallbackFn status_callback = nullptr;
        AddonCompleteFn complete_callback = nullptr;
        std::memcpy(&status_callback, request + 0x20, sizeof(status_callback));
        std::memcpy(&complete_callback, request + 0x30, sizeof(complete_callback));
        auto *state = reinterpret_cast<void *>(
            (reinterpret_cast<std::uintptr_t>(request) + 0x0F) & ~std::uintptr_t{0x0F});
        if (status_callback)
            status_callback(state, 1);
        if (complete_callback)
            complete_callback(state);
        return;
    }
    const auto original = original_addon_query;
    if (original)
        original(context, product, request);
}

void log(vise_log_level_t level, std::string_view message)
{
    session.log(level, message);
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info)
{
    const vise::Host api(host);
    if (const auto status = api.check(); status != VISE_OK)
        return status;
    if (session)
        return VISE_ERR_ALREADY_REGISTERED;
    if (!info)
        return VISE_ERR_INVALID_ARG;
    *info = vise_plugin_info_v1{};
    info->size = sizeof(*info);
    info->abi_major = VISE_ABI_MAJOR;
    info->abi_minor = VISE_ABI_MINOR;
    info->name = {"LocalMember", 11};
    info->version = {"1.2.0", 6};
    info->author = {"LocalMember contributors", 24};

    if (!api.has_capability("hooks")) {
        api.log(VISE_LOG_ERROR, "LocalMember: the host has no hooks capability");
        return VISE_ERR_NOT_SUPPORTED;
    }

    vise::Host mutable_api(host);
    const auto register_all = [&]() -> vise_status_t {
        auto status = mutable_api.register_hook<MembershipFn>(
            kMembershipRva, &detour_membership, &original_membership,
            &membership_hook, std::span<const std::uint8_t>(kMembershipEntry));
        if (status != VISE_OK)
            return status;
        status = mutable_api.register_hook<ProductStatusFn>(
            kProductStatusRva, &detour_product_status, &original_product_status,
            &product_status_hook, std::span<const std::uint8_t>(kProductStatusEntry));
        if (status != VISE_OK)
            return status;
        status = mutable_api.register_hook<RewardCheckFn>(
            kRewardCheckRva, &detour_reward_check, &original_reward_check,
            &reward_check_hook, std::span<const std::uint8_t>(kRewardCheckEntry));
        if (status != VISE_OK)
            return status;
        status = mutable_api.register_hook<RewardRefreshFn>(
            kRewardRefreshRva, &detour_reward_refresh, &original_reward_refresh,
            &reward_refresh_hook, std::span<const std::uint8_t>(kRewardRefreshEntry));
        if (status != VISE_OK)
            return status;
        status = mutable_api.register_hook<AddonStatusFn>(
            kAddonStatusRva, &detour_addon_status, &original_addon_status,
            &addon_status_hook, std::span<const std::uint8_t>(kAddonStatusEntry));
        if (status != VISE_OK)
            return status;
        return mutable_api.register_hook<AddonQueryFn>(
            kAddonQueryRva, &detour_addon_query, &original_addon_query,
            &addon_query_hook, std::span<const std::uint8_t>(kAddonQueryEntry));
    };

    const auto status = register_all();
    if (status != VISE_OK) {
        if (addon_query_hook.id != 0)
            mutable_api.unregister_hook(addon_query_hook);
        if (addon_status_hook.id != 0)
            mutable_api.unregister_hook(addon_status_hook);
        if (reward_refresh_hook.id != 0)
            mutable_api.unregister_hook(reward_refresh_hook);
        if (reward_check_hook.id != 0)
            mutable_api.unregister_hook(reward_check_hook);
        if (product_status_hook.id != 0)
            mutable_api.unregister_hook(product_status_hook);
        if (membership_hook.id != 0)
            mutable_api.unregister_hook(membership_hook);
        addon_query_hook = {};
        addon_status_hook = {};
        reward_refresh_hook = {};
        reward_check_hook = {};
        product_status_hook = {};
        membership_hook = {};
        original_addon_query = nullptr;
        original_addon_status = nullptr;
        original_reward_refresh = nullptr;
        original_reward_check = nullptr;
        original_product_status = nullptr;
        original_membership = nullptr;
        const std::string message =
            std::string("LocalMember: hook setup failed (") + vise_status_name(status) +
            "); unsupported build or hook refused, no hooks installed";
        api.log(VISE_LOG_ERROR, message);
        return status;
    }

    session = api;
    log(VISE_LOG_INFO, "LocalMember: active (membership, reward and add-on hooks installed)");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *host)
{
    if (session.get() != host)
        return;
    if (addon_query_hook.id != 0)
        session.unregister_hook(addon_query_hook);
    if (addon_status_hook.id != 0)
        session.unregister_hook(addon_status_hook);
    if (reward_refresh_hook.id != 0)
        session.unregister_hook(reward_refresh_hook);
    if (reward_check_hook.id != 0)
        session.unregister_hook(reward_check_hook);
    if (product_status_hook.id != 0)
        session.unregister_hook(product_status_hook);
    if (membership_hook.id != 0)
        session.unregister_hook(membership_hook);
    addon_query_hook = {};
    addon_status_hook = {};
    reward_refresh_hook = {};
    reward_check_hook = {};
    product_status_hook = {};
    membership_hook = {};
    original_addon_query = nullptr;
    original_addon_status = nullptr;
    original_reward_refresh = nullptr;
    original_reward_check = nullptr;
    original_product_status = nullptr;
    original_membership = nullptr;
    session.log(VISE_LOG_INFO, "LocalMember: hooks removed");
    session = vise::Host(nullptr);
}
