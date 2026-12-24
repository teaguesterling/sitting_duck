# 046 — C++ selector engine for `ast_select_from`

**Status:** In progress. Phase 1 (1a and 1b) and phase 2a are implemented. This file is the single spec. Issue: #160.
**Related:** #89 (silent empties), #117 (attributes from source columns),
duckdb/duckdb#26036 (planning cost grows super-linearly with statement size),
043 (diagnosis), bugs/040.

**M** = measured. **I** = inferred.

## 0. Decision

Write `ast_select_from` as a C++ table function with a `bind_replace` callback.
At bind time it parses the selector once (same tree-sitter css grammar), runs
validations 1-14, and returns **the macro's own SQL, specialised to that one
selector**. The selector relations become constants. Every block whose feature
the selector does not use becomes its empty stub. DuckDB plans and runs that
small query.

We **specialise the macro text. We do not re-derive it.** Row semantics stay in
SQL, and the existing tests stay the specification.

Expected cost per call (I): under 0.05 s for `.fn`, under 0.15 s for the
selector shapes duckeye sends, under 0.3 s for the heaviest pseudo-class path.
Today: 0.98-1.0 s on the release shell (M).

## 1. Why

`ast_select_from` is one SQL macro of about 2,600 lines. DuckDB plans all of it on
every call. The planning is the cost, not the execution:

| Phase (`.fn`, 1,000-node table, own release build) | Seconds (M) |
|---|---|
| parser | 0.0001 |
| planner | 0.093 |
| optimizer | 0.979 |
| physical planner | 0.020 |
| query total | 1.243 |

- The plan holds about 2,300 operators (M).
- No single block holds the time. The 16 validation CTEs together cost 0.43 s
  (M). Removing every block but the simple type, `#id` and `.class` filters
  leaves 0.24 s (M).
- `PREPARE` does not help: each `EXECUTE` plans again (M).
- Table size and selector shape change the time by under 0.1 s (M).

A plain filter query on the same table plans and runs in 0.001-0.002 s (M).

## 2. Approach and rejected routes

| Route | Per call | Verdict |
|---|---|---|
| **A. `bind_replace` + specialised macro SQL** | `.fn` ≤ 0.05 s; duckeye shapes ≤ 0.15 s; pseudo-class path ≤ 0.3 s (I) | **Chosen.** Execution stays in DuckDB: parallelism, spill and `ORDER BY` come free. |
| B. Native executor (C++ operator) | about 0.01-0.03 s (I) | A later backend, not part of #160. About twice the code (I). It must rebuild the pseudo-class hit sets and cannot call the semantic predicates without re-implementing them. |
| C. Fix the plan shape in SQL | at least 0.34 s (M floor) | Every arm is still planned. `PRAGMA disable_optimizer` on the whole macro gives 0.34 s, so no SQL-only change reaches the target. |
| D. Caller sets `disabled_optimizers` | 0.51 s (M) | Per connection. It needs no sitting_duck change. It is the caller's choice. |

A Phase 0 spike measured route A with four hand-written selectors on DuckDB
v2.0.1 and on the v2.0 development line: `.fn` 0.006 s, `.fn:is-called` 0.014 s,
against 1.3 s for the macro, with equal rows and columns (M). `bind_replace` is
the mechanism DuckDB's own `query_table` uses
(`duckdb/src/function/table/query_function.cpp`). `core/ast_copy_function.cpp`
already parses generated SQL with `Parser::ParseQuery` behind version shims.

### Stub rule

Each macro block has a feature trigger and an empty stub. The cost bisect used
these stubs and kept the rows equal (M). The generator emits the real block when
the selector uses the feature, and the stub when it does not. A block that is
copied cannot drift from the macro.

### Front end that a native executor can reuse

`SelectorModel` holds the parsed selector as plain C++ data, with no SQL text.
The SQL generator is one backend that reads it. A native executor would be a
second backend over the same parse and validations. **Nothing in the parser or the
validations may emit SQL.**

## 3. Components

| Component | What it is |
|---|---|
| `SelectorModel` | The selector relations as plain C++ data. They mirror the macro's `sel_*` relations and the relations derived from them (root, combinator steps, simple filters, pseudo-classes, attribute conditions, list items). |
| Selector parser | Parses the selector with the same tree-sitter css grammar and builds the `SelectorModel`. |
| Validations 1-14 | The macro's guard checks, run in C++ on the model. They raise at bind time. |
| SQL generator | Reads the model and the macro text. Emits the specialised SQL. |
| `ast_select_from` | The table function with `bind_replace`. |
| `ast_select_from_legacy` | The old macro, kept and undocumented until the removal release. |
| Unguarded macro | Generated at build time from the same macro file, by replacing `selector_guard` with checks 15-16 only. One source, no second copy. |

Checks 15-16 (peek column, call-name binding) read data, not the selector. They
stay as SQL guards, cross-joined into every generated query that needs them
(#89).

### Contract for the user

- The source and the selector are constants. The one column-valued caller,
  `ast_select_rules`, is disabled. A column-valued argument gets a clear error.
- A malformed selector raises at **bind time**: `EXPLAIN` and `PREPARE` raise.
  Before, they succeeded and the query raised on execution.
- The error text does not change, and keeps the prefix
  `Invalid Input Error: ast_select: ...`. DuckDB adds a `LINE 1:` context block
  to a bind-time error (M, spike).

### Debug functions for parity

| Function | What it does |
|---|---|
| `ast_selector_model(selector)` | Table macro. Returns the macro's own model relations for one selector, in one long table: `relation VARCHAR`, `row_text VARCHAR`. `row_text` is the row cast to VARCHAR, because the build has no JSON extension. The CTE text is copied from `css_selectors.sql` by `scripts/gen_selector_model_macro.py`, not re-written. |
| `ast_selector_model_cpp(selector)` | The same shape, built by the C++ parser. |

Both are undocumented for users. They exist so that a difference names the
relation, not only a wrong output row.

## 4. Acceptance

1. **Model parity.** For every selector string in `test/sql`, the C++ model
   equals the macro model, relation by relation.
2. **Row parity.** Every existing selector test passes unchanged. The suite is
   the specification. It is thin for `:match`, `:precedes` and `:follows` (one
   line each, M), so a differential harness (old macro against the generated
   query, `EXCEPT` both ways) covers them.
3. **Error text.** Messages stay byte-identical. Only the timing moves to bind
   time.
4. **Cost.** `.fn` ≤ 0.05 s, duckeye shapes ≤ 0.15 s, pseudo-class path ≤ 0.3 s on
   every DuckDB line CI builds.
5. **Canary.** `css_selectors_multilang.test` runs in comparable time on the lines
   CI builds, and the v2.0 canary drops `skip_tests`.
6. **Source shapes.** A table, a CTE name, the `ast_select` wrapper source and the
   `ast_patch` source all resolve (M for the spike).

## 5. Phases

duckeye is the first user that waits. Every document `-Q` adds a descendant
combinator, and its documents teach pseudo-classes and attributes. So the
descendant combinator, attributes and the row-local pseudo-classes come first.

| Phase | Content | User sees |
|---|---|---|
| 0 | Spike. Done. | Nothing. |
| 1a | The spec, the C++ parser, `SelectorModel`, `ast_selector_model`, `ast_selector_model_cpp`, and the model parity test. The model is defined only for selectors that pass validations 1-14: it is undefined for selectors that fail them, and 1b must reject each of these at bind time: `.fn[`, `.a::`, `[a="`, `,,,`, `> > >`, `::::`, and `.fn:nth-child(99999999999999999999)`. | Nothing. |
| 1b | Done. Validations 1-14 in C++ (`core/selector_validation.cpp`). The generated unguarded macro (`core/sql_macros/select_unguarded.sql`). `ast_select_from` is a `bind_replace` table function. About 0.4 s less on every selector (M, below). Bind-time errors. |
| 2a | Done. The specialising SQL generator (`core/select_specialise.cpp`) for a type, `#id`, `.class` and lists of them: duckeye shapes 1, 2, 6 and 7. The macro blocks it copies and the block map come from `css_selectors.sql` (`scripts/gen_select_blocks.py`). Every other selector runs the unguarded macro. | `.fn` 0.84 s to 0.02 s (M, below). |
| 2b | Descendant and `>` combinators, `:has`, `:not`, attributes and row-local pseudo-classes: duckeye shapes 3, 4, 5, 8, 9 and 10. | duckeye `-Q` near the floor. |
| 3 | `~` and `+` combinators, the pseudo-class hit-set group, `:nth-*`. | |
| 4 | Pseudo-elements, custom predicates. The unguarded macro has no caller. | Everything fast. |
| 5 | Remove the legacy and unguarded macros one release later. Drop `skip_tests`. | |

Release after phase 1 and after phase 2. Phases 3-4 may batch.

Before phase 2 starts, the duckeye project lists the selector shapes it emits.
That list fixes phase 2.

#117 (attributes from the source's columns) and the lint that shares the parser
follow phase 2 and phase 1, each as its own change.

### Phase 1b: what shipped, and what changed for users

**Components.** `core/selector_validation.cpp` holds checks 1-14, one function per macro CTE, in the order of
`selector_guard`. The messages are copied from the macro. `core/ast_select_from_function.cpp` is the table
function: parse, check, then `SELECT * FROM ast_select_from_unguarded(source, selector)` through
`bind_replace`. `scripts/gen_select_unguarded_macro.py` cuts the unguarded macro out of `css_selectors.sql`
(selector_guard replaced by checks 15-16). CI fails if the generated file is out of date, the same way as for
`selector_model.sql`. The old macro is `ast_select_from_legacy`: internal, kept until phase 5.

**Behaviour changes (for the release notes).**

| Before | Now |
|---|---|
| A malformed selector raised when the query ran. `EXPLAIN` and `PREPARE` succeeded. | It raises at bind time, so `EXPLAIN` and `PREPARE` raise. The message line is the same. DuckDB adds a `LINE 1:` block to a bind-time error. |
| The selector and the source could be column values (lateral). | Constants only. A column gives DuckDB's `does not support lateral join column parameters` error. |
| `PREPARE p AS ... ast_select_from('t', $1)` worked. | It still works: DuckDB binds the parameter before the function runs, and `EXECUTE p('.fn[')` raises. |
| A NULL selector or source returned 0 rows. | It raises `ast_select: the source and the selector must not be NULL.` |
| An `:nth-*()` integer or coefficient above INT32 raised a CAST error at execution. | The same text, at bind time. |

NULL is outside the model: `ast_selector_model_cpp(NULL)` returns 0 rows, and `ast_selector_model(NULL)` returns 5
all-NULL rows. The two are not compared for NULL. `ast_select_from` never reaches the model with NULL.

The seven inputs that 1a listed (`.fn[`, `.a::`, `[a="`, `,,,`, `> > >`, `::::`, the INT32 overflow) already raised
in the macro: six raise check 1, and the overflow raises a CAST error. Only NULL returned 0 rows.

**Measured (M).** Release build, 8 CPUs, median of 5 after one warm-up call, `sample_app.py` first 1,000
nodes. Rows (md5) and `DESCRIBE` are equal for each selector.

| Selector | Rows | Legacy macro (s) | `ast_select_from` (s) |
|---|---|---|---|
| `.fn` | 19 | 1.328 | 0.862 |
| `.class .fn` | 15 | 1.361 | 0.892 |
| `.fn:has(.call)` | 16 | 1.344 | 0.866 |
| `.fn:is-called` | 8 | 1.295 | 0.864 |
| `.func` (duckeye 6) | 19 | 1.268 | 0.863 |
| `.class#Config` (duckeye 7) | 1 | 1.331 | 0.867 |
| `function_definition#load` (duckeye 2) | 1 | 1.339 | 0.902 |
| `class_definition .call#open` (duckeye 5) | 1 | 1.312 | 0.887 |

The gain is about 0.4 s per call, as the design expected for phase 1. The phase 2 targets (`.fn` at most 0.05 s) need the
specialisation. The unguarded macro still holds every block, so DuckDB still plans all of them.

### Phase 2a: what shipped

`ast_select_from` now builds the SQL itself for a type, `#id` or `.class` selector, or a list of them. The query is the
macro's own text: `ast`, the `matched_base` simple or list arm, `matched_in_doc`, `matched` and the last SELECT are copied; the
selector relations (`sel_props`, `list_filters`, `simple_class`, `simple_id`) are constants from the `SelectorModel`; `pseudo_classes`,
`pseudo_element` and the `:has`, `:not` and attribute relations are empty stubs with the block's columns; `matched_raw` is a
pass-through. Anything else gives `false` from `IsSimpleSelector` and runs `ast_select_from_unguarded`, as in 1b.

- **Block map.** `scripts/gen_select_blocks.py` writes `core/include/select_blocks_gen.hpp`: the copied block text, the stub
  columns, and one row per macro block (role and trigger). CI runs it with `--check`. The C++ holds no block body.
- **Data checks.** Check 16 (a call class with a `#name`) is kept in the generated query. Check 15 needs a `[peek]` attribute, which
  is outside 2a: the selector falls back and the macro raises. A new data check in the legacy guard reaches
  `select_unguarded.sql` (F2) and fails `gen_select_blocks.py` until the specialiser knows its trigger.
- **Debug function.** `ast_select_from_sql(source, selector)` returns the specialised SQL, or an empty string for a fallback.
- **Parity.** `scripts/select_parity.py` compares rows (md5 of the ordered rows) and `DESCRIBE` of `ast_select_from` and
  `ast_select_from_unguarded` for every corpus selector. 587 selectors, on `sample_app.py` (1,246 nodes) and on a 105,040-node table of
  7 languages and 75 files: 108 specialised and equal, 375 fall back (equal by construction), 104 raise (checks 1-14, not compared), 0 differ (M).
- **F4 found a model bug.** Adding the valid selectors of `ast_select_from_bind.test` to the corpus showed that the 1a model saturated the
  offset of `.fn:nth-child(2n+99999999999)`; the macro gives 0 (TRY_CAST). Fixed in `ParseNth`.

Timing (release build, 8 threads, median of 5 after one warm-up; rows and `DESCRIBE` equal on all 14 pairs) (M):

| Selector | t_1000 main (s) | t_1000 2a (s) | 112,092-node table main (s) | 112,092-node table 2a (s) |
|---|---|---|---|---|
| `.fn` | 0.839 | 0.020 | 1.059 | 0.032 |
| `.class` | 0.859 | 0.017 | 0.978 | 0.028 |
| `.func#process` | 0.810 | 0.016 | 0.981 | 0.026 |
| `heading` | 0.855 | 0.019 | 0.944 | 0.022 |
| `heading#install` | 0.842 | 0.016 | 0.955 | 0.024 |
| `.fn, .class` | 0.845 | 0.029 | 1.003 | 0.117 |
| `.class .fn` (fallback) | 0.862 | 0.847 | 1.004 | 0.979 |

The phase 2 target (`.fn` at most 0.05 s) is met on both inputs. A `.call#name` selector costs 0.23 s on a 278,643-node table, against 0.03 s
for `.call`: check 16 scans the source (M).

## 6. Risks

1. **Model drift** in the one re-derived part: the selector model. Net: model
   parity per relation (acceptance 1), then row parity.
2. **Dropped data guards** (#89 silent empties). Checks 15-16 cross-join into
   every generated query that needs them. The harness holds dirty-source cases.
3. **DuckDB API churn.** All DuckDB node handling stays in one file. The output is
   SQL text, not bound plans. CI builds every line from phase 0.
4. **`ast_selector_for` drift.** It mirrors the matching in SQL. It is not part of
   this work.

## 7. Not in scope

- A native executor. The front end keeps the door open (section 2). The work
  itself is a later backend.
- Any change to selector semantics. Behaviour that the tests pin does not change
  in this work.
- Upstream issues for the DuckDB planning cost. duckdb/duckdb#26036 already
  reports the symptom.
