#!/usr/bin/env python3
"""Tests for the generators of the selector macros (#160 phase 2a, F2).

The unguarded macro keeps the legacy guard's data checks. A data check added to the legacy
guard must therefore change the generated macro, so that `gen_select_unguarded_macro.py --check`
fails in CI until the script is run again. Run from the repository root:
  python3 scripts/test_gen_select_macros.py
"""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import gen_select_blocks  # noqa: E402
import gen_select_unguarded_macro as unguarded  # noqa: E402

LEGACY_LAST_CHECK = "(SELECT msg FROM call_name_binding_validation)) AS m)"


def with_new_data_check():
    """css_selectors.sql with a third data check in the legacy guard."""
    text = unguarded.SRC.read_text(encoding="utf-8")
    assert text.count(LEGACY_LAST_CHECK) == 1, "the legacy guard changed shape: update this test"
    return text.replace(LEGACY_LAST_CHECK,
                        "(SELECT msg FROM call_name_binding_validation),\n"
                        "                (SELECT msg FROM new_data_validation)) AS m)")


class DataChecksFollowLegacyGuard(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.src = Path(self.tmp.name) / "css_selectors.sql"
        self.src.write_text(with_new_data_check(), encoding="utf-8")

    def tearDown(self):
        self.tmp.cleanup()

    def test_committed_macro_is_current(self):
        self.assertEqual(unguarded.generate(), unguarded.OUT.read_text(encoding="utf-8"))

    def test_new_data_check_reaches_the_unguarded_macro(self):
        real = unguarded.SRC
        unguarded.SRC = self.src
        try:
            changed = unguarded.generate()
        finally:
            unguarded.SRC = real
        self.assertIn("(SELECT msg FROM new_data_validation)", changed)
        self.assertNotEqual(changed, unguarded.OUT.read_text(encoding="utf-8"))

    def test_check_fails_for_a_new_data_check(self):
        # The CI step: `--check` exits 1 when the committed file differs from the generated one.
        code = (
            "import sys; sys.path.insert(0, 'scripts'); import gen_select_unguarded_macro as g; "
            f"from pathlib import Path; g.SRC = Path({str(self.src)!r}); "
            "sys.argv.append('--check'); "
            "text = g.generate(); sys.exit(0 if g.OUT.read_text(encoding='utf-8') == text else 1)"
        )
        self.assertEqual(subprocess.run([sys.executable, "-c", code]).returncode, 1)

    def test_block_map_refuses_a_data_check_it_cannot_trigger(self):
        real = unguarded.SRC
        unguarded.SRC = self.src
        try:
            with self.assertRaises(SystemExit) as raised:
                gen_select_blocks.generate()
        finally:
            unguarded.SRC = real
        self.assertIn("new_data_validation", str(raised.exception))


class GeneratedHeaderIsCurrent(unittest.TestCase):
    def test_block_header(self):
        self.assertEqual(gen_select_blocks.generate(), gen_select_blocks.OUT.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
