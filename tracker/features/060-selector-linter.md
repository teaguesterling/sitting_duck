# 060 — A selector linter: `ast_select_lint(selector, language := NULL)`

**Status:** approved by Teague 2026-11-27 (D4); v1 implemented on `feat/selector-linter` (`core/sql_macros/css_selector_lint.sql`). Design text below as written, except section 2 (lead decisions). Measured on main `69284f1` (jobs 7563, 7595, 7605). Written by Lane B (Claude Opus),
2026-11-26, for sitting_duck-product-lead.
**Origin:** Teague's ruling on #313 (Secretary, pane %68, 2026-11-26T07:46:41Z),
verbatim: "Only note the unknown node type behaviour in the sitting_duck docs |
comment: Create a linter function with an optional language that the selector
is being linted for. It runs using parse_ast on the astcss with the css
language. If the css language lacks appropriate adapters to utilize the added
features like native name extraction, file and fix."
**Docs half of the ruling:** branch `docs/313-unknown-node-type`
(`docs/reference/node-type-selectors.md`, "A node type that does not exist
matches nothing").
**Dropped:** the #313 error fix `ec66956` and its red test `12aac65` (the test
expects an error, which is not the documented behaviour). Both stay on the
local branch `fix/313-unknown-node-type`, unpushed.

---

## 1. Why a linter and not an error

`ast_select` treats a type that no node has as "no match" (#313). That is
correct for a true negative and wrong for a typo, and the engine cannot tell
them apart at query time. Teague chose to keep the engine as it is and give
the user a separate check. The check runs before the query, or in an editor,
or in CI over a file of selectors. It never changes what `ast_select` returns.

## 2. The interface

```sql
SELECT * FROM ast_select_lint('function_defintion:not(zzz)', language := 'python');
```

| Column | Type | Meaning |
|---|---|---|
| `severity` | VARCHAR | `error` (the engine will refuse it), `warning` (it runs, but probably not as meant), `info` (a check that did not run, and why) |
| `code` | VARCHAR | stable id, for example `unknown-node-type` |
| `message` | VARCHAR | one sentence, with the offending text quoted |
| `item_index` | INTEGER | which item of a selector list (`A, B`) holds the finding, from 1 |
| `item` | VARCHAR | the text of that item |
| `text` | VARCHAR | the offending text itself, for example `zzz` in `:has(zzz)` |
| `start_column` | INTEGER | a 1-based byte offset, half-open, as `parse_ast` gives it: where the offending text starts in the selector string. It counts bytes, not characters: after a multi-byte character such as `é`, it is larger than the character position |
| `end_column` | INTEGER | the byte offset where it ends (exclusive) |

**Lead decisions (sitting_duck-product-lead, 2026-12-03):**

1. **Name and columns:** `ast_select_lint(selector, language := NULL)`, the
   six columns above plus `start_column` and `end_column`. This is Teague's
   "Approve, but add column positions first" (2026-11-27, D4). The positions
   come from `parse_ast(..., source := 'full')` (#383). A finding with no
   offending text (`no-type-list`) has NULL columns.
2. **`language` is one VARCHAR** in v1. No list of languages.

Gap G3 (section 6) is closed by #383: `parse_ast` at `source := 'full'`
gives columns and bytes. `parse_ast_list` still has none, so the linter calls
`parse_ast`, and its arguments must be constants.

Zero rows means "no finding", not "valid": the linter checks only the rules in
section 4. A table function keeps the same shape as the other `ast_*` table
functions.

`language` is optional, as Teague said:

- **NULL:** only checks that need no language (section 4, group A).
- **A language name (or alias, as in `read_ast`):** group A plus the
  language checks (group B).
- A list of languages (a mixed glob) is not in v1 (lead decision 2).

## 3. How it runs: the engine's own parse

The engine already parses every selector with the css grammar:
`core/sql_macros/css_selectors.sql:94`,
`SELECT * FROM parse_ast_list_table(selector, 'css')`, then typed views per
node type (`sel_tag_names`, `sel_class_names`, `sel_id_names`,
`sel_pseudo_classes`, `sel_arg_blocks`, ...). The linter reuses exactly this
parse, as Teague's ruling says. So the linter and the engine cannot disagree
about what the selector *is*.

Implementation shape (my recommendation): a SQL table macro in its own file,
`core/sql_macros/css_selector_lint.sql`, not a CTE inside `ast_select_from`.
The engine macro is ~52 KB and its planning cost is the known DuckDB 2.0 hot
path (tracker/bugs/040, #160); the linter must not add to it.

The checks that `ast_select_from` already raises (the `sel_props.validations_ok`
chain) should move into, or be shared with, the linter, so one rule has one
definition. That is a refactor of the engine, so it is phase 2 and needs its
own go.

## 4. The checks

### Group A: no language needed

| Code | Severity | Source of truth |
|---|---|---|
| `syntax` | error | an `ERROR` node in the parse of `selector || ' {}'`, plus the engine's whole-text check (`:1875`); see section 8, finding 1 |
| `unknown-pseudo-class` | error | the engine's pseudo-class list (`css_selectors.sql:961`) |
| `unknown-pseudo-element` | error | the engine's pseudo-element list (`:1417`, #89) |
| `unknown-attribute` | error | the engine's attribute list (`:1231`, #89) |
| `unsupported-form` | error | the forms the engine refuses today: combinator chains (#127), `:not(compound)` (`:1466`, #338), a selector argument to `:calls()` (#191), `:nth-child` forms (`:1450`) |
| `unknown-class-alias` | error | `ast_semantic_aliases()` (`:1309`, #188) |

Every group A rule mirrors an error the engine already raises (line numbers
in `core/sql_macros/css_selectors.sql` at `69284f1`). The value of group A is
that it reports all findings at once, without a source.

### Group B: with a language

| Code | Severity | Source of truth |
|---|---|---|
| `unknown-node-type` | warning | the grammar's symbol table, section 5 |
| `not-of-unknown` | warning | a `:not()` argument that `unknown-node-type` flags: it matches every candidate |
| `class-alias-empty` | warning | `.class` alias that maps to no type of that language in `ast_type_map` |

`unknown-node-type` is a warning, not an error: the engine runs it, and it
returns 0 rows.

## 5. The list of node types: `ast_type_map` is not enough

`ast_type_map` lists only types that a `.def` file configures. It lacks real
types in 20 of 28 builtin languages (measured 2026-11-26 against `test/data`;
for example Java `switch_block`, PHP `match`). A lint built on it would warn
about valid selectors.

The complete list is the grammar's symbol table. The dropped branch has a
function for it, `ast_grammar_node_types(language) -> VARCHAR[]`
(`core/ast_grammar_node_types_function.cpp` on `ec66956`): every symbol name,
named and anonymous, plus `ERROR`; NULL for `duckdb` and unknown names. It was
never built or tested. The linter needs it, so it is now its own change,
apart from the dropped engine change (the lead's decision, 2026-11-26):

- **Local branch** `feat/ast-grammar-node-types` (in
  `trees/fix-313-unknown-node-type`), from main `69284f1`. Nothing is pushed.
- **Red test first:** `8e680f8`, `test/sql/ast_grammar_node_types.test`.
- **Function:** ported from `ec66956` without the engine change. Green on build
  7332 (job 7606: "All tests passed (24 assertions in 1 test case)"); red on
  `69284f1` (job 7563: "ast_grammar_node_types does not exist"). Commit waits
  for the full suite (jobs 7607, 7608).

**It is a new public function, so it is part of what Teague approves with this
design.** Its contract:

| Call | Returns |
|---|---|
| `ast_grammar_node_types('python')` | sorted, distinct `VARCHAR[]`: every named and anonymous symbol, plus `ERROR` |
| `ast_grammar_node_types('py')` | the same as `'python'` (aliases as in `read_ast`) |
| `ast_grammar_node_types('sql')` | a list: `sql` is the tree-sitter-sql grammar |
| `ast_grammar_node_types('duckdb')` | NULL: DuckDB's own parser, no symbol table |
| an unknown name, or NULL | NULL, not an error |

Measured on build 7332 (`m060c.out`): `python` and `py` 265 types each,
`java` 320, `sql` 726, `css` 130, `html` 34; `duckdb`, `no_such_language`
and NULL give NULL.

`sql` and `duckdb` are two separate languages. A selector linted for `sql`
gets type checks. A selector linted for `duckdb` gets group A only.

**Why `duckdb` gives NULL, although it is a supported language.** Its adapter
does not parse with tree-sitter. It wraps DuckDB's own SQL parser and turns
that parse tree into `read_ast` rows (`core/language_adapter.cpp:1007` treats
it apart for the same reason). So there is no grammar symbol table to read.
NULL means "no list", not "no types". It is not an empty list, because an
empty list would make every type unknown.

**What the linter does for a `duckdb` selector:**

- It runs every group A check, as for any language.
- It skips `unknown-node-type`. It reports one `info` row,
  `no-type-list`: "node types are not checked for duckdb: it has no
  tree-sitter grammar". So a clean result does not look like a type check
  that passed.
- `class-alias-empty` still runs, because it reads `ast_type_map`, not the
  grammar.

**Gap: `ast_type_map('duckdb')` cannot stand in for the list.** Measured in
job 7605 on `69284f1`: `ast_type_map('duckdb')` has 0 rows, while
`read_ast('test/data/sql/*.sql', 'duckdb')` emits 17 distinct types
(`create_table`, `select_node`, `parse_error`, ...). The duckdb types exist
only in the adapter's C++ code. A duckdb list would need the adapter to
publish its own set: a possible follow-up, not in v1. Note that a duckdb
parse error is `parse_error`, not `ERROR`.

Two exceptions the list must handle (both pinned by the dropped red test):

- **HTML:** an element matches by its tag (`section#w`), and a tag is not a
  grammar symbol. With `language := 'html'`, a tag name is not linted as a type.
- **duckdb:** no tree-sitter grammar, so no type check (NULL list).

## 6. "If the css language lacks the adapters: file and fix"

The linter needs, for each css node, its text as `name`. The css native
extractor (`core/include/css_native_extractors.hpp:370-414`) sets a name for
`class_selector`/`class_name`, `id_selector`/`id_name`, `tag_name`,
`pseudo_class_selector`, `pseudo_element_selector`, `property_name`,
`identifier` and the value nodes.

The gaps, measured on `69284f1` (section 8). Each one becomes one issue, then
its fix. The issues go to DuckDB-division-lead as one reviewed set, not filed
by me.

| Gap | What is missing | Effect on the linter | Fix, where |
|---|---|---|---|
| G1 | `arguments` has an empty `name`; its text is only in `peek`, which `read_ast` truncates (an ~80-character peek ended in `...` in job 7324) | the linter cannot quote a long argument | css extractor: name an `arguments` node by its inner text |
| G2 | a pseudo-class name (`has`, `calls`, `nth-child`) comes back as a `class_name` child of `pseudo_class_selector`; the selector's own `name` is its whole text | the linter must find the name by position, as the engine does | css extractor: set `pseudo_class_selector.name` to the pseudo-class name |
| G3 | no column or byte positions: `parse_ast`/`parse_ast_list` emit `start_line`/`end_line` only (job 7563: 0 columns match `%column%` or `%byte%`) | no `start_column` in the findings | schema, not css: a decision for the lead, not a css issue |

Not gaps (the linter handles them):

- A `:calls()` / `:called-by()` argument and a `::parent` name both come back
  as `tag_name`. The linter skips them, as the engine does.
- A bare selector always parses under an `ERROR` node (section 8). The
  linter parses `selector || ' {}'`.

My reading, not Teague's words: "file and fix" means one issue per missing
css adapter feature, then a fix for each.

## 7. Not in scope

- Any change to what `ast_select` returns.
- Fix suggestions ("did you mean `function_definition`?"). Easy to add later
  from the same type list (edit distance); left out of v1.
- Linting a selector against a parsed table (the types the table holds).

## 8. Measured: css parse of the engine's extensions

All measured on a release build of `69284f1` (DuckDB v2.0.0-dev89782).
Scripts and outputs are in Lane B's scratch directory (not in the repo):
`cssprobe.sql`, `m313.out` (job 7563), `m060.sql`, `m060.out` (job 7595),
`m060b.out` (job 7605). The same css probe on `b3e585b` (job 7324) gave the
same rows.

**Finding 1, measured (job 7563, job 7595): a bare selector always parses
under an `ERROR` node.** `ast_select` passes the selector without a rule
body, so the css grammar recovers with `ERROR` at depth 1 for every
selector. A count of `ERROR` nodes is therefore not a syntax check. With
` {}` appended, 11 of 12 test selectors parse with no `ERROR`:

| Selector | `ERROR`, bare | `ERROR`, with ` {}` |
|---|---:|---:|
| `function_definition:has(zzz)` | 1 | 0 |
| `.call:calls(execute)` | 1 | 0 |
| `.func[signature^=int]` | 1 | 0 |
| `.call#execute[file$="app.py"][line=42]` | 1 | 0 |
| `.call::parent` | 1 | 0 |
| `li:nth-child(2n+1)` | 1 | 0 |
| `function_defintion:not(A + B)` | 1 | 0 |
| `a b c` | 1 | 0 |
| `.func:not(:is-referenced), x` | 1 | 0 |
| `module > :zzz(` (broken) | 1 | **1** |
| `[name=foo` (broken) | 1 | **0** |
| `::` (broken) | 1 | **0** |

So ` {}` separates valid from broken for one of the three broken selectors
only. tree-sitter recovers `[name=foo` and `::` without an `ERROR` node
(inferred: as MISSING tokens, which `read_ast` does not emit as rows).
The `syntax` check must therefore also use the engine's own whole-text
check (`css_selectors.sql:1875`, "unclosed bracket, stray token, or unknown
..."). It does not rely on `ERROR` alone.

**Finding 2, measured (job 7563): no column positions.** `DESCRIBE` of
`parse_ast('a{}', 'css')` has no column whose name matches `%column%` or
`%byte%`. That is gap G3.

**Finding 3, measured (job 7563): the names the linter reads.**

| Selector part | Node type | `name` |
|---|---|---|
| `function_definition` | `tag_name` | `function_definition` |
| `.func` | `class_selector` > `class_name` | `.func` > `func` |
| `#execute` | `id_name` | `execute` |
| `:has(...)` | `pseudo_class_selector` > `class_name` | whole text > `has` (G2) |
| `(zzz)` | `arguments` | empty (G1) |
| `zzz` in `:has(zzz)` | `tag_name` | `zzz` |
| `execute` in `:calls(execute)` | `tag_name` | `execute` (a name, not a type) |
| `::parent` | `pseudo_element_selector` > `tag_name` | `parent` (not a type) |
| `[signature^=int]` | `attribute_name`, `plain_value` | `signature`, `int` |
| `[file$="app.py"]` | `attribute_name`, `string_value` | `file`, `"app.py"` (quotes kept) |
| `A + B` in `:not()` | `adjacent_sibling_selector` | `A + B` |
| `2n+1` | `plain_value` | `2n+1` |
