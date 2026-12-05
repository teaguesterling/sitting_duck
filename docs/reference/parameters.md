# Parameters Reference

Complete reference for all `read_ast()` parameters.

## Required Parameters

### File Patterns

**Type:** `VARCHAR` or `LIST(VARCHAR)`

Specify which files to parse.

```sql
-- Single file
SELECT * FROM read_ast('main.py');

-- Glob pattern
SELECT * FROM read_ast('src/**/*.py');

-- File array
SELECT * FROM read_ast(['main.py', 'utils.py']);

-- Mixed array
SELECT * FROM read_ast(['src/**/*.py', 'lib/**/*.js', 'main.cpp']);
```

#### Glob Syntax

| Pattern | Matches |
|---------|---------|
| `*` | Any characters except `/` |
| `**` | Any path (recursive) |
| `?` | Single character |
| `[abc]` | Character set |
| `{a,b}` | Alternatives |

---

## Language Parameter

**Type:** `VARCHAR`
**Default:** `'auto'`

Override automatic language detection.

```sql
-- Auto-detect (default)
SELECT * FROM read_ast('script.py');

-- Explicit language: parse only the files with that language's extensions.
-- A file with another extension is skipped, not parsed as that language
-- (here the .js and .txt files in src/ are skipped).
SELECT * FROM read_ast('src/*', 'python');

-- The same, as a named parameter (since v1.21.0, #395).
-- Give the language once: positional and named together is an error.
SELECT * FROM read_ast('src/*', language := 'python');

-- For arrays (applies to all files)
SELECT * FROM read_ast(['src/*', 'lib/*'], 'javascript');
```

### Supported Languages

| Language | Identifier | Extensions |
|----------|------------|------------|
| Python | `'python'` | `.py` |
| JavaScript | `'javascript'` | `.js`, `.jsx` |
| TypeScript | `'typescript'` | `.ts` |
| TSX | `'tsx'` | `.tsx` |
| Java | `'java'` | `.java` |
| C | `'c'` | `.c`, `.h` |
| C++ | `'cpp'` | `.cpp`, `.hpp`, `.cc` |
| C# | `'csharp'` | `.cs` |
| Go | `'go'` | `.go` |
| Rust | `'rust'` | `.rs` |
| Ruby | `'ruby'` | `.rb` |
| PHP | `'php'` | `.php` |
| Swift | `'swift'` | `.swift` |
| Kotlin | `'kotlin'` | `.kt`, `.kts` |
| Lua | `'lua'` | `.lua` |
| R | `'r'` | `.r`, `.R` |
| Dart | `'dart'` | `.dart` |
| Zig | `'zig'` | `.zig` |
| SQL | `'sql'` | `.sql` |
| DuckDB | `'duckdb'` | `.duckdb` |
| Dart | `'dart'` | `.dart` |
| Markdown | `'markdown'` | `.md`, `.markdown` |
| HTML | `'html'` | `.html`, `.htm` |
| CSS | `'css'` | `.css` |
| JSON | `'json'` | `.json` |
| Bash | `'bash'` | `.sh`, `.bash` |
| HCL | `'hcl'` | `.hcl`, `.tf`, `.tfvars` |
| GraphQL | `'graphql'` | `.graphql`, `.gql` |
| TOML | `'toml'` | `.toml` |

---

## Optional Parameters

### `ignore_errors`

**Type:** `BOOLEAN`
**Default:** `false`

Continue processing when files fail to parse.

```sql
-- Stop on first error (default)
SELECT * FROM read_ast('**/*.py');

-- Continue despite errors
SELECT * FROM read_ast('**/*.py', ignore_errors := true);
```

---

### `context`

**Type:** `VARCHAR`
**Default:** `'native'`

Control semantic analysis depth.

| Value | Description | Performance |
|-------|-------------|-------------|
| `'none'` | Raw AST only | Fastest |
| `'node_types_only'` | + Semantic types | Fast |
| `'normalized'` | + Names | Medium |
| `'native'` | Full extraction | Detailed |

```sql
-- Fastest (raw AST)
SELECT * FROM read_ast('file.py', context := 'none');

-- Full analysis (default)
SELECT * FROM read_ast('file.py', context := 'native');
```

---

### `source`

**Type:** `VARCHAR`
**Default:** `'lines'`

Control source text extraction.

Control which **source-location columns** are emitted. Despite the name, no level
retains per-node source *text* — `'full'` means "all position information", not
"the source code".

| Value | Columns added |
|-------|---------------|
| `'none'` | none |
| `'path'` | `file_path`, `language` |
| `'lines_only'` | `file_path`, `language`, `start_line`, `end_line` |
| `'lines'` | same as `'lines_only'` |
| `'full'` | the above plus `start_column`, `end_column`, `start_byte`, `end_byte` |

Column and byte positions need `source := 'full'`; at the default `'lines'` they are not in the result, for `parse_ast` as for `read_ast`.

Columns not listed for a level are absent from the result schema entirely, not
NULL-filled. `'lines_only'` and `'lines'` yield identical flat output.

Line and column numbers are **1-based**; `start_byte` / `end_byte` are
**0-based and half-open** (`[start_byte, end_byte)`), passed straight through
from tree-sitter. The byte columns were added in PR #198 — select by name rather
than position, since `'full'` adds four columns, not two.

```sql
-- No source location columns at all
SELECT * FROM read_ast('file.py', source := 'none');

-- All position columns, including byte offsets
SELECT * FROM read_ast('file.py', source := 'full');
```

---

### `structure`

**Type:** `VARCHAR`
**Default:** `'full'`

Control tree structure extraction.

| Value | Description |
|-------|-------------|
| `'none'` | No structure info |
| `'minimal'` | Basic structure |
| `'full'` | Complete structure |

```sql
-- Minimal structure
SELECT * FROM read_ast('file.py', structure := 'minimal');
```

---

### `peek`

**Type:** `ANY`
**Default:** `'smart'`

Control source code snippet extraction.

| Value | Description |
|-------|-------------|
| `'none'` | No peek |
| `'smart'` | Intelligent truncation |
| `'full'` | Complete source |
| Integer | Character limit |

```sql
-- No peek
SELECT * FROM read_ast('file.py', peek := 'none');

-- Custom size
SELECT * FROM read_ast('file.py', peek := 200);

-- Smart truncation (default)
SELECT * FROM read_ast('file.py', peek := 'smart');
```

---

### `+schema` Extraction Suffix

**Available on:** `context`, `source`, `structure`, `peek`
**Introduced:** v1.7.0

Any of the extraction-level parameters can take a `+schema` suffix that **keeps all columns in the output schema as NULLs** without computing them. This gives SQL macros and downstream queries a stable schema even when they only need a subset of columns — the expensive data is skipped but the columns are still present.

```sql
-- Skip peek computation (the expensive part) but keep the peek column
-- in the schema so macros that reference it don't break.
SELECT name, peek FROM read_ast('file.py', peek := 'none+schema');
-- peek column is always NULL, but it exists.

-- Keep all context columns in the schema, compute only up to normalized level.
-- native-level fields (parameters, modifiers, annotations, signature_type)
-- will be NULL even though they appear in the output.
SELECT * FROM read_ast('file.py', context := 'normalized+schema');
```

**Why use it:** the primary use case is SQL macros that need to declare a stable output schema regardless of which columns they actually populate. `ast_select` uses `peek := 'none+schema'` internally to skip peek computation while keeping the column available for selectors that reference it.

**What it affects:** only the data is suppressed — the column remains in the output schema, typed normally, with NULL values. Any query that references a suppressed column sees NULL without erroring.

---

### `peek_size`

**Type:** `INTEGER`
**Default:** `120`

Legacy. Peek size in characters. Prefer `peek := '250'`.

`peek_size` takes effect in three cases (since v1.21.0, #395):

- Alone, with no peek level given, the peek is `peek_size` characters. A
  `peek_size` that is given counts at every value, the default `120` included.
- With `peek_mode := 'custom'`, the peek is `peek_size` characters.
- With a numeric size in `peek` or `peek_mode`, `peek_size` wins: `peek := '20', peek_size := 50` gives a 50-character peek.

Beside a named level (`'none'`, `'smart'`, `'full'`, with or without `'+schema'`), it has no effect.

Before v1.21.0, `peek_size` alone had no effect.

```sql
SELECT * FROM read_ast('file.py', peek := '250');
-- legacy equivalents
SELECT * FROM read_ast('file.py', peek_size := 250);
SELECT * FROM read_ast('file.py', peek_mode := 'custom', peek_size := 250);
```

---

### `peek_mode`

**Type:** `VARCHAR`
**Default:** `'smart'`

Legacy. Peek extraction mode. Prefer `peek`. When both are given, `peek_mode` wins.

Accepted values (case is ignored):

| Value | Effect |
|-------|--------|
| `'none'` | No `peek` column |
| `'smart'` | Default peek text |
| `'full'` | Full node text |
| `'custom'` | Peek of `peek_size` characters |
| a numeric size, such as `'200'` | Peek of that many characters. A `peek_size` given beside it wins |
| any of the above with `'+schema'` appended, such as `'none+schema'` | Same peek, and the output keeps the full schema columns; with `'none+schema'` the `peek` column stays, all NULL |

Any other value is an Invalid Input Error.

```sql
SELECT * FROM read_ast('file.py', peek_mode := 'smart');
```

---

### `max_depth`

**Type:** `INTEGER`
**Default:** `-1` (unlimited)
**Introduced:** v1.8.0

Limit AST tree depth at parse time. Nodes beyond the specified depth are not emitted. Boundary nodes at the depth limit have `children_count = 0` and `descendant_count = 0`.

```sql
-- Root node only
SELECT * FROM read_ast('file.py', max_depth := 0);

-- Root + direct children
SELECT * FROM read_ast('file.py', max_depth := 1);

-- Unlimited (default)
SELECT * FROM read_ast('file.py', max_depth := -1);
```

---

### `prune`

**Type:** `LIST(VARCHAR)`
**Default:** `[]` (no pruning)
**Introduced:** v1.8.0

Remove categories of nodes at parse time. The tree is automatically healed — `parent_id`, `children_count`, `descendant_count`, and `sibling_index` stay valid after pruning.

```sql
-- Remove syntax-only nodes
SELECT * FROM read_ast('file.py', prune := ['syntax']);

-- Remove comments and literals
SELECT * FROM read_ast('file.py', prune := ['comments', 'literals']);

-- Combine with max_depth
SELECT * FROM read_ast('file.py', prune := ['syntax'], max_depth := 3);
```

Available policies:

| Policy | Removes | Mode |
|--------|---------|------|
| `syntax` | Syntax-only nodes (keywords, operators, brackets) | Re-parents children |
| `comments` | Comment nodes | Re-parents children |
| `punctuation` | Parser punctuation tokens | Re-parents children |
| `unnamed` | Nodes with empty names | Re-parents children |
| `literals` | Literal value nodes | Drops subtree |
| `imports` | Import/use statements | Drops subtree |
| `types` | Type annotation nodes | Drops subtree |
| `leaves` | Leaf nodes (no children) | Re-parents children |
| `internal` | Non-exported internal definitions | Drops subtree |

**`internal` in detail.** It drops any name binding that `is_exported(flags)`
does not set. Inside a function body it drops only what another file could have
imported had it been at top level — functions and classes — and keeps locals,
parameters and destructuring targets. Those are not exported either, correctly
so, but dropping them removes the body of every function the policy keeps. So
`prune := ['internal']` gives you the public API surface with its
implementations intact, not a list of signatures.

**Re-parents children**: The pruned node is removed but its children are attached to the grandparent. **Drops subtree**: The node and all its descendants are removed entirely.

---

### `batch_size`

**Type:** `INTEGER`

Batch size for streaming large file sets.

```sql
SELECT * FROM read_ast(['**/*.py', '**/*.js'], batch_size := 10);
```

---

## Parameter Combinations

### Maximum Performance

```sql
SELECT file_path, type, COUNT(*)
FROM read_ast(
    '**/*.py',
    context := 'none',
    source := 'none',
    structure := 'none',
    peek := 'none',
    ignore_errors := true
)
GROUP BY file_path, type;
```

### Full Analysis

```sql
SELECT *
FROM read_ast(
    'src/**/*.py',
    context := 'native',
    source := 'full',
    structure := 'full',
    peek := 'full'
);
```

### Balanced

```sql
SELECT file_path, type, name, start_line
FROM read_ast(
    'src/**/*.py',
    context := 'normalized',
    source := 'lines',
    peek := 120,
    ignore_errors := true
);
```

## Next Steps

- [Output Schema](output-schema.md) - Column reference
- [Core Functions](functions.md) - Function reference
- [Semantic Types](semantic-types.md) - Type system
