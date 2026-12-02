洗衣机（旗舰域）
================

洗衣机是 xpert 的**旗舰域**，做得最完善：规则引擎为 **F1 定稿** （可声称准确），
贝叶斯引擎为 **F2 贯通** （已验证正确性、未验证准确性）。

.. list-table:: 保真度分层
   :header-rows: 1

   * - 引擎
     - 保真度
     - 有效性
     - 说明
   * - 规则引擎
     - F1 定稿（Frozen）
     - Reference（有基准）
     - 与 Python 参考实现 ``washing_machine_expert`` parity 零差异
   * - 贝叶斯引擎
     - F2 贯通（Skeleton）
     - Unverified（未标定）
     - 合成数据训练，已验证正确性、未验证准确性

输入词表
--------

域级输入词表是各引擎所需输入字段的**并集**，各引擎声明自己消费的子集。

.. list-table:: 输入字段（canonical）
   :header-rows: 1

   * - 字段
     - 规则引擎
     - 贝叶斯引擎
     - 说明
   * - ``material``
     - required
     - required
     - 材质（18 种，位集）
   * - ``garment_type``
     - required
     - required
     - 衣物类型（19 品类）
   * - ``weight``
     - required（克）
     - required（kg）
     - 单位归一化，引擎各自换算
   * - ``stain`` / ``soil_level``
     - required
     - required
     - 污渍类别 / 污渍程度
   * - ``lint_giver`` / ``lint_taker``
     - required
     - ignored
     - 规则独有（掉绒/吸绒冲突判定）
   * - ``constructions`` / ``bulk_or_fill`` / ``special_finish`` / ``stain_type`` / ``color_strategy`` / ``color_group``
     - required
     - ignored
     - 规则独有

派生事实与条件
--------------

规则引擎在决策前派生每件衣物的护理事实：

* **水洗风险**：``risk_detected`` / ``indeterminate`` （如羊毛/皮革/羊绒的护理温度上限）。
* **机械作用**：``gentle_action`` （蕾丝/天鹅绒/装饰/压缩 → 轻柔）。
* **可见污染**：``visible_contamination`` （呕吐物/排泄物 → 必须单独装载）。
* **限制性填充**：``is_restrictive_fill`` （厚重/羽绒/羽毛/聚酯填充 → 保护洗）。

决策级联（规则引擎）
--------------------

``WashingRulePack::evaluate`` 按固定优先级路由：

1. 空装载 → ``RetryInput`` （未推荐）。
2. 总干重 > ``kDryWeightLimitG = 9000g`` → ``ReloadReweigh``。
3. 可见污染 → ``SuggestSplit`` （原因 ``visible_contamination`` ）。
4. 轻/重污混合 → ``SuggestSplit`` （原因 ``soil_conflict`` ）。
5. 掉绒/吸绒冲突 → ``SuggestSplit`` （原因 ``lint_conflict`` ）。
6. 温度不兼容 → ``SuggestSplit`` （原因 ``temperature_conflict`` ）。
7. 否则按材质/品类/污渍/负载路由到 8 程序之一 → ``Recommendable``。

推理拓扑（贝叶斯引擎）
----------------------

贝叶斯引擎按 ``topology_order`` 逐属性推理，12 属性沿上游依赖（如「烘干温度」受
「烘干开关」门控）；每属性走「定位 cell → 归一化 → argmax → 门控 → 掩码」。

输出词表
--------

规则引擎输出 6 项，贝叶斯引擎输出 12 属性；每字段带 ``origin`` + ``certainty``。

.. list-table:: 规则引擎输出（origin + certainty）
   :header-rows: 1

   * - 字段
     - 类型
     - origin
     - certainty
   * - ``status``
     - 4 状态
     - Supported
     - Deterministic
   * - ``program`` / ``program_name``
     - 8 程序
     - Supported
     - Deterministic
   * - ``temperature_c`` / ``spin_rpm`` / ``wash_duration_min`` / ``rinse_count``
     - 数值
     - Supported
     - Deterministic
   * - ``split_reasons``
     - 位集
     - Supported
     - Deterministic

.. list-table:: 贝叶斯引擎输出（12 属性）
   :header-rows: 1

   * - 属性
     - 说明
   * - ``execution_plan.prewash`` / ``soak_minutes`` / ``water_temperature_c`` / ``spin_rpm``
     - 预洗/浸泡/水温/转速
   * - ``execution_plan.dry_enabled`` / ``dry_temperature_c`` / ``dry_minutes``
     - 烘干开关/烘干温度/烘干时长（门控：不烘干 → ``not_applicable`` ）
   * - ``execution_plan.spin_minutes`` / ``wash_minutes`` / ``detergent_ml`` / ``softener_ml``
     - 甩干/洗涤时长/洗涤剂/柔顺剂用量
   * - ``cleaning.cleaning_event``
     - 自洁事件

阈值与约束角色
--------------

.. list-table:: 规则引擎阈值/约束（角色）
   :header-rows: 1

   * - 常量
     - 值
     - 角色
     - 说明
   * - ``kDryWeightLimitG``
     - 9000 g
     - Safety
     - 总干重门禁（负载安全，永不学习）
   * - ``kLoadTierLowG`` / ``kLoadTierHighG``
     - 3000 / 6000 g
     - Engineering
     - 负载档边界（程序选择）
   * - 各程序温度/转速/时长
     - 见程序目录
     - Engineering
     - 冻结参数（F1 定稿）

学习演示
--------

* **规则引擎**：无学习（``adapt`` 为 no-op），确定性输出永不漂移。
* **贝叶斯引擎**：``adapt`` 更新 ``alpha`` 浓度，仅在 ``Preference`` 类字段（如
  洗涤剂/柔顺剂用量）可学；``Safety``/``Engineering`` 字段永不学习（D-09）。

确定性 vs 自适应（行为对比）
----------------------------

规则引擎在任意轮次输出**完全一致**；贝叶斯引擎随反馈从先验漂移到用户偏好。
两者在 ``prior_strength`` 连续谱两端重合：规则引擎 ≈ ``prior_strength = ∞``。

.. figure:: ../../images/OUT_xpert_sim_drift_coexistence.png
   :alt: 双引擎并存：规则引擎稳住基本盘，贝叶斯引擎自适应分化

   规则引擎确定性不漂移，贝叶斯引擎随反馈从先验漂移到用户偏好。

阶段时长分解（F1 额外）
-----------------------

.. list-table:: 8 程序目录（温度/转速/总时长/漂洗 + 五阶段分钟）
   :header-rows: 1

   * - 程序
     - 温度
     - 转速
     - 总时长
     - 蒸汽浸泡
     - 主洗
     - 一次漂洗
     - 柔顺漂洗
     - 终甩
   * - 日常洗
     - 30°C
     - 800
     - 58
     - —
     - 32
     - 10
     - 5
     - 11
   * - 重污洗
     - 40°C
     - 800
     - 97
     - 30
     - 37
     - 12
     - 7
     - 11
   * - 羊毛洗
     - 30°C
     - 600
     - 52
     - —
     - 32
     - 9
     - 5
     - 6
   * - 深色牛仔洗
     - 常温
     - 800
     - 50
     - —
     - 29
     - 9
     - 5
     - 7
   * - 轻柔洗
     - 30°C
     - 800
     - 75
     - 30
     - 24
     - 9
     - 5
     - 7
   * - 保护洗（20°C）
     - 20°C
     - 400
     - 53
     - —
     - 31
     - 9
     - 5
     - 8
   * - 保护洗（30°C）
     - 30°C
     - 600
     - 75
     - 30
     - 24
     - 9
     - 5
     - 7
   * - 保护洗（40°C）
     - 40°C
     - 600
     - 85
     - 30
     - 34
     - 9
     - 5
     - 7

parity 与证据摘要（F1 额外）
----------------------------

规则引擎与 Python 参考实现 ``washing_machine_expert`` 在 **≥61,172 组** 输入上零差异
（本项目实测 **91,745 组** 零差异）。贝叶斯引擎经差分等价 + 黄金样例验证「实现 = 契约」
（12 属性逐值一致），但「契约 = 真实世界」未证（合成数据训练）。

溯源与假设
----------

* 规则引擎：确定性 1:1 等价移植自 ``washing_machine_expert`` （F1 定稿，不调整核心逻辑）。
* 贝叶斯引擎：由 ``washing_machine_expert_bayesian`` （"washing_rec v1"）生成合成数据训练，
  逐字段对齐 model-contract。

免责声明
--------

本库不承诺真实洗净、除菌、缩水、变形或无损效果；温度/重量限额仅为建议值，必须在
控制层强制。

**May say**：规则引擎与参考实现 parity 零差异；推荐器为 Class A 软件项。
**May not say**：「支持 Class B」「满足 IEC 60730」「AI 驱动」「自动学习用户习惯」。
