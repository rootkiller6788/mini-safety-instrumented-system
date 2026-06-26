# 迷你安全仪表系统

一套**从零构建、零外部依赖的 C 语言实现**，覆盖过程工业安全仪表系统（SIS）工程理论。每个模块对应真实工业标准（IEC 61508 / IEC 61511 / NFPA 72 / ISA TR 84.00.07）及顶尖大学安全工程课程，将安全生命周期方程、PFDavg 公式、Markov 模型、表决架构和 LOPA 方法学转化为可运行的 C 代码。

## 子模块

| 子模块 | 主题 | 参考课程 |
|--------|------|----------|
| [mini-bms-burner-management](mini-bms-burner-management/) | NFPA 85/86 燃烧器序列、火焰检测（闪烁/迟滞）、主燃料跳闸、吹扫计时、阀门验证、SIL/PFDavg 计算 | MIT 2.57（能源安全）、NFPA 85/86 |
| [mini-emergency-shutdown-esd-system](mini-emergency-shutdown-esd-system/) | ESD 状态机与分区、因果矩阵、部分行程测试、跳闸逻辑、关断序列、MooN 表决架构 | MIT 16.863（系统安全）、IEC 61511-1 |
| [mini-fire-gas-fgs-system](mini-fire-gas-fgs-system/) | 火灾/气体探测器布置、气体扩散建模、因果映射、报警/抑制逻辑、覆盖率/表决分析、风险整合 | NTNU TPK 4120、ISA TR 84.00.07 |
| [mini-iec61508-functional-safety](mini-iec61508-functional-safety/) | SIL 定义（1–4）、安全生命周期阶段、共因失效 β 因子、Markov 模型、诊断覆盖率、SIF/PFDavg 公式、HFT 约束 | MIT 16.863、IEC 61508-1/2/6 |
| [mini-iec61511-sis-process-industry](mini-iec61511-sis-process-industry/) | HAZOP 分析、SIS 安全生命周期、SIF 设计与验证、LOPA 集成、过程危险 PFDavg、Markov 可靠性 | IEC 61511-1:2016、ABB/Emerson SIS 指南 |
| [mini-sil-level-determination-lopa](mini-sil-level-determination-lopa/) | 保护层分析（LOPA）、蝴蝶结模型、风险图、独立保护层（IPL）枚举、初始事件频率、后果严重度校准、场景分析 | CCPS LOPA（AIChemE）、IEC 61511-3 附录 F |
| [mini-sis-architecture-1oo1-1oo2-2oo3](mini-sis-architecture-1oo1-1oo2-2oo3/) | 1oo1/1oo2/2oo2/2oo3 表决拓扑、共因失效（CCF）、Markov 可靠性模型、误跳闸率（STR）、RBD 对比 | IEC 61508-6 附录 B、可靠性工程 |
| [mini-sis-proof-test-sif-verification](mini-sis-proof-test-sif-verification/) | 验证测试核心定义、测试覆盖率优化、部分行程测试（PST）、SIF 验证报告、按测试间隔追踪 PFDavg | IEC 61508-6 B.3、IEC 61511-1 §11.8 |

## 设计理念

- **零外部依赖** — 纯 C（C99/C11），仅依赖 `libc` 和 `libm`
- **模块自包含** — 每个目录拥有独立的 `Makefile`、`include/`、`src/`、`examples/`、`demos/`、`tests/`
- **标准到代码映射** — 每个模块直接对应 IEC 61508 / IEC 61511 / NFPA / ISA 条款，显式引用公式
- **工业实用导向** — 覆盖完整 SIS 安全生命周期：从危险辨识（HAZOP）→ SIL 定级（LOPA）→ 架构选择（表决）→ 验证测试与 SIF 验证

## 构建

每个模块独立构建。进入模块目录后执行：

```bash
cd mini-bms-burner-management
make all    # 构建全部
make test   # 运行测试
```

依赖 **GCC** 和 **GNU Make**。

## 项目结构

```
mini-safety-instrumented-system/
├── mini-bms-burner-management/          # NFPA 85/86 BMS、火焰逻辑、主燃料跳闸、SIL
├── mini-emergency-shutdown-esd-system/  # ESD 分区、因果矩阵、部分行程测试、MooN
├── mini-fire-gas-fgs-system/            # F&G 探测器、扩散建模、报警/抑制、ISA TR 84
├── mini-iec61508-functional-safety/     # IEC 61508 SIL、Markov、共因失效、诊断覆盖率
├── mini-iec61511-sis-process-industry/  # IEC 61511 HAZOP、SIF、过程行业 LOPA
├── mini-sil-level-determination-lopa/   # LOPA、蝴蝶结、风险图、IPL、场景分析
├── mini-sis-architecture-1oo1-1oo2-2oo3/ # 1oo1/1oo2/2oo3 表决、CCF、误跳闸、RBD
└── mini-sis-proof-test-sif-verification/ # 验证测试、PST、覆盖率、SIF 验证报告
```

## 许可证

MIT
