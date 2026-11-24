# Dell XPS 14 9440 离线恢复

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

首次实验的风险包括临时断网、设备挂起、错误 DMA 和蓝屏。只读 CSR 也可能需要让原厂驱动让出设备。当前 INF 不匹配 MA，需可在本机正常安全设置下加载的诊断路径。每次升级到绑定、寄存器访问、DMA/固件启动均需机主明确许可。 [Microsoft PnPUtil](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax) · [Microsoft 离线驱动维护](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-driver-servicing-command-line-options-s14)
