# xpert — 通用专家系统框架

![CI](https://github.com/MengWANG-HeT/xpert/actions/workflows/ci-orchestrator.yml/badge.svg)
![License](https://img.shields.io/github/license/MengWANG-HeT/xpert?color=blue&label=license)
![Docs](https://img.shields.io/badge/docs-Sphinx%20%2B%20Doxygen-green)

xpert 把「观测 → 建议 → 反馈更新」做成一个库：一个域声明自己的输入输出与规则，引擎负责决策，
应用负责判断与执行。它不操作设备，也不保证真实世界的结果。

规则引擎把专家知识编译成确定性的 if-else；贝叶斯引擎把同一份知识表示成条件化计数，并按显式
反馈更新。两条路径互不依赖，可以只用其中一条。

<!-- contract: the five sentences below are read by domain_gate U3, interface_gate V5 and
     heap_gate Q5. Edit the prose around them freely; edit these two blocks only when the
     code they describe changed, or the gate is right to red. -->

**接口分工**

`RuleEngine<RulePack>` 实现完整的 `ExpertSystem` 接口（`decide` / `adapt` / `export_state` /
`import_state` / `manifest`）。域包本身不是 `ExpertSystem`：规则包提供五件套与四个静态钩子，
由引擎代为满足接口；贝叶斯包是 header-only 的 schema，经 `bayes::infer` / `bayes::update`
自由函数消费。**两条接口是 split 的，不是同一个**。

**引擎与域**

- **Methods**: 确定性规则引擎（编译期模板、零堆）+ 贝叶斯自适应引擎（运行期数据驱动、有界堆）
- **Domain packs**: 已交付 10 个——洗衣机（规则侧参考对齐、贝叶斯侧未标定，内容最完整），
  烘干机、洗碗机、冰箱、空调、热水器、灌溉、EV 充电、维护、工作项分诊（规则 + 贝叶斯，均未标定）；
  计划再交付 0 个未标定域，所以这是事实而不是一句计划

<!-- /contract -->

## 从这里开始

| 你想做什么 | 去哪 |
|---|---|
| 编译一个 C 消费者，跑出第一次决策 | [入门](docs/sphinx/source/getting-started.rst) |
| 按任务查：选引擎、写规则包、验证一个包 | [任务指南](docs/sphinx/source/guides/index.rst) |
| 搞清数据模型、两个引擎怎么分工 | [概念](docs/sphinx/source/framework/index.rst) |
| 查某个入口点的签名与它怎么失败 | [契约参考](docs/sphinx/source/reference/index.rst) |
| 看一个真实域的完整例子 | [域示例](docs/sphinx/source/examples/washing_machine.rst) |
| 核对某个数字怎么复现、这个仓库怎么被检查 | [开发与溯源](docs/sphinx/source/development/index.rst) |

## 它不做什么

- **不替你做安全联锁。** 库不读传感器、不驱动执行器；集成方必须有自己的独立保护。
- **不证明建议正确。** 与参考实现一致只说明实现符合规格，不说明真实世界的结果。
- **不给未标定的域打包票。** 未标定域的阈值是占位假设，未经独立领域研究。
- **不承诺公开包仓库可用。** 目前从本仓库源码构建。

这些界限的完整版本，连同每条主张的证据等级，在
[claim-basis.json](.github/project/claim-basis.json) 与
[合规说明](docs/sphinx/source/compliance/index.rst)。

## 证据在哪

| 你想核实 | 文件 |
|---|---|
| 每条主张的等级与反证条件 | `.github/project/claim-basis.json` |
| 站点文档（双语、按任务组织） | `docs/sphinx/` |
| 头文件级 API 文档（双语） | `docs/doxygen/` |
| 门禁：谁在检查上面这些说法 | `.github/project/*_gate.py`，清单见 `p3-gates.json` |

## 构建

需要 Python 3.10+、Conan 2、CMake 3.28+、一个 C++17 与一个 C11 编译器。

```bash
conan profile detect --force
conan create . -s build_type=Release --build=missing
```

依赖、编译器矩阵、交叉编译目标与 CI 触发规则都在 `metadata.json` 里；改那一份文件，而不是改命令。
`test_package/` 跑主机侧 GTest，`benchmark/` 跑目标板测量，两者不互相替代。

## 支持范围

- **桌面**：Windows / Linux / macOS，三平台都是构建并运行 CI 腿。
- **交叉编译**：`arm-linux-a53`（Cortex-A，aarch64 Linux）与 `mcu-m4`（Cortex-M，`arm-none-eabi`，
  `-fno-exceptions -fno-rtti`）。两者都验证到「能编译出目标架构的库」，**没有任何结果来自真实硅片**。
- **C++ 模块**：实验性，CI 不覆盖。
- 其它目标可经生成的 Conan profile 构建，但在有 CI 腿之前不算支持。

## 工具链下游契约

HeT DevTools 扩展会在托管通道里构建本仓库（自带 venv、`CONAN_HOME` 与生成的 Conan profile）。
以下接口向后兼容，默认行为与 CI 逐字节相同：

| 变量 | 取值 | 含义 |
|---|---|---|
| `HET_CMAKE_MIN` | 版本号 | 覆盖 `cmake_minimum_required` 下限（CI 基线 3.28） |
| `HET_CMAKE_BUILD_REQUIRE` | `none` 或版本号 | 跳过或替换 ConanCenter 的 `cmake/<cmake_version>` |
| `metadata.graphviz_bin` | 目录 | 缺省时用 `PATH` 上的 `dot`；机器相关，通常不应提交 |
| `conancenter` remote 名 | 保持标准名 | 下游私有 `CONAN_HOME` 可能指向企业镜像，不要假设其 URL |
| `user.het:run_tests` | `True` / `False` | 单次收窄 `metadata.trigger_tests`，并让库不带插桩 |

实现分别在 `CMakeLists.txt`、`conanfile.py`、`test_package/conanfile.py` 与 `docs/build.py`。

## 提交与版本

提交遵循 Conventional Commits 的超集，emoji 写在括号里：`<type>(<emoji>): <description>`，
例如 `feat(:fire:): cross-compile support`。版本号由 **semantic-release** 按前缀自动决定
（`feat` → minor，`fix`/`perf` → patch，`!`/`BREAKING CHANGE` → major），并据此生成 `CHANGELOG.md`
与改写 `metadata.json` 的 `version`。

## 许可

[Apache-2.0](LICENSE)。
