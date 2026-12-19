#!/bin/bash
set -euo pipefail
umask 077
base=$(realpath "${1:?请指定下载的 0.3.6 Radio + IMEI 固件路径}")
sdk=$(realpath "${SDK:?请设置 SDK 目录}")
cd "$(dirname "$0")"
src=$PWD
dest=${OUTPUT_DIR:-$src/dist}
dest=$(realpath -m "$dest")
test ! -e "$dest" || { echo 'dist 已存在，请在新目录构建'; exit 1; }
export PATH="$sdk/mtd/usr/sbin:$PATH"
export PYTHONPATH="$sdk/ubi-tools"
export LD_LIBRARY_PATH="$sdk/mtd/usr/lib/x86_64-linux-gnu"
echo "614c82987cf88ec5f4153230bd92478d7c567228a8ac9872d34754c8f72cfd3b  $base" | sha256sum -c -
work=$(mktemp -d)
echo "临时工作目录 $work"
cd "$work"
# Keep Zig's target CRT and link with GNU ld for the 2.22 ARM loader.
"$sdk/tool/ziglang/zig" cc -target arm-linux-gnueabi.2.22 -Os -Wall -Wextra -Werror -fno-lto -fPIC -pie -v "$src/radio.c" -ldl -o testpie 2>link.log
read -ra args <<< "$(sed -n 's/^ld.lld .* -o testpie //p' link.log)"
test "${#args[@]}" -gt 5
LD_LIBRARY_PATH="$sdk/arm/usr/lib/x86_64-linux-gnu" "$sdk/arm/usr/bin/arm-linux-gnueabi-ld" -pie -z now -z relro -s -o radio-backend "${args[@]}"
fakeroot -s meta -- python3 "$sdk/ubi-tools/bin/ubireader_extract_files" -k -x -o orig "$base"
root=$(echo orig/*/rootfs)
web=$root/opt/nvtl/webui
SDK="$sdk" bash "$src/screen/compile.sh"
python3 "$src/screen/patch.py" "$root/opt/nvtl/bin" .
sh -n nvtl_devui.sh
python3 "$src/configure_defaults.py" "$root"
sh -n "$root/opt/nvtl/bin/int.sh"
cp "$root/etc/radio.key" radio.key
cp "$root/opt/nvtl/etc/webui/imei_tool.pass" imei_tool.pass
assets="$src/../tools/webui"
for f in config.xml menu_layout.json webui_site_config.json;do
 cat "$assets/deploy/$f" > "$root/opt/nvtl/etc/webui/$f"
done
cat "$assets/imei_write.app.tmpl" > "$web/apps/imei_write/app.tmpl"
cat "$assets/imei_tool.sh" > "$root/opt/nvtl/bin/imei_tool.sh"
cat "$assets/imei.cgi" > "$web/public/cgi/imei.cgi"
fakeroot -i meta -s updated -- bash -eu -c '
install -m 755 -o 0 -g 0 devuiappd home-lte nvtl_devui.sh "$1/opt/nvtl/bin/"
install -m 644 -o 0 -g 0 NetworkCard.qml "$1/opt/nvtl/bin/"
install -m 600 -o 0 -g 0 radio.key "$1/etc/radio.key"
install -m 755 -o 0 -g 0 radio-backend "$2/radioctl" "$1/opt/nvtl/bin/"
install -m 755 -o 0 -g 0 "$2/radio.cgi" "$3/public/cgi/"
install -m 644 -o 0 -g 0 "$2"/{radio.html,radio.js,candidates.js} "$3/public/"
mkfs.ubifs -r "$1" -m 4096 -e 253952 -c 1484 -j 8388608 -l 4 -F -x zlib -o rootfs.ubifs
' _ "$root" "$src" "$web"
ubinize -p 262144 -m 4096 -s 4096 -O 4096 -o system-cn036-rebuilt.ubi "$src/rootfs.ini"
fakeroot -s checkmeta -- python3 "$sdk/ubi-tools/bin/ubireader_extract_files" -k -x -o verify system-cn036-rebuilt.ubi
v=$(echo verify/*/rootfs)
for f in etc/{sudoers,radio.key} opt/nvtl/bin/{radioctl,radio-backend,int.sh} opt/nvtl/webui/{apps/status_diagnostics/app.tmpl,public/{radio.html,radio.js,candidates.js,cgi/radio.cgi}};do cmp "$root/$f" "$v/$f";done
fakeroot -i checkmeta -- stat -c '%u:%g %a %n' "$v"/{etc/{radio.key,sudoers},opt/nvtl/bin/{radioctl,radio-backend,int.sh},opt/nvtl/webui/public/cgi/radio.cgi}
diff -qr --no-dereference "$root" "$v"
fakeroot -i checkmeta -- bash "$src/tests/check-imei.sh" "$v"
for f in home-lte devuiappd NetworkCard.qml nvtl_devui.sh; do
 cmp "$f" "$v/opt/nvtl/bin/$f"
done
qemu="$sdk/emu/usr/bin/qemu-arm-static"
test -x "$qemu"
python3 "$src/tests/defaults.py" "$v" "$qemu"
touch "$v/run/radio.lock"
for op in wrong readca live; do
 case $op in wrong) expected=auth;;readca) expected=qmi_init;;live) expected=qmi_init;;esac
 { if [ "$op" != wrong ];then cat radio.key;fi;echo " $op 0 0 0 0 0"; } |
   timeout 8 "$qemu" -L "$(realpath "$v")" -E LD_LIBRARY_PATH=/opt/nvtl/lib "$v/opt/nvtl/bin/radio-backend" > "$op.result" || test $? = 1
 grep -Fx "{\"error\":\"$expected\"}" "$op.result"
done
mkdir -m 700 "$dest"
install -m 600 system-cn036-rebuilt.ubi radio.key "$dest/"
cd "$dest"
sha256sum system-cn036-rebuilt.ubi > SHA256SUMS
sha256sum -c SHA256SUMS
