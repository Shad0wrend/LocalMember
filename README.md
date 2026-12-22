# LocalMember

LocalMember is a small VISE plugin that overrides two local status queries in
the supported executable. It changes memory only while the process runs. It
does not edit files on disk.

This repository contains original source code only. It includes no game files
and no game code. Not affiliated with or endorsed by any game publisher.

## Supported build

LocalMember checks function prologue bytes before it installs a hook. It works
only with the original executable whose BLAKE3 hash is:

```
b99f876b74d4a77f03af5f878223b27bd647b5c35a79d5decd9f716504239e93
```

Any other build is refused, and no hook is installed.

## Behaviour

- Installs two local status query hooks in the running process.
- Returns an active result for the two supported queries.
- Forwards all other arguments to the original functions unchanged.
- Removes its hooks on plugin shutdown.

## Requirements

- Windows x64
- CMake 3.24 or newer
- Visual Studio 2022 or newer with the C++ x64 workload
- VISE SDK 0.1 (not included; obtain it separately)

## Build

Point CMake at a local copy of the VISE SDK:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:/path/to/VISE-SDK"
cmake --build build --config Release
```

The module is written to `build/modules/Release/LocalMember.asi`.

## Install

Copy `LocalMember.asi` into the runner's `plugins` folder beside the runner
executable. Remove the file to disable the plugin.

The runner must load VISE so that modules in `plugins` are loaded.

## License

MIT. See `LICENSE`.
