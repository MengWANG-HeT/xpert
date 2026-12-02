烘干机（F2 贯通域）
===================

烘干机是 xpert 的 **F2 贯通域**：可运行、可解释、可扩展，但不声称精度
（``validity=Unverified``，标未标定）。

.. list-table:: 保真度分层
   :header-rows: 1

   * - 引擎
     - 保真度
     - 有效性
     - 说明
   * - 规则引擎
     - F2 贯通（Skeleton）
     - Unverified（未标定）
     - 保守回退：未知 → 最安全输出
   * - 贝叶斯引擎
     - F2 贯通（Skeleton）
     - Unverified（未标定）
     - schema + 均匀先验，argmax 取第一索引，标 Fallback

输入词表
--------

.. list-table:: 输入字段
   :header-rows: 1

   * - 字段
     - 规则引擎
     - 贝叶斯引擎
     - 说明
   * - ``fabric`` （材质）
     - required
     - required
     - 烘干材质（决定温度档）

派生事实与条件
--------------

规则引擎派生「材质是否已知」这一条件事实：已知 → 确定性档位，未知 → 保守回退。

决策级联（规则引擎）
--------------------

1. 材质未知 → ``DryTemperature::Low`` （50°C），``certainty = Fallback``。
2. 材质已知 → ``DryTemperature::Medium`` （60°C），``certainty = Deterministic``。

推理拓扑（贝叶斯引擎）
----------------------

贝叶斯侧只挂 schema + 均匀先验（不训练、不标定），空 cell 回退均匀先验，argmax 取
第一个索引，标 ``Fallback``。

输出词表
--------

.. list-table:: 规则引擎输出（origin + certainty）
   :header-rows: 1

   * - 字段
     - 类型
     - origin
     - certainty
   * - ``temperature``
     - 3 档（Low 50°C / Medium 60°C / High 70°C）
     - Supported
     - Deterministic / Fallback
   * - ``dry_minutes``
     - 分钟（默认 60）
     - Supported
     - Deterministic / Fallback
   * - ``dry_enabled``
     - 布尔（默认 true）
     - Supported
     - Deterministic

阈值与约束角色
--------------

.. list-table:: 阈值/约束
   :header-rows: 1

   * - 常量
     - 值
     - 角色
     - 说明
   * - ``DryTemperature::Low``
     - 50°C
     - Safety
     - 保守回退温度（未知材质最安全档）
   * - ``DryTemperature::Medium`` / ``High``
     - 60 / 70°C
     - Engineering
     - 确定性档位

学习演示
--------

本域为贯通骨架：规则引擎无学习，贝叶斯引擎挂均匀先验（不训练），二者均不声称精度。

溯源与假设
----------

F2 贯通骨架，阈值/档位为**占位假设** （无独立领域研究佐证）；``PackManifest``
``fidelity=Skeleton``、``validity=Unverified``、``safety_class=ClassA``。

免责声明
--------

本域为贯通骨架，不声称任何烘干效果、能耗或衣物保护性能。

**May say**：可运行、可解释、可扩展的 F2 骨架；未知材质回退低温 + 短时。
**May not say**：「已验证烘干效果」「满足某能效标准」「自动学习用户习惯」。
