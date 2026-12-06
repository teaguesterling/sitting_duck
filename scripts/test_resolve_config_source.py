#!/usr/bin/env python3
"""Test that resolve_config_source() finds a real DEF_TYPE table, or none (#347).

Run with `python3 -I scripts/test_resolve_config_source.py`. Exit 0 means every
case passed; any failure prints its name and exits 1.

WHY THIS EXISTS
---------------
A language's declaration table lives in one of three places:

  1. languages/<lang>/<lang>_types.def                      (most languages)
  2. inline DEF_TYPE entries in languages/<lang>/<lang>_adapter.cpp  (sql, duckdb)
  3. another language's table, taken at run time            (tsx takes typescript's)

The resolver knew the first two. For tsx it fell through to tsx_adapter.cpp,
which holds zero DEF_TYPE entries, so scripts/audit_unreachable_declarations.py
printed `tsx 0 0` -- a row that reads as "clean" and means "not measured".
Each case below pins one way that can go wrong again.
"""
import io
import contextlib
import re
import sys
import tempfile
import traceback
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# `python3 -I` leaves the script's own directory off sys.path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import audit_leaf_text_gaps  # noqa: E402
import audit_unreachable_declarations  # noqa: E402
from audit_leaf_text_gaps import iter_macro_arglists, preprocess_def, resolve_config_source  # noqa: E402


def entry_count(path):
    return sum(1 for _ in iter_macro_arglists(preprocess_def(path)))


def test_tsx_resolves_to_the_table_it_uses_at_run_time():
    # languages/tsx/tsx_adapter.cpp:9 -- "Everything but the grammar is
    # TypeScript's: node configs, names and native extraction."
    source = resolve_config_source("tsx")
    assert source is not None, "tsx resolved to no table"
    assert source == resolve_config_source("typescript"), (
        f"tsx resolved to {source}, not to typescript's table")
    assert entry_count(source) > 0, f"tsx resolved to {source}, which has no DEF_TYPE entry"


def test_an_adapter_with_no_entries_is_not_a_table():
    # Planted: a language whose directory has an adapter but no table and no
    # parent. It must resolve to None (loud), not to the adapter (zero rows).
    with tempfile.TemporaryDirectory() as tmp:
        lang_dir = Path(tmp) / "zyzzyva"
        lang_dir.mkdir()
        (lang_dir / "zyzzyva_adapter.cpp").write_text("// no declarations here\n")
        saved = audit_leaf_text_gaps.LANGUAGES_DIR
        audit_leaf_text_gaps.LANGUAGES_DIR = Path(tmp)
        try:
            source = resolve_config_source("zyzzyva")
        finally:
            audit_leaf_text_gaps.LANGUAGES_DIR = saved
    assert source is None, f"an adapter with no DEF_TYPE entry resolved to {source}"


def test_inline_adapter_tables_still_resolve():
    # The second convention must keep working: sql declares its table inline.
    source = resolve_config_source("sql")
    assert source is not None and source.name == "sql_adapter.cpp", f"sql resolved to {source}"
    assert entry_count(source) > 0, "sql's inline table parsed to zero entries"


def test_audit_measures_tsx():
    # The end-to-end symptom: the audit's tsx row reported 0 declarations.
    out = io.StringIO()
    saved_argv = sys.argv
    sys.argv = ["audit_unreachable_declarations.py", "--language", "tsx"]
    try:
        with contextlib.redirect_stdout(out):
            audit_unreachable_declarations.main()
    finally:
        sys.argv = saved_argv
    match = re.search(r"^tsx\s+(\d+)\s+(\d+)", out.getvalue(), re.M)
    assert match, f"no tsx row in the audit output:\n{out.getvalue()}"
    assert int(match.group(1)) > 0, f"the audit still reports tsx with 0 declarations:\n{match.group(0)}"


def main():
    cases = [v for k, v in sorted(globals().items()) if k.startswith("test_") and callable(v)]
    failed = 0
    for case in cases:
        try:
            case()
            print(f"ok   {case.__name__}")
        except Exception:
            failed += 1
            print(f"FAIL {case.__name__}")
            traceback.print_exc(limit=1)
    print(f"{len(cases) - failed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
