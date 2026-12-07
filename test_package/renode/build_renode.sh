#!/usr/bin/env bash
# 编译 Renode SiL/KAT 镜像。
#
# 用法: build_renode.sh <chain> [cpu]
#   chain ∈ smoke_arm | smoke_riscv | rule_kat_arm | rule_kat_riscv | bayes_kat_riscv
#   cpu   ∈ m3 | m4 | m7 | m23 | m33（Cortex-M 链用；riscv 链忽略）
#
# 环境变量:
#   ARM_EABI_GXX/GCC  覆盖 arm-none-eabi-g++/gcc 路径
#   RISCV_GXX/GCC     覆盖 riscv-none-elf-g++/gcc 路径（RISC-V bare-metal 工具链）
#   RISCV_OBJCOPY     覆盖 riscv-none-elf-objcopy 路径
#   RISCV_BIN         覆盖 RISC-V 工具链 bin 目录（整个目录一次性覆盖 RISCV_GXX/GCC/OBJCOPY）
#   ETL_INCLUDE       etl 头目录（默认从 conan 缓存取）
#   MODEL_BIN         model.bin 路径（bayes_kat_riscv 内嵌；默认入库的冻结模型
#                     test_package/resources/kat/bayes_kat/model.bin，sha256 见 PROVENANCE.md）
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
CHAIN="${1:?usage: build_renode.sh <smoke_arm|smoke_riscv|rule_kat_arm|rule_kat_riscv|bayes_kat_riscv> [m3|m4|m7|m23|m33]}"
CPU="${2:-m4}"
OUT="${OUT:-/tmp/xpert-renode}"

XPERT_TC_ROOT="${XPERT_TC_ROOT:-$ROOT/workspace/toolchains}"
# 同 qemu/build_kat.sh：先在解析工具链之前删掉本链的旧产物。否则工具链解析失败时
# 旧 ELF 还在，run_renode.py 会加载并报 PASS——构建失败被读成通过。
rm -f "$OUT/${CHAIN}.elf" "$OUT/${CHAIN}_${CPU}.elf" 2>/dev/null || true

. "$ROOT/test_package/toolchain.sh"

# 编译器来源：显式变量 → workspace/toolchains/dist（发布口径）→ PATH → /opt/tools（两者都会打印 WARNING）。
# RISCV_BIN 仍然有效：它把整个 bin 目录一起覆盖，保持既有调用方式不变。
_resolve() { # <triplet> <exe> [override]
    local out
    out=$(xp_toolchain_cc "$1" "$2" "${3:-}") || {
        echo "build_renode: 找不到 $2（来源只接受显式变量或 $XPERT_TC_ROOT/dist；PATH 回退已禁用）" >&2
        echo "build_renode: 先运行 python3 workspace/toolchains/provision.py --all（临时排查可设 XPERT_TC_ALLOW_PATH=1）" >&2
        exit 2
    }
    printf '%s' "$out"
}

ARM_GXX=$(_resolve arm-none-eabi arm-none-eabi-g++ "${ARM_EABI_GXX:-}")
ARM_GCC=$(_resolve arm-none-eabi arm-none-eabi-gcc "${ARM_EABI_GCC:-}")
RISCV_GXX=$(_resolve riscv-none-elf riscv-none-elf-g++ "${RISCV_GXX:-${RISCV_BIN:+$RISCV_BIN/riscv-none-elf-g++}}")
RISCV_GCC=$(_resolve riscv-none-elf riscv-none-elf-gcc "${RISCV_GCC:-${RISCV_BIN:+$RISCV_BIN/riscv-none-elf-gcc}}")
RISCV_OBJCOPY=$(_resolve riscv-none-elf riscv-none-elf-objcopy "${RISCV_OBJCOPY:-${RISCV_BIN:+$RISCV_BIN/riscv-none-elf-objcopy}}")

xpert_toolchain_report

MODEL_BIN="${MODEL_BIN:-$ROOT/test_package/resources/kat/bayes_kat/model.bin}"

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
    bayes_kat_riscv)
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
            "$HERE/driver/bayes_kat_riscv.cpp" \
            "$ROOT/src/engine/bayes/model.cpp" "$ROOT/src/engine/bayes/json.cpp" \
            "$HERE/driver/rv64_runtime.cpp" "$HERE/driver/rv64_start.S" \
            "$OUT/model_bin.o" -o "$OUT/bayes_kat_riscv.elf"
        echo "[build_renode] bayes_kat_riscv: $OUT/bayes_kat_riscv.elf"
        ;;
    *)
        echo "build_renode: unknown chain '$CHAIN'" >&2; exit 2 ;;
esac
