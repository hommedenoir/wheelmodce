#!/bin/sh
# Builds bin/WheelModCE-Patcher.exe and bin/WheelModCE.dll (32-bit Windows).
# Needs clang, lld-link and llvm-dlltool (LLVM). No Windows SDK needed.
set -e
cd "$(dirname "$0")"
T="-target i686-pc-windows-msvc -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-sse -Wall -Wno-unused-function"
mkdir -p ../obj ../bin
llvm-dlltool -m i386 -d kernel32.def -l ../obj/kernel32.lib -k
llvm-dlltool -m i386 -d winmm.def -l ../obj/winmm.lib -k
llvm-dlltool -m i386 -d user32.def -l ../obj/user32.lib -k
llvm-dlltool -m i386 -d dinput8.def -l ../obj/dinput8.lib -k
llvm-dlltool -m i386 -d d3d9.def -l ../obj/d3d9.lib -k
for f in pepatch wmpatcher crt wheelmodce ffb hud buttons; do clang $T -c $f.c -o ../obj/$f.o; done
lld-link /nologo /subsystem:console /entry:start /nodefaultlib /safeseh:no /out:../bin/WheelModCE-Patcher.exe ../obj/wmpatcher.o ../obj/pepatch.o ../obj/crt.o ../obj/kernel32.lib
lld-link /nologo /dll /entry:DllMain /nodefaultlib /safeseh:no /export:WheelModCE_Init=_WheelModCE_Init@0 /out:../bin/WheelModCE.dll ../obj/wheelmodce.o ../obj/ffb.o ../obj/hud.o ../obj/buttons.o ../obj/crt.o ../obj/kernel32.lib ../obj/winmm.lib ../obj/user32.lib ../obj/dinput8.lib ../obj/d3d9.lib
rm -f ../bin/*.lib ../bin/*.exp
echo "Build OK"
