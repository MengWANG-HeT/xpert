域级词表与命名桥接
==================

域级输入/输出词表是域包的契约边界（G1/H2）：**输入词表** = 各引擎输入字段并集，
**输出词表** = 各引擎产出字段并集（每字段带 ``origin`` + ``certainty`` ）。

规范名与别名（H2）
------------------

域级词表的权威字段标识是 ``canonical_name``；各引擎内部可能用不同别名（如规则版
``wash_temperature_c`` vs 贝叶斯版 ``water_temperature_c`` ），由 ``FieldSpec`` 桥接：

.. code-block:: cpp

   struct FieldSpec {
       Name canonical;    // 权威标识
       Name rule_alias;   // 规则引擎别名
       Name bayes_alias;  // 贝叶斯引擎别名
       Name unit;         // 权威单位（如 "g" / "kg" / "celsius" / "rpm"）
       Name resolve(alias) -> canonical  // 别名解析，无匹配回退 kNoName
   };

``Vocabulary`` （``pack/vocabulary.hpp`` ）持有输入 + 输出两份 ``FieldSpec`` 表（固定容量
``kMaxVocabularyFields = 64``，零堆），并负责 ``resolve_output`` 把任意别名归一到规范名。

单位归一化
----------

同一物理量在各引擎可能用不同单位（如重量：规则引擎 ``g``、贝叶斯引擎 ``kg`` ），
``FieldSpec.unit`` 声明权威单位，引擎各自换算。词表层不做隐式换算，换算责任在引擎侧。

运行期注册表与编译期清单
------------------------

* **运行期注册表** （``core/registry.hpp`` ）：域内词表/属性/引擎/反馈/注入的声明，
  ``FieldRegistry`` 按 ``canonical`` 或任意别名查询。新增属性 = 追加数据，零 core 改动。
* **编译期清单** （``pack/registry.hpp`` ）：``TypeList`` 列出「哪些域存在」，新增域 =
  加 include + 进 TypeList 一行，不改 core（D-08）。

域包契约
--------

``pack/pack.hpp`` 用检测惯用法表达两类域包契约：

* **``RulePack`` 五件套**：``Vocabulary`` / ``Derivation`` / ``Policy`` /
  ``ThresholdRoles`` / ``Messages``。
* **``BayesPack`` schema**：``attributes`` / ``condition_schema`` / ``support`` /
  ``gate`` / ``constraints`` / ``topology_order`` / ``shared``。

两者都提供 ``manifest()`` （``PackManifest`` ）与域级词表；新增域 = 新增域包，不改 core。
