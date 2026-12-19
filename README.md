# MiFi 8800L · CN 0.3.6 Radio + IMEI

[下载 2026-12-19 完整固件 ZIP](https://github.com/tulay-hub/mifi-8800l/releases/tag/v0.3.6-20261219) · [发布说明](mifi/cn036-radio/release/NOTES.md) · [Radio 源码](mifi/cn036-radio) · [串号页](mifi/tools/webui)

最新包包含系统镜像、中文图文和纯文本说明、实机截图及校验文件。管理员、串号写入和 Radio 管理的默认值已统一，详见包内说明。首次启动单独生成主 Wi-Fi 和访客密码。仅在可信网络使用，请勿公开包内凭据。首次启动脚本可能改写 NV/EFS、恢复出厂设置并自动重启。

## 首页实时网络卡片

| 安装前 | 实机采样 1 | 实机采样 2 |
|---|---|---|
| ![空白页](mifi/cn036-radio/screen/evidence/before.png) | ![B3，RSRP -64 dBm，SNR 29 dB](mifi/cn036-radio/screen/evidence/f1.png) | ![B3，RSRP -68 dBm，SNR 11 dB](mifi/cn036-radio/screen/evidence/f2.png) |

[屏幕实现与限制](mifi/cn036-radio/screen) · [QML 界面](mifi/cn036-radio/screen/NetworkCard.qml) · [QMI 采集器](mifi/cn036-radio/screen/signal.c)

本版镜像 `system-cn036-20261219.ubi` 的 SHA-256 为 `5c6e5e7b227bcf93a7d3482802126939a8f174ba0fa9ec7b69b108b727dd9d23`。屏幕补丁及选频曾在实机增量验收，本次 ZIP 已离线检查，尚未整包刷入验证。

## 实机增量验证 · LTE 选频

实机入口为 `/radio.html`。输入频段管理口令后选择“读取当前配置”，使用单选、多选或快捷按钮，最后点击“应用频段”。恢复时先点击“恢复本次开机初始设置”，再点击“应用频段”。初始设置指本次开机后首次成功读取的值。配置使用 NAS 本次开机有效模式。切频可能短时断网。

在 8800L 上通过真实 WebKit 页面读到 27 项，实测应用 B3、重新读取和恢复原始 256 位掩码。多选已验证界面和离线逻辑。原厂 CA 配置查询失败时显示实际载波和激活状态，开关写入禁用。指定多个频段不能强制聚合，单选 B3 也可能同时激活两条 B3 载波。EARFCN 1200 至 1949 的误报 B4 已更正为 B3，2400 至 2649 的误报 B6 已更正为 B5。

## 开发与重建

以下命令下载较早的同版本底包和工具供重建使用。构建输入必须是未打屏幕补丁的原始镜像。

在 Linux x86_64 上准备 GitHub CLI、Bash、Python 3.13、Node.js、GCC、fakeroot、unzip 和 dpkg-deb。克隆仓库后在根目录执行。若已有本地 downloads 目录，可跳过下载。

```bash
umask 077
mkdir downloads
gh release download v0.3.6-radio-imei -R tulay-hub/mifi-8800l -D downloads
(cd downloads && sha256sum -c system-cn036-radio-imei.ubi.sha256 && sha256sum -c cn036-development.sha256)
export SDK="$(mktemp -d)"
tar -xf downloads/cn036-build-tools.tar -C "$SDK"
tar -xzf downloads/cn036-ubi-tools.tar.gz -C "$SDK"
unzip -q "$SDK/zig.zip" -d "$SDK/tool"
dpkg-deb -x "$SDK/arm.deb" "$SDK/arm"
dpkg-deb -x "$SDK/qemu.deb" "$SDK/emu"
bash mifi/cn036-radio/tests/run.sh
bash mifi/cn036-radio/build.sh downloads/system-cn036-radio-imei.ubi
```

构建脚本校验已发布的 0.3.6 镜像，重编译 ARM 后端和信号采集器，更新首页卡片、Radio 和串号工具，应用本版默认口令，重新打包并通过 QEMU 检查启动。产物写入 `mifi/cn036-radio/dist/system-cn036-rebuilt.ubi`，打包时间和 UBI 标识可能改变哈希。请保留原始下载作为后续开发的输入。脚本在 dist 已存在时停止，避免覆盖已有产物。

管理入口为 `/radio.html` 和 `/imeiwrite/`。旧 Release 中 radio.key 仅对应原始底包。管理界面仅建议通过可信本地网络使用。

## 本次刷机前的配置备份

私有附件 `preflash-files-20261216-141110.tar` 保存 2026-12-16 14:11:10 刷机前的系统配置、应用数据、当时的后台及工具。它是文件级备份，不包含完整 NAND、基带或 EFS 镜像。不要将整包覆盖到新系统。以下命令只在本机展开外层归档并校验内部备份。

```bash
cd downloads
sha256sum -c preflash-files-20261216-141110.tar.sha256
mkdir -m 700 backup-check
tar -xf preflash-files-20261216-141110.tar -C backup-check
(cd backup-check/preflash-files-20261216-141110 && sha256sum -c SHA256SUMS)
```
