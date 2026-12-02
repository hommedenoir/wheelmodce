# WheelModCE

**Steering wheel, pedals, manual gearbox and force feedback for GTA IV and Episodes from Liberty City,
without IV-SDK .NET, script hooks or an ASI loader.**

A small patcher makes the game's own exe load `WheelModCE.dll`. The mod then finds what it needs inside
the game by *signature scanning* (searching for known pieces of code) instead of fixed addresses, so it is
not tied to one exe version. Sister project of [wheelmodIV](https://github.com/hommedenoir/wheelmodiv),
which runs on IV-SDK .NET.

> **1.1.0 beta.** Driven with a Thrustmaster T248 in GTA IV (1.0.7.0), The Lost and Damned (EFLC.exe 1.1.2.0)
> and the Complete Edition (GTAIV.exe 1.2.0.43, all three stories).
> Other wheels and game versions: reports are very welcome (open an issue with your wheel and the log).

## Features
- **Any wheel** Windows sees as a game controller: the one set in `WheelModCE.ini`, otherwise the first
  wheel found (Thrustmaster, Logitech, Fanatec, Moza, Simucube, Simagic, Asetek, Cammus, PXN, or any device
  with 3+ axes and 6+ buttons). Xbox pads are never picked, so a controller keeps working.
- **Steering** matched to each car's steering lock, throttle, brake, optional clutch pedal.
- **Sequential gearbox** on the paddles: R - N - 1 - 2 - ... GTA's own shifting is switched off **for your
  car only**; traffic shifts as normal.
- **Force feedback**: centring, damping, soft lock at the car's steering lock, tyre force that builds in
  corners and goes light when the front slides or leaves the ground, bumps, crash jolts.
- **Gear display** (bottom right): gear, speed in km/h, rev bar that turns red at the limiter.
  Optional input bars (clutch, brake, throttle, force, steering). Position and size adjustable;
  a wheel button cycles everything / gear display only / off.
- **Wheel buttons**: horn, hazards, indicators, headlights (auto/on/off), siren, interior light,
  wheel on/off, input bars on/off, or any keyboard key (phone, camera, get out, ...).
  Thrustmaster T248 owners get a ready layout: see [docs/T248-WheelModCE-mapping.png](docs/T248-WheelModCE-mapping.png).
  Other wheels: D-pad = indicators and hazards; the display shows the number of the last button you press,
  so mapping your own is quick.
- **Cars and motorbikes**.
- The wheel only takes over once you move it, lets go in cutscenes, on arrest or death and when you get
  out. **F7** switches it on and off.

## Game versions
| exe | version | status |
|---|---|---|
| EFLC.exe (TLAD / TBoGT) | 1.1.2.0 | tested in game |
| GTAIV.exe | 1.0.7.0 | tested in game |
| GTAIV.exe | 1.0.8.0 | not tested |
| GTAIV.exe Complete Edition (IV, TLAD, TBoGT in one exe) | 1.2.0.43 | tested in game |
| GTAIV.exe Complete Edition, current Steam / Rockstar Launcher build | 1.2.0.59 | not tested yet |

If a version is not supported, the patcher still works but the mod switches the missing part off and says
so in `WheelModCE.log`; it never patches code it isn't sure about.

## Install
See [INSTALL.txt](INSTALL.txt). Short version: copy `WheelModCE-Patcher.exe` and `WheelModCE.dll` next to
`GTAIV.exe` (and/or `EFLC.exe`), run the patcher once, start the game.

## Settings
`WheelModCE.ini` next to the DLL (written with defaults on first start). Sections: `[Device]`, `[Axes]`,
`[Tuning]`, `[Gearbox]`, `[Behaviour]`, `[ButtonMap]`, `[Display]`, `[ForceFeedback]`. Every line has a comment.

## Uninstall
Run `WheelModCE-Patcher.exe restore` in the game folder (or delete the exe and rename the `.wmbak` backup
back), then delete `WheelModCE.dll`.

## How it works (for modders)
- `WheelModCE-Patcher.exe` adds one import (`WheelModCE.dll`) to the exe in a new section. The game's code
  is not touched; the original is kept as `.wmbak`; the exe's digital signature is removed (any change
  breaks it anyway).
- Signatures (see `src/sigscan.h`): car and motorbike processing calls (same spot IV-SDK hooks),
  FindPlayerPed, the automatic gearbox's shift-up/shift-down decisions, the game's Direct3D device.
- Steering and pedals are written into the car right after `CAutomobile::Process` / the bike equivalent.
- Light and siren flags were read from the game's own natives (`SET_VEH_HAZARDLIGHTS` etc.).
- Plain C, built with clang + lld-link, no Windows SDK: `src/build.sh`.

## Credits
- IV-SDK by Zolika1351 and IV-SDK .NET by ItsClonkAndre: their headers and addresses made the
  signature work much faster.
- Force feedback ideas based on ikt's GTA V Manual Transmission.
- Written with AI assistance (Claude), tested by hand.

## Licence
[PolyForm Noncommercial 1.0.0](LICENSE.md): free to use, study, modify and share for non-commercial
purposes. Selling it or using it commercially is not allowed.

Copyright (c) 2026 hommedenoir. Not affiliated with Rockstar Games or Take-Two Interactive.
GTA IV game files are not included and never will be.
