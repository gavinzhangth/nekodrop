# Meteor Lake AX211 移植调查

调查基线为 2026-11-24 的 `main@051c038e1f59257d87f91f9ed745c2092dbb8944`。目标是 Dell XPS 14 9440 的 `8086:7E40 / 8086:4090 / REV_20`，先实现 On-Demand。2026-11-30 在 Windows D0 读到 `CSR_HW_REV=0x00000441`、`CSR_HW_RF_ID=0x2010d000`，确认该卡为 MA-B0 / GF-A0、CDB=0。API 89 镜像启动、固件返回的 SKU 和 AWDL 仍待实机验证。[实测记录](MTL-TESTING.md)

## 上游及代码来源

- 本地起点干净。公开远端另有 `rel-2.2.0@ba3d49737416abcf913382d01f456ee153dc36b5`。其中 `97f53c1` 为 BE200 加入实验性 Bz 和 MLD 路径。其 `_use_mld = bz() && …` 和 Bz 专用寄存器、队列不能整套应用到 MA。检查了公开的两条分支、提交、49 条议题/PR 条目及 11 个 PR，在此快照未找到可合并的 MA 移植。已有 AX211 双向报告对应支持表中的 So 家族。 [上游提交](https://github.com/zheznanohana/nekodrop/commit/97f53c1) · [AX211 报告](https://github.com/zheznanohana/nekodrop/issues/29)
- `scripts/fetch-deps.ps1` 固定 ForbiddenItlwm `96ff71e0211789239f6fbf6b64ac8e7fd22b41aa`、winawdl `0db7031589dc2bca03c0893db341176376962047`。前者提供固件和许可证；本仓库有自己的 C++ 移植和带本地适配的寄存器头，并未在构建时直接编译整个 macOS HAL。ForbiddenItlwm 的 `ItlIwx.cpp` 19101 附近有 MA-A0/API 63 配置，19188 有 PCI 表项，但该版本的固件目录没有 MA 镜像。OpenIntelWireless/itlwm `53c51c2` 同样有旧配置。另查 Eric-AirportItlwm 默认分支 `de0f2b6`，其配置仍引用 MA-A0/63，无法据其兼容表确认 B0。 [固定的 HAL](https://github.com/retropineaple/ForbiddenItlwm/blob/96ff71e0211789239f6fbf6b64ac8e7fd22b41aa/itlwm/hal_iwx/ItlIwx.cpp#L19101)
- Linux `8d7fe9885c62fc9a95bf55d9db244d9672a8aadc` 的 `pcie/drv.c:501` 将 2729 和 7E40、任意子系统映射到 `iwl_ma_mac_cfg`。`cfg/ax210.c:125` 指定 AX210 family、integrated、gen2 transport、MQ RX、UMAC PRPH 偏移 0x300000，未指定 So 长晶振延迟或 IMR。Linux 的 gen2 transport 和本项目称作 gen3 的 context/TX/RX 格式是不同维度。 [PCI 表](https://github.com/torvalds/linux/blob/8d7fe9885c62fc9a95bf55d9db244d9672a8aadc/drivers/net/wireless/intel/iwlwifi/pcie/drv.c#L501) · [MA 配置](https://github.com/torvalds/linux/blob/8d7fe9885c62fc9a95bf55d9db244d9672a8aadc/drivers/net/wireless/intel/iwlwifi/cfg/ax210.c#L125)
- OpenBSD `9527a91fe806efe93c529d6b51abba96adb681df` 是最接近现有 HAL 的参考。`pcidevs:6675` 的 WL_22500_14 对应 7E40；`if_iwx.c:12512` 对该 PCI 项设置 MA、集成型、无 LTR 延迟；`if_iwxvar.h:483` 指定 MA-B0/GF/API 89。`if_iwx.c:4580` 对 MA/BZ 检查能力位 110 并使用 MLD 命令。它的通配 MAC 步进配置不能作为这台 Dell 的步进证据。 [OpenBSD attach](https://github.com/openbsd/src/blob/9527a91fe806efe93c529d6b51abba96adb681df/sys/dev/pci/if_iwx.c#L12512) · [固件名](https://github.com/openbsd/src/blob/9527a91fe806efe93c529d6b51abba96adb681df/sys/dev/pci/if_iwxvar.h#L483)

## 当前 Windows 路径

2026-11-27 复核了上游 `main@4b8e81e1bcf78bc81b394f125e4a4e8f9df0f205`。该版本 `cards.h` 仍拒绝 MA，另有两条功能分支 localsend、mta-relay。新出现的 #81 跟踪同 PCI ID、同 REV_20 的 **AX201 / SUBSYS_00748086**；维护者确认预览版仍未支持。它不是本机的 AX211 / 40908086。当前主线已经有 Bz 的 MLD 与分片 PNVM（含嵌入式 TLV 74），开发分支已在合并提交 78f73e1 保留这些实现；MA API 89 的外部 PNVM、Gen3 描述符和具体命令版本要单独核实。移植提交从 051c038 开始，现已包含 4b8e81e 的主线历史。 [上游跟踪](https://github.com/zheznanohana/nekodrop/issues/81) · [当前设备表](https://github.com/zheznanohana/nekodrop/blob/4b8e81e1bcf78bc81b394f125e4a4e8f9df0f205/iwxradio/src/cards.h#L83)

`installer/install.ps1` 的检测表、`CardCatalog.MatchActive` 和 `driver/regproxy/winawdl_regproxy.inf` 共同决定能否接管。现有 So AX211 经 `Supervisor`、`IwxBackend.BuildArgs` 启动无线进程，`IwxDevice::open → identify → Firmware::load → alloc_rings → start_hw → load_firmware → load_pnvm → run_init_sequence`。随后 `start_monitor` 建立监听 MAC、PHY、binding、站点和队列。`handle_mpdu` 与发送完成处理连接 `radio_main.cpp` 的设备循环。命名管道 `winawdl-radio` 对接 awdld；AWDL 同步、IPv6/mDNS、HTTPS 收发、BLE 唤醒、后台服务和资源管理器菜单可复用。 [无线入口](https://github.com/zheznanohana/nekodrop/blob/051c038/iwxradio/src/iwx.cpp#L930) · [服务和管道契约](docs/ADDING-A-CARD.md)

发行版通过 **UMDF 2** 代理访问 BAR，由用户态 Intel 后端使用 AWE DMA 并轮询。MA 继续沿用这条路径。`kdriver/` 是已搁置的 WiFiCx 实验，打包脚本仍会编译它，默认安装流程使用 UMDF。独立 KMDF 只读探测包保留作单独诊断。服务、代理 INF、安装器和恢复工具启用 MA 日常接管前，还需验证用户态后端的 DMA、固件、收发及还卡。两个 Wi-Fi Direct 虚拟适配器共享一个物理射频。[架构说明](docs/HOW-IT-WORKS.zh-CN.md) · [适配指南](docs/ADDING-A-CARD.md) · [打包入口](scripts/build-installer.ps1)

## 识别、固件与传输

| 项目 | 源码或离线证据 | 移植决策及待证事项 |
|---|---|---|
| PCI、MAC、RF | Linux `pcie/trans.c:3903` 对此代读取原始 `CSR_HW_REV & 0xf`，MA type 为 0x44。RF type 取 `CSR_HW_RF_ID[23:12]`，CDB 为 bit 28。`iwl_drv_get_fwname_pre` 对 GF 采用 gf-a0 命名。RFID 缺 OTP 时 Linux 另有 `map_crf_id`。 | PnP REV_20 或 SUBSYS 均不能选固件。保留原始低四位，未知/不一致时报告并停止。GF4、HR 和 A0 需要独立组合。 |
| 镜像 | 固定 linux-firmware `a1ebb5ad7eae3caca60b8b3db5792cf43339ba58` 的 intel/iwlwifi 目录含 B0/GF、GF4、HR 的 83、86、89；GF/GF4 各有 PNVM。实读 B0/GF 83 与 89。 | 首选 OpenBSD 同版 B0/GF/89 作离线基准。若硬件是 A0，需取得对应且有合适授权的镜像；第三方报告使用其工程样品与重新封装的固件，不能据此替这台机器选 B0 或分发 A0。 |
| TLV、命令版本 | API 89 真实镜像为 1,753,076 字节，含 IML、60 条运行段记录（含分隔符）、CMD_VERSIONS 和能力字索引 4。旧 `fw.cpp` 仅保存前 128 个能力位。83/89 都声明 MLD 和 fragmented PNVM。 | 依据命令组、命令号分别读 cmd_ver/notif_ver。解析成功只能证明文件布局。 |
| PNVM | 实际 PNVM 55,072 字节，4 组 SKU/HW_TYPE，各有两个 SEC_RT payload。`fw/pnvm.c:iwl_pnvm_handle_section` 用 ALIVE 三字 SKU 和 MAC/RF 匹配；`pcie/ctxt-info-v2.c:482` 按 capability 32 选择分片表。 | 原始实现 `iwx.cpp:490,765` 合并 payload 到一个 buffer。新固件要求保留各段边界并传递 DRAM 映射表，覆盖大小、生命周期、通知错误和超时。文件里的 SKU 均不可当成本机 SKU。 |
| ALIVE | MA-89 表中 legacy group/ALIVE 的通知版本是 6。BSD `if_iwx.c:10996` 的 v6/v7 包含 v5 前缀和 IMR 信息。原代码把所有大于等于 v5 的响应都按 v5 处理。 | 检查版本、报文长度与 status，在决定 PNVM 之前取得 SKU。 |
| 初始化、DMA、队列 | BAR 访问、Gen3 transfer/completion 描述符、peripheral scratch、IML、固件分段和有限等待已有实现。Linux MA 走 AX210 寄存器族。 | 比对 CNVi 电源/锁、CSR 地址和队列深度。物理页能否用于本机 DMA 须单独验证。失败先停止设备再释放缓冲。 |
| MAC/PHY、收发 | 89 的 PHY_CONTEXT 为 v4、TX 为 v10；旧 So-68 表含 MAC_CONTEXT、ADD_STA、BINDING，MA-89 无对应旧命令条目。OpenBSD 有 `iwx_mld_mac_ctxt_cmd`、`iwx_mld_add_sta_cmd`。 | 使用实际命令版本构造 PHY/RLC、MAC、link、sniffer/aux station 及队列。分别验证 MPDU 描述符、TX 完成、地址过滤、单播 ACK。Wi-Fi 6E 设备也会使用名为 MLD 的固件 API。 |
| 频道与 AWDL | `iwx.cpp` 的 PHY 更新、`radio_main.cpp` 的频道状态/发送门控、`awdl_schedule.h` 和上层 awdld 负责不同环节。 | 先在本地合规的信道验证被动监听、社交信道切换和时间戳，再验证发现、同步、双向传输。保持现有监管条件。 |
| 并发、电源 | 旧路径的站点在 `iwx_sta.cpp` 与 `wifi_sta.cpp`，相关调度在 `coex_plan.h`；Windows 原厂驱动和代理需交替持有同一张卡。 | On-Demand 期间原厂 WLAN 会中断。Concurrent 要另做 MLD station、密钥、扫描和跨信道驻留；后台接收需验证唤醒和持卡策略。挂起前停 DMA，恢复后从头初始化并回测还卡、断网及意外退出。 |

[Linux 的固件命名](https://github.com/torvalds/linux/blob/8d7fe9885c62fc9a95bf55d9db244d9672a8aadc/drivers/net/wireless/intel/iwlwifi/iwl-drv.c#L187) · [官方固件清单](https://gitlab.com/kernel-firmware/linux-firmware/-/tree/a1ebb5ad7eae3caca60b8b3db5792cf43339ba58/intel/iwlwifi) · [Linux PNVM 传输](https://github.com/torvalds/linux/blob/8d7fe9885c62fc9a95bf55d9db244d9672a8aadc/drivers/net/wireless/intel/iwlwifi/pcie/ctxt-info-v2.c#L482) · [工程样品报告](https://github.com/ZH40s05/iwlwifi-a0-linux/tree/f8afeb4fe71f5118c845697bef7ef5892e5551fc)

## 方案、许可证及边界

### Windows 变体判定

两个 PCI ID 都选 MA 传输族。共享解码器从 BAR0 的 0x028 取 MAC type 和完整四位 stepping，从 0x09c 取 RF type、step、dash、flavor、CDB 和 jacket。JF/HR 固定使用 b0，GF 固定使用 a0，FM/WH/PE 使用实际 RF step。TC 编码映射到 a，Z 编码映射到 z，CDB 在 RF 名后加 4。命名成功后再查本项目已离线验证的配置。目前 B0/GF 非 CDB 对应 API 89 和同前缀 PNVM。A0/GF 和 B0/GF4 各产生自己的前缀，等待对应配置和镜像验证。[PCI 表](https://github.com/torvalds/linux/blob/8d7fe9885c62fc9a95bf55d9db244d9672a8aadc/drivers/net/wireless/intel/iwlwifi/pcie/drv.c#L501) · [命名函数](https://github.com/torvalds/linux/blob/8d7fe9885c62fc9a95bf55d9db244d9672a8aadc/drivers/net/wireless/intel/iwlwifi/iwl-drv.c#L173) · [共享实现](iwxradio/src/ma_variant.h)

空 OTP 的回退分两步。已取得同一设备、同一次采样的 CRF 和 WFPM 时，解码器采用上游 map_crf_id 的类型表、CRF step、slave 位和 WFPM CDB 位重新生成 RFID。上游取得这两个值还要激活 NIC、取得 NIC access 并写 WFPM_CTRL_REG 切换所有权。Windows 的只读 D0 模式在 RF type 为零时返回 needs-crf 并交回原厂驱动。后续若遇到这种设备，需要单独评估带写入的采集步骤。可以在 Windows 用 --decode-mtl 离线重放已有值。[上游取数和映射](https://github.com/torvalds/linux/blob/8d7fe9885c62fc9a95bf55d9db244d9672a8aadc/drivers/net/wireless/intel/iwlwifi/pcie/trans.c#L3996)

首次识别优先使用发行版 UMDF 代理的独立诊断构建。它复用 regproxy 的 PnP 创建、映射和释放流程。INF 和设备启动代码均核对首台测试机的完整硬件 ID。仅当原始和翻译后的资源列表中有唯一的普通内存窗口、且至少有 8 KiB 时才映射前 160 字节。进入 D0 后通过 WDF 读取两个固定偏移，调用与 iwxradio 相同的 MA 解码器，把带时间的 v1 记录写入该实例的持久 PnP 属性。诊断 DLL 未注册用户 I/O 队列；日常安装器继续使用原来的代理包。还卡后可运行 `winawdl_radio.exe --identify-mtl` 查看保存的采样。[UMDF 入口](driver/regproxy/mtl_probe.cpp) · [项目适配指南](docs/ADDING-A-CARD.md) · [WDF 设备属性](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdfdevice/nf-wdfdevice-wdfdeviceassignproperty)

此前实现的独立 KMDF 配置仍可用。PnP 分配资源后核对 BAR0 的总线地址及翻译资源，只读映射前 160 字节。进入 D0 后核验 PCI 身份与 Memory Space Enable，读取相同的两个 CSR，使用相同的报告格式，将记录写入设备硬件键。普通 WiFiCx 构建在创建 DMA 前拒绝 MA。这两个诊断包都需要独占物理设备，临时接管期间 Windows WLAN 会中断。[KMDF 入口](kdriver/probe/driver.cpp) · [恢复方案](MTL-RECOVERY.md)

优先延伸 iwxradio。用 OpenBSD 核对 MA 的命令结构与顺序、Linux 核对硬件识别及 PNVM，再复用上游 BE200 分支中确实同版本的 MLD 层。这个范围能保留管道和应用。整体引入 Linux mac80211/PCI/电源/中断栈需要补 Windows 平台接口，维护成本高。直接使用 Intel 原厂驱动目前没有已证实能提供所需监听、发送和逐时隙换信道的 Windows 公共接口。现有资料支持继续移植 B0，不能证明此 Dell 上的射频、ACK、签名或 DMA 条件一定满足。

项目为 GPL-2.0-only。移植实现需逐文件检查 Linux SPDX、保留 BSD 许可声明及版权。固件另受 Intel 原样二进制再发行条款和专利许可范围约束，尤其要单独核查其中涉及运行操作系统的条款；本阶段仅获取到忽略的本地目录进行离线处理，发布 Windows 安装包前需核实分发条件。 [本仓库许可证](LICENSE) · [Intel 固件许可证](https://gitlab.com/kernel-firmware/linux-firmware/-/blob/a1ebb5ad7eae3caca60b8b3db5792cf43339ba58/LICENSES/LICENCE.iwlwifi_firmware)
