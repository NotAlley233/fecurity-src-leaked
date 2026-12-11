# Fecurity — UEFI Bootkit / Hypervisor 源码整理

从两份泄漏目录（`FACE_HyperBootkitV3-master`、`face_bootkit-next`）合并去重后的单一源码树。
以 `face_bootkit-next` 为准（它把 hypervisor 按 AMD / Intel 拆开，并新增 `hypervisor_shared`），
补入 V3 独有的构建工具（`utils\*.exe`）。

- 自有代码：95 个文件 / 约 24.7k 行
- 第三方：Zydis 3.x（MIT，含预编译 `Zydis.lib` / `Zycore.lib`）
- EDK2：553 个头文件 + 预编译静态库（`bootkit\utils\uefi\edk2`）
- 总体积：68.8 MB（其中 `OpensslLib.lib` 占 44.5 MB）

## 链路

```text
Loader (5_loader)  ── 释放/修补 UEFI 引导镜像，写入 bootkit
   │
   ├─ 1_bootkit         UEFI 阶段执行：在 winload.efi 内 inline hook BlLdrLoadImage /
   │                    BlImgGetPEImageSize / OslpInitializeFeatureSettings，map 各模块到内核内存
   │     ├─ 2_hypervisor_intel   VMX + EPT，CPUID 后门与 guest 通信
   │     ├─ 3_hypervisor_amd     SVM + NPT
   │     ├─ 4_post_run           boot 后内核驱动（EPT SDK / 手动导入 / 引导还原）
   │     └─ 0_cheat_data         把 drv.sys 转成 C 头（cheat_raw_bytes）
   │
   └─ headers/          模块间共享结构：map_ctx_t / map_ctx_hv_t / SDK
```

通信方式：`cpuid` 带魔数（`0xfacedead11223344` + `exit_handler_key`）触发 VM-Exit，
由 hypervisor 侧处理 `hv_security / hv_protect / hv_swap_page` 等命令。
各模块以 raw bytes 形式编译进上一层（`write_header.exe` 生成 `headers\*_module*.cpp`），
运行时由 bootkit 的 mapper 手工映射 —— 因此没有独立 DLL 产物。

## 目录

| 路径 | 说明 |
|---|---|
| `bootkit/` | UEFI 引导期代码：`bootkit_main.cpp`、`hwid/`、`spoofer/`、`utils/uefi/edk2` |
| `loader/` | 用户态加载器：PE 修补、boot 分区写入、VMProtect 授权（`vmp/lic.hpp`） |
| `driver_post/` | boot 之后落地的内核驱动，走 EPT SDK |
| `hypervisor_intel/` | VMX：EPT、MTF、CPUID/HLT handler、指令模拟器 |
| `hypervisor_amd/` | SVM：NPT、NPF handler、页交换 |
| `hypervisor_shared/` | 两个 hypervisor 共用的 state / reserved pages |
| `headers/` | `shared_data.hpp`、`shared_data_hv.hpp`、`sdk/hypevisor_sdk.hpp` |
| `cheat_proj/` | `0_cheat_data`：把 `_in_driver/drv.sys` 嵌入头文件 |
| `thirdparty/zydis/` | 指令解码/编码库（含 `.lib`） |
| `utils/` | 构建工具：`write_header.exe`、`export2header_pe64.exe`、`strip_export_pe64.exe`、`hot_patch_cold.exe` |

## 构建

环境：VS2022 (v17.5) + x64、LLVM/clang-cl（`C:\Program Files\LLVM`）、WDK 10、VMProtect SDK。

```powershell
msbuild face_boot.sln /p:Configuration=Rel /p:Platform=x64 /m
```

工程编号即依赖顺序：`0_cheat_data → 1_bootkit → 2/3_hypervisor → 4_post_run → 5_loader`。
每个工程 PostBuild 调 `utils\write_header.exe` 把产物转成 `headers\*.cpp`，供上一层编译。

## 已知缺失（泄漏不完整）

| 项 | 影响 | 处理 |
|---|---|---|
| `D:\FACE\Libs`、`D:\Fecurity` 绝对路径（vcxproj 内硬编码） | 无法直接编译 | 建同名目录，或批量替换为 `$(ProjectDir)..\thirdparty` |
| `_in_driver\drv.sys` | `0_cheat_data` 无输入 | 换自己的驱动，或跳过该工程 |
| `headers\bootkit_module_dll.cpp` 等 | 首次构建前不存在 | 正常，由 PostBuild 生成 |
| VMProtect 授权（`loader\vmp\lic.hpp`） | Loader 授权链跑不通 | 需自备 VMProtect SDK / 序列号 |
| 游戏侧 cheat 模块 | 只有 bootkit + hypervisor 半边 | 本仓库不含游戏逻辑 |

## 来源说明

本树里能证明的东西只有这些：

- 产品标识来自代码本身：`Fecurity Labs` / `Version:` 打印、`https://fecurity.cloud/guide/`、
  RootNamespace `FecurityVM`、启动画面字符串 `FECURITY IS HERE. HAPPY NEW YEAR.`（`bootkit/bootkit_main.cpp:523`）。
- 本树是 **loader + bootkit + hypervisor + post-boot driver** 这一半，不含游戏侧：
  全树 grep `pubg|TslGame|battleground|apex|fortnite|bf6|battlefield` 零命中（只有 zydis 指令表里的
  `0xBF6` 这类数字误匹配），没有任何游戏名、偏移表或游戏模块。
- `0_cheat_data` 做的事只是把外部的 `_in_driver\drv.sys` 转成 `cheat_raw_bytes[]` 数组嵌入，
  那个 `drv.sys` 不在包里（`_in_driver` 目录是空的）。对接哪个游戏由这个缺失的驱动决定，本树看不出来。
- 因此本仓库不针对任何具体游戏；谁把它配到哪个游戏上，是补上 `drv.sys` 之后的事。

版权归原作者，仅作研究存档，不提供任何担保。
