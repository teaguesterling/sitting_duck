#!/usr/bin/env python3
"""Generate core/include/select_blocks_gen.hpp from css_selectors.sql.

The C++ table function ast_select_from specialises the selector macro for the simple
selectors (tracker/features/046, #160 phase 2a): it emits the macro's own SQL with the
selector relations as constants and every block the selector does not use as an empty
stub or left out. This script cuts the blocks it copies out of the legacy macro, so the
C++ holds no hand-copied block body, and it writes the block map: for each CTE of the
macro, what the specialiser does with it and which feature makes it needed.

Run from the repository root: python3 scripts/gen_select_blocks.py
`--check` exits 1 if the generated header is out of date.
"""
import re
import sys
from pathlib import Path

from gen_select_unguarded_macro import data_checks, legacy_body

OUT = Path("core/include/select_blocks_gen.hpp")
MAX_LITERAL = 15000  # MSVC refuses a string literal over about 16 KB

HEAD = re.compile(r"^( {4}| {8})(\w+)(?:\([^)]*\))? AS \(")

# Role of each block in the specialised SQL.
#   KEPT         copied from the macro text
#   CONSTANT     rebuilt from the SelectorModel as constants
#   STUB         an empty relation with the block's columns, where a kept block reads it
#   PASSTHROUGH  replaced by a pass-through when the selector has none of its features
#   DROPPED      not emitted: nothing the specialiser keeps reads it
# Anything not listed is DROPPED, or BIND_CHECK for checks 1-14.
ROLES = {
    "ast": ("KEPT", "always"),
    "matched_base": ("KEPT", "the simple arm, or the selector-list arm; combinator arms are left out"),
    "matched_raw": ("PASSTHROUGH", ":has, :not, attribute or pseudo-class filter (outside 2a: falls back)"),
    "matched_in_doc": ("KEPT", "always"),
    "matched": ("KEPT", "always"),
    "sel_props": ("CONSTANT", "always"),
    "simple_class": ("CONSTANT", "check 16 (.call#name)"),
    "simple_id": ("CONSTANT", "check 16 (.call#name)"),
    "list_filters": ("CONSTANT", "selector list"),
    "selector_guard": ("CONSTANT", "any data check is needed"),
    "call_name_binding_validation": ("KEPT", "check 16: a call class with a #name"),
    "peek_filter_validation": ("DROPPED", "check 15: a [peek] attribute (outside 2a: falls back)"),
    "pseudo_classes": ("STUB", "pseudo-class (outside 2a: falls back)"),
    "has_conditions": ("STUB", ":has (outside 2a: falls back)"),
    "not_has_conditions": ("STUB", ":not(:has) (outside 2a: falls back)"),
    "attr_conditions": ("STUB", "attribute (outside 2a: falls back)"),
    "pseudo_element": ("STUB", "pseudo-element (outside 2a: falls back)"),
}
# Columns of the stubs, as the model names them. A stub is `SELECT CAST(NULL AS type) AS col ... WHERE false`.
STUBS = {
    "pseudo_classes": [("pseudo_name", "VARCHAR"), ("pseudo_arg", "VARCHAR"), ("pseudo_arg_class", "VARCHAR"),
                       ("pseudo_arg_name", "VARCHAR"), ("pseudo_arg_plain", "VARCHAR"), ("has_arg_block", "BOOLEAN"),
                       ("negated", "BOOLEAN"), ("nth_arg", "VARCHAR"), ("nth_a", "BIGINT"), ("nth_b", "BIGINT"),
                       ("pc_id", "BIGINT")],
    "has_conditions": [("has_id", "BIGINT"), ("has_type", "VARCHAR"), ("has_name", "VARCHAR"),
                       ("has_class", "VARCHAR")],
    "not_has_conditions": [("not_id", "BIGINT"), ("not_has_type", "VARCHAR"), ("not_has_name", "VARCHAR"),
                           ("not_has_class", "VARCHAR")],
    "attr_conditions": [("attr_name", "VARCHAR"), ("attr_value", "VARCHAR"), ("attr_op", "VARCHAR"),
                        ("attr_value_esc", "VARCHAR")],
    "pseudo_element": [("element_name", "VARCHAR")],
}
# The data checks (guard section 5) the specialiser knows how to trigger. A new one in the legacy
# guard makes this script fail until it is listed here (or the selector falls back).
DATA_CHECK_TRIGGERS = {
    "peek_filter_validation": "attribute",  # needs [peek]: not in 2a, never emitted
    "call_name_binding_validation": "call_name",
}


def block(lines, name):
    """The lines of one CTE: from its head to the line that closes it at the same indent."""
    for i, line in enumerate(lines):
        m = HEAD.match(line)
        if m and m.group(2) == name:
            indent = m.group(1)
            for j in range(i + 1, len(lines)):
                if lines[j].startswith(indent + ")") and not lines[j].startswith(indent + " "):
                    return lines[i : j + 1]
            break
    raise SystemExit(f"css_selectors.sql: CTE {name} not found or not closed")


def literal(name, text):
    if len(text.encode()) > MAX_LITERAL:
        raise SystemExit(f"block {name} is too long for one string literal")
    return f'static const char *const {name} = R"SQLBLOCK({text})SQLBLOCK";\n'


def generate():
    body = legacy_body()
    lines = body.split("\n")
    names = []
    for line in lines:
        m = HEAD.match(line)
        if m and m.group(2) not in names:
            names.append(m.group(2))
    for want in ROLES:
        if want not in names:
            raise SystemExit(f"css_selectors.sql: block {want} of the block map is gone")

    out = [
        "// GENERATED by scripts/gen_select_blocks.py from css_selectors.sql.\n",
        "// Do not edit: change the script or the macro, then run the script.\n",
        "//\n",
        "// The macro blocks that the specialised ast_select_from copies, and the block map\n",
        "// (tracker/features/046, #160 phase 2a). core/select_specialise.cpp reads this header.\n",
        "#pragma once\n\nnamespace duckdb {\nnamespace select_blocks {\n\n",
    ]

    ast = "\n".join(block(lines, "ast")).strip()
    if ast.count("query_table(source)") != 1:
        raise SystemExit("the ast block must read the source once, as query_table(source)")
    out.append("//! `@SOURCE@` stands for the quoted source name.\n")
    out.append(literal("AST_BLOCK", ast.replace("query_table(source)", "query_table(@SOURCE@)").rstrip(",")))

    base = block(lines, "matched_base")
    arms, cur = [], []
    for line in base[1:-1]:
        if line.strip() == "UNION ALL":
            arms.append(cur)
            cur = []
        else:
            cur.append(line)
    arms.append(cur)
    if len(arms) != 6:
        raise SystemExit(f"matched_base: expected 6 arms (simple, list, 4 combinators), found {len(arms)}")
    out.append("//! matched_base arm 0: type, #id, .class. arm 1: selector list. Both read `sel_props` / `list_filters`.\n")
    out.append(literal("BASE_SIMPLE_ARM", "\n".join(arms[0]).strip()))
    out.append(literal("BASE_LIST_ARM", "\n".join(arms[1]).strip()))
    for name, const in (("matched_in_doc", "IN_DOC_BLOCK"), ("matched", "MATCHED_BLOCK")):
        out.append(literal(const, "\n".join(block(lines, name)).strip().rstrip(",")))

    props = "\n".join(block(lines, "sel_props"))
    cols = re.findall(r"\bas (\w+)\s*[,\n]", props, re.I)
    wanted = ["sel_type", "type_filter", "type_filter_like", "name_filter", "class_filter", "left_type",
              "left_type_like", "right_type", "right_type_like", "left_class", "left_id", "right_class", "right_id",
              "validations_ok", "has_nth_in_doc"]
    if cols != wanted:
        raise SystemExit(f"sel_props columns changed: {cols}")
    out.append("//! The columns of sel_props, in order. validations_ok and has_nth_in_doc are BOOLEAN, the rest VARCHAR.\n")
    out.append("static const char *const SEL_PROPS_COLUMNS[] = {" + ", ".join(f'"{c}"' for c in cols) + "};\n")

    # The macro's last SELECT: the type and name of the source are put back, the pseudo-element arms
    # route the rows. Only the first arm (plain matches) is kept; the rest are pseudo-element arms.
    start = next(i for i, l in enumerate(lines) if l.startswith("    SELECT * EXCLUDE (__src_type, __src_name)"))
    union = next(i for i in range(start, len(lines)) if lines[i].strip() == "UNION ALL")
    tail = lines[start:union] + [l for l in lines[union:] if l.strip() in (")", "ORDER BY file_path, node_id;")]
    if tail[-2].strip() != ")" or not tail[-1].strip().startswith("ORDER BY"):
        raise SystemExit("the macro's last SELECT changed shape")
    out.append(literal("TAIL_SELECT", "\n".join(tail).strip().rstrip(";")))

    checks = data_checks(body)
    for c in checks:
        if c not in DATA_CHECK_TRIGGERS:
            raise SystemExit(f"data check {c} of the legacy guard has no trigger in DATA_CHECK_TRIGGERS: "
                             "give it one, or make the specialiser fall back for selectors that need it")
    out.append("//! The legacy guard's data checks, in order (the unguarded macro keeps the same ones).\n")
    out.append("static const char *const DATA_CHECKS[] = {" + ", ".join(f'"{c}"' for c in checks) + "};\n")
    out.append(literal("CALL_NAME_BINDING_BLOCK", "\n".join(block(lines, "call_name_binding_validation")).strip().rstrip(",")))

    out.append("\n//! A stub: the block's name and its columns (name, type).\nstruct StubColumn {\n\tconst char *name;\n\tconst char *type;\n};\n")
    out.append("struct StubBlock {\n\tconst char *block;\n\tconst StubColumn *columns;\n\tint count;\n};\n")
    for stub, columns in STUBS.items():
        text = "\n".join(block(lines, stub))
        for col, _ in columns:
            if not re.search(rf"\b{col}\b", text):
                raise SystemExit(f"stub {stub}: column {col} is not in the macro block")
        out.append(f"static const StubColumn STUB_{stub.upper()}[] = {{" +
                   ", ".join(f'{{"{c}", "{t}"}}' for c, t in columns) + "};\n")
    out.append("static const StubBlock STUBS[] = {\n" + "".join(
        f'\t{{"{s}", STUB_{s.upper()}, {len(c)}}},\n' for s, c in STUBS.items()) + "};\n")

    out.append("\n//! Every block of the macro: its role in the specialised SQL, and the feature that makes it needed.\n")
    out.append("struct BlockRole {\n\tconst char *block;\n\tconst char *role;\n\tconst char *trigger;\n};\n")
    out.append("static const BlockRole BLOCK_MAP[] = {\n")
    for n in names:
        if n in ROLES:
            role, trigger = ROLES[n]
        elif n.endswith("_validation"):
            role, trigger = "BIND_CHECK", "checks 1-14 run in C++ at bind time"
        elif n.startswith("pe_"):
            role, trigger = "DROPPED", "pseudo-element (outside 2a: falls back)"
        else:
            role, trigger = "DROPPED", "selector analysis (a constant from the model) or a feature outside 2a"
        out.append(f'\t{{"{n}", "{role}", "{trigger}"}},\n')
    out.append("};\n\n} // namespace select_blocks\n} // namespace duckdb\n")
    return "".join(out)


if __name__ == "__main__":
    text = generate()
    if "--check" in sys.argv:
        sys.exit(0 if OUT.exists() and OUT.read_text(encoding="utf-8") == text else 1)
    OUT.write_text(text, encoding="utf-8")
    print(f"wrote {OUT}")
