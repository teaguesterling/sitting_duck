# CSS Selectors for AST Querying

Query AST nodes using CSS selector syntax. If you know CSS, you already know how to query code structure.

```sql
-- Functions that call execute() but have no try block
SELECT name, start_line
FROM ast_select('src/**/*.py',
    '.func:has(.call#execute):not(:has(try_statement))');
```

## How It Works

`ast_select` parses your CSS selector using Sitting Duck's own tree-sitter CSS grammar, then translates the parsed selector AST into SQL conditions against your source code's AST. No string parsing — the CSS grammar does the heavy lifting.

Type selectors come in two forms — `.semantic` (cross-language aliases) and tree-sitter node types (language-specific, matched **exactly**; use `[type^=X]` for prefix matching). See [Node Type Selectors](node-type-selectors.md) for details.

Semantic types provide ~80 aliases like `.func`, `.if`, `.loop` that work identically across all 28 languages. See [Semantic Type Aliases](semantic-aliases.md) for the full table.

## `#name` — Name Filter

Match nodes by their identifier name:

```sql
-- The function named "main"
SELECT * FROM ast_select('src/*.py', 'function_definition#main');

-- Calls to "execute"
SELECT * FROM ast_select('src/*.py', '.call#execute');

-- Combine with :has
SELECT * FROM ast_select('src/*.py', '.func:has(.call#execute)');
```

## Combinators

Each side of a combinator is one **step**, and a step can combine a node type, a
semantic alias and a `#name`:

```sql
-- Methods of the UserService class: alias steps, #name on the outer step
SELECT name FROM ast_select('src/**/*.py', '.class#UserService .func');
```

Modifiers written after the last step (`#name`, `[attr]`, `:has(...)`) constrain
that last step: `class_definition function_definition#__init__` selects the
`__init__` methods.

> **Two steps.** Combinators currently take exactly two steps. Chains such as `A B C` or `A > B > C`, and `[attr]` or `:pseudo` filters on the *first* step (`A[name=x] B`), raise an error instead of silently matching nothing ([#127](https://github.com/teaguesterling/sitting_duck/issues/127)). Express deeper structure with `:has()`, or chain `ast_select` calls.


### `A B` — Descendant

B is anywhere inside A (any depth):

```sql
-- Methods inside a class body
SELECT name FROM ast_select('src/*.js', 'class_body method_definition');

-- Return statements inside functions
SELECT name FROM ast_select('src/*.py', 'function_definition return_statement');
```

### `A > B` — Direct Child

B is an immediate child of A:

```sql
-- Methods directly inside a class body (not nested deeper)
SELECT name FROM ast_select('src/*.js', 'class_body > method_definition');
```

### `A ~ B` — General Sibling

B appears after A as a sibling (same parent):

```sql
-- Class definitions that follow an import statement
SELECT name FROM ast_select('src/*.py', 'import_statement ~ class_definition');
```

### `A + B` — Adjacent Sibling

B immediately follows A (next sibling):

```sql
-- Statements immediately after an import
SELECT name FROM ast_select('src/*.py', 'import_statement + expression_statement');
```

## Compound Selectors

All pseudo-classes compose freely:

```sql
-- Functions that call execute() but have no error handling
SELECT name, start_line
FROM ast_select('src/*.py',
    '.func:has(.call#execute):not(:has(try_statement))');

-- Named definitions that are scope boundaries
SELECT name, type FROM ast_select('src/*.py', ':named:definition:is-scope');

-- First function in each scope that has a return
SELECT name FROM ast_select('src/*.py',
    'function_definition:first-child:has(return_statement)');

-- Return statements in scope of functions that follow a class
SELECT peek FROM ast_select('src/*.py',
    'return_statement:in-scope(function_definition):follows(class_definition)');

-- Dead code: exported but never referenced
SELECT name FROM ast_select('src/*.py', ':exported:not(:is-referenced)');

-- Navigate: who calls this function?
SELECT name FROM ast_select('src/*.py', '.func#validate::callers');

-- Navigate: what class contains this method?
SELECT name FROM ast_select('src/*.py', '.func#validate::parent-definition');
```

## Comparison with Other Tools

### vs `ast_has` / `ast_not_has`

`ast_select` composes the same operations in a single string:

```sql
-- These are equivalent:
SELECT name FROM ast_select('src/*.py',
    '.func:has(.call#execute):not(:has(try_statement))');

SELECT h.name
FROM ast_has('src/*.py', 'function_definition', 'call', 'execute') h
WHERE NOT EXISTS (
    SELECT 1 FROM ast_has('src/*.py', 'function_definition', 'try_statement') t
    WHERE t.node_id = h.node_id
);
```

### vs `ast_match`

| Need | Tool |
|------|------|
| "Find functions containing X" | `ast_select` |
| "Extract the return value from functions" | `ast_match` |
| "Find functions with X but not Y" | `ast_select` |
| "Capture both function name and its arguments" | `ast_match` |
| Cross-language structural queries | `ast_select` with `.semantic` |
| Pattern-by-example code search | `ast_match` with wildcards |

### vs grep

`ast_select` answers questions grep cannot:

```sql
-- "Functions that DON'T contain X" — grep can't express absence within scope
SELECT name FROM ast_select('src/*.py', '.func:not(:has(return_statement))');

-- "Functions with X but not Y" — grep can't intersect over scope boundaries
SELECT name FROM ast_select('src/*.py', '.func:has(for_statement):not(:has(try_statement))');
```

## Custom Pseudo-Classes

Define your own pseudo-classes and use them in selectors:

```sql
-- Define a predicate
CREATE MACRO ast_selector_predicate_is_test(node, arg) AS (
    node.name IS NOT NULL AND starts_with(node.name, 'test_')
);

-- Use it like any built-in pseudo-class
SELECT name FROM ast_select('src/*.py', '.func:is_test');
SELECT name FROM ast_select('src/*.py', '.func:not(:is_test):has(return_statement)');
```

For dynamic dispatch, install `func_apply` and run `PRAGMA sitting_duck_enable_dynamic_predicates`. You can also override `ast_dispatch_predicate` directly for a static set of predicates without any dependencies. See [Custom Predicates](css-pseudo-classes.md#custom-predicates) for full details.

## Performance

On 834K AST nodes (2,468 Python files from Rosettacode):

| Query | Time |
|---|---|
| `function_definition:has(return_statement)` | 4.4s |
| Compound `:has` + `:not(:has)` | 4.2s |
| Equivalent `ast_has` | 3.3s |

The ~30% overhead is the CSS selector parsing and CTE dispatch. On smaller codebases (58K nodes), queries return in ~120ms.

Parallel parsing (8 threads) provides 4.9x speedup on medium datasets.

## API Reference

```sql
ast_select(source, selector, language := NULL, peek := NULL)
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `source` | VARCHAR | File path, glob pattern, or array of paths |
| `selector` | VARCHAR | CSS selector string |
| `language` | VARCHAR | Optional language override (auto-detected) |
| `peek` | VARCHAR | Optional `peek` level, forwarded to `read_ast()` (v1.18.1+) |

Returns the same columns as `read_ast()`.

#### The `peek` column is empty unless you ask for it

`ast_select` does not extract `peek` by default, so that column comes back NULL:

```sql
-- peek is NULL here
SELECT name, peek FROM ast_select('src/app.py', '.func');

-- peek carries each function's full text here
SELECT name, peek FROM ast_select('src/app.py', '.func', peek := 'full');
```

This is a cost choice, not an oversight. `peek` copies each node's source text,
so every ancestor of a match carries a copy of the matched region: measured over
27 C++ files (464 KB of source, 93,675 nodes), the extracted text totals 1.23 MB
at `peek := 'smart'` and 4.20 MB at `peek := 'full'` — about 9x the source. The
extraction time itself is not measurable above run-to-run noise, so the cost is
memory, and it grows with tree depth rather than file size.

Two things follow:

- **`peek := 'smart'` is not a cheap substitute for `'full'`.** It truncates to
  the first line, so it gives you a signature, not a body.
- **A `[peek...]` attribute filter still materializes `peek` by itself**, because
  such a filter would otherwise match nothing. An explicit `peek :=` wins over
  that, so passing `peek := 'none'` alongside a `[peek...]` filter raises an
  error with a re-parse hint rather than silently ignoring your argument.

### `ast_select_from` — Parse Once, Query Many (v1.7.4+)

For repeated queries against the same source, parse once into a table and then run selectors against the cached AST:

```sql
-- Parse once (expensive)
CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');

-- Query many times (cheap — no re-parsing)
SELECT * FROM ast_select_from('my_ast', '.func:has(return_statement)');
SELECT * FROM ast_select_from('my_ast', '.class:named');
SELECT * FROM ast_select_from('my_ast', 'class_definition function_definition');
```

```sql
ast_select_from(source, selector)
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `source` | VARCHAR | Name of a pre-parsed AST table (string) |
| `selector` | VARCHAR | CSS selector string |

Same output, same selector syntax. The only difference is the `source` parameter is a table name rather than a file path.

`ast_select_from` checks the selector in C++ when the query is bound, so `EXPLAIN` and `PREPARE` of a malformed selector raise. The `source` and the `selector` must be constants (a literal, or a prepared parameter): a column value raises an error. On large codebases, this amortizes the parse cost across queries — each subsequent `ast_select_from` call runs in ~1s instead of re-parsing from disk.

### `ast_selector_for` — Node to Selector

The reverse direction, like a browser's "Copy selector": given one node of a pre-parsed table, return selectors that select it, best first.

```sql
CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');

SELECT rank, selector, matches, is_unique
FROM ast_selector_for('my_ast', 'src/app.py', 309);
-- 1  .fn#fetch_all .call#execute                    1  true
-- 2  .call#execute[receiver="self"]                 1  true
-- 3  call#execute[file$="app.py"][line=42]          1  true
-- 4  .class#DatabaseConnection .call#execute        2  false
-- 5  call#execute                                   4  false
```

```sql
ast_selector_for(source, target_file, target_node_id)
```

| Column | Description |
|--------|-------------|
| `rank` | Exactly-one-match first, then fewest matches, then shortest |
| `selector` | A selector `ast_select_from` accepts |
| `strategy` | `class_name`, `type_name`, `receiver`, `in_function`, `in_class` or `location` |
| `matches` | How many nodes the selector selects in the same table |
| `is_unique` | `matches = 1` |

Candidates use the node's semantic class or type with its name, the call receiver, the nearest named enclosing function or class, and as a fallback its location (`[file$=…][line=…]`). Names that are not plain identifiers cannot be written as `#name` and are left out. A node that is not in the table raises an error.

### `ast_select_lint` — Check a Selector Before It Runs

`ast_select` does not check a node type against the grammar: a type that no node has matches nothing ([node type selectors](node-type-selectors.md#a-node-type-that-does-not-exist-matches-nothing)). So a typo looks like a true negative. `ast_select_lint` checks the selector itself, with no source, and returns one row per finding. It parses the selector with the same css grammar as the engine. It never changes what `ast_select` returns.

```sql
ast_select_lint(selector, language := NULL)
```

```sql
SELECT severity, code, text, start_column, end_column
FROM ast_select_lint('function_definition:not(function_defintion)', language := 'python');
-- warning  not-of-unknown     function_defintion  25  43
-- warning  unknown-node-type  function_defintion  25  43
```

**Zero rows means "no finding", not "valid".** The linter runs only the checks below.

| Column | Type | Description |
|--------|------|-------------|
| `severity` | VARCHAR | `error`: `ast_select` refuses the selector. `warning`: it runs, but probably not as meant. `info`: a check did not run, and why |
| `code` | VARCHAR | A stable id, from the table below |
| `message` | VARCHAR | One sentence, with the offending text quoted |
| `item_index` | INTEGER | Which item of a selector list (`A, B`) holds the finding, from 1 |
| `item` | VARCHAR | The text of that item |
| `text` | VARCHAR | The offending text, for example `zzz` in `:has(zzz)` |
| `start_column`, `end_column` | INTEGER | Where `text` is in the selector string, as byte offsets: 1-based, end exclusive, as `parse_ast(..., source := 'full')` gives them. They count bytes, not characters: in `.fn#café > zzz`, `zzz` starts at 13, not 12 |

| Code | Severity | Needs `language` | Finds |
|------|----------|:---:|-------|
| `syntax` | error | | The selector does not parse |
| `unknown-pseudo-class` | error | | A `:name` the engine does not know, and no `ast_selector_predicate_name` macro exists. `:scope` is retired |
| `unknown-pseudo-element` | error | | A `::name` the engine does not know |
| `unknown-attribute` | error | | An `[attribute]` the engine does not know |
| `unknown-class-alias` | error | | A `.class` that is neither an alias in `ast_semantic_aliases()` nor a semantic type name |
| `unsupported-form` | error | | A form the engine refuses: a combinator chain of more than two steps, an attribute or combinator in `:not()`, an attribute, pseudo-class or combinator in `:has()`, an `:nth-child()` argument that is not An+B, a selector as the argument of `:calls()` or `:called-by()`, a selector-list item that is not a type, `.class` or `#id` |
| `unknown-node-type` | warning | yes | A type that the language's grammar does not define (`ast_grammar_node_types(language)`) |
| `not-of-unknown` | warning | yes | That unknown type is a `:not()` argument, so the `:not()` excludes nothing |
| `class-alias-empty` | warning | yes | A `.class` that maps to no type of the language in `ast_type_map` |
| `no-type-list` | info | yes | The language has no grammar type list (`duckdb` wraps DuckDB's own parser), so types were not checked. Its item and column columns are NULL |

With `language := NULL`, only the checks with no language run. The language takes the same names and aliases as `read_ast`. For `html`, a type is not checked, because an element matches by its tag. The `:calls()` and `:called-by()` arguments and `::pseudo-element` names are names, not types, and are not checked as types.

`selector` and `language` must be constants: the linter calls `parse_ast`, a table function.

### Multi-Rule Dispatch (not available yet)

> **Not available.** Both macros raise an error that names the cause. They run `ast_select` once per rule through a `LATERAL` join, and DuckDB cannot bind a column-valued selector there (duckdb/duckdb#21890). Call `ast_select` once per rule instead. For rules whose selectors are plain type, `.class` or `#id` items, one selector list (`'A, B'`) answers them in one call (issue #330). The section below describes the intended shape.

For queries that contain **multiple CSS rules** — each with its own selector and declaration block — sitting_duck provides two macros that dispatch `ast_select` once per rule and tag the matches with per-rule metadata.

```sql
ast_select_rules(source, query, language := NULL)    -- flat: row per (rule, match)
ast_select_list(source, query, language := NULL)     -- nested: row per rule, matches as LIST
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `source` | VARCHAR | File path, glob pattern, or array of paths |
| `query` | VARCHAR | Multi-rule CSS query — each rule must include a declaration block (e.g., `'.fn { show: signature; }'`). Bare selectors should use `ast_select` instead. |
| `language` | VARCHAR | Optional language override (auto-detected) |

**Intended query shape:**

```sql
-- Flat form: one row per (rule, match) pair
SELECT rule_index, selector, declarations['show'], name
FROM ast_select_rules('src/**/*.py',
    '.func { show: signature; }
     #main { show: body; }
     .class#Config { show: outline; }');
```

Declarations are stored as `MAP(VARCHAR, VARCHAR)` where the value is the raw text span between `:` and `;` (trimmed). Consumers cast as needed, e.g., `declarations['depth']::INT`, `string_split(declarations['trace'], ',')`.

**Status**: The macros register successfully but any call currently crashes at bind time due to a DuckDB v1.5.1 planner regression ([duckdb/duckdb#21890](https://github.com/duckdb/duckdb/issues/21890)) in the optimizer's dependent-join flattening. The sitting_duck side is complete and will "just work" once the upstream fix lands. See `tracker/bugs/007-duckdb-correlated-macro-bind-error.md` for the minimal repro, workarounds, and resolution plan.

---

```sql
ast_type_map(language := NULL)
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `language` | VARCHAR | Optional: filter to one language |

Returns: `language`, `node_type`, `semantic_type`, `kind`, `name_role`, `is_scope`, `is_syntax`, `name_strategy`, `flags`.

### Scope Resolution Macros

```sql
ast_exports(source, language := NULL)    -- Module-level public definitions
ast_imports(source, language := NULL)    -- Imported names with source module
ast_resolve(source, language := NULL)    -- Reference → definition binding
```

`ast_resolve` walks the scope chain (`scope.current` → `scope.stack`) to find which definition each reference binds to:

```sql
SELECT ref_name, ref_line, def_line, def_type
FROM ast_resolve('src/main.py')
WHERE ref_name = 'config';
```

Cross-file resolution via import/export JOIN:

```sql
SELECT im.imported_name, ex.file_path, ex.type
FROM ast_imports('src/app.py') im
JOIN ast_exports('src/**/*.py') ex
  ON ex.name = im.imported_name
  AND ex.file_path LIKE '%' || im.source_module || '%';
```

### Call Graph Macros

```sql
ast_callees(source, language := NULL)   -- For each function, all calls within its scope
ast_callers(source, language := NULL)   -- For each call, the enclosing function
```

`ast_callees` returns one row per (function, call) pair. `ast_callers` returns one row per (call, enclosing function) pair. Both use scope resolution to handle nested functions correctly.

```sql
-- Full call graph
SELECT caller, callee, COUNT(*) as n
FROM ast_callees('src/**/*.py')
GROUP BY caller, callee ORDER BY n DESC;

-- Who calls validate?
SELECT caller, file_path FROM ast_callers('src/**/*.py') WHERE callee = 'validate';
```

Cross-file call graph with import resolution:

```sql
-- Combine call graph with imports to trace cross-module calls
SELECT c.caller, c.callee, c.file_path as caller_file, ex.file_path as callee_file
FROM ast_callees('src/**/*.py') c
JOIN ast_exports('src/**/*.py') ex ON ex.name = c.callee
WHERE c.file_path != ex.file_path;
```

---

## See Also

- [Node Type Selectors](node-type-selectors.md) — Three tiers of type specificity
- [Semantic Type Aliases](semantic-aliases.md) — Full alias table for `.semantic` selectors
- [Pseudo-Classes Reference](css-pseudo-classes.md) — All pseudo-classes by category
- [Attribute Selectors](css-attributes.md) — Query by name, modifier, annotation, and more
- [Tutorial](../tutorials/css-selectors.md) — Step-by-step walkthrough building up selectors
- [Examples / Cookbook](../how-to/selector-examples.md) — Practical recipes by use case
- [Structural Search](../how-to/structural-search.md) — Pattern matching with `ast_match` and wildcards
