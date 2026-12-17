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
2. 仅对已核实的实验包使用 `dism /Image:D:\ /Remove-Driver /Driver:oemNN.inf`。丢失原厂包时，使用 `dism /Image:D:\ /Add-Driver /Driver:E:\mtl-recovery /Recurse`。重新启动，根据需要通过安全模式阻止实验服务自动启动；复查 PnP 和 WLAN。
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

**断网后可直接使用的恢复步骤**　在本地按 Win+R，输入 `devmgmt.msc`。找到硬件 ID 为 `PCI\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20` 的设备，停止正在接管它的实验程序。在“更新驱动程序 → 浏览我的电脑 → 让我从列表中选取 → 从磁盘安装”中选择移动盘上的 Intel 主包，选回 AX211。当前备份文件是 `D:\Nekodrop-AX211-Recovery-E7997C8C\2026-11-28\netwtw6e.inf_amd64_96d32eb1078116ad\Netwtw6e.INF`。盘符变化时按备份目录名寻找。Windows 提示重新启动时先保存工作。核对设备已启动、驱动提供者为 Intel、Wi-Fi 能连接原网络。系统无法启动时使用上面的安全模式或 WinRE 步骤。

目标是在这台 MA-B0 / GF-A0 上启动 API 89，取得第一条 ALIVE v6 和三个 SKU 字段后停机还卡。`driver/regproxy/build.ps1 -MeteorLakeRadio` 在 `build/mtl-umdf-radio/package` 生成测试包，使用项目现有的 `winawdl_regproxy.dll`，其 INF 原始名为 `nekodrop-mtl-radio.inf`。这与上次只采集两个寄存器的标识包用途不同。当前可在 Intel 在线时构建包和核对固件。用户态单次启动入口和本地自动还卡尚待接入，当前包只供准备。

1. **绑定前**核对离线恢复包、本轮诊断包和签名，重新验证 Intel 主包、扩展、WLAN 和联网基线。关闭正在写入的重要文件。将本轮诊断 INF 的原始名和证书指纹写入离线速查，上次只读实验的包名和指纹仅适用于上次实验。
2. **装载前**按项目的 UMDF 流程核对包签名及目录成员。取得设备后重新读取 D0 标识，以本轮实测值选择固件，校验镜像 SHA-256。由服务使用的执行身份检查 AWE 锁页，并在向设备提交地址之前注册代理的进程退出停机操作。Windows 的 AWE 接口返回页帧号，锁页成功只能验证主机内存分配。还需在该 Dell 上验证设备能否访问这些缓冲区。[项目 DMA 分配器](iwxradio/src/dma.cpp) · [Windows AWE](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-allocateuserphysicalpages)
3. **执行和失败处理**仅在有受信任的限范围启动入口、能独立停 DMA 和还卡时发起测试。读取 ALIVE 并校验版本、长度、状态和 SKU；超时、设备消失或状态异常即停止。确认设备已停止访问缓冲区后再释放内存。DMA 地址错误可能造成系统内存损坏或蓝屏，普通换回 Intel 驱动仅能恢复设备绑定。若停机未获确认，在本机按诊断包恢复步骤和系统重启提示处理，再复查 Intel 和联网。
4. **成功验收**要求保留原始 ALIVE 记录、确认停机、恢复原厂主包与两个扩展、WLAN 重连并通过 DNS 和 HTTPS 检查。这一次只将 SKU 与离线 PNVM 作比对。加载 PNVM、启用射频及测试 AWDL 留到后续窗口。
