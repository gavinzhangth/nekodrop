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

`winawdl_radio.exe --identify-mtl` 是供**另行授权后**使用的诊断入口。它需要已合法绑定的 regproxy，确认物理 PCI ID 后只读取两个固定 CSR，直接退出。诊断退出码 0 仅表示读数成功；随后还要看候选选择结果。不要为了测试此命令运行安装脚本。当前正式 INF 不匹配 MA。若已有该机 Linux 启动日志，读取同一 PCI 设备的原始修订值和完整 loaded firmware 行是优先途径，也无需为采集旧日志重新启动。

## PHY 接口

83/89 的真实命令表同时声明 PHY_CONTEXT v4 与 DATA_PATH/RLC_CONFIG v2。v4 的 rxchain 字段保留为零，ADD/MODIFY 成功后另发 RLC；REMOVE 和失败路径不发。自测核验命令表、32 字节 RLC 消息和字段偏移。Linux `mvm/phy-ctxt.c:iwl_mvm_phy_ctxt_apply` 和 `fw/api/phy-ctxt.h` 是这些布局的依据。旧 v3 继续走原路径。本项无实际换信道结果。

## 2026-11-27 个人 fork 集成

在原移植分支合并 `4b8e81e`。WiFiCx 内核驱动、Intel 无线进程和服务重新编译。服务目录自测为 25 个配置、23 个 active，两个 MA ID 仍为 inactive。安装、报告、恢复和卸载四个脚本的 `-SelfTest` 通过。Intel 回归同时检查旧 API 68、Bz/Gl 和两份 MA 镜像。全部为离线结果。

## 逐级实机验收（待批准）

1. 先核对离线恢复文件及包身份。只读确认原始 CSR_HW_REV、CSR_HW_RF_ID、PCI/subsystem，记录值与候选镜像。A0、未知组合或全一读数在此停止。
2. 单独批准上电/DMA 阶段，记录 IML、段数、环参数、ALIVE 版本/长度/status、SKU 匹配、PNVM 完成和超时；每次失败都验证还卡。在获得有效 SKU 之前不选 PNVM 块。
3. 通过初始化后，依次验证被动 RX、合法信道和时间戳、单播 ACK、信道切换和 AWDL 同步。与苹果设备分别测试双方发现、发件、收件、取消、超时和哈希一致；不依赖共同 WLAN。
4. On-Demand 每轮结束核对 Intel 驱动、Windows WLAN 及互联网恢复。分开记录服务后台接收、右键发送。Concurrent 再测同/异信道、AP 重连、吞吐和长循环；睡眠、唤醒、异常退出另记。每行记录硬件/系统、固件摘要、提交、模式、对端版本、操作和结果。个人设备名及地址只保留本地。
