#!/usr/bin/env bash
# Renode SiL 全链一键跑（本地必跑项，G21 release-local 的 Renode 侧）。
#
# 覆盖：smoke（ARM semihosting + RISC-V finisher）→ 规则引擎 6 核（M3/M4/M7/M23/M33 + RV64）
#       → 贝叶斯 RISC-V 64（12 属性 + export/import 掉电恢复）。
# 任一链失败即中止（set -e），退出码非零。工具链缺失 → 明确报错而非跳过（fail-not-skip）。
#
# 前置：Renode（/opt/tools 或 ~/.cache/renode）、arm-none-eabi、xpack riscv-none-elf（见 README.md）。
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="${OUT:-/tmp/xpert-renode}"

PASS=0
r() {
    if "$@" >/tmp/xpert_renode_last.log 2>&1; then
        PASS=$((PASS + 1))
        echo "PASS: $*"
    else
        echo "FAIL: $*" >&2
        tail -8 /tmp/xpert_renode_last.log >&2
        exit 1
    fi
}

# 冒烟：两退出协议（ARM semihosting / RISC-V finisher）
r "$HERE/build_renode.sh" smoke_arm m4
r python3 "$HERE/run_renode.py" renode-m4-gd32f470 "$OUT/smoke_arm_m4.elf" smoke_m4
r "$HERE/build_renode.sh" smoke_riscv
r python3 "$HERE/run_renode.py" renode-rv64-virt "$OUT/smoke_riscv.elf" smoke_riscv

# 规则引擎 6 核
for pair in "m3 renode-m3-stm32f207zg" "m4 renode-m4-gd32f470" "m7 renode-m7-stm32f767" \
            "m23 renode-m23-gd32l233" "m33 renode-m33-stm32u575"; do
    cpu="${pair%% *}"; board="${pair##* }"
    r "$HERE/build_renode.sh" rule_kat_arm "$cpu"
    r python3 "$HERE/run_renode.py" "$board" "$OUT/rule_kat_arm_${cpu}.elf" "rule_k1_${cpu}" --chain rule_k1
done
r "$HERE/build_renode.sh" rule_kat_riscv
r python3 "$HERE/run_renode.py" renode-rv64-virt "$OUT/rule_kat_riscv.elf" rule_k1_riscv --chain rule_k1

# 贝叶斯引擎 RISC-V 64（model.bin 内嵌 + 掉电恢复）
r "$HERE/build_renode.sh" bayes_kat_riscv
r python3 "$HERE/run_renode.py" renode-rv64-virt "$OUT/bayes_kat_riscv.elf" bayes_kat_riscv --chain bayes_kat

echo ""
echo "===== Renode SiL 全链通过：$PASS 项 ====="
