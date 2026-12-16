#!/bin/bash
set -euo pipefail
v=$1
n=$v/opt/nvtl
p=$n/etc/webui/imei_tool.pass
test "$(stat -c %u:%g:%a "$p")" = 0:0:600
cmp "$p" imei_tool.pass
for f in "$n/bin/imei_tool.sh" "$n/webui/public/cgi/imei.cgi"; do
 test "$(stat -c %u:%g:%a "$f")" = 0:0:755
 sh -n "$f"
done
grep -q '/imeiwrite/' "$n/etc/webui/config.xml"
grep -q 'imei_write' "$n/etc/webui/menu_layout.json"
grep -q 'imei_write' "$n/etc/webui/webui_site_config.json"
grep -q 'id="iw-pass"' "$n/webui/apps/imei_write/app.tmpl"
grep -q 'href="/radio.html"' "$n/webui/apps/status_diagnostics/app.tmpl"
sed -n '/^check_pass() {/,/^}/p' "$n/bin/imei_tool.sh" > check-only.sh
. ./check-only.sh
PASSF=$p
check_pass "$(cat imei_tool.pass)"
if check_pass 'invalid!';then exit 1;fi
echo 'PASS: authentication, permissions, menu and Radio link'
