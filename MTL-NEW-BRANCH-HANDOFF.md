# Dell XPS 14 9440 的 Nekodrop 新分支交接

在新会话中打开这份文件，并以最新官方 `main` 为基线验证这台 Dell 的 AX211。使用最新检出的项目技能 `.claude/skills/add-wifi-card/SKILL.md`。若检出版本也提供 `.agents/skills/add-wifi-card/SKILL.md`，阅读其中的分阶段流程及 `references/field-testing.md`、`radio-bringup.md` 和 `throughput.md`。每个阶段都按项目技能开展。先读 README、`docs/ADDING-A-CARD.md`、`docs/CARDS.zh-CN.md`、兼容表和 `docs/BE200.md`，再沿一款已支持的 AX210/AX211 和 Bz 网卡，查清服务选型、UMDF 绑定、`iwxradio` 启动、固件打包和还卡的完整路径。

## 官方进展和分支

- 此次查到官方 `main` 为 `c81784c`（3.3.7 Preview）。[PR #246](https://github.com/zheznanohana/nekodrop/pull/246) 已合入，最早随 v2.5.10 Preview 发布，之后进入 v2.6.0 稳定版。官方实现用原有 UMDF 代理、AX210 Gen3 传输和 Bz 的 MLD 路径，已接通正常服务目录、安装器、报告、还卡和固件下载。贡献者的 iPhone 双向传输记录与本机两项原始 CSR 一致，验证发生在另一台电脑。
- 官方 `25b26c9`（#331）还覆盖同 PCI ID 的 HR2 AX201。当前 `cards.h` 会按 RF 区分 GF 和 HR，并拒绝部分未知组合。核对当前代码对 MAC stepping 的判断，尤其是 A0 与 CDB 边界。不要把本机的 B0/GF 当成所有 7E40；也不要把 2729 等同于 7E40。官方 `4b9188f`（#549）继续调整了 Ma 接收 Block Ack 和并发 Wi-Fi 让行。[兼容表](https://github.com/zheznanohana/nekodrop/blob/main/docs/COMPATIBILITY.zh-CN.md) · [发行记录](https://github.com/zheznanohana/nekodrop/releases)
- 本地 `origin/main` 已成功抓取到 `c81784c`。远端 `gavinzhangth/nekodrop:main` 原为 `4b8e81e`，实测可快进，fork 独有 0 个提交，落后 966 个。普通推送和 GitHub `merge-upstream` 均被 GitHub 拒绝，因为本机 OAuth 凭据没有更新 Actions 工作流的 `workflow` 权限。GitHub 网页有已登录会话时可在 fork 主页面使用 **Sync fork → Update branch**，同步后复查两侧 SHA。也可以直接在独立工作树从本地已抓取的 `origin/main` 开新分支进行验证，无需等待远端同步。旧分支有暂存文件和未跟踪文件，保留整个原工作区，避免从旧分支整体合并或覆盖。

## 本机已经取得的证据

- Dell XPS 14 9440，Windows 11，`PCI\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20`。比对前先记录当前 Windows build、驱动版本和测试模式。2026-11-30 通过原项目 UMDF 的只读变体在 D0 合法采样，`CSR_HW_REV=0x00000441`、`CSR_HW_RF_ID=0x2010d000`，即 MA-B0 / GF-A0、CDB=0、jacket=1。Windows PnP 保留了采样，旧版 `winawdl_radio.exe --identify-mtl` 可重读。此机无需重复采样或启动 Linux Live USB。
- 固件候选 `iwlwifi-ma-b0-gf-a0-89.ucode` 与 `iwlwifi-ma-b0-gf-a0.pnvm`，解析版本 `89.a67023b2.0`，IML 13,944 字节。旧分支固定提交下载的 SHA-256 与官方 `scripts/fetch-deps.ps1` 一致。四组匹配 MAC/RF 的 PNVM 数据只能由真实 ALIVE 返回的平台 SKU 选定。API 83 仅作离线样本。旧分支验证过解析、地址表和合成通知，未在这台 Dell 上启动 API 89、验证设备 DMA 或完成无线 AirDrop。回环传输、合成帧和模拟管道的结果仅用于软件验证。
- 原厂恢复实测成功，Intel 24.70.0.3 / Netwtw14，当时 `oem399.inf`，扩展当时为 `oem400.inf`、`oem402.inf`。OEM 编号会变。恢复后实测 WLAN 重连、DNS 和 HTTPS。原厂诊断、WPP 与日志调查未得到能唯一判定 MAC stepping 和 RFID 的字段。直接 D0 采样才是依据。单独检查过的管理员进程缺少 `SeLockMemoryPrivilege`，该结果不能代表发行版服务的 LocalSystem 令牌，也不能据此判断设备 DMA 可达性。
- 旧工作区的 `MTL-TESTING.md`、`MTL-RECOVERY.md`、`PORTING-MTL.md` 包含证据和来源。实机恢复备份在 `D:\Nekodrop-AX211-Recovery-E7997C8C\2026-11-28`，三包共 17 个文件已核对。离线说明为同目录仓库根级的 `AX211-ALIVE-离线恢复.md`，即位于备份日期目录的上一级。原厂主包 `netwtw6e.inf_amd64_96d32eb1078116ad\Netwtw6e.INF` 可在设备管理器的“从磁盘安装”选回。联网前先确保说明在本地可打开，出问题时以文档中的设备管理器、安全模式及 WinRE 流程恢复。

## 旧分支取舍

- `feature/meteor-lake-7e40` 的远端截至本轮为 `a80bf8c`，本地 HEAD 为 `5b853b1`。撤回 KMDF 固件诊断及后续 UMDF 测试包准备仍在暂存区，本地 Git 提交曾因 1Password 签名未完成而失败。这与驱动签名或 GitHub 同步权限无关。
- 优先参考 `199e4ad` 的实机记录，`2b6c527` 的 UMDF D0 采样和 `a80bf8c` 中的 `ma_variant.h` 变体判定。需要补日志或确认官方确有缺口时，再查 `81a8739` 的 PNVM 与身份检查、`22170ee` 的 ALIVE、镜像分段和负例。官方与旧分支的命令假设有实际分歧，例如 #246 真机实现的监听队列用 `MGMT_TID`，旧分支按 SCD v3 选择 TID 8，优先按官方真机证据排查。
- 走过的弯路包括 `5b853b1` 的独立 KMDF 固件启动包、把微软内核签名当作前置条件、专门生成只匹配 Dell 的测试代理包。既有发布版的 UMDF、安装器和恢复逻辑都已覆盖 7E40。旧分支还改过老卡共享的命令超时槽位、队列校验、PNVM、换信道和错误恢复，其中超时槽位行为明确和基线不同。将这些改动作为参考资料，出现对应可复现故障再分别评审。

## 按批次实测

1. 先审阅最新官方代码和发布说明。核对源码或官方发布包版本、完整硬件 ID 与当前恢复基线。复用已验证的 CSR 记录。若官方实现可以运行，直接采官方基线的实机日志，凭差异决定是否写补丁。
2. 提前给出一次完整测试窗口供机主批准。窗口内用正常安装和接管流程，备好离线恢复文件和本地日志。按依赖顺序连续跑固件与 PNVM 初始化、`ready`、发现、电脑发 iPhone、iPhone 发电脑、小文件与大文件发送、哈希核对、停止还卡及 WLAN/DNS/HTTPS 恢复。按需批次通过且时间允许时，可在同一次授权窗口内接着测并发、同信道与异信道吞吐、重试或睡眠唤醒。每个模式记录各自的结果，批次末一次性汇总。若初始化失败或 Wi-Fi 恢复失败，保留第一次错误和完整日志并进入恢复。按完成的批次收集证据，无需为了每一项数据单独换驱动和开新会话。
3. 保持 Secure Boot、内存完整性和签名检查的现有设置。原厂驱动持有设备期间使用 Windows 诊断和已保存的采样。旧实验的一次性本机签名及信任授权只适用于当时的 UMDF 探测。本轮按正常项目流程提前说明可能的短时断网、所需授权、失败时的恢复步骤和验收标准。日志的个人设备名、地址、密钥和驱动备份留在本机。
