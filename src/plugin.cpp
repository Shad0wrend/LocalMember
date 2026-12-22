// LocalMember: makes the local membership queries of the supported title
// build report an active membership. Only the supported build is accepted.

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

constexpr std::uint64_t kMembershipRva = 0x19CF6B0;
constexpr std::uint64_t kProductStatusRva = 0x19CF670;
constexpr std::uint32_t kMembershipKind = 0;
constexpr std::uint32_t kProductKey = 0x24FBBFB7;
constexpr std::size_t kProductKeyAt = 0x10;

// Prologue bytes of the supported build, used to reject any other image.
constexpr std::array<std::uint8_t, 7> kMembershipEntry{
    0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20,
};
constexpr std::array<std::uint8_t, 5> kProductStatusEntry{
    0x56, 0x48, 0x83, 0xEC, 0x20,
};

vise::Host session(nullptr);
vise_handle_t membership_hook{};
vise_handle_t product_status_hook{};
MembershipFn *original_membership = nullptr;
ProductStatusFn *original_product_status = nullptr;

std::uint8_t detour_membership(std::uint32_t user, std::uint32_t kind)
{
    if (kind == kMembershipKind)
        return 1;
    const auto original = original_membership;
    return original ? original(user, kind) : 0;
}

std::uint8_t detour_product_status(std::uintptr_t context, const std::uint8_t *product)
{
    if (product != nullptr) {
        std::uint32_t key = 0;
        std::memcpy(&key, product + kProductKeyAt, sizeof(key));
        if (key == kProductKey)
            return 1;
    }
    const auto original = original_product_status;
    return original ? original(context, product) : 0;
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
    info->version = {"1.0.0", 5};
    info->author = {"LocalMember contributors", 24};

    if (!api.has_capability("hooks")) {
        api.log(VISE_LOG_ERROR, "LocalMember: the host has no hooks capability");
        return VISE_ERR_NOT_SUPPORTED;
    }

    vise::Host mutable_api(host);
    const auto m_status = mutable_api.register_hook<MembershipFn>(
        kMembershipRva, &detour_membership, &original_membership,
        &membership_hook, std::span<const std::uint8_t>(kMembershipEntry));
    if (m_status != VISE_OK) {
        const std::string message =
            std::string("LocalMember: membership hook failed (") + vise_status_name(m_status) +
            "); unsupported build or hook refused";
        api.log(VISE_LOG_ERROR, message);
        return m_status;
    }

    const auto p_status = mutable_api.register_hook<ProductStatusFn>(
        kProductStatusRva, &detour_product_status, &original_product_status,
        &product_status_hook, std::span<const std::uint8_t>(kProductStatusEntry));
    if (p_status != VISE_OK) {
        api.unregister_hook(membership_hook);
        membership_hook = {};
        const std::string message =
            std::string("LocalMember: product status hook failed (") + vise_status_name(p_status) +
            "); no hooks installed";
        api.log(VISE_LOG_ERROR, message);
        return p_status;
    }

    session = api;
    log(VISE_LOG_INFO, "LocalMember: active (local membership hooks installed)");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *host)
{
    if (session.get() != host)
        return;
    if (product_status_hook.id != 0)
        session.unregister_hook(product_status_hook);
    if (membership_hook.id != 0)
        session.unregister_hook(membership_hook);
    product_status_hook = {};
    membership_hook = {};
    original_membership = nullptr;
    original_product_status = nullptr;
    session.log(VISE_LOG_INFO, "LocalMember: hooks removed");
    session = vise::Host(nullptr);
}
