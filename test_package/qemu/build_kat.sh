#!/usr/bin/env bash
# 编译 SiL/KAT 镜像。
#
# 用法: build_kat.sh <chain> [cpu]
#   chain ∈ smoke | link_probe | rule_kat | bayes_kat
#   cpu   ∈ m3 | m4（smoke/link_probe/rule_kat 用，默认 m4；bayes_kat 自动用 aarch64）
#
# 环境变量:
#   ARM_EABI_GXX    覆盖 arm-none-eabi-g++ 路径
#   AARCH64_GXX     覆盖 aarch64-linux-gnu-g++ 路径
#   XPERT_TC_ROOT   工具链根目录（默认 <repo>/workspace/toolchains）
#   ETL_INCLUDE     etl 头目录（默认从 conan 缓存取）
#   OUT             输出目录（默认 /tmp/xpert-qemu）
#
# 编译器来源按 test_package/toolchain.sh 的顺序解析：显式变量 → workspace/toolchains/dist
# → PATH → /opt/tools（后两者都会打印 WARNING，因为发布口径要求 dist）。每个三元组都会打印来源与版本。
#
# 产物：$OUT/<chain>_<cpu>.(elf|bin)；raw 板用 .bin（run_kat.py -kernel），userspace 用 .elf。
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
CHAIN="${1:?usage: build_kat.sh <smoke|link_probe|rule_kat|bayes_kat> [m3|m4]}"
CPU="${2:-m4}"
OUT="${OUT:-/tmp/xpert-qemu}"
XPERT_TC_ROOT="${XPERT_TC_ROOT:-$ROOT/workspace/toolchains}"

# 先按链别删掉上一次的产物，再做任何别的事——包括解析工具链。
# 各 build_* 函数内部也有同一个删除，但那只覆盖「已经走到编译」的失败；工具链解析
# 失败、参数错误、版本探测失败都在到达那里之前就退出，旧镜像会留下来，而 run_kat.py
# 会跑它并报 PASS。构建失败看起来全绿，是这一层唯一不能接受的失败方式。
case "$CHAIN:$CPU" in
    smoke:*|link_probe:*|rule_kat:*) rm -f "$OUT/${CHAIN}_${CPU}.elf" "$OUT/${CHAIN}_${CPU}.bin" ;;
    bayes_kat:*) rm -f "$OUT/bayes_kat.elf" ;;
esac

. "$ROOT/test_package/toolchain.sh"

_resolve() { # <triplet> <exe> [override]
    local out
    out=$(xp_toolchain_cc "$1" "$2" "${3:-}") || {
        echo "build_kat: 找不到 $2（来源只接受显式变量或 $XPERT_TC_ROOT/dist；PATH 回退已禁用）" >&2
        echo "build_kat: 先运行 python3 workspace/toolchains/provision.py --all（临时排查可设 XPERT_TC_ALLOW_PATH=1）" >&2
        exit 2
    }
    printf '%s' "$out"
}

GXX=$(_resolve arm-none-eabi arm-none-eabi-g++ "${ARM_EABI_GXX:-}")
GCC=$(_resolve arm-none-eabi arm-none-eabi-gcc "${ARM_EABI_GCC:-}")
OBJCOPY=$(_resolve arm-none-eabi arm-none-eabi-objcopy "${ARM_EABI_OBJCOPY:-}")
AARCH64_GXX=$(_resolve aarch64-none-linux-gnu aarch64-none-linux-gnu-g++ "${AARCH64_GXX:-}")

xpert_toolchain_report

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
    # 先删产物：链接失败时旧镜像若还留着，run_kat.py 会跑上一次的二进制并报 PASS——
    # 一个构建失败看起来全绿。删掉之后失败即「image not found」，不会空转。
    rm -f "$OUT/$stem.elf" "$OUT/$stem.bin"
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
    rm -f "$OUT/$stem.elf" "$OUT/$stem.bin"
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
    bayes_kat)
        rm -f "$OUT/bayes_kat.elf"
        "$AARCH64_GXX" -O2 -std=c++17 -static -I"$ROOT/include" -I"$ETL_INC" \
            -I"$ROOT/test_package/resources/kat/bayes_kat" \
            "$HERE/driver/bayes_kat_driver.cpp" \
            "$ROOT/src/engine/bayes/model.cpp" "$ROOT/src/engine/bayes/json.cpp" \
            "$ROOT/src/api/bridge.cpp" -o "$OUT/bayes_kat.elf"
        echo "[build_kat] bayes_kat: $OUT/bayes_kat.elf"
        ;;
    *)
        echo "build_kat: unknown chain '$CHAIN'" >&2; exit 2 ;;
esac
