# Dell XPS 14 9440 离线恢复

**2026-11-28 当前基线**为 Intel 24.70.0.3（`oem399.inf`），扩展为 `oem402.inf`（KillerNetworkExtension）及 `oem400.inf`（PieExtension）。三包已按已发布 INF 的 SHA-256 从 DriverStore 精确匹配，并复制至 `build/mtl-recovery/2026-11-28/`。17 个文件全部逐一校验通过。以下 11 月 24 日的备份作为历史版本保留。

2026-11-24 查询到当前驱动是 Intel `oem293.inf`（原名 `netwtw6e.inf`，24.40.0.4），两个扩展为 `oem219.inf`（KillerNetworkExtension）和 `oem129.inf`（PieExtension）。`oem49.inf` 是较旧的候选，当前未使用。OEM 编号随重装变化，操作前必须重新查询。

已从 DriverStore 将三个完整包复制至本地 `build/mtl-recovery/`。用 Windows/INF 中已发布 INF 的 SHA-256 选择源目录，再逐文件比对源与副本。主包 13 个文件，两个扩展包各 2 个，每包有一份 SHA-256 清单。该目录被 Git 忽略，清理 build 会删除它。在**任何绑定实验前**另存到可从 WinRE 读取的外部介质，检查清单，准备另一台设备读取本页、已知可用的联网备用方式，以及由机主保管的 BitLocker 恢复密钥。无需把密钥或 WLAN 密码交给协作者。

### 能进入 Windows 但无线消失

本地采集从驱动绑定到自动还卡的流程可以离线运行。聊天断开时让采集进程继续，读取记录最多等 30 秒，Windows 换驱动还需要额外时间。UMDF 探测包绑定后，设备管理器在“系统设备”中显示 `nekodrop Meteor Lake identity probe (UMDF)`；如果启动失败，也检查“其他设备”。用“属性 → 详细信息 → 硬件 ID”确认 `PCI\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20`。当窗口意外退出、还卡失败或报告需要重启时，按下文手动处理。

实验前记录服务状态、原来绑定的 INF、实验包分配的 OEM 名称。用设备管理器按硬件 ID 找到物理 AX211。先停止实验服务及无线进程，防止自动重新接管。用“更新驱动程序 → 浏览我的电脑 → 让我从列表中选取 / 从磁盘安装”选择备份主包的 netwtw6e.inf 及对应 AX211。若包已丢失，可在获准的管理员控制台对备份目录执行 `pnputil /add-driver "<备份目录>\*.inf" /subdirs /install`，再检查实际绑定；Windows 会按驱动排名选择。

核对服务提供者、原名、硬件 ID 和实验前记录，仅对**已确认的实验包**执行 `pnputil /delete-driver <实验包的oemNN.inf> /uninstall`。保留 Intel 主包和扩展。必要时 `pnputil /scan-devices` 并重启。若设备管理器仍显示禁用，恢复该物理适配器。检查 WLAN AutoConfig、系统 Wi-Fi 列表、AP 重连以及 DNS/互联网访问。项目原版 restore.ps1 的设备白名单不含 7E40，不能把它作为唯一恢复方式。

### 蓝屏、启动循环或离线

先进入 WinRE 的“启动设置 → 安全模式”，能进入系统时按上述步骤处理。若无法启动，使用 WinRE 或 Windows 安装介质的“修复计算机”。在命令提示符用 `diskpart` 的 `list volume`、`exit` 及 `dir D:\Windows` 核实离线 Windows 盘符；如卷已锁定，由机主在本地解锁。以下用 D: 代表**已核实**的 Windows 卷，E: 代表备份介质。

1. `dism /Image:D:\ /Get-Drivers /Format:Table` 查清实验包。再用 `dism /Image:D:\ /Get-DriverInfo /Driver:oemNN.inf` 复核原始 INF、提供者及日期。无法确认就停止移除操作。
2. 仅对已核实的实验包使用 `dism /Image:D:\ /Remove-Driver /Driver:oemNN.inf`。丢失原厂包时，使用 `dism /Image:D:\ /Add-Driver /Driver:E:\Nekodrop-AX211-Recovery-E7997C8C\2026-11-28 /Recurse`。重新启动，根据需要通过安全模式阻止实验服务自动启动；复查 PnP 和 WLAN。
3. 保留本地 minidump、SetupAPI.dev.log、失败阶段和原厂还卡结果。若仍不能启动，使用预备好的系统还原点或既有系统备份；停止后续实验。

## 第一次 Windows Hardware Probe Only 测试方案

2026-11-30 已获机主批准，完成 UMDF 采集并在正常 Windows 中自动恢复原厂驱动，联网及证书清理验收通过。三个原厂包、校验清单和离线说明已另存到移动盘。安全模式和 WinRE 仍是未经实机演练的备用步骤。[实测记录](MTL-TESTING.md)

**范围与风险**　仅在本机本地控制台短暂替换 Intel 功能驱动。Windows WLAN 会中断，设备会重新枚举；可能因签名策略、BAR 资源、设备电源或 PnP 重启要求而失败，也有设备挂起或蓝屏风险。终端或系统异常退出时，进程里的 finally 无法保证执行。测试从本地磁盘启动，备份和本页另存到可从 WinRE 读取的介质。此次目标是取得两个 CSR 和验证还卡。固件启动、DMA、发射、AirDrop 传输均另行批准。

1. **准备和签名。** 机主在场，备好备用联网方式、BitLocker 恢复密钥及上文三包的经校验副本。记下 Intel 版本、主包和扩展的发布名，确认 Wi-Fi 已连 AP 且 DNS 和联网正常。运行 `scripts/mtl-hardware-probe.ps1` 保存绑定基线，运行 `-SelfTest` 模拟回滚。优先用 UMDF 包。只编译用 `driver/regproxy/build.ps1 -MeteorLakeProbe`，输出未签名。若批准签名，可用原项目的 `scripts/package-driver.ps1 -MeteorLakeProbe` 生成独立的 signed-* 目录。它沿用 SignTool，创建一次性的当前用户代码签名证书，导出公钥并删除私钥。已有合适证书可指定 `-SignerThumbprint`；该证书和私钥由原持有人管理。

   签名和本机信任是两个独立决定。已有受信任签名时，直接进入包校验。若使用项目的本地证书方案，先由机主核对本轮公钥指纹，审阅发行版安装器对 LocalMachine 的 Root 和 TrustedPublisher 两个证书存储的操作，记录各存储中该指纹的原始状态，再决定是否在这台测试机信任该证书。信任变更影响整台机器。签名脚本与采集脚本均不导入证书。仅信任本轮已核对的包签名，并保留其他应用使用的证书。还卡并清理包后，从对应存储移除本轮新增的确切指纹，复查信任基线。设备管理策略拒绝时停止。KMDF 方案另需符合内核签名策略的 INF/SYS 包。[项目安装器](installer/install.ps1) · [打包脚本](scripts/package-driver.ps1)

2. **执行。** 机主批准短暂断网后，在本地管理员控制台运行下方命令，将路径换成本次签名目录及备份中的原始 Intel INF。脚本核对唯一在线硬件 ID、Intel 提供者、服务、活动 INF 哈希以及目录中 INF 和驱动二进制的签名。UMDF 使用 Authenticode 校验，KMDF 使用内核策略。脚本重新导出活动 Intel 主包，并把恢复收据写到 build/mtl-recovery/probe-* 后才临时绑定。采集时省略传输类型和包路径会选 UMDF。仅指定包路径的旧命令按目录中唯一的诊断 INF 选择类型，显式指定 KMDF 仍可选用内核探测包。脚本无参数运行仍是只读查询。

   ```powershell
   .\scripts\mtl-hardware-probe.ps1 -CaptureAndRestore -Transport UMDF -ProbePackage '<受信任 UMDF 探测包目录>' -IntelBackupInf '<离线备份中 netwtw6e.inf 的完整路径>'
   ```

3. **采集与自动恢复。** 绑定调用返回后，脚本最多等 30 秒，要求记录中的时间和 PCI/subsystem/PCI revision 对应本轮测试和该设备；将原始结果保存到收据目录的 capture.txt。已知候选、未知变体、全一读数、空 OTP、超时和绑定异常都进入恢复步骤。脚本重新选择导出的 Intel 包，检查同一实例、原 INF、版本、提供者、服务和 PnP OK，然后仅移除本轮新暂存且 INF 哈希相同的探测包。不自动重启。若报告需要重启或恢复失败，就按上文设备管理器、安全模式或 WinRE 路线处理。
4. **验收。** 采集验收要求新记录包含两项原始 CSR、有效 MAC/RF 或明确拒绝原因，并可用 --decode-mtl 在 Windows 上重放。还卡验收要求原网卡和扩展可见、PnP Started、Windows 能列出 WLAN、重连原 AP、DNS 和互联网访问恢复。若出现错误状态、反复重连、蓝屏或签名拒绝，记录实验阶段和 SetupAPI 日志，先恢复日常网络。确认数据可重放且还卡成功后，才讨论下一阶段实机启动固件。

[Microsoft 驱动选择 API](https://learn.microsoft.com/en-us/windows/win32/api/newdev/nf-newdev-updatedriverforplugandplaydevicesw) · [PnPUtil](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax) · [离线驱动维护](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-driver-servicing-command-line-options-s14)

## 首次固件启动的实机窗口

独立 KMDF 包 `nekodrop-mtl-alive.inf` 在设备管理器的“系统设备”中显示为 **nekodrop AX211 firmware ALIVE diagnostic**。绑定后等待本地管理员的单次请求。驱动核对本次 Dell 的硬件标识和固定 SHA-256 的 API 89 镜像，使用本设备 WDF 公共缓冲区的逻辑地址启动固件并返回 ALIVE 原始字节。[WDF 公共缓冲区](https://learn.microsoft.com/en-us/windows-hardware/drivers/wdf/using-common-buffers)

**签名检查**　在仓库根目录运行以下命令，可在原厂 Wi-Fi 在线时检查当前包。本地构建返回 `No signature found`。构建生成的 `build/kdriver-alive/nekodrop-mtl-alive.cab` 包含驱动、INF、CAT、固件、许可证和 PDB，可交由有资质的签名方处理。上次 UMDF 测试的本地证书不满足本阶段要求。[Microsoft 内核签名策略](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-)

```powershell
.\scripts\mtl-hardware-probe.ps1 -CheckFirmwareAlivePackage
```

**绑定前**　机主在场，打开离线说明，关闭正在写入的重要文件。核对 Intel 主包和两个扩展、备份及其清单，备好备用联网方式和 BitLocker 恢复密钥。首次固件启动可能造成断网、设备挂起、系统内存损坏或蓝屏。换回 Intel 只能恢复设备绑定。取得受信任包并批准本轮断网后，把 `$signed` 设为已签名包中含 INF 的目录，在本机管理员 PowerShell 执行。

```powershell
$intel = '.\build\mtl-recovery\2026-11-28\netwtw6e.inf_amd64_96d32eb1078116ad\Netwtw6e.INF'
.\scripts\mtl-hardware-probe.ps1 -CheckFirmwareAlivePackage -ProbePackage $signed
# Proceed only after the signed-package check succeeds.
.\scripts\mtl-hardware-probe.ps1 -FirmwareAliveAndRestore -ProbePackage $signed -IntelBackupInf $intel
```

**采集与还卡**　脚本核对签名、固件、原厂 INF 和 Intel 网卡的 IPv4/DNS/HTTPS 基线，导出原厂主包，并在 `build/mtl-recovery/probe-*` 写入基线。启动请求返回后先保存 `alive.txt`，再还卡，并将绑定和联网结果写入 `restored.json`。蓝屏或断电时可能只有基线收据。

**断网时**　保持本地窗口打开，脚本在请求失败时也会尝试还卡。若窗口终止或设备不能启动，按本文“能进入 Windows 但无线消失”一节，在设备管理器按硬件 ID 找到 AX211，用备份中的 `Netwtw6e.INF` 选回 Intel。需要移除诊断包时，先核实发布项的原始名为 **nekodrop-mtl-alive.inf**，提供者为 **nekodrop project**。Windows 提示重启时，保存文件后重启。启动循环按本文 WinRE 一节处理。还卡后核对 Intel 主包、两个扩展、WLAN 和互联网。

**验收**　脚本仅接受 `ok=1 hwTouched=1 masterStopped=1`、ALIVE v6 长度 144、状态 `cafe`，以及与原始字节一致的非零 SKU。`hwTouched=1 masterStopped=0` 表示设备未确认总线主控已停止。驱动将公共缓冲区保留至 Windows 的 ReleaseHardware 回调。即使随后还卡成功，该轮固件验收仍记为失败。成功后可用保存的 SKU 匹配离线 PNVM。加载 PNVM 和启用射频属于后续窗口。[Microsoft ReleaseHardware 生命周期](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdfdevice/nc-wdfdevice-evt_wdf_device_release_hardware)
