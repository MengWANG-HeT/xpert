洗衣机（旗舰域）
================

洗衣机是 xpert 的**旗舰域**，做得最完善：规则引擎为 **F1 定稿**（可声称准确），贝叶斯引擎为 **F2 贯通**（已验证正确性、未验证准确性）。

.. list-table:: 保真度分层
   :header-rows: 1

   * - 引擎
     - 保真度
     - 有效性
     - 说明
   * - 规则引擎
     - F1 定稿（Frozen）
     - Reference（有基准）
     - 与 Python 参考实现 parity 零差异
   * - 贝叶斯引擎
     - F2 贯通（Skeleton）
     - Unverified（未标定）
     - 合成数据训练，已验证正确性、未验证准确性

输入词表
--------

洗衣机域级输入词表是各引擎所需输入字段的**并集**，各引擎声明自己消费的子集。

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
     - 衣物类型
   * - ``weight``
     - required（克）
     - required（kg）
     - 单位归一化，引擎各自换算
   * - ``stain``
     - required
     - required
     - 污渍
   * - ``lint_giver`` / ``lint_taker``
     - required
     - ignored
     - 规则独有
   * - ``garment_construction`` / ``bulk_or_fill`` / ``special_finish`` / ``stain_type`` / ``color_strategy``
     - required
     - ignored
     - 规则独有

输出词表
--------

规则引擎输出 6 项（程序名/水温/转速/时长/漂洗次数/推荐状态），贝叶斯引擎输出 12 属性（预洗/浸泡/水温/转速/烘干/烘干温度/甩干时长/洗涤时长/洗涤剂/柔顺剂/烘干时长/自洁）。

两种方法
--------

* **规则引擎**：确定性 if-else，8 程序、五阶段时长，编译期模板、零堆。
* **贝叶斯引擎**：条件化共轭计数 + 后验更新，运行期数据驱动、有界堆。

等价性
------

规则引擎与 Python 参考实现 `washing_machine_expert` 在 **≥61,172 组**输入上零差异（本项目实测 91,745 组零差异）。

免责声明
--------

本库不承诺真实洗净、除菌、缩水、变形或无损效果；温度/重量限额仅为建议值，必须在控制层强制。
