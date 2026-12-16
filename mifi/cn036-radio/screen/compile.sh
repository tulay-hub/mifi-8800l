#!/bin/bash
set -euo pipefail
src=$(realpath "$(dirname "$0")")
sdk=$(realpath "${SDK:?SDK required}")
"$sdk/tool/ziglang/zig" cc -target arm-linux-gnueabi.2.22 -Os -Wall -Wextra -Werror -fno-lto -fPIC -pie -v "$src/signal.c" -ldl -o nas-pie 2>signal-link.log
read -ra args <<< "$(sed -n 's/^ld.lld .* -o nas-pie //p' signal-link.log)"
test "${#args[@]}" -gt 5
LD_LIBRARY_PATH="$sdk/arm/usr/lib/x86_64-linux-gnu" "$sdk/arm/usr/bin/arm-linux-gnueabi-ld" -pie -z now -z relro -s -o home-lte "${args[@]}"
