# Testing build 0.1 - step by step

Use the spare install in **D:\222222** for this, not your main game.

1. Copy `bin\WheelModCE-Patcher.exe` and `bin\WheelModCE.dll` into **D:\222222\GTAIV**
   (the folder with GTAIV.exe in it).
2. Double-click `WheelModCE-Patcher.exe`. It should say "patched" and "Backup saved as ...".
   Press Enter to close.
3. Start the game from D:\222222\GTAIV the way you normally start that copy. Load a save,
   then quit.
4. Open `D:\222222\GTAIV\WheelModCE.log`. Good result: two lines ending in "- OK".
5. Episodes: copy the same two files into **D:\222222\EFLC**, run the patcher there, start
   TLAD or TBoGT, check the log in that folder.

Send me the log, or tell me what happened if the game did not start.

## If something goes wrong
- Game does not start, or complains about WheelModCE.dll: open a command window in that folder and run
  `WheelModCE-Patcher.exe restore` - or simply delete GTAIV.exe and rename `GTAIV.exe.wmbak` to `GTAIV.exe`.
- Windows warns about the patcher: it is unsigned and edits an exe, which some anti-virus programs
  dislike. The source is in `src\`.
