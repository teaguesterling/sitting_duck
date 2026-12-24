#!/usr/bin/env python3
"""Collect every selector string literal that test/sql passes to a selector macro.

Writes test/data/selector_corpus.csv (one column, `selector`), one row per
distinct string, sorted. The model parity test (test/sql/ast_selector_model_parity.test)
reads it. Selectors that tests build at run time (concatenation, columns,
VALUES lists) are not literals and are not collected.

Run from the repository root: python3 scripts/collect_test_selectors.py
"""
import csv
import glob
import re
import sys

# macro name -> zero-based index of its selector argument
SELECTOR_ARG = {
    "ast_select": 1,
    "ast_select_from": 1,
    "ast_replace": 1,
    "ast_select_lint": 0,
}
# Tests whose selectors are invalid on purpose. The model is defined only for selectors that
# pass checks 1-14 (tracker/features/046), so the parity test must not read them.
SKIP_FILES = {"test/sql/ast_select_from_bind.test"}
# The valid selectors in those files. The test compares them with the legacy macro, so they go
# under model parity too (#160 phase 2a, F4). A selector that becomes invalid must leave this list:
# the parity test then fails on it.
VALID_IN_SKIPPED_FILES = [".fn", ".fn:has(.call)", ".fn:nth-child(2n+99999999999)", "* > .call"]
CALL = re.compile(r"\b(" + "|".join(SELECTOR_ARG) + r")\s*\(")


def read_literal(text, i):
    """text[i] is a quote. Return (value, index after the literal) or None."""
    assert text[i] == "'"
    out = []
    i += 1
    while i < len(text):
        if text[i] == "'":
            if text[i + 1 : i + 2] == "'":
                out.append("'")
                i += 2
                continue
            return "".join(out), i + 1
        out.append(text[i])
        i += 1
    return None


def split_args(text, i):
    """text[i] follows '('. Return [(raw_arg_text, literal_or_None)] up to the matching ')'."""
    args, depth, start = [], 1, i
    cur_literal = None
    while i < len(text) and depth > 0:
        c = text[i]
        if c == "'":
            lit = read_literal(text, i)
            if lit is None:
                return args
            if depth == 1 and text[start:i].strip() == "":
                cur_literal = lit[0]
            else:
                cur_literal = None
            i = lit[1]
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                args.append((text[start:i], cur_literal))
                return args
        elif c == "," and depth == 1:
            args.append((text[start:i], cur_literal))
            start, cur_literal = i + 1, None
        i += 1
    return args


def strip_comment_lines(text):
    return "\n".join("" if l.lstrip().startswith(("#", "--")) else l for l in text.split("\n"))


def main():
    found = set()
    for path in sorted(glob.glob("test/sql/**/*.test", recursive=True)):
        if path in SKIP_FILES:
            continue
        text = strip_comment_lines(open(path, encoding="utf-8", errors="replace").read())
        for m in CALL.finditer(text):
            args = split_args(text, m.end())
            idx = SELECTOR_ARG[m.group(1)]
            if idx < len(args):
                raw, lit = args[idx]
                # A literal is collected only when it is the whole argument.
                if lit is not None and raw.strip() == "'" + lit.replace("'", "''") + "'":
                    found.add(lit)
    found.update(VALID_IN_SKIPPED_FILES)
    with open("test/data/selector_corpus.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["selector"])
        for s in sorted(found):
            w.writerow([s])
    print(f"{len(found)} distinct selector literals", file=sys.stderr)


if __name__ == "__main__":
    main()
