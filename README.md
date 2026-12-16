# MiFi 8800L · CN 0.3.6 Radio + IMEI

[下载 0.3.6 首页网络卡片版和开发工具](https://github.com/tulay-hub/mifi-8800l/releases/tag/v0.3.6-radio-imei) · [Radio 源码](mifi/cn036-radio) · [串号管理页面](mifi/tools/webui) · [实机验收记录](mifi/cn036-radio/release/NOTES.md)

## 首页实时网络卡片

| 安装前 | 实机采样 1 | 实机采样 2 |
|---|---|---|
| ![空白页](mifi/cn036-radio/screen/evidence/before.png) | ![B3，RSRP -64 dBm，SNR 29 dB](mifi/cn036-radio/screen/evidence/f1.png) | ![B3，RSRP -68 dBm，SNR 11 dB](mifi/cn036-radio/screen/evidence/f2.png) |

[屏幕实现与限制](mifi/cn036-radio/screen) · [QML 界面](mifi/cn036-radio/screen/NetworkCard.qml) · [QMI 采集器](mifi/cn036-radio/screen/signal.c)

- **带实时卡片的完整镜像**为 [system-cn036-radio-imei-screen.ubi](https://github.com/tulay-hub/mifi-8800l/releases/download/v0.3.6-radio-imei/system-cn036-radio-imei-screen.ubi)。SHA-256 为 `435a2995c4f8595647b6e3aaf51d0f258dacafb897afe4a4dc34aec8fd7fd711`。
- **构建输入**为同一版本的 `system-cn036-radio-imei.ubi`，不含卡片。请使用 main 分支源码。脚本对原始 devuiappd 校验后再打补丁，不能用已打补丁的镜像重复构建。
- 实机用增量安装验证了卡片显示和刷新。完整镜像经过离线重建和解包校验，尚未整包刷入验证。已经安装卡片的设备无需重复刷机。
- 私有附件未加密，含设备凭据，请勿转发。

## 已验证范围

实机刷入后恢复 LTE CA，Radio 页面可访问，串号工具备份列表可读。实时载波查询可返回 PCI、EARFCN、带宽及激活状态。Radio 网页的频段编号仍有偏差，普通频段和全局聚合读取返回 `band_read` 和 `ca_read`。尚未验证锁频、组合写入或网速改善。首次启动可能重置设置、修改 NV/EFS 并自动重启。

## 开发与重建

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

构建脚本校验已发布的 0.3.6 镜像，重编译 ARM 后端和信号采集器，更新首页卡片、Radio 和串号工具，保留镜像内密钥，重新打包并通过 QEMU 检查启动。产物写入 `mifi/cn036-radio/dist/system-cn036-rebuilt.ubi`，打包时间和 UBI 标识可能改变哈希。请保留原始下载作为后续开发的输入。脚本在 dist 已存在时停止，避免覆盖已有产物。

管理入口为 `/radio.html` 和 `/imeiwrite/`。Radio 管理密钥见私有附件 `radio.key`。管理界面仅建议通过可信本地网络使用。

## 本次刷机前的配置备份

私有附件 `preflash-files-20261216-141110.tar` 保存 2026-12-16 14:11:10 刷机前的系统配置、应用数据、当时的后台及工具。它是文件级备份，不包含完整 NAND、基带或 EFS 镜像。不要将整包覆盖到新系统。以下命令只在本机展开外层归档并校验内部备份。

```bash
cd downloads
sha256sum -c preflash-files-20261216-141110.tar.sha256
mkdir -m 700 backup-check
tar -xf preflash-files-20261216-141110.tar -C backup-check
(cd backup-check/preflash-files-20261216-141110 && sha256sum -c SHA256SUMS)
```
