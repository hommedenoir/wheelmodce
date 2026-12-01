# Testing build 0.2 - step by step

Use the spare install in **D:\\222222**. The exes there are already patched from build 0.1, so you only
need the new WheelModCE.dll (already copied in if Claude did it for you).

1. Make sure the game is closed. `WheelModCE.dll` 0.2 must be in **D:\\222222\\EFLC** (and/or **D:\\222222\\GTAIV**).
2. Start TLAD or TBoGT (or GTA IV) from that folder. Load a save and get in a car.
3. Move the wheel or press a pedal: the wheel takes over. Drive, shift with the paddles
   (right = up, left = down; from 1st, left once = N, again when stopped = R).
4. Quit the game and open `WheelModCE.log` in that folder. Send it to me with what you noticed:
   - does steering go the right way, and is it too quick or too slow?
   - do throttle and brake work, does the car shift when you pull a paddle?
   - does traffic still drive normally?

Settings are in `WheelModCE.ini` in the same folder (made on first start). Steering speed: SteeringRatio
(lower = quicker). Other wheels: the log shows the VID/PID that was picked.

## If something goes wrong
- Game does not start, or complains about WheelModCE.dll: open a command window in that folder and run
  `WheelModCE-Patcher.exe restore` - or delete the exe and rename the `.wmbak` file back.
- Game crashes when you get in a car: send the log; the quickest way back is
  `WheelModCE-Patcher.exe restore` to get back to the untouched game.
