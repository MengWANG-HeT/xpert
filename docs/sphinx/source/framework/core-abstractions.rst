核心抽象：观测 → 决策 → 反馈自适应闭环
==========================================

xpert 的一等公民是**贝叶斯自适应闭环** （观测 → 决策 → 反馈自适应），规则引擎是它的
「先验强度 → ∞」的**行为等价**退化（结构独立）。观测与反馈的形态开放（人类输入 /
传感器读数等），框架不规定来源。

闭环五件套
----------

.. list-table:: 稳定 core 抽象
   :header-rows: 1

   * - 抽象
     - 头文件
     - 职责
   * - ``Modal<T>``
     - ``core/modality.hpp``
     - 三态模态值：``Observed``/``Unknown``/``NotApplicable``
   * - ``Observation``
     - ``core/observation.hpp``
     - 域级输入词表（``etl::vector``，固定容量、零堆）
   * - ``Decision``
     - ``core/decision.hpp``
     - 域级输出词表偏赋值（``origin`` + ``certainty`` 双维度）
   * - ``Feedback``
     - ``core/feedback.hpp``
     - 反馈证据契约（``HumanSelection``/``SensorReading`` ）
   * - ``ExpertSystem``
     - ``core/system.hpp``
     - 单一接口（decide/adapt/export/import/manifest）

模态值 ``Modal<T>``
-------------------

人类输入与传感器读数都归一化到 ``Modal<T>``：

* ``observed(v)`` —— 已观测，携带值。
* ``unknown()`` —— 未知，驱动保守分支。
* ``not_applicable()`` —— 不适用（与 ``Unknown`` 区分，例如「烘干温度」对空气洗不适用）。

``Modal`` 的三态是决策保守性的根基：``Unknown`` → 保守回退，``NotApplicable`` →
字段弃权（``Abstain`` ）。

观测 ``Observation``
--------------------

``Observation`` 携带域级输入词表的**全字段**，各引擎声明自己消费的子集
（required/optional/ignored）。字段是 ``规范名 → Modal<Value>`` 的映射，固定容量
``kMaxObservationFields = 64``，零堆。

决策 ``Decision`` 与双维度语义
------------------------------

``Decision`` 是域级输出词表上的**偏赋值** （每个字段一条 ``FieldValue`` ），两条正交维度：

* **``origin``** （值从哪来）：``Supported`` （本引擎算出）/ ``Prior`` （域默认）/
  ``Unsupported`` （本引擎语义空间外）。
* **``certainty``** （值多可信）：``Deterministic`` / ``Confident`` / ``Fallback`` /
  ``Abstain``。

二者正交（F3）：一个 ``Supported`` 值可以因证据薄弱而 ``Fallback``。

反馈 ``Feedback``
-----------------

反馈由宿主**显式**触发 ``adapt(feedback)``，引擎不猜。证据形态开放：

* ``HumanSelection`` —— 用户选值（``user_value`` / ``recommended_value`` /
  ``was_modified`` ）。
* ``SensorReading`` —— 传感器读数（带不确定性，依似然族更新）。

``was_modified`` 是确认偏置的可观测钩子：仅记「主动纠正」，不把「接受默认」当证据。

单一接口 ``ExpertSystem``
-------------------------

规则引擎与贝叶斯引擎都实现同一接口，外部不区分内部（D-05）：

.. code-block:: cpp

   decide(obs)        -> Decision
   adapt(feedback)    -> void          // no-op for the rule engine
   export_state()     -> StateBlob
   import_state(blob) -> void
   manifest()         -> PackManifest

C++17 无 concept，用检测惯用法（``is_expert_system_v`` ）在编译期表达接口约束，
缺件由 ``static_assert`` 报错（E1）。

错误通道与状态快照
------------------

* **错误处理禁用 C++ 异常（G2）**：core 层可失败函数返回 ``etl::expected<T, xpert_err_t>``，
  不可失败函数返回裸值 + ``noexcept``。错误码五类（通用/模型/状态/反馈/角色，见
  :doc:`api-surfaces`）。
* **``StateBlob``**：``export/import`` 的序列化产物，只存数据 + ``schema_version``，
  破坏性变更才 +1（E7）。
