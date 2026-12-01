#!/usr/bin/env bash
# 编译 SiL/KAT 镜像。
#
# 用法: build_kat.sh <chain> [cpu]
#   chain ∈ smoke | link_probe | rule_kat | bayes_k0
#   cpu   ∈ m3 | m4（smoke/link_probe/rule_kat 用，默认 m4；bayes_k0 自动用 aarch64）
#
# 环境变量:
#   ARM_EABI_GXX    覆盖 arm-none-eabi-g++ 路径
#   AARCH64_GXX     覆盖 aarch64-linux-gnu-g++ 路径
#   ETL_INCLUDE     etl 头目录（默认从 conan 缓存取）
#   OUT             输出目录（默认 /tmp/xpert-qemu）
#
# 产物：$OUT/<chain>_<cpu>.(elf|bin)；raw 板用 .bin（run_kat.py -kernel），userspace 用 .elf。
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
CHAIN="${1:?usage: build_kat.sh <smoke|link_probe|rule_kat|bayes_k0> [m3|m4]}"
CPU="${2:-m4}"
OUT="${OUT:-/tmp/xpert-qemu}"

GXX="${ARM_EABI_GXX:-arm-none-eabi-g++}"
GCC="${ARM_EABI_GCC:-arm-none-eabi-gcc}"
OBJCOPY="${ARM_EABI_OBJCOPY:-arm-none-eabi-objcopy}"
AARCH64_GXX="${AARCH64_GXX:-aarch64-linux-gnu-g++}"

ETL_INC="${ETL_INCLUDE:-$(find "$HOME/.conan2/p" -type d -name etl -path '*/include/etl' 2>/dev/null | head -1 | sed 's|/etl$||')}"
[ -n "$ETL_INC" ] || { echo "build_kat: etl include not found (set ETL_INCLUDE)" >&2; exit 2; }

mkdir -p "$OUT"
MPS2="$HERE/mps2.ld"
COMMON=(-mthumb -O2 -std=c++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit \
    -nostartfiles --specs=nosys.specs -T "$MPS2" -I"$ROOT/include" -I"$ETL_INC")

build_bare() { # <cpu> <out-stem> <src...>
    local cpu="$1" stem="$2"; shift 2
    case "$cpu" in
        m3) local mcpu=cortex-m3 ;;
        m4) local mcpu=cortex-m4 ;;
        *) echo "build_kat: unknown cpu '$cpu'" >&2; exit 2 ;;
    esac
    "$GXX" -mcpu="$mcpu" "${COMMON[@]}" "$@" -o "$OUT/$stem.elf"
    "$OBJCOPY" -O binary "$OUT/$stem.elf" "$OUT/$stem.bin"
    echo "[build_kat] $stem: $OUT/$stem.bin ($(stat -c %s "$OUT/$stem.bin") B)"
}

build_bare_c() { # <cpu> <out-stem> <src.c>：纯 C 探针（无 C++/etl），用 gcc -ffreestanding。
    local cpu="$1" stem="$2"; shift 2
    case "$cpu" in
        m3) local mcpu=cortex-m3 ;;
        m4) local mcpu=cortex-m4 ;;
        *) echo "build_kat: unknown cpu '$cpu'" >&2; exit 2 ;;
    esac
    "$GCC" -mcpu="$mcpu" -mthumb -O2 -ffreestanding -nostartfiles -T "$MPS2" \
        "$@" -o "$OUT/$stem.elf"
    "$OBJCOPY" -O binary "$OUT/$stem.elf" "$OUT/$stem.bin"
    echo "[build_kat] $stem: $OUT/$stem.bin ($(stat -c %s "$OUT/$stem.bin") B)"
}

case "$CHAIN" in
    smoke)
        build_bare_c "$CPU" "smoke_$CPU" "$HERE/smoke/semihost_exit_arm.c"
        ;;
    link_probe)
        build_bare "$CPU" "link_probe_$CPU" "$HERE/link_probe/arm_link_probe.cpp"
        ;;
    rule_kat)
        build_bare "$CPU" "rule_kat_$CPU" -I"$ROOT/test_package/resources/kat/rule_kat" \
            "$HERE/driver/rule_kat_driver.cpp"
        ;;
    bayes_k0)
        "$AARCH64_GXX" -O2 -std=c++17 -static -I"$ROOT/include" -I"$ETL_INC" \
            -I"$ROOT/test_package/resources/kat/bayes_kat" \
            "$HERE/driver/bayes_k0_driver.cpp" \
            "$ROOT/src/engine/bayes/model.cpp" "$ROOT/src/engine/bayes/json.cpp" \
            "$ROOT/src/api/bridge.cpp" -o "$OUT/bayes_k0.elf"
        echo "[build_kat] bayes_k0: $OUT/bayes_k0.elf"
        ;;
    *)
        echo "build_kat: unknown chain '$CHAIN'" >&2; exit 2 ;;
esac
