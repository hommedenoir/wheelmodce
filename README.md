# WheelModCE

Steering wheel, pedal, force feedback and manual-gearbox support for GTA IV,
**without IV-SDK .NET, ClonksCodingLib or an ASI loader**. A small patcher makes the game's
own exe load `WheelModCE.dll`, and the mod finds what it needs in the game by **signature scanning**
(searching for known code patterns) instead of fixed addresses, so it is not tied to one game version.

Sister project of [wheelmodIV](https://github.com/hommedenoir/wheelmodiv), which runs on IV-SDK .NET.

> **Early test build (0.1).** Right now the DLL only checks whether it can find the gearbox code
> and writes the result to `WheelModCE.log`. It does not change anything in the game yet.
> The wheel code from wheelmodIV gets moved over once the loading works on every version.

## Target versions

| exe | version | status |
|---|---|---|
| GTAIV.exe | 1.0.7.0 | patcher + gearbox scan tested on the file |
| EFLC.exe (TLAD / TBoGT) | 1.1.2.0 | patcher + gearbox scan tested on the file |
| GTAIV.exe | 1.0.8.0 | not tested yet |
| GTAIV.exe Complete Edition (Steam / Rockstar Launcher) | 1.2.0.x | not tested yet |

Linux (via Proton) is planned for later.

## How it works
- `WheelModCE-Patcher.exe` adds one entry ("load WheelModCE.dll") to the exe's import table, in a new
  section at the end of the file. The game's own code is not touched. A backup (`.wmbak`) is made first.
- The exe's digital signature is removed, because any change makes it invalid anyway.
- `WheelModCE.dll` must sit next to the patched exe, or the game will not start.
- `WheelModCE-Patcher.exe restore` puts the original exe back from the backup.
- Steam may undo the patch when it updates or verifies the game. Just run the patcher again.

## Folders
| Folder | What's in it |
|---|---|
| `bin\` | Ready-built patcher and DLL |
| `src\` | Source (plain C, no Windows SDK needed), `build.sh` |
| `docs\` | Signature scan findings |
| `tests\` | Test that patches an exe and scans it the way the game would load it |

## Licence
[PolyForm Noncommercial 1.0.0](LICENSE.md): free to use, study, modify and share for non-commercial
purposes. Selling it or using it commercially is not allowed.

Copyright (c) 2026 hommedenoir. Not affiliated with Rockstar Games or Take-Two Interactive.
GTA IV game files are not included and never will be.
