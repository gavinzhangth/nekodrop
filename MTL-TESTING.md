# 测试记录

## 2026-11-24 基线

| 对象 | 方法 | 结果 |
|---|---|---|
| Windows PnP | `pnputil /enum-devices /instanceid <此卡实例> /drivers` | 7E40、SUBSYS_40908086、REV_20，Started；Intel 24.40.0.4 / netwtw6e.inf。仅查询。 |
| Intel 后端 | 按 `scripts/fetch-deps.ps1` 的固定提交稀疏获取 ForbiddenItlwm 的 firmware、许可证及 hal_iwx，再运行 `.\scripts\build-radio.ps1` | MSVC 19.51.36263、Ninja、Windows SDK 10.0.28000.0；无线进程和 iwx_selftest 链接成功，12 个 API 68 镜像和原有自测 all passed。 |
| 安装、报告、恢复 | 分别运行 `installer/install.ps1`、`report.ps1`、`restore.ps1` 的 `-SelfTest` | 三项通过。使用脚本中的模拟数据。 |
| Windows 服务 | `dotnet run --project app/service -c Release -- --selftest` | 沙箱内 SDK 目录访问被拒，放行 SDK/NuGet 后 17 个配置、17 个 active，自测通过。启动 SDK 时输出自动创建 ASP.NET Core HTTPS 开发证书；没有执行信任命令。以后设置 `$env:DOTNET_GENERATE_ASPNET_CERTIFICATE='false'`。 |

本机有 VS 18/2022 Community、.NET SDK 8.0.428/10.0.404。系统 SDK 的四个 Include 目录未找到 km/ntddk.h。完整打包依赖 winawdl、MinGW、WDK 及打包资源。打包脚本生成文件，安装脚本另有签名和证书操作。

## M1 离线结果

另按 engine-test 工作流，用原始 winawdl 和应用项目补丁后的两份引擎运行同一套测试。便携 Python 起初未将对应引擎目录加入子进程搜索路径，两组同一个启动用例失败。修正各自测试运行时的 `python312._pth` 后，两组各 84 项全部通过。测试使用本地回环接口。

原构建脚本重跑通过。两个 MA PCI ID 的合成 raw CSR 用例覆盖 B0/GF、A0、非 B 步进、丢失高步进位会误认 B0 的 0x445、错误 MAC、CDB 和无效 RFID。手工选择 AX200 也不能启动 MA。服务自测现为 19 个配置、17 个 active；安装、报告、恢复三个脚本自测通过。

## M2 离线结果

`.\scripts\fetch-mtl-firmware.ps1` 校验固定提交的 2 份镜像、PNVM、许可证；再次运行使用本地已验证文件。`.\scripts\build-radio.ps1 -TestMeteorLake` 编译无线进程和测试并同时检查原有镜像。实际读出 83.d24e06ed.0 和 89.a67023b2.0，两者均有 60 个运行段记录及 13,944 字节 IML。89 额外报告 capability 129。MA PNVM 的四个候选 SKU 各含两段，总长分别为 13,660、13,840、13,584、13,684 字节；均来自发布文件。测试覆盖长短不符、缺尾部 padding、命令项截断、capability 索引溢出、重载保留有效镜像、SKU/HW_TYPE 筛选、两种 PNVM 布局和超出预留空间。旧 So、So/GF4、Ty 的三个 PNVM 均按真实文件回归通过。

另外从 Microsoft NuGet 在项目内展开 WDK 10.0.26100.6584。对 `051c038` 的独立检出和 M2 工作树分别运行 `scripts/build-kdriver.ps1`，均链接出未签名的 WiFiCx SYS 并生成 catalog。没有加载这些产物。

## M3 通知和只读入口

合成 ALIVE v4/v5/v6 测试验证 status、SKU 位置、UMAC 调试指针和错误长度。两个 MA 镜像均报告 ALIVE v6；真实通知尚未取得。设备路径记录实际版本、长度、status、SKU 及 PNVM 返回状态，固件拒绝与等待超时可以分别定位。

Windows 版 `winawdl_radio.exe --identify-mtl` 通过 SetupAPI 查找在线 MA 设备并显示其最后一次 Windows D0 探测记录。原厂驱动在线时可以执行。首次在 Dell 上找到物理设备，当时还没有记录（退出码 1）。UMDF 或 KMDF 专用探测包取得设备后可生成新采样。退出码 0 表示已读到历史记录，固件候选见记录内的 status 和 offlineApi。

## PHY 接口

83/89 的真实命令表同时声明 PHY_CONTEXT v4 与 DATA_PATH/RLC_CONFIG v2。v4 的 rxchain 字段保留为零，ADD/MODIFY 成功后另发 RLC；REMOVE 和失败路径不发。自测核验命令表、32 字节 RLC 消息和字段偏移。Linux `mvm/phy-ctxt.c:iwl_mvm_phy_ctxt_apply` 和 `fw/api/phy-ctxt.h` 是这些布局的依据。旧 v3 继续走原路径。本项无实际换信道结果。

## 2026-11-27 个人 fork 集成

在原移植分支合并 `4b8e81e`。WiFiCx 内核驱动、Intel 无线进程和服务重新编译。服务目录自测为 25 个配置、23 个 active，两个 MA ID 仍为 inactive。安装、报告、恢复和卸载四个脚本的 `-SelfTest` 通过。Intel 回归同时检查旧 API 68、Bz/Gl 和两份 MA 镜像。全部为离线结果。

## 打包与发送队列回归

原版 `051c038` 的独立检出已完成 `build-installer.ps1 -Offline`，产生 2.1.1 Windows x64 ZIP。构建时对 Realtek 源码使用 MSVC `/utf-8` 并指定本地 vcpkg 缓存和系统代理。此 ZIP 使用 PATH 上的 Python，省略 Apple ID 可选组件；没有运行安装程序。

合并后重新执行当前 CI 的引擎测试，固定版和补丁版分别通过 84/84，另通过 IPv6 mDNS 7/7 和引擎功能 14/14。队列回归核验 12 份 API 68 镜像选择旧命令、MA 83/89 和 Bz/Gl 选择 SCD v3 与响应 v2。模拟固件拒绝、错误命令号、短包、保留队列号及超出发送头字段范围的队列号均被拒绝。无线进程和 WiFiCx 使用相同的响应校验代码。

## 2026-11-28 MLD 监听与接收解析

MA-89 的能力和命令表通过监听路径检查。83 的表缺少显式 LINK_CONFIG v2，保留为解析回归样本。主线的 MLD 监听可以复用，MA 仍使用 AX210 传输路径。STA_CONFIG 缺省版本依照 OpenBSD 和 Linux 使用 96 字节的 v1 布局。

离线故障注入覆盖链路停用、PHY 更新、速率更新、链路激活四个步骤。每一步遭拒都会停止后续命令，重试从已确认的链路状态继续。另用手工构造的 48/64 字节 RX 描述符验证管理帧、QoS 填充、RSSI、频道与速率，并拒绝短包、坏 CRC 或 FIFO 溢出。无线进程自测全部通过，共享同一 HAL 的 WiFiCx 驱动重新编译通过。

## 2026-11-28 原厂驱动下的硬件识别

Windows PnP 报告物理 AX211 为 Started，硬件 ID 为 `8086:7E40 / SUBSYS_40908086 / REV_20`。当前主包是 Intel 24.70.0.3（`oem399.inf`）。其第 237 行将这个子系统精确匹配到 `Install_GEN_MAG_GfP2_211_AX_6G_2x2_WinT`。已绑定的驱动类注册项也使用该安装节。`netsh wlan show wirelesscapabilities` 报告 Windows 固件版本为 `95.63`。

这些记录支持 Magnetar / GF P2 的判断。该版 `Netwtw14.sys` 同时包含 `lmac_Magnetar_a0_gf_a0_d0` 和 `lmac_Magnetar_b0_gf_a0_d0` 两个名称。包内名称、PCI REV_20 和 95.63 都不能唯一确定正在运行的变体。此前检查了 System 中保留的 860 条 Netwtw14 事件和 1,418 条 WLAN AutoConfig 事件，未取得有字段定义的 MAC 修订值或 RFID。B0 与非 CDB 仍需设备证据。

OEM INF 的 Reg_Common_WPP_14 为 WifiDriverIHVSession 配置了 43 个 Enabled 条目。只读查询确认现有循环 ETL 已启用。用 Windows tracerpt 离线处理 .001 至 .004 四个已有文件，分别得到 106921、88162、16838、2651 行 CSV。在文本中查找具名 CSR、RFID、MAC stepping、完整 Magnetar 镜像选择等特征均为零命中。每份文件绝大多数行出现 Unknown 或 No Format Information。Intel 备份包中没有 TMF/PDB。本次没有启动或重配跟踪，临时解码文件已删除。现有证据不足以把私有二进制字段解释为本机 stepping。[Microsoft 软件跟踪工具](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/tools-for-software-tracing)

## Windows 离线复现

原厂包还通过 Ndi\\IHVExtensions 注册 IntelIHVRouter14.dll。离线查看此 DLL 的导出表只有 Dot11ExtIhvGetVersionInfo、Dot11ExtIhvInitService、Dot11ExtIhvInitVirtualStation 三个入口。Windows 提供 WlanIhvControl 传送厂商自定义缓冲区。未找到这个版本可查询 CSR 的公开命令号和字段布局，未向活动的驱动提交私有请求。[Microsoft WlanIhvControl](https://learn.microsoft.com/en-us/windows/win32/api/wlanapi/nf-wlanapi-wlanihvcontrol)

| 入口 | 验证内容 |
|---|---|
| `scripts/build-radio.ps1 -TestMeteorLake` | 两个 PCI ID、所有已移植的 RF/CRF 类型、TC/Z、CDB、CSR 优先、无效输入拒绝，固件 API 68/83/89/97/100 回归。PNVM 尾段失败保留先前的 DMA 内容。错误命令应答不会释放 MA 队列槽。合成 Gen3 RX 描述符与带 FCS 的 AWDL action 帧经过接收路径后，版本 TLV 边界正确。 |
| `build/iwxradio/winawdl_radio.exe --decode-mtl 7e40 440 10d000` | 合成 A0/GF 得到 iwlwifi-ma-a0-gf-a0。将 440 换成 441，得到 B0/GF 与离线 API 89。三至五个参数均是十六进制，程序不打开设备。 |
| `scripts/build-kdriver.ps1` 与 `scripts/build-kdriver.ps1 -HardwareProbeOnly` | 普通 WiFiCx 与独立探测包均通过编译、链接、InfVerif /w 和 Inf2Cat。探测包的 SYS 仅依赖 ntoskrnl.exe 与 WDFLDR.SYS。CAT 状态为 NotSigned。 |
| `scripts/mtl-hardware-probe.ps1` 与 `-SelfTest` | 默认读取 Windows 绑定记录，Dell 返回 Intel 24.70.0.3 / Netwtw14 / oem399.inf。模拟成功、绑定失败、读取失败、恢复失败与过期记录，均符合预期。未执行实机绑定或恢复。 |

此次复跑补丁版 AirDrop 引擎 84 项、IPv6 mDNS 7 项及引擎功能 14 项，全部通过。无线端测试使用真实发布的固件文件与合成数据帧；射频收发、固件启动和真实 Apple 设备互通仍待实机。

## Windows 实机验收

### 2026-11-29 Dell XPS 14 9440 绑定前验证

在开发分支 `a80bf8c` 上复验，并修正现场发现的设备枚举问题。原脚本向 Get-PnpDeviceProperty 一次传入所有在线实例，Windows 返回通用错误。改为直接检查 Get-PnpDevice -PresentOnly 返回的 HardwareID 多字符串。它与独立 CIM 查询均枚举到 446 个在线设备，仅一个实例匹配目标硬件 ID。实际运行修正后的选择函数得到 Intel AX211、PnP OK、Netwtw14、oem399.inf、24.70.0.3。WLAN 报告 connected。模拟用例覆盖目标 ID 位于列表第二项、零匹配和多重匹配。

| 项目 | 实测结果 |
|---|---|
| 恢复文件 | 对本机三个活动 INF、备份和 DriverStore 逐个核对。oem399.inf 的 13 个文件及 oem400.inf、oem402.inf 各 2 个文件均与 SHA-256 清单一致。|
| 内核签名 | Secure Boot 状态值为 1。同一套 SignTool /kp /c 对 Intel 备份中的 INF 与 Netwtw14.sys 均返回 0；对本地探测包的 INF 与 SYS 均返回 1，报告 No signature found。工作区只找到这一份探测 CAT，Authenticode 状态为 NotSigned。探测 INF 通过 InfVerif /w。 |
| 离线回归 | build-radio.ps1 -TestMeteorLake 输出 352 项 ok 和 all passed。PowerShell 探测事务模拟自测通过。单独回放合成 A0/GF、B0/GF、B0/GF4、空 OTP 和全一读数，只有 B0/GF 得到 API 89 离线候选。 |
| 实机采集 | --identify-mtl 找到在线物理网卡，系统中尚无 D0 采集记录。验证在签名检查处停止。未绑定探测驱动，未读取物理 CSR，未执行真实还卡。待取得对应的受信任签名探测包，再按恢复方案进行首次实机采集。 |

## 2026-11-29 UMDF 诊断构建验收

- 使用 `driver/regproxy/build.ps1 -MeteorLakeProbe` 编译 Windows 11 x64 包，InfVerif /w 和 Inf2Cat 通过，输出 INF、DLL、未签名 CAT。SignTool 在 CAT 中找到了 DLL，因 CAT 缺少签名拒绝验证。普通 regproxy 仍可构建，其原有 Windows 10 reflector 警告 2084 仍出现。KMDF 探测包也通过构建。
- 检查编译对象，UMDF 诊断配置包含 D0 采集回调；通用 IOCTL 和句柄清理回调仅见于普通代理。Intel 后端 354 项离线检查通过，含共享 Windows 报告对 B0/GF 和空 RFID 的格式测试。脚本自测覆盖唯一设备、过期或未来记录、绑定和读取失败后的恢复。
- 用替代 SignTool 和证书操作的模拟环境验证了打包脚本的三个分支：一次性私钥成功和签名失败时均进入删除步骤，指定已有证书时保留密钥。真实签名与授信待机主决定。
- 用 Windows PnP 查询确认首个 HardwareId 精确匹配，UMDF 属性当前为 Empty。`--identify-mtl` 找到物理实例，报告暂无已保存的 D0 记录。活动驱动为 Intel 24.70.0.3 / Netwtw14 / oem399.inf。真实 CSR、绑定、还卡及 WLAN 重连均待实测。

## 2026-11-30 对照发行版的代码复核

以本地 fork 主线 `4b8e81e` 为基准，对照适配指南、打包清单和运行入口。服务通过 UMDF 代理启动 Intel 后端，`CardCatalog.MatchActive` 和 `IwxDevice::identify` 均拒绝日常接管 MA。B0/GF 的固件前缀、MLD 监听和队列已有离线覆盖。独立的 KMDF 探测包用于此前要求的内核只读诊断，未接入普通服务。[适配指南](docs/ADDING-A-CARD.md) · [运行架构](docs/HOW-IT-WORKS.zh-CN.md)

- 旧测试按 256 字节校验 PNVM 地址表，实际分配段按 512 字节计算。改为共用固件 ABI 的 64 项地址结构。离线检查验证第 64 项可写入、长度短一个字节时拒绝复制、第 65 个分片在解析阶段被拒绝。[Linux v6.10 地址表上限](https://github.com/torvalds/linux/blob/v6.10/drivers/net/wireless/intel/iwlwifi/iwl-trans.h#L436)
- 修复前重放合成的 `rev=0x441, rf=0x300007a3`，程序输出 `rfStep=0` 和 `cdb=0`。修复后输出 `rfStep=7, dash=a, flavor=3, cdb=1, jacket=1`，状态仍为 `needs-crf`。意外 MAC 配合有效 RFID 时也保留可读字段，两种情况均不授予固件配置。
- Intel 后端通过 359 项离线检查。普通 UMDF、UMDF 诊断、WiFiCx 和 KMDF 诊断四种构建通过。服务目录自测报告 25 个配置，其中 23 个允许接管。安装、报告和恢复脚本分别通过模拟自测。
- 采集脚本在没有指定包时默认选 UMDF，仅传入旧 KMDF 包目录时仍选 KMDF，空目录和同时含两种诊断 INF 的目录均被拒绝。本轮未执行实机采集。

## 2026-11-30 首次 Windows UMDF 实机识别与还卡

在 `81a8739` 的 Dell 7E40 / SUBSYS_40908086 / REV_20 诊断构建上，机主批准了一次短暂换卡、签名及临时信任。恢复文件已逐一比对 SHA-256 并另存移动盘。第一次启动本地 PowerShell 进程时因缺少 Get-FileHash 在授信前退出；重试时使用 Windows 自带模块目录。

| 验收项 | 实测结果 |
|---|---|
| UMDF D0 采集 | `CSR_HW_REV=0x00000441`，`CSR_HW_RF_ID=0x2010d000`。MAC type 0x44、step 1 (B0)，RF type 0x10d (GF)、step 0，dash=0、flavor=0、CDB=0、jacket=1。 |
| 固件选择与重放 | 还卡后 `winawdl_radio.exe --identify-mtl` 读到同一条持久化采样。`--decode-mtl 7e40 441 2010d000` 重放得到 `iwlwifi-ma-b0-gf-a0`、offlineApi=89。该结果限于这块卡。此次仅执行固定寄存器读取，固件启动、DMA 和协议收发仍待验证。 |
| 原厂恢复 | 同一 PCI 实例恢复 Intel 24.70.0.3 / Netwtw14 / oem399.inf，PnP Started。两个原厂扩展 oem400.inf、oem402.inf 均在。 |
| 联网 | 切换前后 AX211 链路均为 Up，IPv4 为 Internet，DNS 解析成功。GitHub HTTPS 与 Windows 联网检测端点均返回 200。 |
| 包与信任清理 | DriverStore 查询到 0 个诊断包。此次证书在 LocalMachine Root、TrustedPublisher 和 CurrentUser My 中均无残留。Secure Boot 为开启。 |

## 2026-11-30 固件装载与平台数据回归

使用上次 D0 实测值 `7e40 / 441 / 2010d000` 重放选型，校验固定版本固件及 PNVM 的 SHA-256。测试调用 Intel 后端实际使用的分段复制与地址表填充函数，缓冲区使用普通进程内存，设备地址由测试提供。

| 发布镜像 | LMAC 段 | UMAC 段 | 分页段 | IML 字节 |
|---|---:|---:|---:|---:|
| 83.d24e06ed.0 | 15 | 16 | 27 | 13,944 |
| 89.a67023b2.0 | 15 | 17 | 26 | 13,944 |

两份镜像都逐段比对了复制内容、表内 64 位地址、未用槽及 IML 内容。分隔符错序和重复、空段、单表第 65 段、长度不足、零地址、未对齐和地址范围溢出均被拒绝。旧逻辑会在额外的分页分隔符处停止计数并忽略尾段，现在解析文件时即报告错误。

用合成的 ALIVE v6 通知重放原厂 PNVM 的四组候选 SKU，每组均精确选中两个分片并逐字节核对。未知 SKU、全零 SKU、固件返回失败和截短通知均无法选中 PNVM。截短通知还会清除上次解码的 SKU 和诊断指针。本机实际 SKU 仍需固件在设备上返回。

MSVC 运行 `scripts/build-radio.ps1 -TestMeteorLake` 共 381 项通过，WiFiCx 共享后端通过 WDK 构建。服务自测为 25 个配置、23 个 active，恢复、报告和只读探测事务模拟自测通过。可选 clang-cl 在本机项目工具链路径中缺失，本轮只记录 MSVC 结果。

本机只读查询时 Intel `oem399.inf` 处于 Up，VBS 状态为 2，Windows 报告支持 DMA 保护，原厂栈的 `DEVPKEY_Device_DmaRemappingPolicy` 命名查询返回 Empty。该属性描述当前设备栈的重映射策略，无法给出实验缓冲区的设备逻辑地址。本轮没有再次换驱动或发起设备 DMA。[Microsoft 设备属性说明](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devpkey-device-dmaremappingpolicy)

还卡后的 PnP 记录与上次保存在本机的原始收据完全一致。单独检查当前提权测试进程的令牌，未分配 `SeLockMemoryPrivilege`。本轮使用主机内存验证装载逻辑；锁页分配和设备读取属于后续实机测试。

### 11 月 30 日批量测试

固定版 winawdl 和应用项目补丁的引擎各通过同一组 84 项测试。两个独立的 Windows 引擎进程在 IPv6 回环上取消了一次待确认请求，双方确认取消后接收目录为空。随后在同一会话中按 A→B、B→A、A→B 传输，每次包含一个 95 MiB 文件和一个空文件。三次接收的文件名、大小与 SHA-256 均通过校验。原生 AWDL 守护进程在独立的模拟无线电管道上发送动作帧、识别回放对端，脱敏模式隐藏了对端标识。AX211 与苹果设备之间的无线传输仍待实机验证。

### 用户态代理准备

`driver/regproxy/build.ps1 -MeteorLakeRadio` 使用发行版的代理源码、设备 ACL 和 UMDF 配置，在独立目录生成 INF、CAT、DLL。INF 只匹配 `PCI\VEN_8086&DEV_7E40&SUBSYS_40908086&REV_20`。InfVerif 返回有效，提示沿用的 Windows 系统反射器 WUDFRd 没有包内 CopyFiles 条目（2084）。Inf2Cat 成功生成目录文件。该包未经签名、暂存或绑定。

用 MSVC 构建 `winawdl_radio` 后，在这台 Dell 的 Intel 驱动持卡时运行下列命令。程序从当前 PCI 实例读取已保存的 D0 记录，重新解码原始 CSR，在已核对 SHA-256 的目录中选到 `iwlwifi-ma-b0-gf-a0-89.ucode`。解析得到版本 `89.a67023b2.0`、13,944 字节 IML 和四个符合 MAC/RF 的 PNVM 段。缺少镜像、用 API 83 替代 API 89、截短 PNVM 均返回 1。检查后 `Get-NetAdapter` 显示 Intel 24.70.0.3，状态 Up。平台 SKU 和设备固件启动结果仍待实测。

```powershell
.\build\iwxradio\winawdl_radio.exe --identify-mtl --firmware .\third_party\linux-firmware-mtl
```

### 后续实机验收顺序

1. 本机已取得只读采样并还卡。新设备仍需核对恢复文件、包身份、PCI/subsystem 和独立的原始 CSR。A0、未知组合或全一读数在此停止。
2. 单独批准上电/DMA 阶段，记录 IML、段数、环参数、ALIVE 版本/长度/status、SKU 匹配、PNVM 完成和超时；每次失败都验证还卡。在获得有效 SKU 之前不选 PNVM 块。
3. 通过初始化后，依次验证被动 RX、合法信道和时间戳、单播 ACK、信道切换和 AWDL 同步。与苹果设备分别测试双方发现、发件、收件、取消、超时和哈希一致；不依赖共同 WLAN。
4. On-Demand 每轮结束核对 Intel 驱动、Windows WLAN 及互联网恢复。分开记录服务后台接收、右键发送。Concurrent 再测同/异信道、AP 重连、吞吐和长循环；睡眠、唤醒、异常退出另记。每行记录硬件/系统、固件摘要、提交、模式、对端版本、操作和结果。个人设备名及地址只保留本地。
