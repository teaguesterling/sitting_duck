# Core Functions

Complete reference for Sitting Duck's main functions.

## `read_ast()`

Parse source code files and return AST data as a table.

### Signatures

```sql
-- Single file
read_ast(file_path VARCHAR) -> TABLE

-- Single file with language
read_ast(file_path VARCHAR, language VARCHAR) -> TABLE

-- File array
read_ast(file_patterns LIST(VARCHAR)) -> TABLE

-- File array with language
read_ast(file_patterns LIST(VARCHAR), language VARCHAR) -> TABLE
```

### Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `file_path` | VARCHAR | required | File path or glob pattern |
| `file_patterns` | LIST(VARCHAR) | required | Array of file paths or glob patterns |
| `language` | VARCHAR | `'auto'` | Language name or `'auto'` for detection. Positional (second argument) or named (`language := 'python'`), not both |
| `ignore_errors` | BOOLEAN | `false` | Continue on parse errors |
| `context` | VARCHAR | `'native'` | `'none'`, `'node_types_only'`, `'normalized'`, `'native'` |
| `source` | VARCHAR | `'lines'` | `'none'`, `'path'`, `'lines_only'`, `'lines'`, `'full'` |
| `structure` | VARCHAR | `'full'` | `'none'`, `'minimal'`, `'full'` |
| `peek` | ANY | `'smart'` | `'none'`, `'smart'`, `'full'`, or integer size |
| `peek_size` | INTEGER | `120` | Legacy. Alone, the peek is this many characters (since v1.21.0). Also sets the size for `peek_mode := 'custom'`, and overrides a numeric `peek` or `peek_mode` size. No effect beside a named level such as `'smart'`. Prefer `peek := '<n>'` |
| `peek_mode` | VARCHAR | `'smart'` | Legacy. `'none'`, `'smart'`, `'full'`, `'custom'`, or a numeric size such as `'200'`; any of these with `'+schema'` appended. Overrides `peek`. Prefer `peek` |
| `batch_size` | INTEGER | - | Batch size for streaming |

### Output Schema

| Column | Type | Description |
|--------|------|-------------|
| `node_id` | BIGINT | Unique node identifier |
| `type` | VARCHAR | Tree-sitter AST node type |
| `semantic_type` | SEMANTIC_TYPE | Universal semantic category |
| `flags` | UTINYINT | Node property flags |
| `name` | VARCHAR | Extracted identifier name |
| `signature_type` | VARCHAR | Type/return type information |
| `parameters` | STRUCT[] | Function parameters (name and type) |
| `modifiers` | VARCHAR[] | Access modifiers and keywords |
| `annotations` | VARCHAR | Decorator/annotation text |
| `receiver` | VARCHAR | Call receiver: the object a method is invoked on (#86) |
| `qualified_name` | LIST&lt;STRUCT&gt; | Scope path as segment list of `{semantic_type, name, index}`. Use `ast_qualified_name_as_string()` to render as `C[User] F[__init__]` for display. See [Output Schema](output-schema.md#qualified_name) for full details. |
| `scope` | STRUCT | Scope info bundle: `{current, function, class, module, stack}`. `current` is the nearest enclosing scope's node_id; `function`/`class`/`module` are precomputed shortcuts to the nearest ancestor of that kind (so `a.scope.function` gives "what function is this inside?" as a single field read, no range join needed). `stack` is a typed `LIST<STRUCT<id, kind SEMANTIC_TYPE>>` populated only on scope boundary nodes. See [Scope structure](#scope-structure) below. |
| `file_path` | VARCHAR | Source file path |
| `language` | VARCHAR | Detected language |
| `start_line` | UINTEGER | Starting line (1-based) |
| `end_line` | UINTEGER | Ending line (1-based) |
| `start_column` | UINTEGER | Starting column, 1-based (**only with `source := 'full'`**) |
| `end_column` | UINTEGER | Ending column, 1-based (**only with `source := 'full'`**) |
| `start_byte` | UINTEGER | Byte offset of the first byte, 0-based (**only with `source := 'full'`**) |
| `end_byte` | UINTEGER | Byte offset one past the last byte, 0-based exclusive (**only with `source := 'full'`**) |
| `parent_id` | BIGINT | Parent node ID (NULL for root) |
| `depth` | UINTEGER | Tree depth (0 for root) |
| `sibling_index` | INTEGER | Position among siblings |
| `children_count` | UINTEGER | Direct children count |
| `descendant_count` | UINTEGER | Total descendants |
| `peek` | VARCHAR | Source code snippet |

### Scope structure

The `scope` column is a STRUCT with five fields, letting common scope
questions resolve to a single field read instead of a range join:

```
scope: STRUCT<
    current   BIGINT,   -- every node: nearest enclosing scope's node_id
    function  BIGINT,   -- every node: nearest function ancestor's node_id
    class     BIGINT,   -- every node: nearest class/struct/trait ancestor
    module    BIGINT,   -- every node: nearest module/namespace ancestor
    stack     LIST<STRUCT<id BIGINT, kind SEMANTIC_TYPE>>
                        -- scope nodes only: full ancestor chain with kinds
>
```

Common access patterns:

```sql
-- "what function is this inside?"
SELECT name FROM nodes WHERE scope.function = <target_function_node_id>;

-- "all module-level definitions"
SELECT * FROM nodes WHERE scope.current IS NULL OR scope.current <= 0;

-- "all calls inside any try block (kind-filtered scope walk)"
SELECT * FROM nodes c
WHERE c.semantic_type = 'COMPUTATION_CALL'
  AND list_filter(c.scope.stack, s -> s.kind = 'ERROR_TRY') != [];
```

Replaces the pre-v1.7.4 `scope_id` and `scope_stack` columns:
- `scope_id` → `scope.current`
- `scope_stack` → `scope.stack` (now typed; project `.id` for the scalar node_id)

See [Output Schema](output-schema.md) for detailed column documentation and parameter effects.

### Examples

```sql
-- Basic usage
SELECT * FROM read_ast('main.py');

-- With language override
SELECT * FROM read_ast('script.txt', 'python');

-- Multiple files
SELECT * FROM read_ast(['src/**/*.py', 'lib/**/*.js']);

-- With options
SELECT * FROM read_ast(
    'src/**/*.py',
    context := 'native',
    ignore_errors := true,
    peek := 200
);
```

### `read_ast_flat()`

`read_ast_flat` is an alias of `read_ast`. It has the same signatures, parameters and output.

```sql
SELECT count(*) FROM read_ast_flat('test/data/python/qualified_names.py');
```

---

## `parse_ast()`

Parse source code from a string.

### Signature

```sql
parse_ast(source_code VARCHAR, language VARCHAR) -> TABLE
```

### Parameters

| Parameter | Type | Required | Description |
|-----------|------|----------|-------------|
| `source_code` | VARCHAR | Yes | Source code to parse |
| `language` | VARCHAR | Yes | Programming language |

### Output Schema

Same as `read_ast()` but with synthetic `file_path`.

### Examples

```sql
-- Parse Python code
SELECT * FROM parse_ast('def hello(): pass', 'python');

-- Parse JavaScript
SELECT type, name FROM parse_ast('function greet() { return "hi"; }', 'javascript');

-- Find specific constructs
SELECT name, start_line
FROM parse_ast('
class MyClass:
    def method1(self):
        pass
    def method2(self):
        pass
', 'python')
WHERE type = 'function_definition';
```

### `parse_ast_flat()`

`parse_ast_flat` is an alias of `parse_ast`. It has the same signature, parameters and output.

```sql
SELECT type, name FROM parse_ast_flat('def hello(): pass', 'python') WHERE name = 'hello';
```

### Parse a column of code

`parse_ast()` is a table function. It takes literal arguments only. Passing a column fails at bind time:

```
Binder Error: Table function "parse_ast" does not support lateral join column parameters - cannot use column "t.code" in this context.
The function only supports literals as parameters.
```

DuckDB raises this error, so it does not name a fix. To parse a column of code, use the scalar `parse_ast_list(code, language)` and `unnest` the list:

```sql
WITH snippets(id, code) AS (
    VALUES (1, 'def f(): pass'),
           (2, 'class A:
    def g(self): pass')
)
SELECT id, node.name
FROM (SELECT id, unnest(parse_ast_list(code, 'python')) AS node FROM snippets)
WHERE node.type = 'function_definition'
ORDER BY id;
```

```
┌───────┬─────────┐
│  id   │  name   │
│ int32 │ varchar │
├───────┼─────────┤
│     1 │ f       │
│     2 │ g       │
└───────┴─────────┘
```

See [`parse_ast_list()`](#parse_ast_list) for the full signature.

---

## `parse_ast_list()`

Parse source code from a string and return the AST as a `LIST<STRUCT>` — the scalar equivalent of `parse_ast()`. Useful inside CTEs, lateral joins, and scalar expressions where a table function isn't allowed.

### Signature

```sql
parse_ast_list(source_code VARCHAR, language VARCHAR) -> LIST<STRUCT(...)>
```

### Parameters

| Parameter | Type | Required | Description |
|-----------|------|----------|-------------|
| `source_code` | VARCHAR | Yes | Source code to parse |
| `language` | VARCHAR | Yes | Programming language |

Returns `NULL` on invalid input language; other parse errors are raised as `InvalidInputException`.

### Output

A `LIST(STRUCT(...))` whose element struct type matches the default flat schema of `read_ast()` (type, name, semantic_type, qualified_name, start_line, end_line, ...).

### Examples

```sql
-- Count nodes in a snippet
SELECT length(parse_ast_list('def hello(): pass', 'python'));
-- → 6

-- Use inside a CTE / scalar context where parse_ast() table function isn't allowed
WITH ast_nodes AS (
    SELECT unnest(parse_ast_list('x = 1; y = 2', 'python')) AS node
)
SELECT node.type, node.name FROM ast_nodes WHERE node.name IS NOT NULL;

-- Per-row parsing of a column (lateral-friendly)
SELECT file.path, length(parse_ast_list(file.content, 'python')) AS node_count
FROM my_files file;
```

Introduced in v1.7.0 specifically to unblock CTE/lateral-join use cases that can't call table functions. Internally used by `ast_select`'s pattern-matching pseudo-classes (`:match`, `:contains`).

---

## `parse_ast_list_table()`

Table-macro wrapper around `parse_ast_list()`. Presents the same row-shaped interface as `parse_ast()` (so it can be used as a drop-in replacement in `FROM` clauses) while internally calling `parse_ast_list()` so it accepts column-valued arguments.

### Signature

```sql
parse_ast_list_table(source_code, language) -> TABLE
```

### Parameters

| Parameter | Type | Description |
|-----------|------|-------------|
| `source_code` | VARCHAR | Source code to parse. May be a column reference or expression (unlike `parse_ast()`, which requires a literal). |
| `language` | VARCHAR | Programming language |

### Output

Same row shape as `parse_ast()`: `node_id`, `parent_id`, `type`, `name`, `start_line`, `end_line`, `depth`, `sibling_index`, `descendant_count`, `semantic_type`, `flags`, `peek`, and the other flat schema columns.

### Example

```sql
-- Drop-in replacement for parse_ast() in FROM clauses
SELECT node_id, type, name
FROM parse_ast_list_table('.fn#main {}', 'css')
WHERE type = 'class_selector';
```

### Why this exists

`parse_ast()` is a table function and, like all DuckDB table functions, its arguments must be literals at bind time. `parse_ast_list_table()` is the macro-level escape hatch: it wraps the scalar `parse_ast_list()` inside a table-shaped relation, which allows downstream SQL macros to substitute column-valued arguments at macro-expansion time and still produce a row-shaped result.

`ast_select()`'s internal `sel` CTE uses `parse_ast_list_table` rather than `parse_ast` for exactly this reason — it's the plumbing that enables per-row selector dispatch for features like `ast_select_rules()`.

---

## `ast_supported_languages()`

List all registered and built-in programming languages.

### Signature

```sql
ast_supported_languages() -> TABLE
```

### Output Schema

| Column | Type | Description |
|--------|------|-------------|
| `language` | VARCHAR | Language identifier (e.g. `'python'`, `'cpp'`, `'duckdb'`) |
| `extensions` | LIST(VARCHAR) | Associated file extensions (e.g. `['py', 'pyi']`) |
| `parser_type` | VARCHAR | Parser engine (`'tree-sitter'` or `'native'`) |
| `node_type_count` | BIGINT | Number of registered AST node types in grammar |

### Example

```sql
SELECT language, parser_type, extensions, node_type_count
FROM ast_supported_languages()
ORDER BY language;
```

---

## `ast_type_map()`

Discover node type definitions, semantic type classifications, and extraction rules across all languages or for a specific language.

### Signature

```sql
-- All languages
ast_type_map() -> TABLE

-- Specific language
ast_type_map(language VARCHAR) -> TABLE
```

### Output Schema

| Column | Type | Description |
|--------|------|-------------|
| `language` | VARCHAR | Programming language identifier |
| `node_type` | VARCHAR | Tree-sitter AST node type (the first `DEF_TYPE` argument) |
| `semantic_type` | VARCHAR | Semantic type NAME, e.g. `'DEFINITION_FUNCTION'`. Use `semantic_type_code()` for the byte that `is_semantic_type()` filters on |
| `kind` | VARCHAR | The semantic type's family, e.g. `'definition'`, `'literal'`, `'syntax'` |
| `name_role` | VARCHAR | `'reference'`, `'declaration'`, `'definition'`, or NULL |
| `is_scope` | BOOLEAN | The node opens a scope |
| `is_syntax` | BOOLEAN | The node is syntax only (a keyword or punctuation token) |
| `name_strategy` | VARCHAR | Name extraction strategy, e.g. `'find_identifier'`, `'node_text'`, `'none'` |
| `native_strategy` | VARCHAR | Native context extraction strategy, e.g. `'function_with_params'`, `'variable_with_type'`, `'none'`. This is what drives `parameters`, `signature_type` and `modifiers` |
| `flags` | UTINYINT | The raw node property flag byte |
| `named` | BOOLEAN | `true` for a `DEF_TYPE` declaration: it applies to named nodes, and to an unnamed node whose type has no anonymous declaration. `false` for a `DEF_TYPE_ANON` declaration: it applies to unnamed (anonymous token) nodes only |

The two strategy columns are the third and fourth `DEF_TYPE` arguments, and the
table reports the **loaded** declaration map rather than any source file — so it
answers for a language module whose table is assembled by the preprocessor, or
that ships no sources at all.

A type string can name two grammar symbols: ruby `if` is both the if-statement
rule and the bare `if` keyword token. Such a type has two rows, one per
declaration, told apart by `named`. `(language, node_type, named)` is a key;
`(language, node_type)` is not.

```sql
SELECT node_type, semantic_type, is_syntax, named
FROM ast_type_map('ruby') WHERE node_type = 'if';
-- if | FLOW_CONDITIONAL | false | true    the if-statement
-- if | FLOW_CONDITIONAL | true  | false   the keyword token
```

A few node types are refined at parse time by their position in the tree, which
a declaration keyed on the type string cannot express. A row here is the
declaration, not the final answer for those types:

| Language | Node type | Declared | At parse time |
|----------|-----------|----------|---------------|
| python | `@` | `OPERATOR_ARITHMETIC` | `METADATA_ANNOTATION` under a `decorator` |
| python | `in` | `OPERATOR_COMPARISON` | `FLOW_LOOP`, syntax only, under `for_statement` or `for_in_clause` |
| dart | `selector` | `COMPUTATION_ACCESS` | `COMPUTATION_CALL` when it holds an `argument_part` |
| graphql | `field` | `COMPUTATION_ACCESS` | `COMPUTATION_CALL` when it holds `arguments` |

### Examples

```sql
-- View all function node types across languages
SELECT language, node_type, name_strategy
FROM ast_type_map()
WHERE semantic_type = 'DEFINITION_FUNCTION';

-- Reverse lookup for Python
SELECT node_type, semantic_type, name_strategy
FROM ast_type_map('python')
WHERE node_type LIKE '%function%';

-- Which node types CLAIM to deliver a function signature?
SELECT language, count(*) AS declaring_node_types
FROM ast_type_map()
WHERE native_strategy IN ('function_with_params', 'function_with_decorators',
                          'arrow_function', 'async_function', 'generic_function',
                          'method_definition', 'constructor_definition')
GROUP BY language
ORDER BY declaring_node_types DESC;
```

---

## `register_language()`

Dynamically load and register an external Tree-sitter grammar shared library (`.so`, `.dylib`, `.dll`) at runtime.

### Prerequisites

Dynamic grammar loading executes native code and is gated behind an extension configuration option:

```sql
SET sitting_duck_enable_runtime_grammars = true;
```

### Signature

```sql
register_language(
    name VARCHAR,
    grammar_path VARCHAR,
    [config := NULL],
    [extensions := []],
    [aliases := []],
    [symbol := NULL],
    [overwrite := false]
) -> TABLE
```

### Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `name` | VARCHAR | required | Name to register for the language |
| `grammar_path` | VARCHAR | required | Path to the compiled tree-sitter shared library |
| `config` | VARCHAR | `NULL` | Optional path or JSON string with node mapping configurations. Its schema is the ABI's data layer — see [Module ABI](module-abi.md) |
| `extensions` | LIST(VARCHAR) | `[]` | File extensions to associate with the language |
| `aliases` | LIST(VARCHAR) | `[]` | Alternative language names for detection |
| `symbol` | VARCHAR | `NULL` | C symbol name (defaults to `tree_sitter_<name>`) |
| `overwrite` | BOOLEAN | `false` | Whether to overwrite an existing language registration |

### Example

```sql
SELECT * FROM register_language(
    'my_dsl',
    '/opt/grammars/libtree-sitter-my_dsl.so',
    extensions := ['mydsl', 'dsl']
);
```

See the [Module ABI](module-abi.md) for the contract your library and config must
satisfy. Two parts of it decide whether a registration succeeds:

- **The shared library** exports one C symbol, `const TSLanguage *(*)()`, and its
  grammar's `ts_language_version()` must fall in the supported range. That is the
  whole binary contract; registration also smoke-parses the empty string, so a
  library that loads but cannot parse fails here rather than mid-query.
- **The `config`** gives each node type a `semantic_type`, an optional
  `refinement`, a `name_strategy` and `flags`, using names the taxonomy defines.
  An unknown name is refused rather than ignored. **`native_strategy` is refused
  too** — native context extraction needs compiled-in C++, so the `parameters`
  and `signature_type` columns stay empty for a runtime-registered language.

---

## `ast_unparse()`

Unparse a source file on disk into formatted source code text. To unparse an AST
that is already in memory — a table, CTE, or view — use `ast_unparse_from()`.

### Signature

```sql
ast_unparse(path VARCHAR, [preset := '']) -> TABLE(file_path VARCHAR, source VARCHAR)
ast_unparse_from(ast_table VARCHAR, [preset := '']) -> TABLE(file_path VARCHAR, source VARCHAR)
```

Both are table macros, so both are called in a `FROM` clause. Calling
`ast_unparse` as a scalar raises `Binder Error: Function "ast_unparse" is a
table function but it was used as a scalar function.`

### Example

```sql
-- a file on disk
SELECT source FROM ast_unparse('src/main.py');

-- an AST already in memory; a CTE name works as the table argument
WITH ast AS (
    SELECT * FROM parse_ast('def add(a, b): return a + b', 'python')
)
SELECT source FROM ast_unparse_from('ast');
```

See the [AST Unparse Reference](unparse.md) for the full macro set, the `preset`
values, and formatting guarantees.

---

## `ast_unparse_rules()`

Return active whitespace, linebreak, and indentation rules used by the unparser engine.

### Signature

```sql
-- All languages
ast_unparse_rules() -> TABLE

-- Specific language
ast_unparse_rules(language VARCHAR) -> TABLE
```

---

## Function Discoverability via `duckdb_functions()`

Sitting Duck's C++ functions and its documented SQL macros carry metadata that
DuckDB's built-in `duckdb_functions()` exposes, so an agent connected to a
database can discover them without reading this page:

```sql
-- List all Sitting Duck functions with descriptions and categories
SELECT function_name, function_type, description, parameters, examples
FROM duckdb_functions()
WHERE list_contains(categories, 'sitting_duck')
ORDER BY function_name;
```

Measured on v1.17.0, that query returns **110 rows**: 19 table functions and 33
scalar functions from C++, plus 52 table macros and 6 scalar macros.

**It does not return every macro.** 39 scalar macros carry no description yet,
so they have no `FunctionDescription` for `duckdb_functions()` to report and the
`categories` filter cannot see them. They are documented on this page and are
callable; they are not yet self-describing. That coverage grows as a
`-- <name>: <summary>` banner is written beside each one (#170).

### Internal functions

These functions are registered and callable, but they are not part of the supported API. They can change or go away in any release. Do not build on them.

| Function | Why it is internal |
|----------|--------------------|
| `read_ast_hierarchical`, `read_ast_hierarchical_new`, `parse_ast_hierarchical` | Older nested-STRUCT output schema. Use `read_ast` / `parse_ast`. `read_ast_hierarchical_new` is migration residue (#203). |
| `ast_pattern_list` | Parses a pattern for `ast_match`. To inspect a pattern, use `ast_pattern` ([Pattern Matching](pattern-matching.md#inspecting-patterns)). |
| `is_pattern_wildcard`, `wildcard_capture_name`, `parse_html_wildcard`, `pattern_has_variadic`, `pattern_has_recursive` | Wildcard parsing steps inside `ast_match`. |

---

## Error Handling

### Invalid File Path

```sql
SELECT * FROM read_ast('nonexistent.py');
-- Error: File not found: nonexistent.py

-- Use ignore_errors to skip
SELECT * FROM read_ast('nonexistent.py', ignore_errors := true);
-- Returns empty result set
```

### Empty Array

```sql
SELECT * FROM read_ast([]);
-- Error: File pattern list cannot be empty
```

### NULL Values

```sql
SELECT * FROM read_ast(['file.py', NULL]);
-- Error: File pattern list cannot contain NULL values
```

### Parse Errors

```sql
-- With ignore_errors, parse errors create ERROR nodes
SELECT * FROM read_ast('broken.py', ignore_errors := true)
WHERE type = 'ERROR';
```

## Next Steps

- [AST Unparsing](unparse.md) - Reconstruct source code from AST tables
- [Utility Functions](utility-functions.md) - Predicates, file utilities, and helper functions
- [Parameters Reference](parameters.md) - Detailed parameter documentation
- [Output Schema](output-schema.md) - Column details
- [Semantic Types](semantic-types.md) - Type system reference
