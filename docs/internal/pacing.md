# ResponsePacing — internal design note

> 内部说明（Q-11）。本文件不进入对外文档；它记录 `ResponsePacing` 的设计
> 意图、边界与可观测性，供维护者判断该模块是否被误接入控制/安全路径。

## Purpose

`ResponsePacing` 是**表现层**的响应节奏整形：它把一次决策结果的呈现拉长
到符合产品节奏的时长，让用户感知到「系统在推理」。它**不参与决策**、
**不改变任何输出字节**、**不进入安全/执行路径**。

## Design

- 默认**关闭**（`Mode::None`）：CI、测试、维护环境强制关闭，`next_delay_ms()`
  恒返回 0。产品线按型号调用 `enable()` 开启。
- 冻结参数（Q-09）：`base=800ms`、`sigma=150ms`、`max=1500ms`（硬上限）。
- 抖动生成：**手写 xorshift32 + Irwin-Hall(3)** 近似 N(0,1)，纯整数、
  无 `exp`/`log`/`cos`。不用 `etl::random_xorshift`，因为 `etl/random.h`
  经 `binary.h` → `limits.h` 间接引入 `<math.h>`，与 freestanding 干净相悖；
  xorshift32 的算法与 `etl::random_xorshift` 等价。
- `sample_ms()`：3 个 `[0,999]` 均匀和 `u`，标准化 `z = 2·(u/1000) − 3`
  近似 N(0,1)，`delay = base + z·sigma`。整数化后实际 σ = 150ms（与冻结
  参数一致，非 75ms 的旧缩放）。

## Boundaries

- 只在 **UI/通信适配层**调用；宿主拿到 `next_delay_ms()` 的返回值后，
  用 `platform::sleep_for_ms()` 执行等待。
- **不忙等、不占控制周期**：`platform::sleep_for_ms()` 在 SoC 用 `nanosleep`，
  在 MCU 由宿主定时器注入（库不提供忙等空转）。
- **不进入安全/执行路径**：决策与阈值计算不引用 `ResponsePacing`；G12
  要求「决策不受影响、CI 时延 0、无安全路径调用」。

## Observability

`ResponsePacing` 提供只读统计（`last_delay_ms` / `sample_count` / `sum_ms` /
`min_ms` / `max_ms` / `mean_ms`），用于审计与监控：

- `Mode::None` 下统计证明「CI 时延恒 0」（`sum_ms == 0`）。
- `Mode::Enabled` 下统计暴露实际抖动分布（均值 ≈ 800、σ ≈ 150）。

## Alternative / positive suggestion

相比单纯拉长等待，逐步展示「命中了哪条规则、用了哪个阈值」的推理轨迹
（复用 `DecisionRecord`）更能建立「在推理」的感知；这部分可进入对外文档，
与 `ResponsePacing`（仅表现层整形）相互独立。
