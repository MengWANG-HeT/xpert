# SiL（QEMU）+ KAT 模拟测试

软件在环（Software-in-the-Loop）测试：不用真板子，把交叉编译出的目标二进制放到 QEMU 上跑，
验证规则引擎（Cortex-M）与贝叶斯引擎（AArch64 Linux 用户态）在目标架构上的**功能正确性**。

> **边界（plan §17.4）**：QEMU 是功能模拟器，非 cycle-accurate 模型，只验证行为/输出对错，
> **不测性能**（cycles/RAM/ROM）。性能数据由 `benchmark/` 真机承担，二者不可混用。

## 依赖

| 工具 | 用途 |
|---|---|
| `qemu-system-arm` | 裸机 Cortex-M 全系统模拟 |
| `qemu-aarch64` | AArch64 Linux 用户态模拟（贝叶斯 SoC 轨道） |
| `arm-none-eabi-g++` | Cortex-M 交叉编译（规则引擎裸机） |
| `aarch64-linux-gnu-g++` | AArch64 交叉编译（贝叶斯 SoC） |
| etl（conan 缓存） | 运行时唯一基础库 |

Ubuntu 安装：

```sh
sudo apt-get install -y qemu-system-arm qemu-user gcc-arm-none-eabi gcc-aarch64-linux-gnu g++-aarch64-linux-gnu
```

## 目录结构

```
test_package/qemu/
├── run_kat.py            # 单镜像单板 runner（退出码判定）
├── build_kat.sh          # 编译各链镜像
├── mps2.ld               # 裸机链接脚本（向量表在 0）
├── boards/               # 板型 profile（声明式 JSON）
│   ├── m4-an386.json     #   Cortex-M4（mps2-an386）
│   ├── m3-an385.json     #   Cortex-M3（mps2-an385）
│   └── aarch64-linux.json#   AArch64 Linux 用户态
├── smoke/                # 最小退出探针（先于一切）
├── link_probe/           # 规则引擎裸机链接探针（C++17 模板 + etl 能否上 MCU）
└── driver/               # KAT 裸机 driver（目标内比对）

test_package/resources/kat/
├── rule_kat/rule_kat_cases.h    # 规则 KAT 冻结向量（12 组：8 程序选择 + 3 边缘状态）
└── bayes_kat/bayes_k0_cases.h   # 贝叶斯 KAT 冻结向量（12 属性逐值）
```

## 如何跑

```sh
# 编译 + 跑规则引擎 KAT（m4 + m3）
./test_package/qemu/build_kat.sh rule_kat m4
python3 test_package/qemu/run_kat.py m4-an386 /tmp/xpert-qemu/rule_kat_m4.bin --chain rule_k1

./test_package/qemu/build_kat.sh rule_kat m3
python3 test_package/qemu/run_kat.py m3-an385 /tmp/xpert-qemu/rule_kat_m3.bin --chain rule_k1

# 编译 + 跑贝叶斯引擎 KAT（AArch64 用户态，含掉电恢复）
./test_package/qemu/build_kat.sh bayes_k0
python3 test_package/qemu/run_kat.py aarch64-linux /tmp/xpert-qemu/bayes_k0.elf \
    --chain bayes_k0 --arg workspace/washing_machine_expert_bayesian/data/models/model.bin
```

每条 `run_kat.py` 输出 `PASS` 即该链在目标架构上行为正确（退出码 0）。

## 链说明

| 链 | 目标 | 验证内容 |
|---|---|---|
| `smoke` | m4/m3 | 工具链 → 裸 ELF → QEMU 链路通（semihosting 退出） |
| `link_probe` | m4/m3 | C++17 规则引擎模板 + etl 在 Cortex-M 以 hosted（nosys）链接并跑通一个最小装载 |
| `rule_k1` | m4/m3 | 12 组全量 KAT（8 程序选择 + 3 边缘状态）+ 100 轮长稳无漂移 |
| `bayes_k0` | aarch64 | 12 属性逐值比对 + export/import 掉电恢复往返一致 |

## 判定协议

- **裸机（m3/m4）**：semihosting `SYS_EXIT_EXTENDED`（`bkpt 0xAB`），QEMU 把应用退出码转成自身退出码；
  首轮第 i 个 KAT 向量不符 → 退出码 `i+1`，长稳第 r 轮（r≥1）漂移 → 退出码 `100+r`。
- **用户态（aarch64）**：进程退出码即判定，与 host 一致；`0` = PASS，非零 = 具体失败点。

## 冻结向量来源

- `rule_kat_cases.h`：由 `workspace/sim/emit_rule_kat.py` 从 Python oracle（`washing_machine_expert`）烘焙。
- `bayes_k0_cases.h`：由 `washing_inference` oracle + 真实 `model.bin` 烘焙（`model.bin` 不入库，运行时经 `--arg` 传入）。
