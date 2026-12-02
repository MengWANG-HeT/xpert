术语表（Glossary）
==================

本页为 xpert 文档所有专有术语的**唯一权威定义**，中英对照，全文统一（plan §3.17，H1）。
中文名统一采用下表用词。

.. list-table:: 核心抽象
   :header-rows: 1

   * - 英文术语
     - 中文名
     - 定义
   * - ``Observation``
     - 观测
     - 一次决策的模态输入，携带域级输入词表的全字段（来源开放：人/传感器）
   * - ``Modal``
     - 模态值
     - 三态值：``Observed`` （已观测）/ ``Unknown`` （未知）/ ``NotApplicable`` （不适用）
   * - ``Decision``
     - 决策
     - 域级输出词表上的偏赋值，每字段带 ``origin`` + ``certainty``
   * - ``Feedback``
     - 反馈
     - 宿主显式触发的证据（人类选值/传感器读数等），驱动后验更新
   * - ``ExpertSystem``
     - 专家系统
     - 单一稳定接口（decide/adapt/export/import/manifest），两引擎共同实现

.. list-table:: 引擎与域包
   :header-rows: 1

   * - 英文术语
     - 中文名
     - 定义
   * - ``RuleEngine``
     - 规则引擎
     - 确定性 if-else 引擎，编译期模板、零堆
   * - ``BayesEngine``
     - 贝叶斯引擎
     - 条件化共轭计数引擎，运行期数据驱动、有界堆
   * - ``Domain Pack``
     - 域包
     - 一个域的定义：``RulePack`` （五件套）或 ``BayesPack`` （model.bin schema）
   * - ``RulePack``
     - 规则域包
     - 规则引擎的域定义，五件套：Vocabulary / Derivation / Policy / ThresholdRoles / Messages
   * - ``BayesPack``
     - 贝叶斯域包
     - 贝叶斯引擎的域定义：model.bin schema（attributes/condition_schema/support/gate/constraints）

.. list-table:: 贝叶斯模型契约
   :header-rows: 1

   * - 英文术语
     - 中文名
     - 定义
   * - ``cell``
     - 条件格
     - 条件维度的全笛卡尔积中的一个组合（``alpha`` 稠密表的行）
   * - ``model_kind``
     - 模型种类
     - 贝叶斯六类属性结构
   * - ``alpha``
     - 浓度
     - Dirichlet/Beta 后验浓度向量/表（``= base_prior + count`` ）
   * - ``m0_alpha``
     - 全局回退浓度
     - 全样本（满足门控）标签边际计数 + base_prior 的**独立统计**
   * - ``mask``
     - 掩码
     - 物理约束物化的 0/1 合法性表，``alpha ⊙ mask`` 后归一化
   * - ``prior_strength``
     - 先验强度
     - 全局统一旋钮，决定专家推荐档位的额外浓度
   * - ``DirectPrior``
     - 直接先验
     - 知识注入通道：专家点决策 → informative prior

.. list-table:: 输出语义
   :header-rows: 1

   * - 英文术语
     - 中文名
     - 定义
   * - ``origin``
     - 来源
     - 输出字段值从哪来：``Supported``/``Prior``/``Unsupported``
   * - ``certainty``
     - 置信度
     - 输出字段值多可信：``Deterministic``/``Confident``/``Fallback``/``Abstain``
   * - ``Fallback``
     - 回退
     - 定位不到 cell 或空 cell 时回退 ``m0_alpha``
   * - ``Abstain``
     - 弃权
     - 硬约束维（material）缺失时，拒绝推荐该字段
   * - ``canonical_name``
     - 规范名
     - 域级词表的权威字段标识
   * - ``alias``
     - 别名
     - 引擎内部对同一字段的命名（如规则版 ``wash_temperature_c`` ）

.. list-table:: 保真度与证据
   :header-rows: 1

   * - 英文术语
     - 中文名
     - 定义
   * - ``F1 / F2``
     - 保真度一级/二级
     - F1 定稿（可声称准确）；F2 贯通（不声称精度，标未标定）
   * - ``E1–E4``
     - 证据一级~四级
     - 构造性/规格一致/不确定边界/运行与人类
   * - ``validity``
     - 模型有效性
     - ``Reference`` （有基准）/ ``Unverified`` （未标定）
   * - ``fidelity``
     - 保真度
     - ``Frozen`` （定稿）/ ``Skeleton`` （贯通）
   * - ``safety_class``
     - 安全等级
     - ``ClassA``/``ClassB``/``NotApplicable`` （IEC 60730-1 软件分类）

.. list-table:: 状态与可扩展性
   :header-rows: 1

   * - 英文术语
     - 中文名
     - 定义
   * - ``StateBlob``
     - 状态快照
     - ``export/import`` 的序列化产物，只存 ``alpha`` 浓度 + ``schema_version``
   * - ``schema_version``
     - 契约版本
     - 数据产物（model.bin/StateBlob/词表）的版本，破坏性变更才 +1
   * - ``TypeList``
     - 类型清单
     - 编译期域包清单（header-only）
   * - ``confirmation bias``
     - 确认偏置
     - 「未修改也算证据」导致模型自我强化的正反馈

.. list-table:: 测试层级与在环
   :header-rows: 1

   * - 英文术语
     - 中文名
     - 定义
   * - ``KAT``
     - 已知答案测试
     - Known Answer Test；冻结输入 → 断言输出 == 已知正确答案（即「黄金样例」的正式术语）
   * - ``SiL``
     - 软件在环
     - Software-in-the-Loop；真实二进制在模拟器（QEMU/Renode）上跑，验证目标架构行为正确
   * - ``MiL``
     - 模型在环
     - Model-in-the-Loop；纯软件模型（Python 参考实现 oracle）
   * - ``HiL``
     - 硬件在环
     - Hardware-in-the-Loop；真实二进制在真板子上跑（benchmark）
   * - ``QEMU``
     - QEMU 模拟器
     - 全系统模拟器；SiL 的 ISA 正确性载体（通用参考板 mps2 / 用户态）
   * - ``Renode``
     - Renode 模拟器
     - 板级模拟器；SiL 的真实厂商板卡贴合载体（.repl），与 QEMU 互补

.. note::

   ``SiL`` 的载体在 plan §3.17 定案为 QEMU；Renode 是其后补充的板级互补交付，
   二者共同覆盖「ISA 正确性（QEMU）+ 真实板卡贴合（Renode）」。性能数据仍只归
   benchmark（HiL），QEMU/Renode 均非 cycle-accurate，不产性能数字（plan §17.4）。
