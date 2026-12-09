"""Regression tests for the prior chart's SVG viewport.

The functions under test draw a string; they need no docutils. The extension imports it at
module level for the directive classes, so a runner without the docs dependencies gets a
minimal stub instead of a skipped test -- the geometry rule is exactly the kind of thing that
should be checkable on any machine.
"""

from __future__ import annotations

import pathlib
import sys
import types
import unittest
import xml.etree.ElementTree as ET

SOURCE = pathlib.Path(__file__).resolve().parents[1] / "source"
NS = {"svg": "http://www.w3.org/2000/svg"}


def _import_extension():
    sys.path.insert(0, str(SOURCE))
    try:
        import docutils  # noqa: F401
    except ImportError:
        nodes = types.ModuleType("docutils.nodes")
        rst = types.ModuleType("docutils.parsers.rst")
        parsers = types.ModuleType("docutils.parsers")
        top = types.ModuleType("docutils")

        class Directive:  # the extension only subclasses it
            pass

        rst.Directive = Directive
        rst.directives = types.SimpleNamespace(unchanged=object)
        nodes.Element = object
        sys.modules["docutils"] = top
        sys.modules["docutils.nodes"] = nodes
        sys.modules["docutils.parsers"] = parsers
        sys.modules["docutils.parsers.rst"] = rst
    from _ext import compliance

    return compliance


class PriorChartTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compliance = _import_extension()

    def _draw(self, count: int) -> str:
        values = [f"value{i}" for i in range(count)]
        return self.compliance._prior_svg(values, [1 / count] * count, values[0])

    def test_viewport_declares_the_same_box_it_draws(self):
        for count in (1, 3, 4):
            with self.subTest(count=count):
                root = ET.fromstring(self._draw(count))
                self.assertEqual(
                    root.attrib["viewBox"],
                    f'0 0 {root.attrib["width"]} {root.attrib["height"]}',
                )

    def test_every_element_fits_inside_the_viewport(self):
        for count in (1, 3, 4):
            with self.subTest(count=count):
                root = ET.fromstring(self._draw(count))
                height = float(root.attrib["height"])
                width = float(root.attrib["width"])
                for rect in root.findall("svg:rect", NS):
                    top, tall = float(rect.attrib["y"]), float(rect.attrib["height"])
                    left, wide = float(rect.attrib["x"]), float(rect.attrib["width"])
                    self.assertLessEqual(top + tall, height)
                    self.assertLessEqual(left + wide, width)
                for text in root.findall("svg:text", NS):
                    # A baseline needs room below it for descenders.
                    bottom = float(text.attrib["y"]) + 0.3 * float(text.attrib["font-size"])
                    self.assertLessEqual(bottom, height)

    def test_a_bar_past_the_bottom_is_refused_rather_than_clipped(self):
        """The old `22 * n + 8` cut five pixels off the last bar; this is that shape."""
        with self.assertRaises(ValueError):
            self.compliance._assert_fits(
                '<svg><rect x="0" y="62" width="10" height="14"/></svg>', 420, 74
            )

    def test_a_bar_past_the_right_edge_is_refused(self):
        with self.assertRaises(ValueError):
            self.compliance._assert_fits(
                '<svg><rect x="400" y="0" width="40" height="10"/></svg>', 420, 100
            )

    def test_a_label_with_no_room_below_its_baseline_is_refused(self):
        with self.assertRaises(ValueError):
            self.compliance._assert_fits('<svg><text y="70" font-size="12">x</text></svg>', 420, 71)


if __name__ == "__main__":
    unittest.main()
