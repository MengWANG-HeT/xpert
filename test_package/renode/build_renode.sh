#!/usr/bin/env bash
# 编译 Renode SiL/KAT 镜像。
#
# 用法: build_renode.sh <chain> [cpu]
#   chain ∈ smoke_arm | smoke_riscv | rule_kat_arm | rule_kat_riscv | bayes_k0_riscv
#   cpu   ∈ m3 | m4 | m7 | m23 | m33（Cortex-M 链用；riscv 链忽略）
#
# 环境变量:
#   ARM_EABI_GXX/GCC  覆盖 arm-none-eabi-g++/gcc 路径
#   RISCV_GXX/GCC     覆盖 riscv-none-elf-g++/gcc 路径（RISC-V bare-metal 工具链）
#   RISCV_OBJCOPY     覆盖 riscv-none-elf-objcopy 路径
#   RISCV_BIN         覆盖 RISC-V 工具链 bin 目录（自动探测 ~/.cache/riscv-toolchain 的 xpack）
#   ETL_INCLUDE       etl 头目录（默认从 conan 缓存取）
#   MODEL_BIN         model.bin 路径（bayes_k0_riscv 内嵌；默认 workspace 下真实 model.bin）
#   OUT              输出目录（默认 /tmp/xpert-renode）
#
# 产物：$OUT/<chain>_<cpu>.elf；Renode 用 LoadELF 加载，无需 objcopy。
#
# RISC-V 工具链：贝叶斯引擎依赖 std::map/string/stod/stoll，须 bare-metal 工具链
# （xpack riscv-none-elf，含 newlib + libstdc++）；Linux 工具链的 libstdc++ 依赖完整
# glibc（locale/iconv/gettext），裸机不可用。
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
CHAIN="${1:?usage: build_renode.sh <smoke_arm|smoke_riscv|rule_kat_arm|rule_kat_riscv|bayes_k0_riscv> [m3|m4|m7|m23|m33]}"
CPU="${2:-m4}"
OUT="${OUT:-/tmp/xpert-renode}"

ARM_GXX="${ARM_EABI_GXX:-arm-none-eabi-g++}"
ARM_GCC="${ARM_EABI_GCC:-arm-none-eabi-gcc}"

# RISC-V bare-metal 工具链定位：RISCV_BIN 显式指向 bin 目录，否则自动探测 xpack 缓存。
RISCV_BIN="${RISCV_BIN:-}"
if [ -z "$RISCV_BIN" ]; then
    for d in "$HOME"/.cache/riscv-toolchain/xpack-riscv-none-elf-gcc-*/bin; do
        [ -x "$d/riscv-none-elf-g++" ] && RISCV_BIN="$d" && break
    done
fi
RISCV_GXX="${RISCV_GXX:-${RISCV_BIN:+$RISCV_BIN/}riscv-none-elf-g++}"
RISCV_GCC="${RISCV_GCC:-${RISCV_BIN:+$RISCV_BIN/}riscv-none-elf-gcc}"
RISCV_OBJCOPY="${RISCV_OBJCOPY:-${RISCV_BIN:+$RISCV_BIN/}riscv-none-elf-objcopy}"
command -v "$RISCV_GXX" >/dev/null 2>&1 || { echo "build_renode: riscv-none-elf-g++ not found (set RISCV_BIN or RISCV_GXX)" >&2; exit 2; }

MODEL_BIN="${MODEL_BIN:-$ROOT/workspace/washing_machine_expert_bayesian/data/models/model.bin}"

ETL_INC="${ETL_INCLUDE:-$(find "$HOME/.conan2/p" -type d -name etl -path '*/include/etl' 2>/dev/null | head -1 | sed 's|/etl$||')}"
[ -n "$ETL_INC" ] || { echo "build_renode: etl include not found (set ETL_INCLUDE)" >&2; exit 2; }

mkdir -p "$OUT"
CORTEXM_LD="$HERE/link/cortexm.ld"
RISCV_LD="$HERE/link/riscv64.ld"

mcpu() { # <cpu> -> -mcpu
    case "$1" in
        m3) echo cortex-m3 ;;
        m4) echo cortex-m4 ;;
        m7) echo cortex-m7 ;;
        m23) echo cortex-m23 ;;
        m33) echo cortex-m33 ;;
        *) echo "build_renode: unknown cpu '$1'" >&2; exit 2 ;;
    esac
}

case "$CHAIN" in
    smoke_arm)
        # 纯 C 探针：无 C++/etl，用 gcc -ffreestanding。
        "$ARM_GCC" -mcpu="$(mcpu "$CPU")" -mthumb -O2 -ffreestanding -nostartfiles \
            -T "$CORTEXM_LD" "$HERE/driver/smoke_arm.c" -o "$OUT/smoke_arm_$CPU.elf"
        echo "[build_renode] smoke_arm_$CPU: $OUT/smoke_arm_$CPU.elf"
        ;;
    smoke_riscv)
        # 纯 C 探针：无 C++/libc 依赖，-ffreestanding 裸机。
        "$RISCV_GCC" -march=rv64gc -mabi=lp64d -O2 -ffreestanding -nostartfiles \
            -mcmodel=medany -T "$RISCV_LD" "$HERE/driver/smoke_riscv.c" \
            -o "$OUT/smoke_riscv.elf"
        echo "[build_renode] smoke_riscv: $OUT/smoke_riscv.elf"
        ;;
    rule_kat_arm)
        # C++17 规则引擎模板 + etl，hosted nosys（非 freestanding，见 qemu/build_kat.sh 注释）。
        "$ARM_GXX" -mcpu="$(mcpu "$CPU")" -mthumb -O2 -std=c++17 \
            -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit \
            -nostartfiles --specs=nosys.specs -T "$CORTEXM_LD" \
            -I"$ROOT/include" -I"$ETL_INC" -I"$ROOT/test_package/resources/kat/rule_kat" \
            "$HERE/driver/rule_kat_arm.cpp" -o "$OUT/rule_kat_arm_$CPU.elf"
        echo "[build_renode] rule_kat_arm_$CPU: $OUT/rule_kat_arm_$CPU.elf"
        ;;
    rule_kat_riscv)
        # RISC-V 64 裸机 C++17 规则引擎（xpack riscv-none-elf + newlib nosys）。
        # -fno-builtin 防止编译器把 rv64_runtime 的循环识别为 memset 模式后递归调用自身。
        "$RISCV_GXX" -march=rv64gc -mabi=lp64d -O2 -std=c++17 \
            -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit \
            -fno-builtin -nostartfiles --specs=nosys.specs -mcmodel=medany -T "$RISCV_LD" \
            -I"$ROOT/include" -I"$ETL_INC" -I"$ROOT/test_package/resources/kat/rule_kat" \
            "$HERE/driver/rule_kat_riscv.cpp" "$HERE/driver/rv64_runtime.cpp" \
            "$HERE/driver/rv64_start.S" -o "$OUT/rule_kat_riscv.elf"
        echo "[build_renode] rule_kat_riscv: $OUT/rule_kat_riscv.elf"
        ;;
    bayes_k0_riscv)
        # model.bin 内嵌为 ELF 对象（裸机无 argv/文件系统）。objcopy 用相对路径，
        # 使符号名稳定为 _binary_model_bin_start/_end（绝对路径会把路径编进符号名）。
        [ -f "$MODEL_BIN" ] || { echo "build_renode: MODEL_BIN not found: $MODEL_BIN" >&2; exit 2; }
        (cd "$(dirname "$MODEL_BIN")" && "$RISCV_OBJCOPY" -I binary -O elf64-littleriscv -B riscv \
            "$(basename "$MODEL_BIN")" "$OUT/model_bin.o")
        # 贝叶斯引擎（model.cpp/json.cpp）+ 运行时 + 启动，xpack newlib + libstdc++。
        "$RISCV_GXX" -march=rv64gc -mabi=lp64d -O2 -std=c++17 \
            -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit \
            -fno-builtin -nostartfiles --specs=nosys.specs -mcmodel=medany -T "$RISCV_LD" \
            -I"$ROOT/include" -I"$ETL_INC" -I"$ROOT/test_package/resources/kat/bayes_kat" \
            "$HERE/driver/bayes_k0_riscv.cpp" \
            "$ROOT/src/engine/bayes/model.cpp" "$ROOT/src/engine/bayes/json.cpp" \
            "$HERE/driver/rv64_runtime.cpp" "$HERE/driver/rv64_start.S" \
            "$OUT/model_bin.o" -o "$OUT/bayes_k0_riscv.elf"
        echo "[build_renode] bayes_k0_riscv: $OUT/bayes_k0_riscv.elf"
        ;;
    *)
        echo "build_renode: unknown chain '$CHAIN'" >&2; exit 2 ;;
esac
