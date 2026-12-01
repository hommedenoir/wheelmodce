# Testing build 0.3 (force feedback) - step by step

1. Game closed. New `WheelModCE.dll` 0.3 in **D:\222222\EFLC**.
2. Delete (or rename) `WheelModCE.ini` in that folder, so the new [ForceFeedback] settings get written.
3. Start TLAD, get in a car, move the wheel. After a moment the wheel should get centring and weight.
4. Drive a few corners, go over kerbs, bump into something, open the pause menu while turning.
5. Quit and send `WheelModCE.log` plus what you felt:
   - does the wheel pull towards the centre, or push away? (push away: set FfbInvert=1)
   - weight in corners, does it go light when the car slides?
   - any jolts when nothing happened? (raise CollisionG)
   - does the force let go in the pause menu?

The log should say "Force feedback running" and, after some straight driving, "Motion check OK".
Strength: FfbGain in `WheelModCE.ini` (1 = as in wheelmodIV).

## If something goes wrong
- Game freezes or crashes: end EFLC.exe in Task Manager, send the log.
- Back to the untouched game: `WheelModCE-Patcher.exe restore`, or delete the exe and rename the `.wmbak` file back.
