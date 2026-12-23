# Pseudo-Classes Reference

All pseudo-classes supported by `ast_select`, organized by category. Pseudo-classes compose freely — chain as many as you need on a single selector.

> **Arguments are checked.** A pseudo-class that takes no argument raises if you give
> it one, rather than ignoring it. `:typed(None)` and `:decorated(by="property")` used
> to parse, run, and return the same rows as bare `:typed` / `:decorated` — so a
> nonsense argument behaved exactly like a plausible one and the mistake was invisible.
> Both now raise and name the attribute form that actually filters:
>
> ```
> .func:typed(None)      -> error: :typed takes no argument ... use [signature="None"]
> .func:decorated(by=…)  -> error: :decorated takes no argument ... use [annotation*="…"]
> ```
>
> An unknown pseudo-class name raises too. A **well-formed** selector that simply
> matches nothing returns no rows — as in CSS, an empty result is an answer, not an
> error.

## Containment

### `:has()` — Contains Descendant

```sql
-- Functions containing a return statement
SELECT name FROM ast_select('src/*.py', '.func:has(return_statement)');

-- Functions that call execute()
SELECT name FROM ast_select('src/*.py', '.func:has(.call#execute)');
```

### `:not(:has())` — Does Not Contain

```sql
-- Functions without a return statement
SELECT name FROM ast_select('src/*.py', '.func:not(:has(return_statement))');

-- Functions that never call execute()
SELECT name FROM ast_select('src/*.py', '.func:not(:has(.call#execute))');
```

## Positional

### `:first-child` / `:last-child`

```sql
-- First function definition among its siblings
SELECT name FROM ast_select('src/*.py', 'function_definition:first-child');

-- Last method in a class
SELECT name FROM ast_select('src/*.js', 'method_definition:last-child');
```

### `:nth-child(An+B)`

1-based position among siblings. The position counts every sibling, syntax
tokens included. The argument takes the CSS An+B forms: an integer, `odd`,
`even`, or `An+B` such as `2n+1`, `3n-1` or `-n+3`. A node matches when its
position equals A*n + B for some integer n >= 0.

```sql
-- Second function definition
SELECT name FROM ast_select('src/*.py', 'function_definition:nth-child(2)');
-- Every other top-level statement, starting with the first
SELECT name FROM ast_select('src/*.py', 'module > *:nth-child(odd)');
-- The first three siblings
SELECT name FROM ast_select('src/*.py', 'function_definition:nth-child(-n+3)');
```

Any other argument raises an error. This includes the `of S` form
(`:nth-child(2n+1 of .func)`) and upper-case keywords such as `ODD`, which
the CSS grammar rejects.

### `:nth-of-type(An+B)` / `:first-of-type` / `:last-of-type`

The same positions, counted only among siblings with the same `type` (CSS
semantics, #359). The siblings are the nodes with the same parent. The
argument takes the same forms as `:nth-child`.

- `:first-of-type` is `:nth-of-type(1)`.
- `:last-of-type` has no later sibling of its type.

```sql
-- The second function definition among its siblings, whatever is between them
SELECT name FROM ast_select('src/*.py', 'function_definition:nth-of-type(2)');
-- The last class in each module
SELECT name FROM ast_select('src/*.py', 'class_definition:last-of-type');
```

`:nth-child(2)` and `:nth-of-type(2)` differ when other node types sit
between the siblings. In a module of `def f1`, `class C1`, `def f2`,
`function_definition:nth-child(2)` matches nothing, because position 2 is
the class. `function_definition:nth-of-type(2)` matches `f2`.

These pseudo-classes count among siblings, not over the whole result. For a
count over the whole result, use `:nth-seen` (`:Nth`) or `:nth-in-doc`.

### `:nth-seen(N)` / `:Nth(N)` / `:nth-in-doc(N)` — counts in document order

None of these is CSS. They count matches in document order, per file (#359;
Teague's decisions, 2026-12-05). They are not short forms of `:nth-of-type`.
`:Nth` is an alias of `:nth-seen`; write it with a capital N.

- **`X:nth-seen(N)`** (and `X:Nth(N)`) keeps the Nth match of the whole
  selector so far: the type, `.class`, `#name`, `[attr]`, the other
  pseudo-classes, and a combinator's earlier step.
- **`X:nth-in-doc(N)`** counts the nodes in the file that match the last
  compound alone (its type and its other filters), and ignores the
  combinator. The combinator check applies after the count.

Both use these rules:

- **Document order** is `node_id` order: by start position, and an outer node
  before the nodes inside it.
- **Per file:** the count restarts for each file and nowhere else. A source of
  many files gives the Nth match in each file.
- The place where you write the pseudo-class in the compound does not change
  the result. If a compound has both, `:nth-in-doc` counts first, then the
  combinator applies, then `:nth-seen` counts.
- **Last step only:** on an earlier step of a combinator
  (`section:Nth(2) table`), they raise the same error as every pseudo-class
  there (#127).
- **N bigger than the number of matches** gives no rows, not an error.
- **N <= 0** raises an error, for example `:Nth(0) counts from 1`.
- The argument also takes the `:nth-child` forms: `:Nth(-n+3)` is the first
  three matches and `:Nth(odd)` is every other one.
- In `:not(...)`, they remove those positions and keep the others:
  `:not(:Nth(1))` is every match but the first.
- A pseudo-element applies after the count: `table:Nth(2)::parent` is the
  parent of the second table.

The two counts differ only with a combinator. Take a markdown document with
one table outside any block quote (A), then one table in each of two block
quotes (B, C):

| Selector | Result | Why |
|---|---|---|
| `table:Nth(2)` | B | the 2nd table |
| `block_quote table:nth-seen(2)` | C | the 2nd of the tables inside a block quote (B, C) |
| `block_quote table:nth-in-doc(2)` | B | B is the 2nd table in the file, and it is inside a block quote |
| `block_quote table:nth-in-doc(1)` | no rows | A is the 1st table, but it is not inside a block quote |

`section table:nth-seen(2)` is not "the second table in each section": the
count does not restart per section. (In markdown, a table before the first
heading is also in a `section`, one with no heading.)

```sql
-- duckeye: -E table:2 is -Q 'table:Nth(2)' -x, the second table in the document
SELECT * FROM ast_select_from('blocks', 'table:Nth(2)');
-- The second function in each file, nested functions included
SELECT name FROM ast_select('src/*.py', '.func:Nth(2)');
```

In a document whose two tables sit under different headings, the tables are
not siblings. `table:Nth(2)` gives the second table; `table:nth-of-type(2)`
gives no rows, because each table is the first of its type under its heading.

### `:empty`

Nodes with no children (leaf nodes):

```sql
-- Empty blocks (pass-only functions, empty classes)
SELECT name FROM ast_select('src/*.py', 'block:empty');
```

### `:root`

The top-level node (module/program):

```sql
-- The module node
SELECT type FROM ast_select('src/*.py', ':root');
```

## Structural

### `:named`

Nodes with a non-empty `name` field. Filters out the many anonymous structural nodes:

```sql
-- Only named function definitions (excludes unnamed wrappers)
SELECT name, start_line FROM ast_select('src/*.py', '.func:named');
```

### `:syntax`

Syntax-only tokens (keywords, punctuation). Useful for distinguishing keywords from their parent constructs:

```sql
-- Just the `if` keyword tokens (not if_statement)
SELECT * FROM ast_select('src/*.py', 'if:syntax');

-- if_statement constructs (not keywords) — use :not(:syntax) or exact type
SELECT * FROM ast_select('src/*.py', 'if:not(:syntax)');
```

### `:definition` / `:reference` / `:declaration`

Query by NAME_ROLE flag:

```sql
-- All name-binding sites (functions, classes, variables, parameters)
SELECT name, type FROM ast_select('src/*.py', ':definition');

-- All name references (identifiers that use a name)
SELECT name, type FROM ast_select('src/*.py', 'identifier:reference');

-- Forward declarations only (C++ prototypes, TS signatures)
SELECT name FROM ast_select('src/*.cpp', ':declaration');
```

## Scope

There are **three** scope operations, and the difference between them is what you get
back. Two filter the rows you already have; one replaces them.

| Selector | Kind | What it does |
|---|---|---|
| `::scope` | **map** (pseudo-element) | replaces each match with its **enclosing scope** |
| `:is-scope(…)` | **filter** | keeps matches that **are** a scope boundary |
| `:in-scope(…)` | **filter** | keeps matches **contained within** a scope |

`::scope` and `:in-scope(…)` are inverses: one goes from nodes to the scopes around
them, the other from scopes to the nodes inside them. `:is-scope(…)` asks about the
node itself, mirroring CSS where `:scope` is the reference element and never its
descendants.

```sql
-- 90 calls -> the 90 scopes those calls sit in            (map: cardinality preserved)
SELECT * FROM ast_select('src/*.py', '.call::scope');

-- the functions that are themselves scope boundaries      (filter on the node)
SELECT * FROM ast_select('src/*.py', '.func:is-scope');

-- the functions inside class Animal                       (filter on the container)
SELECT * FROM ast_select('src/*.py', '.func:in-scope(.class#Animal)');
```

> **`:scope` is not a pseudo-class.** It was ambiguous between all three of the above,
> so it raises an error naming them rather than guessing. Use `::scope` to map,
> `:is-scope` to filter by being a scope, `:in-scope(X)` to filter by containment.

Both filters take the same argument: a `function` / `class` / `module` keyword, a
semantic class (`.fn`, `.cls`, `.mod`, and their aliases), or a bare tree-sitter node
type — and **any** of those forms may carry a `#name` filter.

### `:is-scope` — Is a Scope Boundary

```sql
-- All scope-creating nodes (functions, classes, module, …)
SELECT type, name FROM ast_select('src/*.py', ':is-scope');

-- Only class scopes; only the scope named Config
SELECT name FROM ast_select('src/*.py', ':is-scope(class)');
SELECT name FROM ast_select('src/*.py', ':is-scope(.class#Config)');

-- `#name` works on every argument form, not just the semantic class:
--   :is-scope(.fn#handler)                  semantic class + name
--   :is-scope(function#handler)             keyword + name
--   :is-scope(function_definition#handler)  exact tree-sitter type + name
-- Note the keyword/semantic-class forms include lambdas, the exact type does not.
```

### `:in-scope(type)` — Contained Within Nearest Scope

The most powerful pseudo-class. Matches nodes contained within the nearest scope of
the given kind. For `function` / `class` / `module` it reads the precomputed
`scope.*` struct; for a bare tree-sitter type it walks to the nearest ancestor of
that type, **excluding subtrees of nested ancestors of the same type**.

> **Containers that are not scope providers** ([#166](https://github.com/teaguesterling/sitting_duck/issues/166)). The `scope.*` struct is populated only beneath nodes flagged `IS_SCOPE`, and a semantic class need not be one — SQL's `create_table` is a `DEFINITION_CLASS` that provides no scope. Where the struct is empty, the `.class#name` form falls back to the same ancestor walk the bare-type form uses, so both forms give the same answer. It used to return nothing at all, silently.

This solves the nested function problem:

```sql
-- Return statements within their DIRECT enclosing function
-- (not returns in nested inner functions)
SELECT peek, start_line
FROM ast_select('src/*.py', 'return_statement:in-scope(function_definition)');

-- Variables inside the function named `load`  (the workhorse form)
SELECT name FROM ast_select('src/*.py', '.var:in-scope(.fn#load)');
```

Without `:in-scope()`, `ast_has` reports `outer_function` as containing `execute()`
even when the call is inside a nested `inner_function`. With `:in-scope(function)`,
only the direct enclosing function matches.

> **`#name` works on every argument form.** `:in-scope(.fn#load)`,
> `:in-scope(function#load)` and `:in-scope(function_definition#load)` are all
> accepted and agree. (The CSS grammar hands `function#load` over as a single token
> because there is no `.` to break it; sitting_duck splits it. Earlier versions
> rejected that spelling.) Malformed shapes — more than one `#`, or an empty side
> such as `function#` — still raise.
>
> Arbitrary semantic scopes (e.g. `:in-scope(.loop)`) and full nested selectors are
> still deferred to #145.

### Scope Columns

Every node in `read_ast` output carries a `scope` STRUCT:

```
scope: STRUCT<
    current   BIGINT,   -- nearest enclosing scope's node_id (-1/NULL at root)
    function  BIGINT,   -- nearest function ancestor's node_id
    class     BIGINT,   -- nearest class/struct/trait ancestor
    module    BIGINT,   -- nearest module/namespace ancestor
    stack     LIST<STRUCT<id BIGINT, kind SEMANTIC_TYPE>>
                        -- scope nodes only: full ancestor chain with kinds
>
```

`scope.current` replaces the pre-v1.7.4 `scope_id` column. The
`function`/`class`/`module` shortcuts are the big win: they let you ask
"what function is this in?" as a single struct-field read instead of a
range join against the AST. `scope.stack` replaces the old
`scope_stack` (now typed — each entry carries its semantic kind).

```sql
-- Scope chain for a class method:
SELECT name, type, scope.current, list_transform(scope.stack, s -> s.id)
FROM read_ast('src/*.py')
WHERE type IN ('module', 'class_definition', 'function_definition')
ORDER BY node_id LIMIT 5;
-- module:     scope.current=NULL, stack=[0]
-- Config:     scope.current=0,    stack=[0, 32]
-- __init__:   scope.current=32,   stack=[0, 32, 42]

-- "who calls ExecuteRecursivePipelines?" — O(1) per candidate
SELECT DISTINCT caller.name
FROM read_ast('src/**/*.cpp') call_site
JOIN read_ast('src/**/*.cpp') caller
  ON caller.node_id = call_site.scope.function
 AND caller.file_path = call_site.file_path
WHERE call_site.semantic_type = 'COMPUTATION_CALL'
  AND call_site.name = 'ExecuteRecursivePipelines';
```

To get any node's full scope chain when it isn't a scope node itself:
look up its `scope.current` → read that node's `scope.stack`.

### Scope Resolution Macros

Three macros build on `scope.current`, `scope.function`, and `scope.stack`
for name resolution:

**`ast_exports(source)`** — module-level public definitions:
```sql
SELECT name, type FROM ast_exports('src/**/*.py');
```

**`ast_imports(source)`** — imported names with source module hints:
```sql
SELECT source_module, imported_name FROM ast_imports('src/*.py');
```

**`ast_resolve(source)`** — reference → definition binding via scope chain walk:
```sql
-- For each reference, find which definition it binds to
SELECT ref_name, ref_line, def_line, def_type, scope_hops
FROM ast_resolve('src/main.py');
```

Cross-file resolution: JOIN `ast_imports` with `ast_exports` to resolve imports:
```sql
SELECT im.imported_name, ex.file_path as resolved_file, ex.type
FROM ast_imports('src/app.py') im
JOIN ast_exports('src/**/*.py') ex
  ON ex.name = im.imported_name
  AND ex.file_path LIKE '%' || im.source_module || '%';
```

## Call Graph

### `:calls(name)` — Function Directly Calls a Name

Matches a **function** whose own body directly calls `name`. This is **direct** (immediate scope): a call inside a nested function or lambda belongs to *that* inner scope, not to the outer function, so it does not match here. Resolved through the precomputed `scope.function` edge (bounded — see note below), unlike `:has(.call#name)`, which is a subtree match that would include nested calls.

```sql
-- Functions that directly call execute (calls inside nested lambdas excluded)
SELECT name FROM ast_select('src/**/*.py', '.func:calls(execute)');
```

### `:called-by(name)` — Immediate Enclosing Function Is `name`

Matches nodes (typically calls) whose **immediate** enclosing function is named `name`. **Direct/lambda-aware**: a call inside a lambda inside `F` is called-by the *lambda*, not `F` — the call belongs to the nearest function scope, which a lambda is.

```sql
-- Calls whose immediate enclosing function is main() (not calls nested in a lambda inside main)
SELECT name, start_line FROM ast_select('src/**/*.py', '.call:called-by(main)');

-- Database calls immediately inside process_request
SELECT name FROM ast_select('src/**/*.py', '.call:called-by(process_request)');
```

> **Note (name-matched, not resolved).** `:calls`/`:called-by` match on the call's *name*, not a resolved call target — same-named functions across files are not disambiguated (that is the resolver's job). Both are evaluated through the bounded `scope.function` equi-join, which is what keeps them from exhausting memory on large tables.

> **Written bare, with no parentheses, both match regardless of name.** `.call:called-by` is "this node has some enclosing function", and `.fn:calls` is "this function calls something". The suite relies on these; this reference previously omitted them.
>
> **With parentheses, the argument is a bare name, and only a bare name** ([#191](https://github.com/teaguesterling/sitting_duck/issues/191)). Write `:calls(execute)`. A selector argument — `#execute`, `.fn#execute` — and an empty `:calls()` both raise. They used to be discarded silently, which left the pseudo-class matching every node with any call while still looking like a filter. This is the one place in the dialect where a bare token means a *name* rather than a node type; a later release adds `:calls-name()` as the explicit spelling and gives the selector forms their own meaning.

### `:is-called` — Function Is Called

Matches function definitions that are called somewhere in the file.

> **Per file, by design** ([#472](https://github.com/teaguesterling/sitting_duck/issues/472)). A call in one file does not count for a definition in another file. For a call graph across files, use `ast_dead_code` or `ast_callers_of`.

```sql
-- Functions that are actually called
SELECT name FROM ast_select('src/**/*.py', '.func:is-called');

-- Unused functions (defined but never called)
SELECT name FROM ast_select('src/**/*.py', '.func:not(:is-called)');
```

### `:is-referenced` — Definition Is Referenced

Matches definitions that are referenced somewhere outside themselves:

```sql
-- Variables that are actually used
SELECT name FROM ast_select('src/**/*.py', '.var:is-referenced');

-- Dead code: defined but never referenced
SELECT name FROM ast_select('src/**/*.py', '.func:not(:is-referenced)');
```

> **A definition does not reference itself** ([#147](https://github.com/teaguesterling/sitting_duck/issues/147)). References from inside the definition's own subtree do not count. That includes a **recursive call**: a function called only by itself is not referenced, because dead-code detection is what this pseudo-class is for. A definition's own name is a separate node carrying the reference flag, so without this rule every named definition referenced itself and `:not(:is-referenced)` was always empty.
>
> `ast_dead_code()` answers a different question and may disagree here. It matches on name alone, counts a self-call as a call, and excludes `main`, `setup`, `teardown`, `init`, `constructor` and dunder names outright.

### `:exported` — Visible Outside the File

Matches definitions that the language treats as visible outside the file. All 28
language adapters give a rule. Eleven of them:

| Language | Rule |
|---|---|
| Python | the name does not start with `_` |
| Go | the name starts with a capital letter |
| Dart | the name does not start with `_` |
| C | no `static` storage class |
| C++ | namespace or global scope, or after `public:` |
| Ruby | public unless a preceding bare `private` or `protected` |
| Java | a `public` modifier; no modifier means package-private, so no |
| C# | a `public` or `internal` modifier |
| Rust | a `pub` visibility modifier |
| JavaScript | the declaration, or its parent, is an `export` statement |
| TypeScript | the same, or an explicit `public` modifier |

**A public method matches in most of these languages, and not in JavaScript.**
Measured on an `export class` holding one method:

```
js  class_declaration    Service        exported
js  method_definition    publicMethod   NOT exported
ts  method_definition    publicMethod   exported       -- `public` is written
ts  method_definition    bareMethod     NOT exported
py  function_definition  public_method  exported
```

JavaScript's rule tests the declaration and its parent for `export`. A method's
parent is the class body, so a method can never match. TypeScript adds a test
for an accessibility modifier, so a method matches only where `public` is
written.

A definition inside a function body does not match, whatever its name (#148).
Nothing can import a name bound inside a function body, so the language's own
visibility rule is not sufficient on its own.

Dart needs its own rule, because its `function_signature` carries the
function's name and is a *sibling* of its `function_body`, not its parent.
Since v1.22.0 (#314) the walker treats a Dart `function_body`,
`function_expression_body` or `formal_parameter_list` as being inside a
function directly, so a Dart local or parameter no longer matches. In earlier
releases both did.

```
dart    local_variable_declaration  localSecret  does not match
python  assignment                  localSecret  does not match
```

```sql
-- Public API surface
SELECT name, type FROM ast_select('src/**/*.py', ':exported');

-- Exported but never referenced internally
SELECT name FROM ast_select('src/**/*.py', ':exported:not(:is-referenced)');
```

For module-level definitions only, use `ast_exports()`. It adds the
module-scope condition that `:exported` does not apply:

```sql
SELECT name, type FROM ast_exports('src/**/*.py');
```

### Pseudo-Elements (`::` — Navigation)

Pseudo-elements return *different* nodes rather than filtering. They navigate FROM matched nodes to related nodes.

#### Tree Navigation

```sql
-- Parent node
SELECT * FROM ast_select('src/*.py', 'return_statement::parent');

-- Enclosing scope
SELECT * FROM ast_select('src/*.py', '.func#inner::scope');

-- Nearest enclosing definition (function, class, variable)
SELECT * FROM ast_select('src/*.py', 'return_statement::parent-definition');

-- Adjacent siblings
SELECT * FROM ast_select('src/*.py', '.func#validate::next-sibling');
SELECT * FROM ast_select('src/*.py', '.func#validate::prev-sibling');
-- ::previous-sibling is accepted as an alias for ::prev-sibling
```

#### Call Graph Navigation

```sql
-- Functions that call this function
SELECT name FROM ast_select('src/*.py', '.func#get_user::callers');

-- What this function calls
SELECT name FROM ast_select('src/*.py', '.func#main::callees');

-- WHERE this function is called — the call expressions themselves
SELECT file_path, start_line FROM ast_select('src/*.py', '.func#main::call-sites');
```

> **`::callers` vs `::call-sites`.** `::callers` returns the *functions* doing the
> calling, so a call with no enclosing function has no caller to return. That makes
> `.func#main::callers` empty for the common `if __name__ == '__main__': main()`
> pattern — correct for "which functions call main", useless for "where is main
> called". `::call-sites` answers the second question: it returns the call nodes
> regardless of where they sit, including module level.

### Pseudo-Element Quick Reference

| Pseudo-element | Returns | Cardinality |
|---|---|---|
| `::parent` | Parent node | 1 |
| `::scope` | Enclosing scope node (the **map**; compare `:is-scope` / `:in-scope`) | 1 |
| `::parent-definition` | Nearest enclosing definition | 1 |
| `::next-sibling` | Next sibling | 1 |
| `::prev-sibling` | Previous sibling | 1 |
| `::callers` | Functions that call this | N |
| `::callees` | Calls made directly by this (immediate scope; nested lambdas excluded) | N |
| `::call-sites` | The call expressions invoking this, anywhere — including module level, which `::callers` cannot return | N |

## Ordering

### `:precedes(type)` — Before a Sibling

```sql
-- Comments that appear before function definitions
SELECT peek FROM ast_select('src/*.py', 'comment:precedes(function_definition)');

-- Import statements before class definitions (:precedes arg is an EXACT type)
SELECT name FROM ast_select('src/*.py', 'import_statement:precedes(class_definition)');
```

### `:follows(type)` — After a Sibling

```sql
-- Functions defined after a class (:follows arg is an EXACT type)
SELECT name FROM ast_select('src/*.py', 'function_definition:follows(class_definition)');

-- Statements after imports (module-level constants, etc.)
SELECT peek FROM ast_select('src/*.py', 'expression_statement:follows(import_statement)');
```

These provide the reverse direction that CSS combinators (`~`, `+`) can't express. `A ~ B` returns B; `:precedes(B)` returns the A nodes.

## Modifiers

```sql
-- Async functions
SELECT name FROM ast_select('src/*.py', '.func:async');

-- Static methods
SELECT name FROM ast_select('src/*.java', '.func:static');

-- Abstract classes
SELECT name FROM ast_select('src/*.java', '.class:abstract');

-- Const/final variables
SELECT name FROM ast_select('src/*.js', '.var:const');

-- Access modifiers
SELECT name FROM ast_select('src/*.java', '.func:public');
SELECT name FROM ast_select('src/*.java', '.func:private');
SELECT name FROM ast_select('src/*.java', '.func:protected');
```

## Annotations

```sql
-- Decorated functions (have any annotation/decorator)
SELECT name FROM ast_select('src/*.py', '.func:decorated');

-- Functions with type annotations
SELECT name FROM ast_select('src/*.py', '.func:typed');

-- Functions without a return type (void/None)
SELECT name FROM ast_select('src/*.py', '.func:void');

-- Functions with variadic parameters (*args, **kwargs, ...rest)
SELECT name FROM ast_select('src/*.py', '.func:variadic');
```

## Pattern Matching

Two pseudo-classes parse their argument as real code and compare it structurally to the AST. They differ in *what* they compare against:

- **`:match("code")`** — the **current node** is the root of the parsed pattern. Strict: the target's type must equal the pattern root's type.
- **`:contains("code")`** — **some descendant** of the current node is the root of the parsed pattern. Equivalent to `:has(:match("code"))`.

### `:match("code")` — Current-Node Structural Match

Use `:match` when you know the type of node you're looking for and want to check it directly:

```sql
-- Find call expressions that are exactly db.execute() with no arguments
SELECT name FROM ast_select('src/*.py', 'call:match("db.execute()")');

-- Find return statements that return None
SELECT peek FROM ast_select('src/*.py', 'return_statement:match("return None")');
```

`.func:match("db.execute()")` returns **zero rows** — a function_definition is not a call node, so the types don't match. Use `:contains` for "function contains X".

### `:contains("code")` — Subtree Structural Match

Use `:contains` when you want to find a pattern *anywhere inside* a larger node:

```sql
-- Functions that contain a db.execute() call somewhere in their body
SELECT name FROM ast_select('src/*.py', '.func:contains("db.execute()")');

-- Functions containing a specific return pattern
SELECT name FROM ast_select('src/*.py', '.func:contains("return None")');

-- Classes that contain a self.db assignment anywhere inside
SELECT name FROM ast_select('src/*.py', '.class:contains("self.db = ___")');
```

### Wildcards and Semantics

Both pseudo-classes share the same pattern parser. Use `___` (triple underscore) as a wildcard for "any name":

```sql
-- Match any assignment to self.<something>
SELECT name FROM ast_select('src/*.py', '.func:contains("self.___ = ___")');
```

Both use DFS pre-order contiguity — a subtree is a contiguous slice of the node array, so structural matching becomes array substring matching. No recursive tree traversal. `:match` is a direct lookup on the current node; `:contains` scans descendants.

### One Pattern per Selector

Only one `:match` or `:contains` is supported per selector. To combine multiple patterns, chain `ast_select` calls via a CTE:

```sql
WITH execute_callers AS (
    SELECT * FROM ast_select('src/*.py', '.func:contains("db.execute()")')
)
SELECT f.name FROM execute_callers f
WHERE EXISTS (
    SELECT 1 FROM ast_select('src/*.py', '.func:contains("return ___")') r
    WHERE r.file_path = f.file_path AND r.node_id = f.node_id
);
```

## Custom Predicates

Define your own pseudo-classes by registering macros with the `ast_selector_predicate_<name>` naming convention. Once registered, use them in selectors as `:<name>` or `:<name>("arg")`.

### Setup

Dynamic custom predicates require the [`func_apply`](https://community-extensions.duckdb.org/extensions/func_apply.html) extension for runtime dispatch:

```sql
INSTALL func_apply FROM community;
PRAGMA sitting_duck_enable_dynamic_predicates;
```

The pragma loads `func_apply` and replaces the internal dispatch stub with a real `apply()`-based dispatcher. If `func_apply` isn't installed, the pragma raises a clear error with next steps.

### Defining a Predicate

A predicate macro takes two arguments: `node` (the AST row as a struct) and `arg` (the string argument from the selector, or `NULL` if none):

```sql
-- Predicate with an argument: :name_starts("prefix")
CREATE MACRO ast_selector_predicate_name_starts(node, prefix) AS (
    node.name IS NOT NULL AND starts_with(node.name, prefix)
);

-- Predicate with no argument: :is_deep
CREATE MACRO ast_selector_predicate_is_deep(node, arg) AS (
    node.depth >= 3
);

-- Predicate using semantic types: :is_test
CREATE MACRO ast_selector_predicate_is_test(node, arg) AS (
    node.name IS NOT NULL AND (
        starts_with(node.name, 'test_')
        OR starts_with(node.name, 'Test')
    )
);
```

The `node` struct contains all columns from `read_ast()` — `name`, `type`, `depth`, `semantic_type`, `peek`, `start_line`, `scope`, etc. Use any column to build your predicate logic.

### Using Custom Predicates

Custom predicates work exactly like built-in pseudo-classes:

```sql
-- With an argument
SELECT name FROM ast_select('src/*.py', '.func:name_starts("test_")');

-- Without an argument
SELECT name FROM ast_select('src/*.py', 'function_definition:is_deep');

-- Negation
SELECT name FROM ast_select('src/*.py', '.func:not(:is_test)');

-- Combined with built-in pseudo-classes
SELECT name FROM ast_select('src/*.py', '.func:named:is_deep');
SELECT name FROM ast_select('src/*.py', '.func:is_test:has(return_statement)');
```

### Discoverability

All registered predicates are discoverable via DuckDB's function catalog:

```sql
SELECT function_name
FROM duckdb_functions()
WHERE function_name LIKE 'ast_selector_predicate_%';
```

### Example: FTS Predicate

Combine with DuckDB's full-text search to find nodes by content:

```sql
-- Build a text index on the AST
CREATE TABLE code AS SELECT * FROM read_ast('src/**/*.py');
PRAGMA create_fts_index('code', 'node_id', 'peek');

-- Predicate that checks FTS relevance
CREATE MACRO ast_selector_predicate_mentions(node, term) AS (
    node.peek IS NOT NULL AND node.peek ILIKE '%' || term || '%'
);

-- Functions mentioning "database"
SELECT name FROM ast_select('src/**/*.py', '.func:mentions("database")');
```

### Error Messages

If you use a custom pseudo-class without the required setup, you'll get targeted guidance:

- **No `func_apply` installed**: suggests `INSTALL func_apply FROM community;` then `PRAGMA sitting_duck_enable_dynamic_predicates;`
- **`func_apply` loaded but no matching macro**: reports the specific macro name that's missing

### Advanced: Custom Dispatch Without `func_apply`

Under the hood, custom predicates are dispatched through the `ast_dispatch_predicate(fn, node, arg)` macro. When `func_apply` is loaded, Sitting Duck registers this as a call to `apply()`. Without `func_apply`, it's a no-op stub.

You can replace this macro with your own dispatcher — no `func_apply` required:

```sql
CREATE OR REPLACE MACRO ast_dispatch_predicate(fn, node, arg) AS (
    CASE fn
        WHEN 'ast_selector_predicate_is_test'
            THEN node.name IS NOT NULL AND starts_with(node.name, 'test_')
        WHEN 'ast_selector_predicate_mentions'
            THEN node.peek IS NOT NULL AND node.peek ILIKE '%' || arg || '%'
        ELSE false
    END
);
```

This is useful in environments where you can't install community extensions, or when you have a fixed set of predicates and want to avoid the `func_apply` dependency.

---

## Quick Reference

| Pseudo-class | Meaning |
|---|---|
| **Containment** | |
| `:has(sel)` | Contains descendant matching sel |
| `:not(:has(sel))` | Does NOT contain descendant |
| `:match("code")` | Current node IS the parsed pattern root (direct match) |
| `:contains("code")` | Some descendant IS the parsed pattern root (subtree match) |
| **Positional** | |
| `:first-child` | First among siblings |
| `:last-child` | Last among siblings |
| `:nth-child(An+B)` | Sibling position (1-based): an integer, `odd`, `even`, or An+B |
| `:nth-of-type(An+B)` | Position among siblings of the same type |
| `:first-of-type` | First among siblings of the same type |
| `:last-of-type` | Last among siblings of the same type |
| `:nth-seen(N)`, `:Nth(N)` | The Nth match of the selector so far, per file, in document order (not CSS) |
| `:nth-in-doc(N)` | The Nth node in the file that matches the last compound; the combinator applies after the count (not CSS) |
| `:empty` | No children |
| `:root` | Top-level node (depth 0) |
| **Structural** | |
| `:named` | Has a non-empty name |
| `:syntax` | Syntax-only token (keyword, punctuation) |
| `:definition` | Introduces a name with implementation |
| `:reference` | Uses a name |
| `:declaration` | Introduces a name without implementation |
| **Scope** | |
| `:is-scope` | Is a scope boundary (optionally of a kind/name) |
| `:in-scope(type)` | Contained within nearest scope of type (scope-aware) |
| **Call Graph** | |
| `:calls(name)` | Function directly calls name (immediate scope; nested lambdas excluded) |
| `:called-by(name)` | Immediate enclosing function is name (a lambda counts as the function) |
| `:is-called` | Function is called somewhere |
| `:is-referenced` | Definition is referenced somewhere |
| `:exported` | Definition the language treats as visible outside the file |
| **Ordering** | |
| `:precedes(type)` | Before a sibling of type |
| `:follows(type)` | After a sibling of type |
| **Modifiers** | |
| `:async` | Has async modifier |
| `:static` | Has static modifier |
| `:abstract` | Has abstract modifier |
| `:const` | Has const/final modifier |
| `:public` / `:private` / `:protected` | Access modifiers |
| **Annotations** | |
| `:decorated` | Has decorators/annotations — boolean only; to filter on *which*, use `[annotation*=x]` |
| `:typed` | Has type annotation/signature — boolean only; to filter on *what*, use `[signature=x]` |
| `:void` | No return type |
| `:variadic` | Has variadic parameters (*args, ...rest) |
| **Custom** | |
| `:<name>` | User-defined predicate (requires `func_apply`) |
| `:<name>("arg")` | User-defined predicate with argument |

---

## See Also

- [CSS Selectors Overview](css-selectors.md) — Combinators, compound selectors, API reference
- [Node Type Selectors](node-type-selectors.md) — Three tiers of type specificity
- [Attribute Selectors](css-attributes.md) — Query by name, modifier, annotation, and more
- [Semantic Type Aliases](semantic-aliases.md) — Full alias table for `.semantic` selectors
