# Dell XPS 14 9440 离线恢复

**2026-11-28 当前基线**为 Intel 24.70.0.3（`oem399.inf`），扩展为 `oem402.inf`（KillerNetworkExtension）及 `oem400.inf`（PieExtension）。三包已按已发布 INF 的 SHA-256 从 DriverStore 精确匹配，并复制至 `build/mtl-recovery/2026-11-28/`。17 个文件全部逐一校验通过。以下 11 月 24 日的备份作为历史版本保留。

2026-11-24 查询到当前驱动是 Intel `oem293.inf`（原名 `netwtw6e.inf`，24.40.0.4），两个扩展为 `oem219.inf`（KillerNetworkExtension）和 `oem129.inf`（PieExtension）。`oem49.inf` 是较旧的候选，当前未使用。OEM 编号随重装变化，操作前必须重新查询。

已从 DriverStore 将三个完整包复制至本地 `build/mtl-recovery/`。用 Windows/INF 中已发布 INF 的 SHA-256 选择源目录，再逐文件比对源与副本；主包 13 个文件，两个扩展包各 2 个，每包有一份 SHA-256 清单。该目录被 Git 忽略，清理 build 会删除它。在**任何绑定实验前**另存到可从 WinRE 读取的外部介质，检查清单，准备另一台设备读取本页、已知可用的联网备用方式，以及由机主保管的 BitLocker 恢复密钥。无需把密钥或 WLAN 密码交给协作者。当前只验证了文件副本；回装和 WinRE 流程仍待验证。

### 能进入 Windows 但无线消失

实验前记录服务状态、原来绑定的 INF、实验包分配的 OEM 名称。用设备管理器按硬件 ID 找到物理 AX211。先停止实验服务及无线进程，防止自动重新接管。用“更新驱动程序 → 浏览我的电脑 → 让我从列表中选取 / 从磁盘安装”选择备份主包的 netwtw6e.inf 及对应 AX211。若包已丢失，可在获准的管理员控制台对备份目录执行 `pnputil /add-driver "<备份目录>\*.inf" /subdirs /install`，再检查实际绑定；Windows 会按驱动排名选择。

核对服务提供者、原名、硬件 ID 和实验前记录，仅对**已确认的实验包**执行 `pnputil /delete-driver <实验包的oemNN.inf> /uninstall`。保留 Intel 主包和扩展。必要时 `pnputil /scan-devices` 并重启。若设备管理器仍显示禁用，恢复该物理适配器。检查 WLAN AutoConfig、系统 Wi-Fi 列表、AP 重连以及 DNS/互联网访问。项目原版 restore.ps1 的设备白名单不含 7E40，不能把它作为唯一恢复方式。

### 蓝屏、启动循环或离线

先进入 WinRE 的“启动设置 → 安全模式”，能进入系统时按上述步骤处理。若无法启动，使用 WinRE 或 Windows 安装介质的“修复计算机”。在命令提示符用 `diskpart` 的 `list volume`、`exit` 及 `dir D:\Windows` 核实离线 Windows 盘符；如卷已锁定，由机主在本地解锁。以下用 D: 代表**已核实**的 Windows 卷，E: 代表备份介质。

1. `dism /Image:D:\ /Get-Drivers /Format:Table` 查清实验包。再用 `dism /Image:D:\ /Get-DriverInfo /Driver:oemNN.inf` 复核原始 INF、提供者及日期。无法确认就停止移除操作。
2. 仅对已核实的实验包使用 `dism /Image:D:\ /Remove-Driver /Driver:oemNN.inf`。丢失原厂包时，使用 `dism /Image:D:\ /Add-Driver /Driver:E:\mtl-recovery /Recurse`。重新启动，根据需要通过安全模式阻止实验服务自动启动；复查 PnP 和 WLAN。
3. 保留本地 minidump、SetupAPI.dev.log、失败阶段和原厂还卡结果。若仍不能启动，使用预备好的系统还原点或既有系统备份；停止后续实验。

## 第一次 Windows Hardware Probe Only 测试方案（待机主批准）

**范围与风险**　仅在本机本地控制台短暂替换 Intel 功能驱动。Windows WLAN 会中断，设备会重新枚举；可能因签名策略、BAR 资源、设备电源或 PnP 重启要求而失败，也有设备挂起或蓝屏风险。终端或系统异常退出时，进程里的 finally 无法保证执行。测试从本地磁盘启动，备份和本页另存到可从 WinRE 读取的介质。此次目标是取得两个 CSR 和验证还卡。固件启动、DMA、发射、AirDrop 传输均另行批准。

1. **准备。** 机主在场，备好备用联网方式、BitLocker 恢复密钥及上文三包的经校验副本。先记下原 Intel 版本、主包和扩展的发布名，确认本机 Wi-Fi 已连 AP 且 DNS/联网正常。运行 `scripts/mtl-hardware-probe.ps1` 保存绑定基线，运行 `-SelfTest` 检查模拟回滚。当前本地构建的 CAT 未签名，不能进入实机测试。需要先取得可在此机现行 Windows 内核签名策略下加载、与该 INF 和 SYS 匹配的受信任签名包。保留现有系统保护。
2. **执行。** 机主批准这一轮后，在本地管理员控制台运行下方命令，将路径换成已签名包及备份中实际的原始 Intel INF。脚本核对唯一在线硬件 ID、Intel 提供者、服务、活动 INF 哈希以及 SYS/INF 的目录签名，重新导出活动 Intel 主包并将恢复收据写入 build/mtl-recovery/probe-*。完成这些检查后才临时绑定诊断驱动。

   ```powershell
   .\scripts\mtl-hardware-probe.ps1 -CaptureAndRestore -ProbePackage '<受信任探测包目录>' -IntelBackupInf '<离线备份中 netwtw6e.inf 的完整路径>'
   ```

3. **采集与自动恢复。** 绑定调用返回后，脚本最多等 30 秒，要求记录中的时间和 PCI/subsystem/PCI revision 对应本轮测试和该设备；将原始结果保存到收据目录的 capture.txt。已知候选、未知变体、全一读数、空 OTP、超时和绑定异常都进入恢复步骤。脚本重新选择导出的 Intel 包，检查同一实例、原 INF、版本、提供者、服务和 PnP OK，然后仅移除本轮新暂存且 INF 哈希相同的探测包。不自动重启。若报告需要重启或恢复失败，就按上文设备管理器、安全模式或 WinRE 路线处理。
4. **验收。** 采集验收要求新记录包含两项原始 CSR、有效 MAC/RF 或明确拒绝原因，并可用 --decode-mtl 在 Windows 上重放。还卡验收要求原网卡和扩展可见、PnP Started、Windows 能列出 WLAN、重连原 AP、DNS 和互联网访问恢复。若出现错误状态、反复重连、蓝屏或签名拒绝，记录实验阶段和 SetupAPI 日志，先恢复日常网络。确认数据可重放且还卡成功后，才讨论下一阶段实机启动固件。

[Microsoft 驱动选择 API](https://learn.microsoft.com/en-us/windows/win32/api/newdev/nf-newdev-updatedriverforplugandplaydevicesw) · [PnPUtil](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax) · [离线驱动维护](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-driver-servicing-command-line-options-s14)
