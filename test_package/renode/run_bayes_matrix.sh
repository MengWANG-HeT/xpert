#!/usr/bin/env bash
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CPU="${1:?usage: run_bayes_matrix.sh <m23|m3|m4|m7|m33|rv64>}"
OUT="${OUT:?set OUT to a dedicated output directory}"
case "$CPU" in
    m23) BOARD=renode-m23-gd32l233 ;;
    m3) BOARD=renode-m3-stm32f207zg ;;
    m4) BOARD=renode-m4-gd32f470 ;;
    m7) BOARD=renode-m7-stm32f767 ;;
    m33) BOARD=renode-m33-stm32u575 ;;
    rv64) BOARD=renode-rv64-virt ;;
    *) echo "Invalid CPU: $CPU" >&2; exit 2 ;;
esac
DOMAINS=(washing_machine dryer dishwasher refrigerator hvac_mode water_heater irrigation ev_charging maintenance triage)
WORK="$OUT/$CPU"
mkdir -p "$WORK" || exit 2
printf 'cpu\tdomain\tstatus\tlog\n' > "$WORK/results.tsv"
failed=0

for i in "${!DOMAINS[@]}"; do
    name="${DOMAINS[$i]}"
    build_log="$WORK/${name}.build.log"
    run_log="$WORK/${name}.run.log"
    image="$WORK/bayes_${CPU}_${i}.elf"
    if ! OUT="$WORK" bash "$HERE/build_bayes_matrix.sh" "$CPU" "$i" > "$build_log" 2>&1; then
        printf '%s\t%s\tBUILD_FAIL\t%s\n' "$CPU" "$name" "$build_log" | tee -a "$WORK/results.tsv"
        failed=1
        continue
    fi
    args=()
    if [ "$CPU" = rv64 ]; then
        args=(--chain bayes_kat)
    else
        address=$(readelf -sW "$image" | awk '$NF == "xpert_heap_high_water" {print $2; exit}')
        if [ -z "$address" ]; then
            echo "xpert_heap_high_water symbol is missing" > "$run_log"
            printf '%s\t%s\tRUN_FAIL\t%s\n' "$CPU" "$name" "$run_log" | tee -a "$WORK/results.tsv"
            failed=1
            continue
        fi
        args=(--read-word "0x$address")
    fi
    if TMPDIR="$WORK" python3 "$HERE/run_renode.py" "$BOARD" "$image" "$CPU-$name" "${args[@]}" > "$run_log" 2>&1; then
        printf '%s\t%s\tPASS\t%s\n' "$CPU" "$name" "$run_log" | tee -a "$WORK/results.tsv"
    else
        printf '%s\t%s\tRUN_FAIL\t%s\n' "$CPU" "$name" "$run_log" | tee -a "$WORK/results.tsv"
        failed=1
    fi
done
exit "$failed"
