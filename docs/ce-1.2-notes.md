# Complete Edition 1.2 port - notes (2026-12-02)

**Status: done in 1.1.0-beta, tested in game in 1.2.0.43 (everything works). 1.2.0.59 still to check.**

## Signatures and offsets used (1.2.0.43 VA)
| part | address | note |
|---|---|---|
| car processing call | 0xC34535 -> 0xA4B4B0 | same 7 callers as 1.0.7.0's 0x9C9BA0 |
| motorbike call | 0xCEC554 -> 0xA4B4B0 | |
| FindPlayerPed | 0x93EBF0 | player info ped at +0x598 (was +0x58C) |
| shift up | 0xC30600 | `movzx eax,[esi+0x40] / cmp edi,eax / jge short` - own stub (wm_up_stub12) |
| shift down | 0xC3062B | `cmp dx,1 / jle` - same stub as before |
| D3D device reader | 0x601BF0, global 0x17ED8D8 | |
Car fields from about +0xDC0 upward: -0x50 (g_vd). Player info control flags 0x4BC -> 0x4C8 (g_pid).
Unchanged: matrix +0x20, +0x688, handling struct, wheel struct (0x170, flags +0x164).


Test install: D:\666666, GTAIV.exe FileVersion **1.2.0.43** (17,422,976 bytes), episodes as TLAD\ and TBoGT\
folders inside the game folder (no separate EFLC.exe). Steam's current version is 1.2.0.59 (not checked yet).

## What works already
- Patcher: patches cleanly, 0 bytes of game code changed. Code is not packed (entropy 6.5, normal prologues).
- Sections: .text .rdata .data .tls _RDATA .rsrc .reloc .rkstr .tbm

## What doesn't
- None of the 6 signatures match: the exe was rebuilt with a newer compiler, same logic, different bytes.
  The mod would start and switch the missing parts off (log says why).

## Car layout moved by -0x50 (at least from 0xF1C on)
Read from GTA's own natives in 1.2.0.43 (native registration: push func, push hash, call):
| what | 1.0.7.0 / EFLC | 1.2.0.43 | native (hash) |
|---|---|---|---|
| hazards bit 0x02 | car+0xF6C | car+0xF1C | SET_VEH_HAZARDLIGHTS (0x24B42ED2) -> 0xBCE310 |
| "indicator lights" bit 0x04 | car+0xF6C | car+0xF1C | SET_VEH_INDICATORLIGHTS (0x71D72486) -> 0xBCE340 |
| forced headlights, low 2 bits | car+0x1112 | car+0x10C2 | FORCE_CAR_LIGHTS (0x71B81DE7) -> 0xBC9B20 |
In 1.2 the natives get the car from a handle via `mov ecx,[0x12E22A4]; call 0x499D20` (pool GetAt).

Likely also -0x50 (to verify): left indicator 0xF6B->0xF1B, siren 0xF69->0xF19 / 0xF6E->0xF1E,
gas 0x10C8->0x1078, brake 0x10CC->0x107C, steer 0x10D8->0x1088, transmission 0x10E0->0x1090,
handling ptr 0xE18 and driver 0xFA0: unknown, may sit before the shifted block.

## To do
1. New 1.2 signatures: car + bike processing call, FindPlayerPed, gearbox shift up/down
   (find via the transmission functions: constants 0.6 clutch rule, 0.93 up-shift factor, 2000/3000 ms),
   Direct3D device global, light-drawing code (indicator bits).
2. Offset table per layout, chosen at start-up (e.g. by which signature set matches).
3. Verify every offset in game (drive log, FFB log) in D:\666666.
4. Check 1.2.0.59 (Steam) once its GTAIV.exe is available.
