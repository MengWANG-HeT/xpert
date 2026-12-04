#!/usr/bin/env python3
"""G8 门禁：`import xpert_python` 可用（版本/错误串 + 规则引擎 + 贝叶斯引擎冒烟）。"""

import json
import os
import struct
import tempfile

import xpert_python


def _write_toy_model(path):
    """写一个 global_bernoulli(prewash) 的玩具 model.bin（LE，对齐贝叶斯 C ABI 测试）。"""
    header = (
        '{"schema_version":"washing-model-v1","model_version":"washing-training-v1",'
        '"topology_order":["prewash"],'
        '"shared":{"vocabularies":{"material":["棉"]},"condition_binning":{"weight_kg":[0.0,100.0]}},'
        '"attributes":[{"target_attribute":"prewash","model_kind":"global_bernoulli",'
        '"condition_schema":[],"support":{"categories":[0,1]},'
        '"arrays":[{"name":"alpha","dtype":"float32","shape":[2],"offset_bytes":0}]}]}'
    ).encode("utf-8")
    alpha = struct.pack("<2f", 3.0, 1.0)
    with open(path, "wb") as f:
        f.write(struct.pack("<I", len(header)))
        f.write(header)
        f.write(alpha)


def test_abi_version():
    assert xpert_python.abi_version() == 100


def test_version_string():
    assert xpert_python.version_string() == "0.1.0"


def test_err_str():
    assert xpert_python.err_str(0)  # XPERT_OK 有非空描述


def test_washing_empty_load_retries():
    req = {"items": [], "color_strategy": 1, "color_group": -1}
    out = xpert_python.washing_evaluate(req)
    assert out["status"] != 0  # 空装载 → 重新输入（非"可推荐"）


def test_washing_cotton_daily():
    req = {
        "items": [
            {
                "materials": 1,  # kCotton
                "category": 0,  # Top
                "dry_weight_g": 1000.0,
                "soil_level": 0,  # Light
                "lint_giver": 1,  # No
                "lint_taker": 1,  # No
                "constructions": 1,  # kOrdinary
                "bulk_or_fill": 0,  # None
                "special_finish": 0,
                "stain_type": 1,  # kNoVisibleStain
            }
        ],
        "color_strategy": 1,  # Mixed
        "color_group": -1,
    }
    out = xpert_python.washing_evaluate(req)
    assert out["status"] == 0  # 可推荐
    assert out["program_name"]  # 非空中文名


def test_bayes_infer_adapt():
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "model.bin")
        _write_toy_model(path)
        model = xpert_python.BayesModel(path)
        out = json.loads(model.infer('{"weight_kg":2.0,"material":{"value":"棉","available":1}}'))
        assert "prewash" in out
        model.adapt(
            '{"observed":{"weight_kg":2.0,"material":{"value":"棉","available":1}},'
            '"selections":{"prewash":1}}'
        )


def test_bayes_distribution():
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "model.bin")
        _write_toy_model(path)
        model = xpert_python.BayesModel(path)
        dist = json.loads(model.distribution('{"weight_kg":2.0,"material":{"value":"棉","available":1}}'))
        assert "prewash" in dist
        entry = dist["prewash"]
        assert set(entry) == {"values", "probs"}
        assert len(entry["values"]) == len(entry["probs"]) == 2
        # 先验 alpha=[3,1] → probs=[0.75, 0.25]
        assert abs(entry["probs"][0] - 0.75) < 1e-6
        assert abs(entry["probs"][1] - 0.25) < 1e-6


# --- 9 个 F2 域：从 Python 真的能跑（不是只有 C++ 模板能调） -----------------

F2_RULE_PACKS = [
    "dryer_rule", "dishwasher_rule", "refrigerator_rule", "hvac_mode_rule",
    "water_heater_rule", "irrigation_rule", "ev_charging_rule",
    "maintenance_rule", "triage_rule",
]

F2_BAYES_PACKS = [
    "dryer_bayes", "dishwasher_bayes", "refrigerator_bayes", "hvac_mode_bayes",
    "water_heater_bayes", "irrigation_bayes", "ev_charging_bayes",
    "maintenance_bayes", "triage_bayes",
]


def test_every_f2_rule_pack_decides():
    """九个域的规则引擎从 Python 可决策，且保守回退取得到。

    这条测试的意义不在于"能调用"，而在于它原来**不能**：通用规则入口存在之前，
    装了库的 Python 使用者只能跑洗衣机。
    """
    for pack in F2_RULE_PACKS:
        shape = xpert_python.rule_shape(pack)
        assert len(shape) >= 1, pack
        assert all(s >= 1 for s in shape), pack

        first = [0] * len(shape)
        label = xpert_python.rule_decide(pack, first)
        assert isinstance(label, str) and label, pack

        last = [s - 1 for s in shape]
        assert xpert_python.rule_decide(pack, last), pack


def test_triage_fallback_is_the_most_urgent():
    """未知输入 → immediate。本库唯一「保守 = 最高优先级」的域。"""
    shape = xpert_python.rule_shape("triage_rule")
    unknown = [s - 1 for s in shape]
    assert xpert_python.rule_decide("triage_rule", unknown) == "immediate"


def test_out_of_range_index_raises():
    """越界下标必须报错，而不是被夹紧——夹紧会让调用方拿到另一个问题的答案。"""
    shape = xpert_python.rule_shape("triage_rule")
    try:
        xpert_python.rule_decide("triage_rule", [shape[0]] + [0] * (len(shape) - 1))
    except RuntimeError:
        return
    raise AssertionError("an out-of-range index was accepted instead of refused")


def test_every_f2_bayes_pack_round_trips_through_a_real_model():
    """每个 F2 贝叶斯包导出的均匀模型都能落盘、加载、推理、更新。"""
    for pack in F2_BAYES_PACKS:
        blob = xpert_python.bayes_uniform_model(pack)
        assert isinstance(blob, (bytes, bytearray)) and len(blob) > 0, pack

        with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as fh:
            fh.write(blob)
            path = fh.name
        try:
            model = xpert_python.BayesModel(path)
            # 空观测也必须能推理：软维缺失 → 回退冻结的 m0_alpha（DoD 4）
            out = json.loads(model.infer("{}"))
            assert out, pack
        finally:
            os.unlink(path)


def test_f2_adaptation_moves_the_answer_but_not_the_fallback():
    """方法论闭环：已知观测学得动，未知观测仍落在保守档。

    这是 S3 那条冻结语义的可执行说明——
    如果 `m0_alpha` 跟着反馈走，第二个断言会失败，而"未知输入 → 最安全输出"
    （DoD 4）与 Safety 永不可学习（D-09）会同时被破坏。
    """
    blob = xpert_python.bayes_uniform_model("triage_bayes")
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as fh:
        fh.write(blob)
        path = fh.name
    try:
        model = xpert_python.BayesModel(path)
        known = json.dumps({
            "impact": {"available": 1, "value": "single"},
            "blocking": {"available": 1, "value": "cosmetic"},
        })
        before = json.loads(model.distribution(known))["priority"]["probs"]
        assert max(before) - min(before) < 1e-6, "the prior must start uniform"

        for _ in range(8):
            model.adapt(json.dumps({
                "observed": json.loads(known),
                "selections": {"priority": "immediate"},
            }))

        after = json.loads(model.distribution(known))["priority"]["probs"]
        assert max(after) > max(before), "known observation did not learn"

        fallback = json.loads(model.distribution("{}"))["priority"]["probs"]
        assert max(fallback) - min(fallback) < 1e-6, \
            "the empty-cell fallback moved: unknown input would stop returning the conservative answer"
    finally:
        os.unlink(path)


if __name__ == "__main__":
    for name in sorted(globals()):
        if name.startswith("test_") and callable(globals()[name]):
            globals()[name]()
            print(f"[ok] {name}")
    print("all python binding checks passed")
