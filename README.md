# LocalMember

![LocalMember banner](assets/banner.png)

LocalMember is a small client-side VISE plugin for a single supported game
executable. It makes the game treat the local profile as an active premium
member, so local member features stay available while the plugin is loaded.

## What it does

The game asks local functions whether the signed-in profile has a premium
membership and whether a premium product is active. LocalMember hooks those two
queries and returns an active result when the plugin is loaded. The game then
shows the member state as active and enables local member features, such as the
member boost toggle and other member-only menu options.

LocalMember also hooks the local product check and state refresh for the
account linking reward. The reward check answers owned and the refresh answers
active, so the reward shows as owned while the plugin is loaded.

LocalMember also hooks the local add-on product status check and its query
callback for the two add-on products recognized by the supported build. Both
answer owned, so both add-on packs show as owned while the plugin is loaded.

It does not contact a server, change account data, or modify files on disk. It
changes only the running process memory. All other queries and all other game
logic still go to the original functions unchanged. When the plugin is removed
or unloaded, the original results return.

This repository contains original source code only. It includes no game files
and no game code. Not affiliated with or endorsed by any game publisher. Use it
only with a legally obtained copy of the game.


## Behaviour

- Installs six local query hooks in the running process.
- Returns an active member result for the two supported membership queries.
- Reports the account linking reward and both add-on packs as owned.
- Forwards all other arguments to the original functions unchanged.
- Removes its hooks on plugin shutdown.

## Requirements

- Windows x64
- CMake 3.24 or newer
- Visual Studio 2022 or newer with the C++ x64 workload
- VISE SDK 0.1 (not included; obtain it separately)

## Build

Run `build.ps1` from the repository root. The script builds in Release mode and
copies `LocalMember.asi` to the repository root.

```
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

The script looks for the SDK in `.\VISE-SDK` by default. To use another path,
set the `VISE_SDK` environment variable or pass `-ViseSdk <path>`.

You can also build with CMake directly:

```
cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH="C:/path/to/VISE-SDK"
cmake --build build --config Release
```

## Install

Copy `LocalMember.asi` into the runner's `plugins` folder beside the runner
executable. Remove the file to disable the plugin.

The runner must load VISE so that modules in `plugins` are loaded.

## License

MIT. See `LICENSE`.
