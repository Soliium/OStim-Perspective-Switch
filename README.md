# OPerspective Switch — source

An SKSE plugin that lets you cycle first-person points of view during an OStim Standalone scene: OStim's camera, your eyes, each partner's eyes, then back to OStim's camera. It's the OStim version of SexLab Perspective Switch.

This repository holds only the source code. **To use the mod, download the release from [LoversLab](https://www.loverslab.com/files/file/53330-operspective-switch/)**, not from here. The release has the DLL and the INI with all settings and their defaults.


## Source layout

| Path | What it does |
|---|---|
| `main.cpp` | Plugin entry point: sets up the log, loads the config and reacts to SKSE messages. |
| `PCH.h` | Precompiled header: CommonLibSSE-NG, spdlog and standard library includes. |
| `Core.h` | Game-independent logic (look math, cycle order, OStim versions and thread table, key names), kept free of CommonLib. |
| `Config.*` | Setting definitions, INI reading and writing, and thread-safe access to the current settings. |
| `Menu.*` | Settings page for SKSE Menu Framework, if it's installed. |
| `Input.*` | Cycle key listener and key capture for the settings page. |
| `Hooks.*` | Hooks on the free camera's End, Update and GetRotation. |
| `POV.*` | The POV itself: cycling, placing the camera at the eyes, free look, hiding the head and near clip. |
| `OStim/` | Reads OStim Standalone scenes from its native thread interface, or from its mod events on versions the interface doesn't match. |

## Building

This repo doesn't include build files. Set up your own SKSE plugin project (for example from a CommonLibSSE-NG template), add the files in `src`, and use `PCH.h` as the precompiled header.

Dependencies:

- [CommonLibSSE-NG](https://github.com/CharmedBaryon/CommonLibSSE-NG)
- [SimpleIni](https://github.com/brofield/simpleini)
- [spdlog](https://github.com/gabime/spdlog)
- `SKSEMenuFramework.h` from [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352)

All except the menu framework and OStim headers are available through vcpkg. Build for x64 with MSVC and C++23. The result is a single DLL that works on SE 1.5.97 and every AE runtime through the Address Library.

## Credits

- CommonLibSSE-NG, by the CommonLib contributors
- SKSE Menu Framework, by Thiago099
- SmoothCam, by mwilsnd, for the camera position write this mod reuses
- OStim Standalone, by VersuchDrei and contributors, for its thread interface and events

## License

Public domain under [the Unlicense](LICENSE). Do whatever you want with the code; no credit needed.
