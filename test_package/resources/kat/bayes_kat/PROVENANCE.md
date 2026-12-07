# `model.bin` 出处与可复现性

本目录里的 `model.bin` 是**冻结的测试资产**，不是构建产物：贝叶斯引擎的 KAT 必须能在一个
干净克隆里复跑，所以模型随仓库交付（68,566 字节，远低于 KAT 资源 2 MB 上限）。

## 身份

| 项 | 值 |
| --- | --- |
| 字节数 | `68566` |
| sha256 | `e201d1a340490e7f681bea02a524d8c98e7ac79d4ad36d27e8877bfaace62f31` |
| 来源 | `workspace/washing_machine_expert_bayesian/data/models/model.bin`（参考实现的部署产物） |
| schema | `washing-model-v1`，12 属性，`topology_order` 12 项 |

`.github/project/kat_gate.py` 的 K6 校验本文件的 sha256，所以它不能被悄悄替换。

## 为什么是这一份，而不是 golden 那份

参考实现里有**两份** `model.bin`，字节数相同但内容不同：

| 路径 | sha256 | 用途 |
| --- | --- | --- |
| `data/models/model.bin` | `e201d1a3…` | 部署/推理用的正式模型 |
| `tests/training/golden/model.bin` | `40cec49b…` | 训练模块的回归基准 |

两者有 2,406 个字节不同（是真的不同的训练结果，不是字节填充）。本 KAT 取 **`data/models/`
那一份**：它是推理侧正式消费的模型，`washing_inference` 文档与旧 KAT 也是对它烘焙的。
K6 把 sha256 钉死，避免有人「顺手改成 golden」而让 78 条向量的期望值全部悄悄失效。

## 怎么重新生成期望值

```sh
python3 workspace/sim/emit_bayes_kat.py
```

脚本用 `workspace/washing_machine_expert_bayesian/inference/python/washing_inference`
对**本目录的** `model.bin` 跑推理，把 78 条用例的 12 个属性值逐值写进 `bayes_kat_cases.h`。
需要 `numpy`（参考实现依赖）。

注意：重新生成之前先确认 `model.bin` 的 sha256 没变，否则「重跑一次就好了」会把真实回归
洗成新基线。

## 这个模型不是 xpert 的交付物

它只是**测试向量**。xpert 域包自己的模型视图（P5 的 `model.bin` 视图、差分等价与黄金样例）
由域包自己负责，与本文件的用途不同：这里要的是「同一份模型 + 同一组观测 → 宿主与目标板
逐值一致」这条链的锚点。
