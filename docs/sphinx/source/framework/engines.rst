双引擎：规则 vs 贝叶斯
======================

xpert 每个域都提供两个引擎，共享同一 ``ExpertSystem`` 接口，结构独立、可单独拆分
（REQ-26）。

.. list-table:: 引擎对比
   :header-rows: 1

   * - 维度
     - 规则引擎
     - 贝叶斯引擎
   * - 头文件
     - ``engine/rule/rule.hpp``
     - ``engine/bayes/{infer,model,prior,update}.hpp``
   * - 方法
     - 确定性 if-else
     - 条件化共轭计数 + 后验更新
   * - 分层
     - 编译期模板、**零堆** （MCU）
     - 运行期数据驱动、**有界堆** （``load_model`` 一次性分配，推理路径不分配）
   * - 学习
     - 无（``adapt`` 为 no-op）
     - 有（``adapt`` 更新 ``alpha`` 浓度）
   * - 知识注入
     - 直接编码为 if-else
     - DirectPrior（informative prior）
   * - 输出置信度
     - ``Deterministic``
     - ``Confident`` / ``Fallback`` / ``Abstain``

规则引擎：编译期模板五件套
--------------------------

``RuleEngine<RulePack>`` 把域包的「五件套」编排为 ``parse → evaluate → write_decision``：

.. code-block:: cpp

   RulePack::parse(obs)          -> Expected<Request>
   RulePack::evaluate(request)   -> Result
   RulePack::write_decision(..)  -> 写 FieldValue 数组

阈值分区（``ThresholdRole`` ）：``Safety`` （安全）/ ``Engineering`` （工程）/
``Preference`` （偏好，唯一可学）。**Safety 永不学习（D-09）**：编译期
``static_assert`` + 运行期 ``XPERT_ERR_ROLE`` 双重拒绝进入可更新通道。

贝叶斯引擎：运行期数据驱动
--------------------------

推理五步（``infer.hpp`` ）：定位 cell → 归一化 → argmax → 门控 → 掩码。

* **定位 cell**：按观测维度定位 ``alpha`` 稠密表行；定位不到或空 cell → 回退 ``m0_alpha``。
* **归一化 + argmax**：``alpha ⊙ mask`` 后归一化，取众数；tie-break 契约 = 均匀取最小索引。
* **门控 + 掩码**：物理约束（``mask`` ）物化的 0/1 合法性；门控决定字段是否适用（如
  「烘干温度」对不烘干场景 → ``not_applicable`` ）。
* **后验更新** （``update.hpp`` ）：``alpha[cell, bin] += 1`` （level-1）。

``prior_strength`` 连续谱
-------------------------

单一旋钮 ``prior_strength`` 决定「信专家 vs 信数据」，把规则与贝叶斯连成一条连续谱：

.. code-block:: text

   prior_strength = ∞   → 后验钉在专家推荐，行为等价规则引擎
   prior_strength 大（如 50）→ 先信专家，需大量反馈才偏移
   prior_strength = 0   → 均匀先验，完全信数据

专家知识的两条注入路径
----------------------

1. **规则**：直接编码为确定性 if-else（零堆，MCU）。
2. **先验**：编码为 informative prior，由 ``prior_strength`` 控制强度。

引擎零耦合（拆分预留）
----------------------

``engine/rule/`` 与 ``engine/bayes/`` 互不 include，只 include ``core/``；C ABI 前缀分离
（``xpert_*`` / ``xpert_bayes_*`` ）。这是未来拆分的前提（G19/D-26），不许埋耦合。
