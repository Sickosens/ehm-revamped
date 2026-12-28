#!/bin/sh
# Builds the two DLLs and the installer app from this folder. Needs Python 3 and the Zig compiler as a Python package:  pip install ziglang
set -e
cd "$(dirname "$0")"; mkdir -p out
INC=$(python3 -c "import ziglang,os;print(os.path.dirname(ziglang.__file__)+'/lib/libc/include/any-windows-any')")
python3 -m ziglang cc -target x86-windows-gnu -DMOD_PUBLIC -shared -O2 -w -s -o out/ehm_modern.dll src/ehm_modern.c src/heat.c src/version.rc
(cd loader && python3 -m ziglang cc -target x86-windows-gnu -shared -Os -fno-builtin -fno-sanitize=all -fno-stack-protector -nostdlib -isystem "$INC" -s -o ../out/d3d9.dll d3d9.c d3d9.def d3d9.rc -lkernel32 -luser32)
(cd installer && python3 -m ziglang cc -target x86-windows-gnu -O2 -s -municode -Wall -fno-ident -Wl,--subsystem,windows -o "../out/EHM Revamped Setup.exe" setup.c setup.rc -lkernel32 -luser32 -lgdi32 -ladvapi32 -lshell32 -lcomdlg32 -lcomctl32 -luxtheme -ldwmapi)
ls -l out
