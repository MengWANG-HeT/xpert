第三方依赖
==========

本页由 ``metadata.json`` + ``conandata.yml`` 派生（F1）。

.. list-table:: 运行时 / 构建依赖
   :header-rows: 1

   * - 依赖
     - 版本
     - 许可证
     - 用途
   * - etl
     - 20.47.1
     - MIT
     - 唯一基础库（固定容量容器 / expected / span）
   * - gtest
     - 1.16.0
     - BSD-3-Clause
     - 单元测试（infra，仅测试）
   * - pybind11
     - 3.0.1
     - BSD-3-Clause
     - Python 绑定（infra，可选）

说明：贝叶斯引擎的 model.bin JSON 头解析使用自包含的最小 JSON 解析器（零第三方依赖），
以遵守脚手架 clang-tidy 门禁（WarningsAsErrors）对 ``include/src`` 下第三方头文件的限制。
