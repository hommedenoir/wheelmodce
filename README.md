# WheelModCE

Steering wheel, pedal, force feedback and manual-gearbox support for GTA IV,
**without IV-SDK .NET, ClonksCodingLib or an ASI loader**. A small patcher makes the game's
own exe load `WheelModCE.dll`, and the mod finds what it needs in the game by **signature scanning**
(searching for known code patterns) instead of fixed addresses, so it is not tied to one game version.

Sister project of [wheelmodIV](https://github.com/hommedenoir/wheelmodiv), which runs on IV-SDK .NET.

> **Test build 0.5.** Steering, throttle, brake, clutch pedal, sequential gearbox on the paddles, force feedback,
> on-screen gear display. Not in yet: wheel-button actions (horn, indicators, ...).

## What works in 0.5
- Cars and motorbikes (bikes since 0.5: their processing is hooked through the same stub).
- Any wheel the Windows game-controller panel sees: the one in `WheelModCE.ini`, otherwise the first
  wheel found (Thrustmaster, Logitech, Fanatec, Moza, Simucube, Simagic, Asetek, Cammus, PXN, or any
  device with 3+ axes and 6+ buttons). Xbox pads are never picked.
- Steering matched to each car's steering lock, throttle, brake, optional clutch pedal.
- Paddles: R - N - 1 - 2 - ...; R and N only when (nearly) stopped. GTA's own shifting is switched off
  **for your car only** while you drive with the wheel; traffic keeps shifting by itself.
- The wheel only takes over once you move it, so a controller still works. It lets go when the game
  takes control (cutscene, arrest, death) and when you leave the car.
- Force feedback (same model as wheelmodIV): centring, damping, soft lock at the car's steering lock,
  tyre force that builds in corners and goes light when the front slides or leaves the ground, bumps,
  crash jolts. The car's motion is worked out from its position and orientation each frame. The force
  drops to zero when the game stops processing the car (pause menu, loading, leaving the car).
- Gear display (bottom right, while driving with the wheel): gear, speed in km/h, rev bar that turns red
  at the limiter. Drawn through Direct3D 9 (hooked Present), so it does not depend on the game version.
  [Display] ShowHud / HudScale / HudX / HudY (position in percent of the screen).
- Optional input bars (ShowInputs=1): clutch, brake, throttle, force feedback, steering.
- Settings: `WheelModCE.ini` next to the DLL (written with defaults on first start).
- `WheelModCE.log` lists what was found in the game and which wheel is used.

## Target versions

| exe | version | status |
|---|---|---|
| GTAIV.exe | 1.0.7.0 | all 4 signatures found in the file |
| EFLC.exe (TLAD / TBoGT) | 1.1.2.0 | 0.2.1 driven in TLAD with a T248 |
| GTAIV.exe | 1.0.8.0 | not tested yet |
| GTAIV.exe Complete Edition (Steam / Rockstar Launcher) | 1.2.0.x | not tested yet |

Linux (via Proton) is planned for later.

## How it works
- The mod hooks the game's car processing (the same spot IV-SDK uses) and, right after the game has
  worked out the car's controls, writes steering, throttle and brake from the wheel.
- Signatures: car processing call, FindPlayerPed, and the two automatic-shift jumps. If one is not found
  exactly once, the part that needs it stays off and the log says so.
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
