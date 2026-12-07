#!/usr/bin/env bash
# 交叉工具链解析（被 qemu/build_kat.sh 与 renode/build_renode.sh 共用）。
#
# 发布口径：板级 SiL 用的交叉编译器必须取自 workspace/toolchains/，而不是 PATH 上
# 某个发行版包。理由很具体——发行版的 arm-none-eabi 会随 apt upgrade 变，而「这次
# 上板验证用的到底是哪套编译器」必须能从输出里读出来，且可复现。
#
# 解析顺序（显式优先；隐式回退默认**不允许**）：
#   1. 显式环境变量（ARM_EABI_GXX / RISCV_BIN / AARCH64_GXX …）——调用者当场指定，
#      记录为 env。这是唯一能在 dist 之外指定编译器的途径。
#   2. workspace/toolchains/dist/ 下已物化的工具链（sha256 校验过的上游 artifact，
#      版本由 MANIFEST.json 给出，脚本不自己拼版本号）
#   3. 否则**失败**。
#
# 为什么不回退 PATH：回退会静默换掉编译器。实测过——dist 不在时，发行版
# arm-none-eabi-g++ 13.2.1 顶上来，只打一行 WARNING 就继续构建，于是「SiL 报告
# 说用固定工具链跑的」与事实不符。版本 pin 只在拒绝回退时才成立。
# 确实需要用发行版编译器时（例如临时排查），显式设 XPERT_TC_ALLOW_PATH=1；
# 那时会打印 WARNING，且报告里来源写作 PATH / opt-tools，不会冒充发布口径。
#
# 每个可执行文件都会打印一行来源与一行版本，写进 SiL 日志，作为「用了哪套工具链」的证据。
#
# 用法（在脚本里）：
#   . "$ROOT/test_package/toolchain.sh"
#   XPERT_TC_ROOT="${XPERT_TC_ROOT:-$ROOT/workspace/toolchains}"
#   ARM_GXX=$(xp_toolchain_cc arm-none-eabi arm-none-eabi-g++) || exit 2
#   xpert_toolchain_report

# 允许多次 source。
if [ -z "${XPERT_TOOLCHAIN_SH_LOADED:-}" ]; then
XPERT_TOOLCHAIN_SH_LOADED=1

# 解析结果记录：按 "三元组/可执行文件" 去重，报告如实反映每一个可执行文件的来源。
#
# 用状态文件而不是 shell 数组：调用方一律写成 `GXX=$(xp_toolchain_cc ...)`，命令替换
# 在子 shell 里跑，数组写入出了子 shell 就没了——报告会静默变空，而这正是「用了哪套
# 工具链」唯一的证据。$$ 在子 shell 里仍是父进程号，所以同一次运行的多路解析落到同一个文件。
_XP_TC_STATE="${TMPDIR:-/tmp}/xpert-toolchain-$$.tsv"
: > "$_XP_TC_STATE" 2>/dev/null || _XP_TC_STATE=""

_xp_tc_record() { # <key> <path> <source>
    [ -n "$_XP_TC_STATE" ] || return 0
    if cut -f1 "$_XP_TC_STATE" 2>/dev/null | grep -qxF "$1"; then
        return 0
    fi
    printf '%s\t%s\t%s\n' "$1" "$2" "$3" >> "$_XP_TC_STATE"
}

# workspace/toolchains/dist 下该三元组的 bin 目录；没有则返回 1。
_xp_tc_provisioned_bin() { # <triplet>
    local triplet="$1" root="${XPERT_TC_ROOT:-}" out
    [ -n "$root" ] || return 1
    [ -f "$root/provision.py" ] || return 1
    out=$(python3 "$root/provision.py" --print-path "$triplet" 2>/dev/null) || return 1
    [ -n "$out" ] || return 1
    printf '%s' "$out"
}

# /opt/tools 下的系统级安装（最后回退）：<triplet> <exe> -> echoes absolute path。
# 它既不是发布口径，也没有 dist/ 的 sha256 校验，只在前三层都拿不到时才用。
_xp_tc_system_tool() { # <triplet> <exe>
    local triplet="$1" exe="$2" candidate
    for candidate in /opt/tools/*/bin/"$exe" /opt/tools/*/"$triplet"/bin/"$exe"; do
        if [ -x "$candidate" ]; then
            printf '%s' "$candidate"
            return 0
        fi
    done
    return 1
}

# 隐式回退：PATH 上的编译器优先，再退 /opt/tools。
_xp_tc_implicit() { # <triplet> <exe> -> echoes path
    local triplet="$1" exe="$2" resolved
    resolved=$(command -v "$exe" 2>/dev/null) || resolved=""
    if [ -n "$resolved" ]; then
        printf '%s' "$resolved"
        return 0
    fi
    _xp_tc_system_tool "$triplet" "$exe"
}

# dist 里没有、又没允许回退时的报错。它必须能让人当场修好，所以列出：
# 找的是哪个三元组/可执行文件、搜过哪些目录、以及一条能直接粘贴的命令。
_xp_tc_missing() { # <triplet> <exe>
    local triplet="$1" exe="$2" root="${XPERT_TC_ROOT:-<unset>}" rootdir
    rootdir="${XPERT_TC_ROOT:-}"
    if [ -n "$rootdir" ] && [ -f "$rootdir/provision.py" ]; then
        echo "[toolchain] ERROR ${triplet}: 没有已物化的 ${exe}。" >&2
        echo "[toolchain]   dist 根目录: ${rootdir}/dist（--print-path ${triplet} 返回空）" >&2
        echo "[toolchain]   修复: python3 ${rootdir}/provision.py --all" >&2
    else
        echo "[toolchain] ERROR ${triplet}: 没有已物化的 ${exe}，且找不到 provision.py。" >&2
        echo "[toolchain]   XPERT_TC_ROOT=${root}（需要它指向仓库内的 workspace/toolchains）" >&2
        echo '[toolchain]   修复: 在仓库根目录运行 python3 workspace/toolchains/provision.py --all' >&2
    fi
    echo "[toolchain]   已禁止回退到 PATH：那会静默换掉编译器，让「用固定工具链跑的」变成一句空话。" >&2
    echo "[toolchain]   确要用发行版编译器（仅限临时排查）: XPERT_TC_ALLOW_PATH=1" >&2
}

# 解析一个可执行文件：<triplet> <exe> [<env-override-value>]
# 成功时把路径写到 stdout；失败返回 1。
xp_toolchain_cc() { # <triplet> <exe> [override]
    local triplet="$1" exe="$2" override="${3:-}" bindir resolved
    if [ -n "$override" ]; then
        resolved="$override"
        # 显式给了相对名（如 arm-none-eabi-g++）也要落到绝对路径，日志才有用。
        case "$resolved" in
            /*) ;;
            *) resolved=$(command -v "$resolved" 2>/dev/null) || resolved="$override" ;;
        esac
        _xp_tc_record "$triplet/$exe" "$resolved" "env"
    elif bindir=$(_xp_tc_provisioned_bin "$triplet") && [ -x "$bindir/$exe" ]; then
        resolved="$bindir/$exe"
        _xp_tc_record "$triplet/$exe" "$resolved" "workspace/toolchains"
    elif [ "${XPERT_TC_ALLOW_PATH:-0}" = "1" ]; then
        resolved=$(_xp_tc_implicit "$triplet" "$exe") || resolved=""
        [ -n "$resolved" ] || return 1
        if command -v "$exe" >/dev/null 2>&1 && [ "$(command -v "$exe")" = "$resolved" ]; then
            _xp_tc_record "$triplet/$exe" "$resolved" "PATH"
        else
            _xp_tc_record "$triplet/$exe" "$resolved" "opt-tools"
        fi
    else
        _xp_tc_missing "$triplet" "$exe"
        return 1
    fi
    printf '%s' "$resolved"
}

# 打印解析结果（来源 + 版本）。PATH / opt-tools 回退显式标注为不是发布口径。
xpert_toolchain_report() {
    [ -n "$_XP_TC_STATE" ] && [ -s "$_XP_TC_STATE" ] || return 0
    local key path src ver
    while IFS=$'\t' read -r key path src; do
        [ -n "$key" ] || continue
        # 探测失败不能终止脚本：`set -e` 下 `ver=$(...)` 一旦非零就直接退出，而且
        # 此时还没打印任何一行，调用方看到的是「无声的 99」而不是「哪套工具链坏了」。
        # 一个连 --version 都跑不通的编译器本身就是要报出来的事实。
        ver=$("$path" --version 2>/dev/null | head -1) || ver="(version probe failed)"
        case "$src" in
            PATH)
                echo "[toolchain] WARNING ${key}: 来自 PATH，不是发布口径（workspace/toolchains）" >&2
                ;;
            opt-tools)
                echo "[toolchain] WARNING ${key}: 来自 /opt/tools 的最后回退，不是发布口径（workspace/toolchains）" >&2
                ;;
        esac
        echo "[toolchain] ${key} ← ${src}: ${path}"
        echo "[toolchain] ${key} version: ${ver}"
    done < "$_XP_TC_STATE"
    rm -f "$_XP_TC_STATE" 2>/dev/null || true
}

fi # XPERT_TOOLCHAIN_SH_LOADED
