#!/bin/sh
# Builds wsusoff.exe (32-bit, runs on Windows XP RTM to Windows 7) and runs the unit tests.
set -e
cd "$(dirname "$0")"
gcc -Wall -Wextra -o test_core test_core.c core.c && ./test_core
python3 gen_manifest.py ../manifest.csv > manifest.h
i686-w64-mingw32-windres wsusoff.rc wsusoff.res.o
i686-w64-mingw32-gcc -std=gnu99 -Os -Wall -municode -o wsusoff.exe main.c gui.c core.c wsusoff.res.o \
  -lwininet -ladvapi32 -lcomctl32 -lgdi32 -lshell32 -static-libgcc -s \
  -Wl,--major-subsystem-version,5,--minor-subsystem-version,1,--major-os-version,5,--minor-os-version,1
