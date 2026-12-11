Glossary
========

This page is the **single authoritative definition** of every xpert term, used
consistently throughout the documentation. Each entry gives the English term
(the canonical identifier) and the Chinese translation.

.. list-table:: Core abstractions
   :header-rows: 1

   * - Term
     - Chinese
     - Definition
   * - ``Observation``
     - 观测
     - the modal input of one decision, carrying every field of the domain input vocabulary (source open: human or sensor)
   * - ``Modal``
     - 模态值
     - a three-state value: ``Observed`` / ``Unknown`` / ``NotApplicable``
   * - ``Decision``
     - 决策
     - a partial assignment over the output vocabulary, each field carrying ``origin`` + ``certainty``
   * - ``Feedback``
     - 反馈
     - host-triggered evidence (human selection, sensor reading) driving the posterior update
   * - ``ExpertSystem``
     - 专家系统
     - the detection trait (decide/adapt/export/import/manifest); ``RuleEngine`` implements it on a rule
       pack's behalf, the Bayesian side does not — the two interfaces are split, and ``interfaces.json``
       says so

.. list-table:: Engines and domain packs
   :header-rows: 1

   * - Term
     - Chinese
     - Definition
   * - ``RuleEngine``
     - 规则引擎
     - the deterministic if-else engine; compile-time templates, zero heap
   * - ``BayesEngine``
     - 贝叶斯引擎
     - the conditioned-conjugate-count engine; runtime data-driven, and it builds its distributions per call (``infer.hpp:13``). No type carries this name: the engine is the free functions in ``engine/bayes/infer.hpp`` over a ``bayes::Model``, and ``interfaces.json`` records the split interface (``mode: split``) instead of a second class
   * - ``Domain Pack``
     - 域包
     - one domain's definition: a ``RulePack`` (five pieces) or a ``BayesPack`` (model.bin schema)
   * - ``RulePack``
     - 规则域包
     - the rule engine's domain definition: Vocabulary / Derivation / Policy / ThresholdRoles / Messages
   * - ``BayesPack``
     - 贝叶斯域包
     - the Bayesian engine's domain definition: the model.bin schema (attributes/condition_schema/support/gate/constraints)

.. list-table:: Bayesian model contract
   :header-rows: 1

   * - Term
     - Chinese
     - Definition
   * - ``cell``
     - 条件格
     - one combination in the full Cartesian product of the conditioning dimensions (a row of the ``alpha`` dense table)
   * - ``model_kind``
     - 模型种类
     - the Bayesian six-attribute structure family
   * - ``alpha``
     - 浓度
     - the Dirichlet/Beta posterior concentration vector/table (``= base_prior + count``)
   * - ``m0_alpha``
     - 全局回退浓度
     - the independent statistic of all samples' (gate-satisfying) label marginals + ``base_prior``
   * - ``mask``
     - 掩码
     - the 0/1 legality table materialising physical constraints; normalisation happens after ``alpha ⊙ mask``
   * - ``prior_strength``
     - 先验强度
     - the single global knob setting the extra concentration of the expert-recommended bin
   * - ``DirectPrior``
     - 直接先验
     - the knowledge-injection channel: expert point decision → informative prior

.. list-table:: Output semantics
   :header-rows: 1

   * - Term
     - Chinese
     - Definition
   * - ``origin``
     - 来源
     - where a field value came from: ``Supported`` / ``Prior`` / ``Unsupported``
   * - ``certainty``
     - 置信度
     - how trustworthy a field value is: ``Deterministic`` / ``Confident`` / ``Fallback`` / ``Abstain``
   * - ``Fallback``
     - 回退
     - fall back to ``m0_alpha`` when a cell cannot be located or is empty
   * - ``Abstain``
     - 弃权
     - refuse to recommend a field when a hard constraint dimension is missing
   * - ``canonical_name``
     - 规范名
     - the authoritative field identifier of a domain vocabulary
   * - ``alias``
     - 别名
     - an engine-internal name for the same field (e.g. the rule engine's ``wash_temperature_c``)

.. list-table:: Fidelity and evidence
   :header-rows: 1

   * - Term
     - Chinese
     - Definition
   * - reference-aligned / uncalibrated
     - 参考对齐 / 未标定
     - The first level aligns with a frozen reference; the second is a runnable example whose values are placeholders. Neither proves real-world effectiveness; see :doc:`fidelity`.
   * - evidence level 1 to 4
     - 证据一级~四级
     - designed / checked on a host / run in a simulator / run on hardware
   * - validity
     - 模型有效性
     - ``Reference`` (has a baseline) / ``Unverified`` (has none)
   * - fidelity
     - 校准程度
     - ``Frozen`` (the rules are the specification) / ``Skeleton`` (the values are placeholders)
   * - safety class
     - 安全等级
     - ``ClassA`` / ``ClassB`` / ``NotApplicable`` (IEC 60730-1 software classification), and no board has measured one

.. list-table:: State and extensibility
   :header-rows: 1

   * - Term
     - Chinese
     - Definition
   * - ``StateBlob``
     - 状态快照
     - the serialisation artefact of ``export``/``import``: ``alpha`` concentrations + ``schema_version``
   * - ``schema_version``
     - 契约版本
     - the version of a data artefact (model.bin / StateBlob / vocabulary), bumped only on breaking change
   * - ``TypeList``
     - 类型清单
     - the compile-time domain-pack list (header-only)
   * - ``confirmation bias``
     - 确认偏置
     - the positive-feedback loop of treating "unmodified" as evidence

.. list-table:: Test tiers and in-the-loop
   :header-rows: 1

   * - Term
     - Chinese
     - Definition
   * - ``KAT``
     - 已知答案测试
     - Known Answer Test; frozen input → assert the output equals the known-correct answer
   * - ``SiL``
     - 软件在环
     - Software-in-the-Loop; the real binary runs on a simulator (QEMU / Renode) to verify target-architecture behaviour
   * - ``MiL``
     - 模型在环
     - Model-in-the-Loop; the pure-software model (the Python reference oracle)
   * - ``HiL``
     - 硬件在环
     - Hardware-in-the-Loop; the real binary runs on a real board (benchmark)
   * - ``QEMU``
     - QEMU 模拟器
     - a full-system simulator; the SiL carrier for ISA correctness
   * - ``Renode``
     - Renode 模拟器
     - a platform simulator using board descriptions (``.repl``), complementary to QEMU; it does not replace tests on hardware

.. note::

   ``SiL`` is fixed as QEMU; Renode is a later, complementary board-level
   deliverable. Both execute selected cases in simulated environments; neither
   establishes behaviour on physical hardware.
