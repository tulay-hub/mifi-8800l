#!/bin/sh
# ============================================================
# MiFi 8800L / 8000 —— IMEI（NV item 550）特权侧工具
#
# webui 的 /cgi/imei.cgi 以 lighttpd 身份通过 sudo 调用本脚本，
# sudoers 白名单只放行本文件的绝对路径，因此每个 op 必须自己
# 校验 passcode，不能依赖调用方的身份。
#
# 用法：
#   imei_tool.sh status
#   imei_tool.sh list
#   imei_tool.sh set     <15位IMEI> <passcode>
#   imei_tool.sh restore <latest|序号|备份文件名> <passcode>
#   imei_tool.sh reboot  <passcode>
#   imei_tool.sh setpass <新passcode>      # 仅 root 直接执行
#
# 输出：单行 JSON  {"ok":true|false,"msg":"...",<额外字段>}
# ============================================================

export PATH=$PATH:/opt/nvtl/bin
export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:/opt/nvtl/lib

ITEM=/nvm/num/550
PASSF=/opt/nvtl/etc/webui/imei_tool.pass
BAKDIR=/opt/nvtl/data/imei_backups
TMP=/dev/shm/imei_nv550.new
CUR=/dev/shm/imei_cur
CHK=/dev/shm/imei_chk
MDMLOG=/dev/shm/system_log
FAILF=/dev/shm/imei_fail_count
LOCKF=/dev/shm/imei_locked_until
MAXFAIL=5
LOCKSEC=120

# ---------------- 输出 ----------------

jesc() {
    printf '%s' "$1" | sed 's/\\/\\\\/g; s/"/\\"/g'
}

emit() {
    # $1 ok(true|false)  $2 msg  $3 额外字段(含前导逗号，或空)
    printf '{"ok":%s,"msg":"%s"%s}\n' "$1" "$(jesc "$2")" "$3"
}

# ---------------- passcode ----------------

now() { date +%s; }

locked_out() {
    [ -f "$LOCKF" ] || return 1
    until=$(cat "$LOCKF" 2>/dev/null)
    [ -n "$until" ] || return 1
    [ "$(now)" -lt "$until" ] && return 0
    rm -f "$LOCKF"
    return 1
}

note_fail() {
    n=$(cat "$FAILF" 2>/dev/null)
    case "$n" in ''|*[!0-9]*) n=0 ;; esac
    n=$((n + 1))
    printf '%s' "$n" > "$FAILF" 2>/dev/null
    if [ "$n" -ge "$MAXFAIL" ]; then
        printf '%s' "$(( $(now) + LOCKSEC ))" > "$LOCKF" 2>/dev/null
        rm -f "$FAILF"
    fi
}

clear_fail() {
    rm -f "$FAILF" "$LOCKF" 2>/dev/null
}

check_pass() {
    [ -f "$PASSF" ] || return 1
    [ -n "$1" ] || return 1
    printf '%s' "$1" | cmp -s - "$PASSF"
}

require_pass() {
    if locked_out; then
        left=$(( $(cat "$LOCKF" 2>/dev/null) - $(now) ))
        [ "$left" -lt 0 ] && left=0
        emit false "口令错误次数过多，请 ${left} 秒后重试" ""
        exit 0
    fi
    if ! check_pass "$1"; then
        note_fail
        emit false "操作口令不正确" ""
        exit 0
    fi
    clear_fail
}

# ---------------- NV550 编解码 ----------------
# byte[0]=0x08 长度标记；byte[1..8] 为 16 个 nibble，低半字节在前，
# 解码结果 = 填充位 'A' + 15 位 IMEI。

luhn_ok() {
    s=$1; n=${#s}; total=0; i=0
    while [ "$i" -lt "$n" ]; do
        idx=$((n - 1 - i))
        d=$(printf '%s' "$s" | cut -c$((idx + 1)))
        if [ $((i % 2)) -eq 1 ]; then
            d=$((d * 2))
            [ "$d" -gt 9 ] && d=$((d - 9))
        fi
        total=$((total + d))
        i=$((i + 1))
    done
    [ $((total % 10)) -eq 0 ]
}

make_blob() {
    s="A$1"
    fmt="\\010"
    i=0
    while [ "$i" -lt 16 ]; do
        lo=$(printf '%s' "$s" | cut -c$((i + 1)))
        hi=$(printf '%s' "$s" | cut -c$((i + 2)))
        case $lo in A|a) lov=10 ;; *) lov=$lo ;; esac
        case $hi in A|a) hiv=10 ;; *) hiv=$hi ;; esac
        fmt="$fmt\\$(printf '%03o' $(( (hiv << 4) + lov )))"
        i=$((i + 2))
    done
    printf "$fmt" > "$TMP"
}

read_nv() {
    rm -f "$1"
    nwcli qmi_idl read_file "$1" $ITEM 64 >/dev/null 2>&1
    [ -s "$1" ]
}

blob2imei() {
    od -An -tx1 -v "$1" | tr -s ' ' '\n' | sed '/^$/d' | head -9 | awk '
        NR == 1 { next }
        { lo = substr($1, 2, 1); hi = substr($1, 1, 1); printf "%s%s", lo, hi }
    ' | sed 's/^[aA]//'
}

blob2hex() {
    od -An -tx1 -v "$1" | tr -s ' ' ' ' | sed 's/^ //; s/ $//'
}

file_imei() {
    # 从备份文件名 nv550.<时间戳>.<IMEI>.bin 中取 IMEI
    b=$(basename "$1")
    printf '%s' "$b" | sed 's/^nv550\.[0-9_]*\.\([0-9]*\)\.bin$/\1/'
}

# ---------------- 状态 ----------------

modem_imei() {
    [ -f "$MDMLOG" ] || return 1
    grep -a -o 'imei = [0-9]*' "$MDMLOG" 2>/dev/null | tail -1 | sed 's/.*= *//'
}

backups_json() {
    [ -d "$BAKDIR" ] || { printf '[]'; return; }
    first=1
    printf '['
    for f in $(ls -1 "$BAKDIR" 2>/dev/null | sort -r | grep '^nv550\..*\.bin$'); do
        p="$BAKDIR/$f"
        [ -s "$p" ] || continue
        [ "$(wc -c < "$p")" -eq 9 ] || continue
        [ "$first" -eq 1 ] || printf ','
        first=0
        printf '{"file":"%s","imei":"%s","hex":"%s"}' \
            "$(jesc "$f")" "$(file_imei "$p")" "$(blob2hex "$p")"
    done
    printf ']'
}

do_status() {
    extra=""
    if read_nv "$CUR"; then
        nv=$(blob2imei "$CUR")
        extra=",\"imei\":\"$nv\",\"hex\":\"$(blob2hex "$CUR")\""
        modem=$(modem_imei)
        if [ -n "$modem" ]; then
            extra="$extra,\"modem\":\"$modem\""
            [ "$modem" != "$nv" ] && extra="$extra,\"pending\":true"
        fi
    else
        extra=",\"pending\":false"
    fi
    extra="$extra,\"backups\":$(backups_json)"
    emit true "ok" "$extra"
}

do_list() {
    emit true "ok" ",\"backups\":$(backups_json)"
}

# ---------------- 写入 ----------------

backup_current() {
    mkdir -p "$BAKDIR"
    if read_nv "$CUR"; then
        cp "$CUR" "$BAKDIR/nv550.$(date +%Y%m%d_%H%M%S).$(blob2imei "$CUR").bin" 2>/dev/null
    fi
}

write_verify() {
    # $1 = 待写入的 9 字节文件
    nwcli qmi_idl write_file "$1" $ITEM >/dev/null 2>&1 || return 1
    read_nv "$CHK" || return 2
    cmp -s "$1" "$CHK" || return 3
    return 0
}

do_set() {
    imei=$1
    require_pass "$2"

    case "$imei" in
        ''|*[!0-9]*) emit false "IMEI 必须全数字" ""; exit 0 ;;
    esac
    if [ ${#imei} -ne 15 ]; then
        emit false "IMEI 必须 15 位（当前 ${#imei} 位）" ""; exit 0
    fi
    if ! luhn_ok "$imei"; then
        emit false "Luhn 校验不通过，不是合法 IMEI" ""; exit 0
    fi

    make_blob "$imei"
    if [ "$(wc -c < "$TMP")" -ne 9 ]; then
        emit false "内部错误：编码结果不是 9 字节" ""; exit 0
    fi

    backup_current

    write_verify "$TMP"
    rc=$?
    case $rc in
        0) ;;
        1) emit false "写入 EFS 失败（nwcli）" ""; exit 0 ;;
        2) emit false "回读失败，无法确认写入结果" ""; exit 0 ;;
        3) emit false "回读与写入不一致" ""; exit 0 ;;
    esac

    emit true "已写入 NV550，重启后生效" \
        ",\"imei\":\"$imei\",\"hex\":\"$(blob2hex "$TMP")\",\"pending\":true"
}

# ---------------- 回滚 ----------------

pick_backup() {
    # $1 = latest | 序号(1=最新) | 文件名
    [ -d "$BAKDIR" ] || return 1
    list=$(ls -1 "$BAKDIR" 2>/dev/null | sort -r | grep '^nv550\..*\.bin$')
    [ -n "$list" ] || return 1
    case "$1" in
        ''|latest|LATEST)
            echo "$list" | head -1
            return 0
            ;;
        *[!0-9]*)
            # 文件名，禁止路径穿越
            case "$1" in
                */*|*..*) return 1 ;;
            esac
            case "$1" in
                nv550.*.bin) echo "$1"; return 0 ;;
            esac
            return 1
            ;;
        *)
            echo "$list" | sed -n "$(( $1 ))p"
            return 0
            ;;
    esac
}

do_restore() {
    which=$1
    require_pass "$2"

    f=$(pick_backup "$which")
    if [ -z "$f" ]; then
        emit false "找不到对应备份（可用：latest / 序号 / 备份文件名）" ""; exit 0
    fi
    src="$BAKDIR/$f"
    if [ ! -s "$src" ]; then
        emit false "备份文件不存在或为空" ""; exit 0
    fi
    if [ "$(wc -c < "$src")" -ne 9 ]; then
        emit false "备份文件不是 9 字节，拒绝写入" ""; exit 0
    fi

    target=$(file_imei "$src")
    case "$target" in ''|*[!0-9]*) emit false "备份文件名中的 IMEI 不可用" ""; exit 0 ;; esac

    backup_current

    write_verify "$src"
    rc=$?
    case $rc in
        0) ;;
        1) emit false "写入 EFS 失败（nwcli）" ""; exit 0 ;;
        2) emit false "回读失败，无法确认写入结果" ""; exit 0 ;;
        3) emit false "回读与备份不一致" ""; exit 0 ;;
    esac

    emit true "已回滚到 $target，重启后生效" \
        ",\"imei\":\"$target\",\"hex\":\"$(blob2hex "$src")\",\"file\":\"$(jesc "$f")\",\"pending\":true"
}

# ---------------- 其它 ----------------

do_reboot() {
    require_pass "$1"
    emit true "设备将在 2 秒后重启" ""
    ( sleep 2; reboot ) >/dev/null 2>&1 &
}

do_setpass() {
    if [ "$(id -u)" != "0" ]; then
        emit false "权限不足" ""; exit 0
    fi
    # 拒绝任何经过 sudo 转手的调用（lighttpd/CGI 都走 sudo），
    # 保证只有本机 root 直连 adb/shell 才能改口令。
    if [ -n "$SUDO_USER" ] || [ -n "$SUDO_UID" ]; then
        emit false "setpass 只允许本地 root 直接执行" ""; exit 0
    fi
    case "$1" in
        ''|*[!A-Za-z0-9]*) emit false "passcode 只能是字母数字" ""; exit 0 ;;
    esac
    if [ ${#1} -lt 8 ]; then
        emit false "passcode 至少 8 位" ""; exit 0
    fi
    printf '%s' "$1" > "$PASSF"
    chmod 600 "$PASSF"
    clear_fail
    emit true "passcode 已更新" ""
}

case "$1" in
    status)  do_status ;;
    list)    do_list ;;
    set)     do_set "$2" "$3" ;;
    restore) do_restore "$2" "$3" ;;
    reboot)  do_reboot "$2" ;;
    setpass) do_setpass "$2" ;;
    *)       emit false "未知操作" "" ;;
esac
