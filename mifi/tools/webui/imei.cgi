#!/bin/sh
# ============================================================
# webui 门面 CGI —— 以 lighttpd(uid 4000) 身份运行
#
# 只做三件事：解析参数、裁剪非法字符、把 passcode 原样转交，
# 然后调用 sudo 白名单里的特权脚本 /opt/nvtl/bin/imei_tool.sh。
# 真正的校验（passcode、Luhn、备份、回读比对）全部在特权侧完成。
#
#   GET /cgi/imei.cgi?op=status
#   GET /cgi/imei.cgi?op=list
#   GET /cgi/imei.cgi?op=set&imei=<15位数字>&pass=<passcode>
#   GET /cgi/imei.cgi?op=restore&which=latest&pass=<passcode>
#   GET /cgi/imei.cgi?op=reboot&pass=<passcode>
# ============================================================

TOOL=/opt/nvtl/bin/imei_tool.sh

printf 'Content-Type: application/json\r\n'
printf 'Cache-Control: no-store\r\n'
printf 'X-Content-Type-Options: nosniff\r\n'
printf '\r\n'

op=""
imei=""
pass=""
which=""

OLDIFS=$IFS
IFS='&'
for pair in $QUERY_STRING; do
    k=${pair%%=*}
    v=${pair#*=}
    case "$k" in
        op)    op=$(printf '%s' "$v" | tr -cd 'A-Za-z') ;;
        imei)  imei=$(printf '%s' "$v" | tr -cd '0-9') ;;
        pass)  pass=$(printf '%s' "$v" | tr -cd 'A-Za-z0-9') ;;
        which) which=$(printf '%s' "$v" | tr -cd 'A-Za-z0-9._-') ;;
    esac
done
IFS=$OLDIFS

case "$op" in
    status)
        exec sudo -n "$TOOL" status 2>/dev/null
        ;;
    list)
        exec sudo -n "$TOOL" list 2>/dev/null
        ;;
    set)
        if [ -z "$imei" ]; then
            printf '{"ok":false,"msg":"缺少 imei 参数"}\n'
            exit 0
        fi
        exec sudo -n "$TOOL" set "$imei" "$pass" 2>/dev/null
        ;;
    restore)
        [ -z "$which" ] && which=latest
        exec sudo -n "$TOOL" restore "$which" "$pass" 2>/dev/null
        ;;
    reboot)
        exec sudo -n "$TOOL" reboot "$pass" 2>/dev/null
        ;;
    *)
        printf '{"ok":false,"msg":"未知 op"}\n'
        ;;
esac
