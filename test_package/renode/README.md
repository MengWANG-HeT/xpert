# Renode SiL + KAT（与 QEMU 互补的板级验证）

QEMU（`test_package/qemu/`）回答「编译产物在 ARM ISA 上行为正确」；Renode 回答互补的
问题：**同一镜像在可购买的真实厂商板卡上**（该板卡的 Flash 基址 / RAM 尺寸 / 外设 /
中断），是否仍与冻结期望一致。两者共同构成板级验证的证据，且只验证功能正确性，
不测性能。

## 依赖

| 工具 | 用途 |
|---|---|
| Renode（v1.17.x，portable `/opt/tools/renode-1.17.1`；`~/.cache/renode/` 为回退） | MCU / RISC-V 板级模拟 |
| `arm-none-eabi-g++` | Cortex-M 交叉编译（规则引擎裸机） |
| `riscv-none-elf-g++`（xpack，含 newlib + libstdc++） | RISC-V 64 交叉编译（规则 + 贝叶斯裸机） |

**交叉编译器不按 PATH 取。** `build_renode.sh` 经 `test_package/toolchain.sh` 解析，顺序是
显式环境变量 → `workspace/toolchains/dist/` → PATH → `/opt/tools`（后两者都打 WARNING）。
发布口径是 `dist/`，由配方锁定的上游 artifact 物化而成：

```sh
python3 workspace/toolchains/provision.py --all     # 首次；约 720 MB 下载
python3 workspace/toolchains/provision.py --verify  # 校验版本未漂移
```

Renode 本身是模拟器，不在这套工具链口径里，单独装一次即可：

```sh
# Renode portable：装到全系统共享目录 /opt/tools，软链进 /usr/local/bin
sudo mkdir -p /opt/tools && cd /opt/tools
sudo curl -sSLO https://github.com/renode/renode/releases/download/v1.17.1/renode-1.17.1.linux-portable.tar.gz
sudo tar xzf renode-1.17.1.linux-portable.tar.gz && sudo mv renode_1.17.1-portable renode-1.17.1
sudo ln -sfn /opt/tools/renode-1.17.1/renode /usr/local/bin/renode
```

> Renode 也可不装系统目录：解包到 `~/.cache/renode/`，`run_renode.py` 会探测
> `/opt/tools` 与 `~/.cache/renode` 两处。

## 目录结构

```
test_package/renode/
├── run_renode.py          # telnet 驱动 monitor；退出码判定（fail-not-skip）
├── build_renode.sh        # 编译各链镜像
├── platforms/*.repl       # 板型描述（借用 Renode 自带 + 自写 GD32/RISC-V）
├── boards/*.json          # 板型 profile（backend=renode、chains、exit 协议）
├── link/                  # cortexm.ld（flash 0x08000000）/ riscv64.ld（dram 0x80000000）
└── driver/                # 冒烟探针 + 规则/贝叶斯 RISC-V driver + 裸机运行时

test_package/resources/kat/
├── rule_kat/rule_kat_check.hpp   # 规则 KAT 判定逻辑（宿主单测/QEMU/Renode 共用）
├── bayes_kat/bayes_kat_check.hpp # 贝叶斯 KAT 判定逻辑（宿主单测/QEMU/Renode 共用）
├── bayes_kat/bayes_kat_cases.h   # 78 条 × 12 属性冻结向量
└── bayes_kat/model.bin           # 内嵌进 RISC-V 镜像的冻结模型
```

## 板卡矩阵（尽量广：5 核 Cortex-M + RISC-V 64）

| 板卡 profile | 核 | 来源 | .repl |
|---|---|---|---|
| `renode-m3-stm32f207zg` | Cortex-M3 | ST F2（F205 替代） | 自写 |
| `renode-m4-gd32f470` | Cortex-M4 | GigaDevice | 自写 |
| `renode-m7-stm32f767` | Cortex-M7 | ST NUCLEO-F767ZI | 借用 |
| `renode-m23-gd32l233` | Cortex-M23 | GigaDevice | 自写 |
| `renode-m33-stm32u575` | Cortex-M33 | ST | 自写 |
| `renode-rv64-virt` | RISC-V 64 | SiFive-style virt | 自写 |

## 如何跑

```sh
# 一键跑全链（本地必跑项）：18 项，任一失败即中止
./test_package/renode/run_all.sh
```

也可以逐链跑：

```sh
# 规则引擎 KAT：6 核（5×Cortex-M semihosting + RISC-V finisher）
for b in m3-stm32f207zg m4-gd32f470 m7-stm32f767 m23-gd32l233 m33-stm32u575; do
  cpu="${b%%-*}"; board="renode-$b"
  ./test_package/renode/build_renode.sh rule_kat_arm "$cpu"
  python3 test_package/renode/run_renode.py "$board" "/tmp/xpert-renode/rule_kat_arm_${cpu}.elf" "rule_k1_${cpu}" --chain rule_k1
done

./test_package/renode/build_renode.sh rule_kat_riscv
python3 test_package/renode/run_renode.py renode-rv64-virt /tmp/xpert-renode/rule_kat_riscv.elf rule_k1_riscv --chain rule_k1

# 贝叶斯引擎 KAT：RISC-V 64 裸机（model.bin 内嵌，含 export/import 掉电恢复）
./test_package/renode/build_renode.sh bayes_kat_riscv
python3 test_package/renode/run_renode.py renode-rv64-virt /tmp/xpert-renode/bayes_kat_riscv.elf bayes_kat_riscv --chain bayes_kat
```

每条 `run_renode.py` 输出 `PASS` 即该链在目标板卡上行为正确。

## 十域贝叶斯矩阵

`run_bayes_matrix.sh` 逐域构建独立镜像并逐项运行，即使某项失败也继续后续项。
它检查洗衣机的 78 条冻结向量、状态恢复和一条反馈更新，以及其余九域的先验、
反馈后学习、未知输入回退与状态恢复。宿主单测使用相同检查；九域仍是未标定示例。

```sh
# OUT 必须是独立的输出目录；六次运行各自写入一个子目录。
export OUT=/path/to/dedicated/results
for cpu in m23 m3 m4 m7 m33 rv64; do
  bash test_package/renode/run_bayes_matrix.sh "$cpu"
done
```

与宿主单测的差别只在内存：裸机镜像受各自的链接容量和 8 KiB 栈预留限制，
容量不足时构建或运行会明确失败而不是通过。RAM 在 512 KiB 以上的三个目标能跑完
十域；128 KiB 和 32 KiB 的目标跑不完，原因见下表。

### 各目标实测结果

RAM 与 Flash 取自 `build_bayes_matrix.sh` 里各目标声明的容量。

| 目标 | 板卡 | RAM | Flash | 十域结果 |
|---|---|---|---|---|
| m7 | STM32F767 | 512 KiB | 2 MiB | 10/10 通过 |
| m33 | STM32U575 | 768 KiB | 2 MiB | 10/10 通过 |
| rv64 | virt | 256 MiB | 另用 RISC-V 链接脚本 | 10/10 通过 |
| m3 | STM32F207ZG | 128 KiB | 1 MiB | 9/10 |
| m23 | GD32L233 | 32 KiB | 256 KiB | 0/10 |
| m4 | GD32F470 | 32 KiB | 256 KiB | 0/10 |

失败都来自容量，而不是判定不一致。十个域对堆的需求分成两档：

| 域 | 堆峰值 | 说明 |
|---|---|---|
| 洗衣机 | 504 472 B | 镜像内嵌 68 566 B 的 `model.bin`，读入后峰值在 m7 上测得 |
| 其余九域 | 25 264 B | 各 ARM 目标一致 |

- **m3**：九域峰值 25 264 B，堆上限 119 472 B，通过；洗衣机域需要约 492 KiB
  （m7 上实测 504 472 B），m3 的堆扩张到上限 119 448 B 时下一次申请越界，
  `_sbrk` 以退出码 240 结束。
- **m23 / m4**：静态数据止于偏移 3 408 B，扣掉栈预留后堆上限 21 168 B，
  连九域需要的 25 264 B 都不够，因此九个域都以退出码 240 结束，日志里的
  `word[...]` 记到上限即停。洗衣机域的镜像还要内嵌 68 566 B 的 `model.bin`，
  链接时就超出 256 KiB Flash（m23 超 46 144 B，m4 超 21 716 B），所以它是构建失败。
- **m7**：堆上限 512 664 B，洗衣机域峰值 504 472 B，余 8 192 B，十域通过。

所以「十域矩阵」在 128 KiB 及以下的目标上成立的是九域，洗衣机域只有在 512 KiB
RAM 以上的目标上才跑通。宿主单测不受这些容量限制，十域全部通过。

各子目录的 `results.tsv` 指向逐项构建和运行日志；任何一项失败时脚本返回非零。
ARM 镜像使用软浮点 ABI、各目标的链接容量和 8 KiB 栈预留；日志中的 `word[...]`
是 newlib 堆扩展的高水位字节数，不含静态数据和栈，也不是实物测量。
预留区底部有栈哨兵，但它不是完整的栈峰值测量。RISC-V 使用现有 64 MiB
不回收测试分配器，因此不能据此推断最低 RAM。

GD32F470 的现有模型只映射 32 KiB RAM 和 256 KiB Flash，是保守模型，不等于
该芯片全部实际存储容量；F767 的 Renode SRAM 映射超过实物，本测试的链接器
另限为 512 KiB。单域镜像通过不代表十个模型可同时驻留，也不代表任何真板
或其他型号已经验证。

## 链说明

| 链 | 目标 | 验证内容 |
|---|---|---|
| `rule_k1` | 6 核 | 256 条规则 KAT + 100 轮长稳无漂移 |
| `bayes_kat` | RISC-V 64 | 78 条 × 12 属性逐值 + 掉电恢复后整表复跑一致 |

## 判定协议

- **Cortex-M（semihosting）**：`bkpt 0xAB` SYS_EXIT_EXTENDED，与 QEMU 同一协议；`.repl`
  必须注册 `CPU.SemihostingHandler`，否则 run 会挂起而非失败。
- **RISC-V（finisher）**：写 `(code<<16)|0x5555` @0x100000，monitor 读回精确数值；
  Renode 无 SiFive finisher 设备，`.repl` 映射一页到该地址。
- **fail-not-skip**：显式点名的板型缺工具 / 缺 `.repl` = FAIL，绝不静默通过。
- **chains 字段**：板卡声明其 RAM 能容纳的链，装不下则显式 SKIP（附 `chains_why`）。

## 与 QEMU 的互补

| 维度 | QEMU（`qemu/`） | Renode（本目录） |
|---|---|---|
| 载体 | mps2-an385/an386 + qemu-aarch64 用户态 | 真实厂商 SoC `.repl` |
| 验证 | ISA/内核正确性 | 板级贴合（Flash 基址/RAM/外设/中断） |
| 覆盖 | Cortex-M3/M4 + ARM64 | Cortex-M3/M4/M7/M23/M33 + RISC-V 64 |

## 技术要点（踩坑记录）

- **RISC-V 启动**：C 函数 `_start` 会生成用未初始化 sp 的 prologue 并经 GOT 间接加载
  `_estack`（裸机无动态重定位会跳飞），故用纯汇编 `rv64_start.S`（`lla` PC-relative）。
- **dram 尺寸**：`_estack` 须在 `-mcmodel=medany` 的 ±2GB 范围内，故 dram 取 256 MiB
  （`_estack`=0x90000000），而非 2GB。
- **裸机 memset**：`-nostdlib` 下自写 memset 会被编译器识别为 memset 模式后递归调用自身，
  须 `-fno-builtin`。
- **贝叶斯工具链**：贝叶斯引擎依赖 std::map/std::string/stod/stoll，Linux 工具链
  （riscv64-linux-gnu）的 libstdc++ 依赖完整 glibc（locale/iconv/gettext），裸机不可用；
  须 bare-metal 工具链（xpack riscv-none-elf，newlib + libstdc++）。
