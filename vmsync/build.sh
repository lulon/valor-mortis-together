#!/bin/sh
# Build the native sync DLL for the verified Steam executable.
python -m ziglang cc -target x86_64-windows-gnu -shared -O2 -s -o main.dll main.c build_guard.c hook.c save.c state.c log.c attributes.c blob.c codec.c -lkernel32 -luser32 -lbcrypt
