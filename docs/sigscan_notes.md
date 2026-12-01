# Gearbox signature scan - findings (2026-12-01)

Idea: find the automatic-shift jumps by byte pattern instead of fixed addresses,
so the gearbox patch works on more exe versions. Patch only if each pattern
matches exactly once and the bytes are as expected; otherwise leave the gearbox
patch off and log why (rest of the mod keeps working).

## Patterns (?? = wildcard)
- Shift up   : 0F 2F F5 76 ?? 0F B6 76 ?? 3B C6 [0F 8D ?? ?? ?? ??] 0F 2F DA 76 ??
               patch at +11: jge -> jmp  (E9 <rel+1> 90)
- Shift down : 66 83 FA 01 [7E ??] F3 0F 10 54 86 ?? F3 0F 59 05 ?? ?? ?? ??
               patch at +4: jle -> jmp   (EB ??)

## Results
| exe                    | version | shift up  | shift down | matches |
|------------------------|---------|-----------|------------|---------|
| GTAIV.exe              | 1.0.7.0 | 0xC7EEB9  | 0xC7EF01   | 1 / 1   |
| EFLC.exe (TLAD/TBoGT)  | 1.1.2.0 | 0xCC2819  | 0xCC2861   | 1 / 1   |

- 1.0.7.0 hits are exactly the hand-found addresses (docs/gearbox_notes.md).
- EFLC: same bytes at both spots, same distance between them (0x48).
- Transmission offset vehicle+0x10E0: used the same way in both exes
  (14x "lea reg,[reg+10E0]" in each). Strong hint the car layout is the same; not yet tested in game.
- Note: IV-SDK .NET officially runs on GTAIV.exe 1.0.7.0 / 1.0.8.0 only, so EFLC.exe 1.1.2.0
  is a test of the scanner, not (yet) a supported target.

## Still to test
- GTAIV.exe 1.0.8.0 (via ClonkAndre's downgrader on a copy of the Steam folder)
- Newest Steam/RGL 1.2.0.x, for later
