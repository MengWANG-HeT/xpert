#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
CPU="${1:?usage: build_bayes_matrix.sh <m23|m3|m4|m7|m33|rv64> <domain 0..9>}"
DOMAIN="${2:?usage: build_bayes_matrix.sh <m23|m3|m4|m7|m33|rv64> <domain 0..9>}"
OUT="${OUT:?set OUT to a dedicated output directory}"
case "$DOMAIN" in [0-9]) ;; *) echo "Invalid domain: $DOMAIN" >&2; exit 2 ;; esac

XPERT_TC_ROOT="${XPERT_TC_ROOT:-$ROOT/workspace/toolchains}"
. "$ROOT/test_package/toolchain.sh"
ETL_INC="${ETL_INCLUDE:-$(find "$HOME/.conan2/p" -type d -name etl -path '*/include/etl' 2>/dev/null | head -1 | sed 's|/etl$||')}"
[ -n "$ETL_INC" ] || { echo "ETL headers missing; set ETL_INCLUDE" >&2; exit 2; }
mkdir -p "$OUT"
IMAGE="$OUT/bayes_${CPU}_${DOMAIN}.elf"
rm -f "$IMAGE"

COMMON=(-O2 -std=c++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit
    -ffunction-sections -fdata-sections -nostartfiles --specs=nosys.specs
    -DXPERT_BAYES_DOMAIN="$DOMAIN" -I"$ROOT/include" -I"$ETL_INC"
    -I"$ROOT/test_package/resources/kat/bayes_kat"
    -I"$ROOT/test_package/resources/kat/f2_bayes_kat")
SOURCES=("$HERE/driver/bayes_matrix.cpp" "$ROOT/src/engine/bayes/model.cpp" "$ROOT/src/engine/bayes/json.cpp")
EXTRA=()

case "$CPU" in
    m23) CORE=cortex-m23; RAM=32768; FLASH=262144 ;;
    m3) CORE=cortex-m3; RAM=131072; FLASH=1048576 ;;
    m4) CORE=cortex-m4; RAM=32768; FLASH=262144 ;;
    m7) CORE=cortex-m7; RAM=524288; FLASH=2097152 ;;
    m33) CORE=cortex-m33; RAM=786432; FLASH=2097152 ;;
    rv64) CORE=rv64; RAM=268435456; FLASH=0 ;;
    *) echo "Invalid CPU: $CPU" >&2; exit 2 ;;
esac

if [ "$CPU" = rv64 ]; then
    GXX=$(xp_toolchain_cc riscv-none-elf riscv-none-elf-g++ "${RISCV_GXX:-}")
    OBJCOPY=$(xp_toolchain_cc riscv-none-elf riscv-none-elf-objcopy "${RISCV_OBJCOPY:-}")
    EXTRA=(-march=rv64gc -mabi=lp64d -mcmodel=medany -fno-builtin -T "$HERE/link/riscv64.ld"
        -Wl,--gc-sections)
    SOURCES+=("$HERE/driver/rv64_runtime.cpp" "$HERE/driver/rv64_start.S")
else
    GXX=$(xp_toolchain_cc arm-none-eabi arm-none-eabi-g++ "${ARM_EABI_GXX:-}")
    OBJCOPY=$(xp_toolchain_cc arm-none-eabi arm-none-eabi-objcopy "${ARM_EABI_OBJCOPY:-}")
    EXTRA=(-mcpu="$CORE" -mthumb -Wl,--defsym,ram_length="$RAM",--defsym,flash_length="$FLASH"
        -T "$HERE/link/bayes_cortexm.ld" -Wl,--gc-sections)
    SOURCES+=("$HERE/driver/bayes_arm_runtime.cpp" "$HERE/driver/bayes_arm_start.S")
fi
xpert_toolchain_report

if [ "$DOMAIN" = 0 ]; then
    MODEL="$ROOT/test_package/resources/kat/bayes_kat/model.bin"
    MODEL_OBJECT="$OUT/model_${CPU}.o"
    if [ "$CPU" = rv64 ]; then
        FORMAT=elf64-littleriscv
        ARCH=riscv
    else
        FORMAT=elf32-littlearm
        ARCH=arm
    fi
    (cd "$(dirname "$MODEL")" && "$OBJCOPY" -I binary -O "$FORMAT" -B "$ARCH" \
        --rename-section .data=.rodata,alloc,load,readonly,data,contents \
        model.bin "$MODEL_OBJECT")
    SOURCES+=("$MODEL_OBJECT")
fi

"$GXX" "${EXTRA[@]}" "${COMMON[@]}" "${SOURCES[@]}" -o "$IMAGE"
echo "[build_bayes_matrix] $CPU domain $DOMAIN: $IMAGE (RAM=$RAM FLASH=$FLASH)"
