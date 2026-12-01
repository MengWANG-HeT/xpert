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


if __name__ == "__main__":
    for name in sorted(globals()):
        if name.startswith("test_") and callable(globals()[name]):
            globals()[name]()
            print(f"[ok] {name}")
    print("all python binding checks passed")
