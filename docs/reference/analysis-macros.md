# Structural Analysis Macros

SQL table macros for navigating and analyzing AST structure. Each macro takes either a table name (`table`) or a file path or glob (`source`) as a string, as its signature shows, and returns a table.

## Overview

| Macro | Purpose |
|-------|---------|
| **Tree Navigation** | |
| `ast_children(table, node_id)` | Get direct children of a node |
| `ast_descendants(table, node_id)` | Get all descendants of a node |
| `ast_ancestors(table, node_id)` | Get ancestors from node to root |
| `ast_siblings(table, node_id)` | Get siblings (same parent) |
| `ast_containing_line(source, line)` / `ast_containing_line_from(table, line)` | Find nodes containing a line |
| `ast_in_range(source, start, end)` / `ast_in_range_from(table, start, end)` | Find nodes in a line range |
| `ast_call_arguments(table, call_node_id)` | Get arguments of a function call |
| **Relational Operators** | |
| `ast_has(source, ancestor_type, desc_type, desc_name)` / `ast_has_from(table, ...)` | Ancestors containing a descendant at any depth |
| `ast_not_has(source, ancestor_type, desc_type, desc_name)` / `ast_not_has_from(table, ...)` | Ancestors NOT containing a descendant |
| `ast_inside(source, desc_type, anc_type, anc_name, desc_name)` / `ast_inside_from(table, ...)` | Descendants within an ancestor type |
| `ast_precedes(source, node_type, before_type, before_name)` / `ast_precedes_from(table, ...)` | Nodes preceding a sibling of given type |
| `ast_follows(source, node_type, after_type, after_name)` / `ast_follows_from(table, ...)` | Nodes following a sibling of given type |
| **Definition Helpers** | |
| `ast_definitions(source)` / `ast_definitions_from(table)` | Get all definitions with metadata |
| `ast_definition_parent(table)` | Nearest definition ancestor per definition |
| `ast_resolve_entity(path, name)` | Current line range and qualified name of a named definition |
| **Scope Analysis** | |
| `ast_function_scope(table, node_id)` | Function descendants excluding nested functions |
| `ast_class_members(table, node_id)` | Direct members of a class |
| **Code Metrics** | |
| `ast_function_metrics(source)` | Complexity metrics per function |
| `ast_nesting_analysis(source)` | Nesting depth analysis per function |
| `ast_functions_containing(source, type)` | Find functions with specific node types |
| **Call Analysis** | |
| `ast_get_calls(source)` | Extract calls with caller attribution and type |
| `ast_call_graph(source)` | Aggregated caller→callee graph |
| `ast_find_references(source, name)` | Scope-aware symbol reference resolution |
| `ast_callees(source)` | What does each function call? |
| `ast_callers(source)` | Who calls each function? |
| `ast_import_aliases(source)` | Which name does each import bind, and under which alias? |
| `ast_callers_of(source, name, module := NULL)` | Who calls `name`, also through an alias or a module qualifier? |
| **Quality Analysis** | |
| `ast_security_audit(source)` | Detect security anti-patterns |
| `ast_dead_code(source)` | Find unused functions/classes |

---

## Tree Navigation

### `ast_children(table, node_id)`

Get direct children of a node.

```sql
CREATE TEMP TABLE my_ast AS SELECT * FROM parse_ast('def foo(): pass', 'python');

-- Get children of the function definition (node_id=1)
SELECT type, name FROM ast_children('my_ast', 1);
-- def, identifier (foo), parameters, :, block
```

### `ast_descendants(table, node_id)`

Get all descendants of a node (subtree).

```sql
-- Get everything inside a function
SELECT COUNT(*) FROM ast_descendants('my_ast', 1);
```

Uses `descendant_count` for O(1) subtree queries - no recursion needed.

### `ast_ancestors(table, node_id)`

Get all ancestors from a node up to the root.

```sql
-- Find containing scopes for a deeply nested node
SELECT type, name FROM ast_ancestors('my_ast', 22) ORDER BY depth;
-- module → function_definition → block → function_definition → block → ...
```

Returns a `depth` column (0 = root) for ordering.

### `ast_siblings(table, node_id)`

Get sibling nodes (same parent, excluding self).

```sql
-- Find other statements in the same block
SELECT type, name FROM ast_siblings('my_ast', 14) ORDER BY node_id;
```

### `ast_containing_line(source, line)` / `ast_containing_line_from(table, line)`

Find all nodes whose range contains a specific line. `ast_containing_line` parses a file path or glob; `ast_containing_line_from` reads a parsed AST table.

```sql
-- What's on line 5?
SELECT type, name FROM ast_containing_line_from('my_ast', 5)
ORDER BY (end_line - start_line);  -- smallest (most specific) first
```

### `ast_in_range(source, range_start, range_end)` / `ast_in_range_from(table, range_start, range_end)`

Find all nodes within a line range. `ast_in_range` parses a file path or glob; `ast_in_range_from` reads a parsed AST table.

```sql
-- Get all nodes in lines 10-20
SELECT type, name FROM ast_in_range_from('my_ast', 10, 20);
```

### `ast_call_arguments(table, call_node_id)`

Extract arguments from a function call node.

```sql
CREATE TEMP TABLE call_ast AS SELECT * FROM parse_ast('foo(a, b, "hello", 42)', 'python');

-- Find the call node
SELECT node_id, name FROM call_ast WHERE type = 'call';
-- node_id=2, name=foo

-- Get its arguments
SELECT arg_position, arg_name, arg_type FROM ast_call_arguments('call_ast', 2);
```

| Column | Description |
|--------|-------------|
| `arg_position` | 0-based position in argument list |
| `arg_node_id` | Node ID of the argument |
| `arg_name` | Name or text of the argument |
| `arg_type` | AST type of the argument |
| `arg_peek` | Preview of the argument |
| `semantic_type` | Semantic type of the argument |
| `start_line`, `end_line` | Location |

Works across languages (Python, C++, Java, etc.) by detecting the appropriate argument list type (`argument_list`, `arguments`, `actual_parameters`).

---

## Relational Operators

These macros use the `descendant_count` range-check for O(1) subtree membership queries. Each one has two forms:

- The path form (`ast_has`, ...) takes a file path or glob and calls `read_ast()` itself. It accepts `language :=`.
- The `_from` form (`ast_has_from`, ...) takes the **name** of a table that already holds a parsed AST. Parse once, then query many times. It has no `language` parameter, because the table carries its own. The other arguments and the output are the same as the path form.

```sql
CREATE TEMP TABLE rel_ast AS SELECT * FROM parse_ast('
def check(x):
    # guard
    if x:
        return 1
    print(x)

def log(x):
    print(x)
', 'python');

SELECT name FROM ast_has_from('rel_ast', 'function_definition', 'return_statement');
-- check
SELECT name FROM ast_not_has_from('rel_ast', 'function_definition', 'return_statement');
-- log
SELECT name, start_line FROM ast_inside_from('rel_ast', 'call', 'function_definition', 'log');
-- print, 9
SELECT type, start_line FROM ast_precedes_from('rel_ast', 'if_statement', 'expression_statement');
-- if_statement, 4
SELECT type, start_line FROM ast_follows_from('rel_ast', 'expression_statement', 'if_statement');
-- expression_statement, 6
```

The examples below use the path form.

### `ast_has(source, ancestor_type, descendant_type, descendant_name, language)`

Find nodes of `ancestor_type` that contain a descendant of `descendant_type` at any depth.

```sql
-- Functions containing a return statement
SELECT name, start_line
FROM ast_has('src/**/*.py', 'function_definition', 'return_statement');

-- Functions containing a call to 'execute'
SELECT name, start_line
FROM ast_has('src/**/*.py', 'function_definition', 'call', 'execute');

-- If statements containing a return (unnamed ancestor type works)
SELECT start_line FROM ast_has('src/**/*.py', 'if_statement', 'return_statement');
```

### `ast_not_has(source, ancestor_type, descendant_type, descendant_name, language)`

Inverse of `ast_has` — find nodes that do NOT contain a descendant.

```sql
-- Functions WITHOUT return statements
SELECT name, start_line
FROM ast_not_has('src/**/*.py', 'function_definition', 'return_statement');
```

### `ast_inside(source, descendant_type, ancestor_type, ancestor_name, descendant_name, language)`

Find descendant nodes that are inside an ancestor of a given type.

```sql
-- Return statements inside function 'process_data'
SELECT peek, start_line
FROM ast_inside('src/**/*.py', 'return_statement', 'function_definition', 'process_data');

-- All calls to 'execute' inside any function
SELECT name, start_line
FROM ast_inside('src/**/*.py', 'call', 'function_definition', descendant_name := 'execute');
```

### `ast_precedes(source, node_type, before_type, before_name, language)`

Find nodes that come before (lower `sibling_index`) a sibling of given type.

```sql
-- Comments that appear before function definitions
SELECT peek, start_line
FROM ast_precedes('src/**/*.py', 'comment', 'function_definition');
```

### `ast_follows(source, node_type, after_type, after_name, language)`

Find nodes that come after (higher `sibling_index`) a sibling of given type.

```sql
-- Return statements that follow an if statement (same parent)
SELECT peek, start_line
FROM ast_follows('src/**/*.py', 'return_statement', 'if_statement');
```

> **Note:** `ast_has`/`ast_not_has` use AST subtree ranges, not function-scope-aware regions. A function containing a nested function will include the nested function's descendants. Use `ast_function_scope()` for scope-aware queries.

---

## Definition Helpers

### `ast_definitions(source)` / `ast_definitions_from(table)`

Get all definitions (functions, classes, variables, etc.) with unified metadata. `ast_definitions` parses a file path or glob; `ast_definitions_from` reads a parsed AST table.

```sql
SELECT name, definition_type, start_line
FROM ast_definitions_from('my_ast')
ORDER BY start_line;
```

| Column | Description |
|--------|-------------|
| `name` | Definition name |
| `definition_type` | `function`, `class`, `variable`, `module`, `type` |
| `language` | Source language |
| `file_path` | Source file |
| `start_line`, `end_line` | Location |
| `node_id` | For joining back to AST |
| `type` | Original AST node type |
| `semantic_type` | Semantic type code |

```sql
-- Count definitions by type
SELECT definition_type, COUNT(*)
FROM ast_definitions('src/**/*.py')
GROUP BY definition_type;

-- Find all functions
SELECT name, file_path, start_line
FROM ast_definitions('src/**/*.py')
WHERE definition_type = 'function';
```

### `ast_resolve_entity(path, entity_name, kind := NULL, language := NULL)`

Find a definition by name in a file, and return its current line range. Use it to keep a stored citation (path and name) pointing at the right lines after the file changes. What counts as a definition, and its kind, is what `ast_definitions` returns. `kind` filters to `'function'`, `'class'`, `'variable'`, `'module'`, `'type'` or `'other'`.

```sql
SELECT name, entity_kind, start_line, end_line, qualified_name
FROM ast_resolve_entity('test/data/python/qualified_names.py', '__init__');
-- three rows: User, Account and Account.Settings each have an __init__;
-- qualified_name tells them apart
```

| Column | Description |
|--------|-------------|
| `name` | Definition name |
| `entity_kind` | Same values as `definition_type` in `ast_definitions` |
| `start_line`, `end_line` | Current location |
| `qualified_name` | Name with its enclosing scopes, such as `C[User] F[__init__]`. Use it when a name occurs more than once |
| `language`, `file_path` | Source |

### `ast_definition_parent(table)`

Resolve the nearest definition ancestor for each definition node, skipping organizational/structural nodes (blocks, bodies). Useful for building stable structural identity keys like `(name, kind, parent_name, parent_kind)` for cross-revision diffs.

```sql
SELECT def_name, kind, parent_def_name, parent_def_kind
FROM ast_definition_parent('my_ast');
```

| Column | Description |
|--------|-------------|
| `node_id` | Definition node ID |
| `def_name` | Definition name |
| `kind` | Semantic type string (e.g., `DEFINITION_FUNCTION`) |
| `parent_def_name` | Name of nearest definition ancestor |
| `parent_def_kind` | Semantic type of nearest definition ancestor |
| `parent_def_node_id` | Node ID of nearest definition ancestor |

Example resolution chain for Python:
```
inner_var  (DEFINITION_VARIABLE) → nested     (DEFINITION_FUNCTION)
nested     (DEFINITION_FUNCTION) → method     (DEFINITION_FUNCTION)
method     (DEFINITION_FUNCTION) → OuterClass (DEFINITION_CLASS)
OuterClass (DEFINITION_CLASS)    → <module>   (DEFINITION_MODULE)
```

---

## Scope Analysis

### `ast_function_scope(table, node_id)`

Get function descendants **excluding nested function bodies**.

This is critical for accurate per-function analysis. Without it, metrics for outer functions would incorrectly include inner function code.

```sql
-- Outer function has 38 total descendants, inner has 15
-- ast_function_scope returns 38 - 15 = 23 nodes for outer
SELECT COUNT(*) FROM ast_function_scope('my_ast', 1);  -- 23, not 38
```

Example with nested functions:
```python
def outer():
    x = 1           # Included in outer's scope
    def inner():
        y = 2       # NOT included in outer's scope
        return y
    return inner()  # Included in outer's scope
```

### `ast_class_members(table, node_id)`

Get direct members of a class (methods, fields, nested classes).

```sql
SELECT name, type FROM ast_class_members('my_ast', 1) ORDER BY node_id;
-- class_var    assignment
-- __init__     function_definition
-- method       function_definition
```

Excludes:
- Local variables inside methods
- Syntax nodes (keywords, punctuation)
- Nodes with empty names

---

## Code Metrics

### `ast_function_metrics(source, [language])`

Compute complexity metrics for all functions. `source` is a file path or glob; there is no table-taking variant.

```sql
SELECT name, lines, return_count, conditionals, loops, cyclomatic
FROM ast_function_metrics('src/**/*.py')
ORDER BY cyclomatic DESC;
```

| Column | Description |
|--------|-------------|
| `file_path` | Source file path |
| `name` | Function name |
| `language` | Source language |
| `start_line` | First line of function |
| `end_line` | Last line of function |
| `lines` | Total lines (end - start + 1) |
| `return_count` | Number of return statements |
| `conditionals` | Count of if/switch/match/ternary |
| `loops` | Count of for/while/do loops |
| `cyclomatic` | Cyclomatic complexity (1 + conditionals + loops) |
| `max_depth` | Maximum nesting depth within the function |

**Scope awareness**: Uses `ast_function_scope` internally - nested function metrics are separate.

```sql
-- outer: 1 return, 0 conditionals (inner's if excluded)
-- inner: 2 returns, 1 conditional
SELECT name, return_count, conditionals, cyclomatic
FROM ast_function_metrics('nested.py');
```

### `ast_nesting_analysis(source, [language])`

Analyze nesting depth per function. `source` is a file path or glob.

```sql
SELECT name, max_depth, avg_depth, deep_nodes
FROM ast_nesting_analysis('src/**/*.py')
ORDER BY max_depth DESC;
```

| Column | Description |
|--------|-------------|
| `name` | Function name |
| `max_depth` | Maximum nesting depth within function |
| `avg_depth` | Average nesting depth |
| `deep_nodes` | Count of nodes with relative depth > 5 |
| `total_nodes` | Total nodes in function scope |

### `ast_functions_containing(source, target_type, [language])`

Find functions that contain a specific node type. `source` is a file path or glob.

```sql
-- Find functions with try statements
SELECT func_name, match_line, match_peek
FROM ast_functions_containing('src/**/*.py', 'try_statement');

-- Find functions calling eval
SELECT func_name, match_name
FROM ast_functions_containing('src/**/*.py', 'call')
WHERE match_name = 'eval';
```

| Column | Description |
|--------|-------------|
| `func_name` | Containing function name |
| `func_line` | Function start line |
| `match_name` | Name of matched node (if any) |
| `match_line` | Line of matched node |
| `match_peek` | Preview of matched node |

**Scope awareness**: Respects function boundaries - nested function contents attributed to the nested function, not the outer one.

---

## Call Analysis

### `ast_get_calls(source, language := NULL)`

Extract all function/method calls with caller attribution and call-type classification. Uses `scope.function` for O(1) caller lookup.

```sql
-- All calls in a codebase
SELECT caller_name, called_name, call_type, start_line
FROM ast_get_calls('src/**/*.py');

-- Method calls only
SELECT caller_name, called_name
FROM ast_get_calls('src/**/*.py')
WHERE call_type = 'method';
```

| Column | Description |
|--------|-------------|
| `file_path` | Source file |
| `caller_name` | Containing function (or `<module>`) |
| `called_name` | Called function/method name |
| `call_expression` | Code preview |
| `call_type` | `function`, `method`, `constructor`, or `macro` |
| `language` | Source language |
| `start_line` | Call site line |
| `node_id` | Call node ID |
| `caller_node_id` | Caller function node ID |

### `ast_call_graph(source, language := NULL)`

Build an aggregated caller-to-callee graph with call counts.

```sql
-- Full call graph
SELECT caller, callee, call_type, call_count
FROM ast_call_graph('src/**/*.py')
ORDER BY call_count DESC;

-- What does main() call?
SELECT callee, call_type, call_count
FROM ast_call_graph('src/**/*.py')
WHERE caller = 'main';
```

| Column | Description |
|--------|-------------|
| `file_path` | Source file |
| `caller` | Caller function name |
| `callee` | Called function name |
| `call_type` | Call classification |
| `call_count` | Number of calls |

### `ast_find_references(source, target_name, language := NULL, follow_imports := false)`

Find all uses of a symbol via scope-chain resolution. Handles shadowed names correctly — if two scopes define the same name, only references that resolve to the specific definition are returned.

```sql
-- All references to 'process'
SELECT ref_kind, start_line, scope_name, peek
FROM ast_find_references('src/**/*.py', 'process');

-- Call sites only
SELECT start_line, peek
FROM ast_find_references('src/**/*.py', 'execute')
WHERE ref_kind = 'call';

-- Also match calls through an import, an alias or a module qualifier
SELECT file_path, start_line, peek
FROM ast_find_references('src/**/*.py', 'process', follow_imports := true)
WHERE ref_kind = 'call';
```

`follow_imports` (default `false`) turns on the import pass described below. It parses `source` two more times, so on a large tree a name used across files can take about 15x as long.

| Column | Description |
|--------|-------------|
| `file_path` | Source file |
| `name` | Target symbol name |
| `ref_kind` | `definition`, `call`, or `reference` |
| `node_type` | AST node type |
| `start_line` | Location |
| `peek` | Code preview |
| `scope_name` | Containing function (or `<module>`) |
| `def_node_id` | Resolved definition's node ID |

**Calls to a definition in another file.** A call whose name no scope of its own file defines is matched to a definition of that name in another file of `source`:

- *Through an import (only with `follow_imports := true`):* a bare call of an imported name (`from a import f; f()`), a call through an alias (`from a import f as h; h()`, `use a::f as h`, `{ f as h }`), and a call through a module qualifier (`a.f()`, `a::f()`, `pkg.F()`, `ns.f()`) are matched by `ast_callers_of`, with `module` set to the name of the file that defines the target (its folder for Go files and for the module files of other languages: Rust `mod.rs`, `lib.rs`, `main.rs`, TS/JS `index.*`, Python `__init__.py`; a Python `pkg/mod.py` is `mod`, so `import pkg.mod` and `from pkg import mod` match). When two calls of the name share a line (`a.f(1) + obj.f(2)`), only the call that `ast_callers_of` matched gets a row. With `follow_imports := true` the pass runs only when a node named like the target exists in a file other than a definition file; otherwise it is skipped and costs nothing. The import text is matched, not opened. A call is attributed only to the definition in the module it imports.
- *With no import:* a bare call with no import of the name is matched to a definition of that name in another file. By default it gets one row, for the first definition by file. With `follow_imports := true` it gets one row per definition, told apart by `def_node_id` (a node ID is unique only inside one file).
- *Not matched:* a call on an object that is not an imported module (`obj.f()` on a local instance), and a call to a name defined in the same file's scope chain, which resolves there as before.

### `ast_callees(source, language := NULL)`

Find what each function calls. Simpler than `ast_get_calls` — no call-type classification.

```sql
SELECT caller, callee, callee_line
FROM ast_callees('src/**/*.py')
WHERE caller = 'main';
```

### `ast_callers(source, language := NULL)`

Find who calls each function. Module-level calls get `caller = '<module>'`.

```sql
SELECT caller, callee, call_line, language
FROM ast_callers('src/**/*.py')
WHERE callee = 'execute';
```

`ast_callees` and `ast_callers` both return a `language` column after the call columns. A call inside a closure or lambda is attributed to the nearest enclosing named function.

### `ast_callers_of(source, name, module := NULL)`

One row per call site of the function `name`, matched through the imports of the same file. `ast_callers` filtered with `callee = 'name'` is a name match only: it misses a call through an alias and keeps a homonym from another module. This macro matches the alias, and with `module` it drops the homonym.

```sql
SELECT file_path, call_line, caller
FROM ast_callers_of('src/**/*.rs', 'emit_event', module := 'events');
```

| Column | Description |
|--------|-------------|
| `file_path`, `call_line`, `language` | Where the call is |
| `call_node_id` | The `read_ast` `node_id` of the call (last column; unique only inside one file) |
| `caller` | Nearest enclosing named function, as in `ast_callers`; `<module>` for none |
| `callee` | The name as the call spells it (`emit_event`, or the alias `notify`) |
| `callee_qualifier` | The receiver (Go, TS) or the text before the name (Rust `events` of `events::emit_event(..)`); for a call on a call expression, that expression (`C()` of `C().emit()`, `x().y()` of `x().y().emit()`). That text has each newline and the blanks around it removed (a chain over several lines gives `x().y()`); a newline between two words becomes one blank (`f(x as\n u8)` gives `f(x as u8)`). A string literal that holds a newline is rewritten by the same rule, and a Python `\` line continuation leaves the backslash in the text. A paren inside a string or char literal does not count (`f(g(1), ")")` of `f(g(1), ")").emit()`). Not covered: a paren inside a comment in the receiver, a Rust raw string that holds a `"` (`r"..."` and `r#"..."#` otherwise work), a Python triple-quoted string, a TS regex literal with a paren (`/\)/`), a C++ digit separator next to a char literal (`1'000, ')'`), and a call whose text the `peek` column cuts before the name; NULL for a bare call |
| `matched_by` | `bare` (the name, no qualifier), `alias` (a local alias of `name` from `ast_import_aliases`: Rust `use m::name as g`, TS `{ name as g }`, Python `from m import name as g`), `qualifier` (a qualifier that is an imported module, by alias or by the last path segment: Go `ev.EmitEvent`, TS `events.emitEvent` via `import * as events`, Rust `events::emit_event`; or a path that ends in `module`), `dot_import` (a bare call in a Go file with `import . "m"`) |

Without `module`, every call spelled `name` is returned, homonyms included (`audit::emit_event` has `matched_by = 'qualifier'` and `callee_qualifier = 'audit'`). With `module`, a row stays only when its import points at that module. A path matches `module` when it equals it or ends in `::module`, `/module` or `.module`: `module := 'events'` matches `crate::events`, `./events` and `example.com/kit/events`. A bare call needs an import of `name` (or a Go dot import) from that module.

There is no `language` parameter: it would shadow the `language` column.

`gate := false` skips the parse and returns no rows (default `true`; `ast_find_references` uses it).

This is a match on the text of the import, not a resolution of files. Not covered:

- a bare call in a file with no import of `name` when `module` is given (same-file and same-crate calls, `use super::*`, Rust glob imports: `ast_import_aliases` gives no row for a glob);
- a call through a variable or a receiver that is not an imported module (`x.emit()`, `C().emit()`, `a.b().emit()`): it is returned only when `module` is NULL, with its receiver text as `callee_qualifier` (`C()`, `a.b()`) and `matched_by = 'qualifier'`;
- a Go package whose name differs from the last segment of its import path (`import "m/v2"`), and TS/JS re-exports, default imports, `require()` and dynamic imports;
- C++ `using namespace ns;` (no row from `ast_import_aliases`: a bare call stays unmatched when `module` is given). `ns::name`, `namespace x = ns;` aliases and `using ns::name;` are read;
- the definition of `name` (only calls are returned) and two functions of the same name in one module.

### `ast_import_aliases(source)`

One row per imported name, with the alias it is bound to. `ast_imports` loses several alias forms (Rust `use a::b as c`, Python `from m import p as q`, TS `import { b as c }`, Go `import ev "m"`); this macro keeps them.

`gate := false` skips the parse and returns no rows (default `true`; `ast_callers_of` passes it on).

```sql
SELECT file_path, line, module, imported_name, alias
FROM ast_import_aliases('src/**/*.rs')
WHERE alias IS NOT NULL;
```

| Column | Description |
|--------|-------------|
| `file_path`, `line`, `language` | Where the import is |
| `module` | Path the name comes from (Rust `crate::events`, Go import path, TS source string, Python module). NULL for a bare Rust `use foo` and for a C++ alias |
| `imported_name` | Name taken from the module. NULL when the whole module is imported (Go, Python `import x`). `*` for a TS namespace import, `default` for a TS default import. For C++ `using A = T` and `namespace fs = ...`, the target text |
| `alias` | Local name, or NULL. `.` for a Go dot import, `_` for a blank import |
| `form` | `use`, `use_as` (Rust); `import`, `import_alias` (Go); `namespace`, `named`, `default` (TS/JS); `import`, `import_as`, `from`, `from_as` (Python); `using`, `using_alias`, `namespace_alias` (C++) |

Rust nested use groups give the full module path at any depth, `crate::`, `super::` and `self::` prefixes included: `use a::{b::{c as e, f}, g};` gives (`a::b`, `c`, `e`), (`a::b`, `f`) and (`a`, `g`). `self` in a group names the group's own path: `use a::{self, k}` gives (NULL, `a`) and (`a`, `k`), and `use a::b::{self as m}` gives (`a`, `b`, `m`).

Not covered: Rust glob imports (`use a::*`), `from m import *`, C++ `using namespace`, `#include`. TS/JS re-exports (`export {x as y} from 'm'`, `export * from 'm'`, `export * as q from 'm'`), side-effect imports (`import './x'`) and `require()` give no row. `import type` rows look the same as value imports; `form` does not mark them.

---

## Quality Analysis

### `ast_security_audit(source, [language])`

Detect common security anti-patterns. `source` is a file path or glob.

```sql
SELECT function_name, risk_category, risk_level, finding, matched_pattern
FROM ast_security_audit('src/**/*.py')
WHERE risk_level = 'high'
ORDER BY function_name;
```

| Risk Category | Patterns | Level |
|---------------|----------|-------|
| Code Injection | `eval`, `exec`, `compile`, `Function` | high |
| Command Injection | `system`, `popen`, `spawn`, `execSync` | high |
| Deserialization | `pickle.load`, `yaml.load`, `unserialize` | high |
| SQL Injection | `execute`, `raw`, `rawQuery` | medium |
| Path Traversal | `readFile`, `writeFile`, `unlink` | medium |
| Weak Crypto | `md5`, `sha1`, `DES`, `RC4` | medium |
| Debug Code | `console.log`, `print`, `debugger` | low |

Output columns:
- `file_path`, `language`, `start_line`
- `function_name` - containing function (or `<module>`)
- `risk_category`, `risk_level`, `finding`
- `matched_pattern` - the detected pattern
- `context` - code preview

### `ast_dead_code(source, [language])`

Find potentially unused functions and classes. `source` is a file path or glob.

```sql
SELECT name, definition_type, file_path, start_line
FROM ast_dead_code('src/**/*.py');
```

| Column | Description |
|--------|-------------|
| `name` | Function/class name |
| `definition_type` | `'function'` or `'class'` |
| `file_path` | Source file |
| `start_line`, `end_line` | Location |
| `type` | AST node type |
| `reason` | Why it's considered dead |

**Exclusions** (not flagged as dead):
- Dunder methods (`__init__`, `__str__`, etc.)
- Common entry points (`main`, `setup`, `teardown`, `init`, `constructor`)
- Functions/classes referenced anywhere (calls or identifiers)

**Limitations**:
- Heuristic analysis - cannot detect dynamic usage
- Best used on entire codebase, not single files
- Cross-file references require all files in the table

---

## Usage Patterns

### Analyze a Codebase

```sql
-- Create cached AST table
CREATE TABLE codebase AS
SELECT * FROM read_ast('src/**/*.py', ignore_errors := true);

-- The analysis macros below take a file path or glob, not a table name:
-- they call read_ast themselves.

-- Get function metrics for all code
SELECT * FROM ast_function_metrics('src/**/*.py')
WHERE cyclomatic > 10
ORDER BY cyclomatic DESC;

-- Security scan
SELECT * FROM ast_security_audit('src/**/*.py')
WHERE risk_level = 'high';

-- Find dead code
SELECT * FROM ast_dead_code('src/**/*.py');
```

### Investigate a Specific Function

```sql
-- Find the function
SELECT node_id, name FROM codebase
WHERE is_function_definition(semantic_type) AND name = 'process_data';
-- node_id = 42

-- Get its children
SELECT type, name FROM ast_children('codebase', 42);

-- Get metrics
SELECT * FROM ast_function_metrics('src/**/*.py') WHERE name = 'process_data';

-- Check nesting
SELECT * FROM ast_nesting_analysis('src/**/*.py') WHERE name = 'process_data';
```

### Find Complex Nested Code

```sql
SELECT name, max_depth, deep_nodes
FROM ast_nesting_analysis('src/**/*.py')
WHERE deep_nodes > 10
ORDER BY max_depth DESC;
```

---

## See Also

- [Utility Functions](utility-functions.md) - Semantic predicates and file utilities
- [Cookbook](../how-to/cookbook.md) - More SQL recipes
- [Core Functions](functions.md) - `read_ast` and `parse_ast`
