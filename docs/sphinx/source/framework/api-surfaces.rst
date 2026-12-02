三个 API 面与错误码
====================

xpert 提供三个 API 面（plan §3.5）：C11 ABI（冻结）、C++（头文件）、Python（可选，绑
C ABI）。三者共享同一套 ``xpert_err_t`` 错误码。

.. list-table:: 三个 API 面
   :header-rows: 1

   * - API 面
     - 头文件/入口
     - 消费方
   * - C11 ABI
     - ``api/xpert_types.h`` + ``api/xpert_api.h``
     - 非 C++ 主控 / 脚本 / 第三方固件
   * - C++（头文件）
     - ``include/xpert/**``
     - C++ 库消费者
   * - Python
     - ``import xpert_python``
     - 仿真、数据分析、案例撰写

C11 冻结 ABI
------------

``xpert_types.h`` 是 C11 可消费的稳定 ABI：不含 C++ 特性，跨 ABI 结构体带 ``size``
供运行时探测（H3）。

* **ABI 版本**：``XPERT_ABI_VERSION = 100`` （= 1.0.0，H3），破坏性变更时递增主版本。
* **前缀分离**：规则侧 ``xpert_*``，贝叶斯侧 ``xpert_bayes_*`` （拆分预留）。

C++ 层错误处理（G2）
--------------------

core 层禁用 C++ 异常：可失败函数返回 ``etl::expected<T, xpert_err_t>``，不可失败函数
返回裸值 + ``noexcept``；C ABI 层把 ``expected`` 映射为 ``xpert_err_t`` 返回码（E4）。

统一错误码（五类）
------------------

.. list-table:: xpert_err_t（``api/xpert_types.h`` ）
   :header-rows: 1

   * - 类别
     - 码值
     - 含义
   * - 通用
     - ``XPERT_OK`` / ``XPERT_ERR_NULL`` / ``XPERT_ERR_RANGE`` / ``XPERT_ERR_STATE``
     - 空指针 / 越界 / 状态错误
   * - 模型
     - ``XPERT_ERR_MODEL_SCHEMA`` / ``MODEL_VERSION`` / ``MODEL_SHAPE``
     - model.bin 契约不符 / 版本不符 / 形状越界
   * - 状态
     - ``XPERT_ERR_STATE_VERSION`` / ``STATE_CORRUPT``
     - StateBlob 版本不符 / 数据损坏
   * - 反馈
     - ``XPERT_ERR_FEEDBACK_INCONSISTENT`` / ``FEEDBACK_RANGE``
     - 反馈自相矛盾 / 越界
   * - 角色
     - ``XPERT_ERR_ROLE``
     - Safety/Engineering 阈值进入可更新通道（D-09）

Python 绑定
-----------

``xpert_python`` 直接绑定 C ABI（非重写逻辑）：规则引擎的 ``washing_evaluate``、
贝叶斯引擎的 ``BayesModel`` （``infer``/``adapt``/``distribution``/``export_state``/
``import_state`` ）。仿真与案例撰写以此为唯一入口，Python 参考实现只作正确性基准。
