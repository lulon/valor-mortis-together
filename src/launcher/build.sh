#!/bin/sh
set -eu
python -m ziglang cc -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror -s -municode '-Wl,--subsystem,windows' -o VMCoop.exe launch.c export.c gvas.c ../../vmsync/codec.c -lkernel32 -luser32 -lbcrypt
