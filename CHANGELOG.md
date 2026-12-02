# Changelog

## 1.1.0-beta (2026-12-02)
- Complete Edition support: GTAIV.exe 1.2.0.43 (IV, TLAD and TBoGT from the same exe), no downgrade needed.
  Second set of code signatures for the 1.2 build; the mod picks the right one at start-up.
- Tested in 1.2.0.43 with a Thrustmaster T248: steering, pedals, gearbox, force feedback, display, buttons, motorbikes
- 1.0.7.0 and EFLC 1.1.2.0 work as before

## 1.0.0-beta (2026-12-01)
First public test release.
- Patcher: adds WheelModCE.dll to GTAIV.exe / EFLC.exe, backup + restore
- Steering, throttle, brake, clutch; any wheel (auto-detect)
- Sequential gearbox on the paddles; GTA's shifting off for the player's car only
- Force feedback (DirectInput constant force), car motion measured over time windows
- Gear display (Direct3D 9), optional input bars, adjustable position/size
- Wheel buttons: horn, hazards, indicators, headlights, siren, interior light, wheel on/off, display mode (all / gear only / off), keyboard keys
- Ready button layout for the Thrustmaster T248 (mapping picture in docs/)
- Cars and motorbikes
- Tested in GTA IV (1.0.7.0) and The Lost and Damned (EFLC 1.1.2.0) with a Thrustmaster T248
