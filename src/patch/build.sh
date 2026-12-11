#!/bin/sh
# Build the native null-guard DLL. No Visual Studio needed — cross-compile with zig.
#   pip install ziglang    (or install zig directly)
# then:
python3 -m ziglang cc -target x86_64-windows-gnu -shared -O2 -s -o main.dll patch.c -lkernel32 -luser32
# Place main.dll at: <game>/ValorMortis/Binaries/Win64/ue4ss/Mods/vmcoop_patch/dlls/main.dll
