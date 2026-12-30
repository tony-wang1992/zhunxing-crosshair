#!/bin/sh
# 用 Zig cc 交叉编译 Windows x64（本机为 Linux 时）
set -e
cd "$(dirname "$0")"
ZIG="${ZIG:-$HOME/workspace/tools/zig-x86_64-linux-0.17.1/zig}"
mkdir -p dist
"$ZIG" rc src/app.rc dist/app.res
"$ZIG" cc -target x86_64-windows-gnu -std=c17 -O2 -Wall -Wextra \
  -o dist/zhunxing.exe src/main.c dist/app.res \
  -lgdiplus -luser32 -lgdi32 -lshell32 -ladvapi32 \
  -Wl,--subsystem,windows -s
echo "built dist/zhunxing.exe"
