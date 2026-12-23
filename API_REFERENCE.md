# Sitting Duck API Reference

**Complete reference for the Sitting Duck DuckDB extension - accurate documentation for the current implementation.**

## Table of Contents

1. [Core Table Functions](#core-table-functions)
2. [Scalar Functions](#scalar-functions)
3. [Utility Functions](#utility-functions)
4. [Semantic Type System](#semantic-type-system)
5. [Language Support](#language-support)
6. [Runtime Language Registration](#runtime-language-registration)
7. [Common Usage Patterns](#common-usage-patterns)

---

## Core Table Functions

### `read_ast(file_patterns, [language], [options...])`

**Main parsing function** - Reads source code files and returns a flattened AST table.

**Parameters:**
- `file_patterns` (VARCHAR | LIST(VARCHAR)): File path(s) or glob pattern(s)
  - Single file: `'script.py'`
  - Single pattern: `'src/**/*.py'`
  - **Array of patterns (NEW!)**: `['src/**/*.py', 'lib/**/*.js', 'main.cpp']`
  - Cross-language: `'**/*.{py,js,cpp}'` or `['**/*.py', '**/*.js', '**/*.cpp']`
- `language` (VARCHAR, optional): Language override (auto-detected from extension if omitted)
- `ignore_errors` (BOOLEAN, optional): Continue processing when encountering syntax errors (default: false)
- `peek` (VARCHAR | INTEGER, optional): How much source text to put in the `peek`
  column (default: `'smart'`). Accepts:
  - `'none'` — omit the `peek` column entirely
  - `'smart'` — a short preview, currently capped at 80 characters
  - `'full'` — the node's complete source text, however large
  - an INTEGER — requested preview size in characters
  - any of the above with `'+schema'` appended (e.g. `'none+schema'`) to keep the
    column in the schema while suppressing its content

  A numeric `peek` is honoured exactly: `peek := '20'` yields peeks of at most
  20 characters, `peek := '400'` at most 400. This is the middle ground between
  `'smart'` (fixed 80-character cap) and `'full'` (unbounded), and it is the
  setting to reach for on minified input — see "Extracting source from minified
  files" below.

> **Superseded parameters.** `peek_size` (INTEGER) and `peek_mode` (VARCHAR) are
> legacy and retained only for backward compatibility. Use `peek` instead.
> Note that `peek_mode` takes `'none' | 'smart' | 'full' | 'custom'` — *not*
> `'auto' | 'chars' | 'lines'`, which are not valid values and are rejected.

**Returns:** Table with complete AST node data

| Column | Type | Description |
|--------|------|-------------|
| `node_id` | BIGINT | Unique node identifier |
| `type` | VARCHAR | Language-specific AST node type |
| `name` | VARCHAR | Node name/identifier (NULL if not applicable) |
| `file_path` | VARCHAR | Source file path |
| `language` | VARCHAR | Detected programming language |
| `start_line` | UINTEGER | Starting line number (1-based) |
| `end_line` | UINTEGER | Ending line number (1-based) |
| `start_column` | UINTEGER | Starting column (1-based). **Only present when `source := 'full'`** — see note below |
| `end_column` | UINTEGER | Ending column (1-based). **Only present when `source := 'full'`** — see note below |
| `start_byte` | UINTEGER | Byte offset of the node's first byte (**0-based**). **Only present when `source := 'full'`** — see "Byte offsets" below |
| `end_byte` | UINTEGER | Byte offset one past the node's last byte (**0-based, exclusive**). **Only present when `source := 'full'`** |
| `parent_id` | BIGINT | Parent node ID (NULL for root) |
| `depth` | UINTEGER | Tree depth (0 for root) |
| `sibling_index` | INTEGER | Position among siblings (0-based) |
| `children_count` | UINTEGER | Number of direct children |
| `descendant_count` | UINTEGER | Total descendants (complexity metric) |
| `scope` | STRUCT | Scope info: `{current, function, class, module, stack}` — see [Output Schema](docs/reference/output-schema.md#scope) |
| `peek` | VARCHAR | Source code snippet for this node |
| `semantic_type` | SEMANTIC_TYPE | Universal semantic category; displays as a name such as `DEFINITION_FUNCTION`, stored as UTINYINT |
| `flags` | UTINYINT | Universal semantic flags (IS_SYNTAX_ONLY, NAME_ROLE, IS_SCOPE, IS_EXPORTED, IS_CONSTITUENT) — see [Universal Flags](#universal-flags) |
| `qualified_name` | STRUCT(semantic_type, name, index)[] | Scope-based path as a segment list, unique within a file |
| `signature_type` | VARCHAR | Type / return type information |
| `parameters` | STRUCT(name, type)[] | Function parameters with names and types |
| `modifiers` | VARCHAR[] | Access modifiers and keywords |
| `annotations` | VARCHAR | Decorator/annotation text |
| `receiver` | VARCHAR | Call receiver: the object a method is invoked on (#86) |

The table groups the columns by topic. `SELECT *` returns them in this order: `node_id, type, semantic_type, flags, name, qualified_name, signature_type, parameters, modifiers, annotations, receiver, file_path, language, start_line, end_line`, then the four `source := 'full'` columns, then `parent_id, depth, sibling_index, children_count, descendant_count, scope, peek`. `context` levels below `'native'` omit some of these; see [Column Availability](docs/reference/output-schema.md#column-availability-by-parameter).

> **Column availability.** `source := 'full'` is what adds the four positional
> columns `start_column`, `end_column`, `start_byte` and `end_byte`; every
> lower `source :=` level omits all four. (`source := '<level>+schema'`
> declares them at any level but fills them with NULL — that is what the
> `+schema` suffix means: the FULL schema with only the requested data.)
>
> **Select by name, not by position.** `start_byte` and `end_byte` were added
> (v1.x, tracker 048 #2) immediately after `end_column`, inside the positional
> group where they belong. At `source := 'full'` — and only there — that moves
> the seven columns after them two positions right:
>
> | column | position before | position after |
> |---|---|---|
> | `parent_id` | 18 | 20 |
> | `depth` | 19 | 21 |
> | `sibling_index` | 20 | 22 |
> | `children_count` | 21 | 23 |
> | `descendant_count` | 22 | 24 |
> | `scope` | 23 | 25 |
> | `peek` | 24 | 26 |
>
> Every one of those columns keeps its name, its declared type and its value
> for every node — nothing was altered, two columns were inserted. So anything
> that names its columns (`SELECT peek FROM …`, or any of the `ast_*` macros,
> all of which reference columns by name) is unaffected. The only code that
> notices is code that consumes `SELECT *` **by ordinal** at
> `source := 'full'`: a positional unpack, a `read_csv`-style column index, a
> client binding that reads result columns by number. Name your columns and
> this cannot reach you — which is the right habit against every future
> addition, not just this one.
>
> Lower `source :=` levels are byte-for-byte unchanged, schema and values.
>
> For `docs/releases/`, ready to paste under **Upgrading**: *"`read_ast` /
> `parse_ast` with `source := 'full'` gained two columns, `start_byte` and
> `end_byte`, inserted after `end_column`; `parent_id`, `depth`,
> `sibling_index`, `children_count`, `descendant_count`, `scope` and `peek`
> therefore each shift two positions right at that one source level, with
> their names, types and values unchanged — select columns by name rather than
> by ordinal. All lower `source :=` levels are unchanged."*
>
> **Older builds returned 0.** A community build reporting `extension_version`
> `f7b9c60` returned `start_column = 0` for all 169 nodes of
> `test/data/test_native_context.py` under `source := 'full'`. Line numbers were
> unaffected, so anything spot-checking `start_line` looked correct.
>
> This is **already fixed in v1.9.0 and later** — verified against the community
> build reporting `1da4374`, which returns 52 distinct column values on that same
> file. If you see zeros, check what you actually have loaded before anything
> else: `SELECT extension_version, install_path FROM duckdb_extensions() WHERE
> extension_name = 'sitting_duck'`.

### Byte offsets (`start_byte` / `end_byte`)

`source := 'full'` also exposes `start_byte` and `end_byte`: tree-sitter's own
absolute byte positions for the node, surfaced verbatim.

**They are 0-based and half-open — `[start_byte, end_byte)` — unlike
`start_line` / `start_column` / `end_line` / `end_column`, which are all
1-based.** The same row therefore carries 1-based line/column numbers next to
0-based byte offsets. That asymmetry is deliberate: the bytes are exactly what
tree-sitter reports, so `end_byte - start_byte` is the node's length in bytes
and no off-by-one correction is needed to slice it.

**Slicing is byte-indexed, and DuckDB's `substring()` is not.** On VARCHAR,
`substring()` counts *characters*: `substring('héllo', 2, 2)` is `'él'`, not the
two bytes at offset 1. DuckDB v1.5.6 has no `substring(BLOB, …)` overload
either. The byte-exact primitive is to hex-encode first — `to_hex()` of a BLOB
is pure ASCII at exactly two characters per byte, so character indexing over
the hex string *is* byte indexing over the bytes:

```sql
-- the exact bytes of every node of a file
SELECT n.node_id, n.type,
       decode(from_hex(substring(f.hex, 2 * n.start_byte + 1,
                                        2 * (n.end_byte - n.start_byte)))) AS exact_source
FROM read_ast('src/main.py', source := 'full') n
JOIN (SELECT filename, to_hex(content) AS hex FROM read_blob('src/main.py')) f
  ON f.filename = n.file_path;
```

Use `read_blob()` rather than `read_text()` so nothing can normalize the bytes
on the way in.

**There is a second, cheaper primitive: `blob[i:j]`.** DuckDB's list-slice
operator applies to BLOB and is **1-based inclusive and byte-indexed**, so the
same slice is `content[start_byte + 1 : end_byte]` — no hex round trip, and
O(slice) rather than O(file) per slice. `src/sql_macros/ast_patch.sql` has
relied on it since it landed, and `src/sql_macros/ast_unparse.sql`'s byte-exact
splice uses it; the two spellings were verified to agree byte for byte on every
node of the CRLF + multi-byte fixtures (`test/sql/ast_unparse_exact.test` §4a
asserts the agreement, and `scripts/verify_unparse_byte_exact.sh` re-checks it
on every run). Prefer `blob[i:j]`; the hex form above remains the right answer
for anything that must slice a *VARCHAR* by byte, and is useful precisely
because it has no UTF-8 validity constraint — a boundary planted inside a
multi-byte sequence yields wrong hex rather than a `decode()` error, which is
what makes it the right tool for a negative control.

**Byte-exact unparse now exists.** `ast_unparse_exact(path)` splices these
offsets back into the original file, byte for byte — see
[`ast_unparse_exact`](#ast_unparse_exactpath-language--null--byte-exact-round-trip).

**Why not reconstruct from line/column?** `start_column` is itself a byte offset
*within its line*, so an absolute position can in principle be rebuilt from
line starts — but doing so means re-deriving every line's start offset from the
text, which has to get multi-byte characters and mixed line endings (LF vs
CRLF) right. Byte offsets make exact extraction a slice instead of a
reconstruction; this is the substrate for byte-exact unparse
(`write_ast(read_ast(x, source := 'full')) = x`).

**Not available for the `duckdb` language adapter.** The `duckdb` adapter wraps
DuckDB's own SQL parser rather than tree-sitter, and has no byte positions to
report — it already hardcodes `start_line`/`end_line`/`start_column`/
`end_column` to `1`, and reports `start_byte = end_byte = 0` for every node.
Byte offsets are meaningful for tree-sitter-backed languages only. A zero-width
range is at least a self-evidently empty slice rather than a plausible-looking
wrong one, but do not read it as a position.

### Extracting source from minified files

Minified bundles are the hard case for source extraction, because every node
reports `start_line = end_line = 1`: a single "line" can be tens of thousands of
characters, so line-addressed extraction returns the whole file.

This matters because **every `ast_get_source*` function is line-addressed**
(`ast_get_source(file_path, start_line, end_line)`,
`ast_get_source_numbered(...)`, `ast_get_source_line(file_path, line_num)`).
On minified input they cannot isolate a node.

Two character-oriented paths remain, and on v1.9.0+ both work:

| Approach | Minified input |
|---|---|
| `ast_get_source*` | Unusable — line-addressed, and everything is line 1 |
| `start_column` / `end_column` | Works (v1.9.0+) — the only way to locate a node *within* the single line |
| `peek := 'smart'` | Works, but capped at 80 characters |
| `peek := <integer>` | Works — an explicit character budget, e.g. `peek := '400'` |
| `peek := 'full'` | Works, but unbounded — a single node can be tens of KB |

On a 40-function minified bundle, `source := 'full'` reports one distinct
`start_line` and 600 distinct `start_column` values — so the columns carry all
the positional information the line numbers have lost, and a node can be sliced
out of the raw text by character offset.

**Practical recommendation:** use `peek := 'smart'` for triage (safe and
bounded), a numeric `peek` when 80 characters is too few but `'full'` is too
much, and `peek := 'full'` when you need the complete node and can tolerate the
size. Combine with `semantic_type` to narrow the node set first — for
example `semantic_type = 144` (FLOW_CONDITIONAL) to find decision sites rather
than every textual match:

```sql
SELECT type, name, peek
FROM read_ast('bundle.js', peek := 'full')
WHERE semantic_type = 144 AND peek LIKE '%win32%';
```

**Examples:**
```sql
-- Parse single file with auto-detection
SELECT * FROM read_ast('main.py');

-- Parse multiple files with glob pattern
SELECT file_path, COUNT(*) as nodes
FROM read_ast('src/**/*.py', ignore_errors := true)
GROUP BY file_path;

-- Parse multiple patterns using DuckDB-style arrays (NEW!)
SELECT file_path, language, COUNT(*) as nodes
FROM read_ast([
    'src/**/*.py',    -- All Python files in src/
    'lib/**/*.js',    -- All JavaScript files in lib/
    'main.cpp',       -- Specific C++ file
    'tests/**/*.ts'   -- All TypeScript test files
], ignore_errors := true)
GROUP BY file_path, language
ORDER BY nodes DESC;

-- Mixed files and patterns with language override
SELECT file_path, name, start_line
FROM read_ast(['**/*.py', '**/*.js'], 'auto', ignore_errors := true)
WHERE semantic_type = 240; -- DEFINITION_FUNCTION

-- Array with explicit language (applies to all files)
SELECT * FROM read_ast(['script1.py', 'script2.py'], 'python');

-- Find cross-language patterns using arrays
SELECT language, COUNT(*) as import_count
FROM read_ast(['**/*.py', '**/*.js', '**/*.java'], ignore_errors := true)
WHERE semantic_type = 48; -- EXTERNAL_IMPORT
GROUP BY language;
```

### `parse_ast(source_code, language)`

**String parsing function** - Parses source code string directly.

**Parameters:**
- `source_code` (VARCHAR): Source code to parse
- `language` (VARCHAR): Programming language (required)

**Returns:** Same schema as `read_ast()` but with synthetic file_path

**Example:**
```sql
SELECT node_id, type, name, semantic_type
FROM parse_ast('def hello(): return "world"', 'python')
WHERE semantic_type = 240; -- Functions only
```

### DuckDB-Consistent Array Interface

**Pattern arrays follow DuckDB conventions** (like `read_csv`, `read_parquet`) for maximum consistency.

#### Function Overloads
```sql
-- Single pattern (VARCHAR)
SELECT * FROM read_ast('main.py');
SELECT * FROM read_ast('main.py', 'python');

-- Pattern array (LIST(VARCHAR)) - NEW!
SELECT * FROM read_ast(['src/**/*.py', 'lib/**/*.js']);
SELECT * FROM read_ast(['**/*.py'], 'python');
```

#### Array Features
- **File deduplication**: Multiple patterns matching the same file return it only once
- **Sorted output**: Results are consistently ordered by file path (DuckDB convention)
- **Error handling**: Use `ignore_errors := true` for robust multi-pattern processing
- **Parameter validation**: Clear error messages for invalid inputs

#### Array Error Handling
```sql
-- Empty array error
SELECT * FROM read_ast([]);
-- Error: File pattern list cannot be empty

-- NULL values error  
SELECT * FROM read_ast(['file.py', NULL]);
-- Error: File pattern list cannot contain NULL values

-- Wrong type error
SELECT * FROM read_ast(123);
-- Error: File patterns must be VARCHAR or LIST(VARCHAR)

-- Handle mixed valid/invalid patterns gracefully
SELECT COUNT(*) FROM read_ast([
    'valid_file.py',
    'nonexistent_file.py'
], ignore_errors := true);
-- Processes valid files, skips invalid ones
```

---


## Utility Functions

### `ast_supported_languages()`

**Language metadata** - Returns information about registered and built-in languages.

**Returns:** Table with:
- `language` (VARCHAR): Language identifier
- `extensions` (LIST(VARCHAR)): Supported file extensions
- `parser_type` (VARCHAR): Parser engine (`'tree-sitter'` or `'native'`)
- `node_type_count` (BIGINT): Total registered AST node types in grammar

**Example:**
```sql
SELECT language, parser_type, extensions, node_type_count
FROM ast_supported_languages()
ORDER BY language;
```

### `ast_type_map([language])`

**Grammar & taxonomy discovery** - Discover node type mappings, semantic classifications, and extraction strategies across all languages or for a specific language.

**Parameters:**
- `language` (VARCHAR, optional): Language filter (e.g. `'python'`, `'cpp'`)

**Returns:** Table with:
- `language` (VARCHAR): Programming language
- `node_type` (VARCHAR): Tree-sitter AST node type
- `semantic_type` (UTINYINT): Semantic code
- `semantic_name` (VARCHAR): Semantic name
- `selector` (VARCHAR): CSS selector alias
- `strategy` (VARCHAR): Extraction strategy
- `flags` (UTINYINT): Pre-configured node flags

**Example:**
```sql
SELECT language, node_type, strategy
FROM ast_type_map()
WHERE selector = '.func';
```

### `ast_unparse(path, [preset := ''])`

**AST unparsing & code generation** - Parses a file and reconstructs formatted source code from its AST, satisfying $\text{parse}(\text{unparse}(\text{parse}(S))) \equiv \text{parse}(S)$.

**Parameters:**
- `path` (VARCHAR): File path
- `preset` (VARCHAR, optional): Formatting preset, such as `'black'` or `'gofmt'`

**Returns:** Table with `file_path`, `source` (reconstructed source code)

Siblings: `ast_unparse_code(source_code, lang, [preset])` for a string, `ast_unparse_from(ast_table, [preset])` for a parsed AST table, `ast_unparse_custom(ast_table, rules_table)` for your own rules. See [Unparse](docs/reference/unparse.md).

**Example:**
```sql
SELECT source FROM ast_unparse('src/main.py', 'black');

CREATE TABLE my_ast AS SELECT * FROM parse_ast('def add(a, b): return a + b', 'python');
SELECT source FROM ast_unparse_from('my_ast');
```

### `ast_unparse_rules([language])`

**Unparser rules discovery** - Return active whitespace, indentation, and linebreak formatting rules.

**Parameters:**
- `language` (VARCHAR, optional): Language filter (omitted = all languages)

**Returns:** Table with `language`, `rule_kind`, `node_type`, `int_arg`, `str_arg`.

**Example:**
```sql
SELECT rule_kind, node_type, int_arg
FROM ast_unparse_rules('python');
```

### `ast_unparse_exact(path, [language := NULL])` — byte-exact round trip

**Byte-exact unparse.** Reproduces the file verbatim from its own AST, satisfying
the textual law that `source := 'full'` buys:

```
write_ast(read_ast(x, source := 'full')) = x          -- byte for byte
```

This is a different guarantee from `ast_unparse` above. `ast_unparse` and its
siblings reconstruct source from node types and names, never read a position
column, and **normalise inter-token whitespace** — which is conformant below
`source := 'full'`, where only the structural law
`read_ast(write_ast(read_ast(x))) = read_ast(x)` applies, and is not a bug
(issue #89). `ast_unparse_exact` instead **splices the original bytes**.

| | `ast_unparse*` | `ast_unparse_exact*` |
|---|---|---|
| guarantee | structural (tree survives) | **textual (byte for byte)** |
| needs `source := 'full'` | no | **yes** |
| needs the original bytes | no | **yes** (re-read, or the string argument) |
| whitespace | normalised | verbatim |
| hidden delimiters (kotlin string quotes) | lost | **recovered** |
| multi-file glob | one row per file | **errors** — scope to one file |
| cannot produce an answer | n/a | **errors**, never falls back |

**How it works — a splice over the leaf frontier.** The output is assembled
from byte ranges of the original bytes, in one ordered pass over the rows with
no descendants (`descendant_count = 0`), whose spans are therefore disjoint:

```
for each leaf, in (start_byte, end_byte, node_id) order:
    emit bytes [previous leaf's end_byte, this leaf's start_byte)   -- the GAP
    emit bytes [this leaf's start_byte,   this leaf's end_byte)     -- the LEAF
emit bytes [last leaf's end_byte, EOF)                              -- the TAIL
```

Every byte of the file is emitted exactly once, attributed either to a leaf or
to a gap. Because the gaps are computed from **byte offsets rather than from
grammar knowledge**, they recover whatever is not inside a leaf: inter-token
whitespace, leading and trailing whitespace outside the root's own span, and
**delimiters a grammar hides entirely** — tree-sitter-kotlin's `string_literal`
has no child node for its quote characters, so leaf *concatenation* cannot
recover them, while the splice emits them as gap bytes. No per-language
knowledge is involved at any point.

**Family:**

| macro | input | bytes come from |
|---|---|---|
| `ast_unparse_exact(path, language := NULL)` | a file path | `read_blob(path)`, in the same statement |
| `ast_unparse_exact_from(ast_table, files, language := NULL, file_path := NULL)` | a node table you already have | `read_blob(files)` |
| `ast_unparse_exact_code(source_code, language)` | an in-memory string | the string argument itself |
| `ast_unparse_exact_splice(ast_table, blob_table, language := NULL, file_path := NULL)` | the shared core | a relation of `(fp, cblob)` |

`files` is required on the `_from` form because DuckDB table functions accept
only literal arguments — there are no per-row lateral paths — so the bytes
cannot be looked up from a column. Pass the same path or glob used for
`read_ast`. This is the same constraint `ast_patch` documents.

`ast_unparse_exact_splice`'s `blob_table` argument is **trusted**: the macro
checks that the bytes are the right *length* for the parse, but cannot check
that they are that path's bytes at all. Prefer `ast_unparse_exact` (which
establishes them from the path in the same statement) or
`ast_unparse_exact_from`.

**`language :=` is an override, never a requirement.** The language is inferred
from the `language` column `read_ast`/`parse_ast` already emit; an explicit
`language :=` disambiguates a table that carries more than one. `file_path :=`
does the same for a table carrying more than one file.

**Returns:** Table with `file_path` (VARCHAR) and `source` (VARCHAR), one row.

**Examples:**
```sql
-- The law, in one statement.
SELECT source FROM ast_unparse_exact('src/main.py');

-- Verify it: compared as BLOBs, so no decode step can mask a difference.
SELECT encode(u.source) = b.content   -- true
FROM ast_unparse_exact('src/main.py') u, read_blob('src/main.py') b;

-- From a table you already have (pass the same path used for read_ast).
CREATE TABLE t AS SELECT * FROM read_ast('src/main.py', source := 'full');
SELECT source FROM ast_unparse_exact_from('t', 'src/main.py');

-- One file out of a multi-language table.
CREATE TABLE all_src AS
SELECT * FROM read_ast('src/**/*', source := 'full', ignore_errors := true);
SELECT source FROM ast_unparse_exact_from('all_src', 'src/**/*', file_path := 'src/main.py');

-- No file needed: the bytes are the string argument.
SELECT source = $code FROM ast_unparse_exact_code($code, 'python');
```

**It errors rather than guessing (issue #89).** Byte-exact output is impossible
without the original bytes, and returning normalised text where byte-exact text
was asked for is worse than returning nothing, because it looks like a round
trip. Every one of these raises:

| condition | why |
|---|---|
| `start_byte`/`end_byte` are NULL | parsed below `source := 'full'` (a `'<level>+schema'` parse declares the columns and fills them with NULL). Below `'full'` without `+schema` the columns do not exist and the macro fails to bind — also an error |
| more than one distinct `language` | no single textual answer; pass `language :=` |
| more than one distinct `file_path` | no single textual answer; pass `file_path :=` |
| no root row, or more than one | not one whole parse |
| row count ≠ `root.descendant_count + 1` | a **filtered subset**. This one matters: the missing nodes would be absorbed into the gaps and the output would be byte-exact anyway, looking right while proving nothing |
| the file is not readable via `files` | pass the same path used for `read_ast` |
| `file_path = '<inline>'` | in-memory `parse_ast` output has no file; use `ast_unparse_exact_code` |
| `root.end_byte ≠ octet_length(file)` | the file **changed since the parse** — see staleness below |
| any `end_byte` past end of file | likewise |
| leaf spans overlap | the frontier is not an antichain, so a splice would duplicate or drop bytes |

**Staleness, and what it cannot catch.** No extraction configuration retains
per-node source text, so the bytes are re-read at unparse time. The guard is
`root.end_byte = octet_length(file)`: tree-sitter's root node ends at EOF
(measured for all 26 tree-sitter languages, including empty, whitespace-only
and no-trailing-newline files), so any change to the file's **length** is
caught and errors. A **same-length edit is invisible**, exactly as for
`ast_patch`. Parse and unparse in one motion — `ast_unparse_exact(path)` does
both in one statement for precisely this reason — and do not cache a node table
across a file change.

**Not available for input that is not valid UTF-8.** `source` is VARCHAR, and
DuckDB requires VARCHAR to be valid UTF-8, so such a file cannot be returned
byte-exactly at all — `decode()` raises a conversion error. That is honest
failure rather than corruption, and it is worth contrasting with the
rules-based path: `read_ast` parses such a file happily (tree-sitter works on
bytes) and `ast_unparse` returns a *string* for it, having silently dropped the
offending bytes. Serving it would need a BLOB-returning variant.

**Not available for the `duckdb` language adapter**, for two reasons that both
outlive issue #197. PR #205 fixed that adapter's constant-zero
`children_count` / `sibling_index` / `depth`, so its tree structure is now
correct — but it still reports `start_byte = end_byte = 0` (and an empty
`file_path`) for every node, and its tree is an **AST rather than a CST**: no
node for any keyword, punctuation or comment, so no leaf frontier over it could
tile the text even if the offsets were there. `ast_unparse_exact` errors with a
dedicated message naming the missing byte positions, rather than letting the
readability or staleness guard fire first and misdiagnose it as a missing or
changed file.

**Verified by:** `test/sql/ast_unparse_exact.test` (61 assertions / 77 as the
runner counts them, covering all 26 tree-sitter languages, the CRLF +
multi-byte fixtures, every error path, and a negative control that plants a
one-byte boundary shift and a replaced leaf and requires both to be detected).
`scripts/verify_unparse_byte_exact.sh` sweeps a corpus with per-language
numbers; re-run it after a grammar bump.

### `COPY (<query>) TO '<path>' (FORMAT ast)` — write byte-exact source to disk

**The unparse sink** (tracker `045`, issue #174, "level 5"). The same byte-exact
writer as `ast_unparse_exact`, addressed as a `COPY` destination rather than as
a scalar:

```sql
COPY (FROM read_ast('src/main.c', source := 'full')) TO 'out/main.c' (FORMAT ast);
COPY (FROM read_ast('src/main.c', source := 'full')) TO 'out/main.c' (FORMAT ast, LANGUAGE 'c');
```

`out/main.c` is then byte-for-byte identical to `src/main.c`.

**Byte-exact or refuse — there is no normalising mode.** A file on disk looks
authoritative in a way a result set does not, so the one outcome this must never
produce is a file that quietly holds normalised text where the original bytes
were expected. `FORMAT ast` therefore writes a verbatim reproduction of the
parsed file or it writes nothing at all. The whitespace-normalising unparser is
still available, but only by naming it:

```sql
-- deliberately lossy: normalised whitespace, not the original file
COPY (SELECT encode(source) FROM ast_unparse('src/main.py', preset := 'black'))
TO 'out/main.py' (FORMAT blob);
```

**Options.** Only the two the law defines; everything else is refused with a
reason rather than ignored.

| option | meaning |
|---|---|
| `LANGUAGE '<language>'` | **optional.** An override for the `language` column `read_ast`/`parse_ast` already emit, and a disambiguator for a table carrying several |
| `FILE_PATH '<path>'` | **optional.** A disambiguator for a table carrying more than one `file_path` |

`PRESET`, `INDENT`, `LINE_ENDINGS` and `STRIP_COMMENTS` (listed in `045`'s
original spec) belong to the normalising unparser and are **rejected**:
byte-exact output has no layout left to choose. `PARTITION_BY`,
`PER_THREAD_OUTPUT`, `FILE_SIZE_BYTES`, `FILENAME_PATTERN` and `FILE_EXTENSION`
are rejected because one parse means one file. `USE_TMP_FILE` is rejected
because `FORMAT ast` decides it — see below.

**It errors rather than guessing (issue #89).** Every condition in
`ast_unparse_exact`'s table above applies unchanged, because this *is* that
writer: the copy function rewrites the statement into a `FORMAT blob` `COPY`
over `ast_unparse_exact_splice`, so there is exactly one splice and exactly one
set of guards in the codebase. Four refusals are specific to the sink:

| condition | message |
|---|---|
| the query does not carry the node columns | names the missing ones (`file_path`, `language`, `node_id`, `depth`, `descendant_count`, `start_byte`, `end_byte`) and says `source := 'full'` is required |
| the query produced no rows | a 0-byte file is a faithful reproduction of an empty *source file* and of nothing else |
| a `LANGUAGE` / `FILE_PATH` override matched nothing | says the override emptied the table, not that the query did |
| the destination cannot be opened | DuckDB's own IO error, raised before any of the above |

**A refusal leaves no file, and does not truncate an existing one.** Every guard
above fires *after* the destination would have been opened, so the sink writes
through a temporary file and renames (this is why `USE_TMP_FILE` is not
accepted: turning it off would trade the guarantee for nothing). Measured:
after each of the fourteen refusals in `test/sql/ast_copy_format.test`, the
destination does not exist, no temporary file is left behind, and a pre-existing
destination still holds its original bytes.

The same mechanism makes **writing back over the file that was parsed** safe —
the splice has read every byte it needs before the destination is touched:

```sql
COPY (FROM read_ast('x.py', source := 'full')) TO 'x.py' (FORMAT ast);  -- in place
```

**A remote destination is refused.** DuckDB's `COPY` binder discards
`USE_TMP_FILE` unconditionally for a remote path, so an `s3://` or `https://`
object would be created before any guard ran and a refusal would leave a 0-byte
object — which looks exactly as authoritative as a 0-byte file. Write locally
and upload, or accept the risk explicitly with
`COPY (SELECT encode(source) FROM ast_unparse_exact('<path>')) TO 's3://…' (FORMAT blob)`.

**`/dev/stdout` works** and is the one destination written without a temporary
file (it is a stream; there is nothing to truncate):
`COPY (FROM read_ast('x.py', source := 'full')) TO '/dev/stdout' (FORMAT ast)`
pipes the reconstructed source out verbatim.

`PREPARE` / `EXECUTE` work, including a parameterised input path
(`PREPARE p AS COPY (FROM read_ast($1, source := 'full')) TO 'out' (FORMAT ast)`).

**`COPY ... FROM ... (FORMAT ast)`** — the read direction — is not implemented;
`read_ast()` is that direction.

**Known limit, inherited from the substrate:** `descendant_count` is emitted
through a `uint16` field, so it **wraps at 65 536** (measured: a 100 001-node
tree reports `root.descendant_count = 34 464 = 100 000 − 65 536`). The splice's
completeness guard is `row count = root.descendant_count + 1`, so a file whose
AST exceeds 65 536 nodes is **refused** — loudly, with the "not a complete tree"
message, which is the right behaviour for the wrong reason. Byte-exactness is
never silently lost; a correct file is rejected. Affects `ast_unparse_exact*`
identically. Pinned in `test/sql/ast_copy_format.test` §2.

**Verified by:** `test/sql/ast_copy_format.test` (140 assertions: the round trip
for all 26 tree-sitter languages plus CRLF, multi-byte, empty, no-trailing-
newline and 60 KB files, compared as BLOBs against the files themselves; every
refusal condition; the destination-integrity assertions; and negative controls
in hex space). Three planted faults — an appended newline, the normalising
unparser swapped in for the splice, and the no-rows guard disabled — were each
caught by it.

### `ast_source_bytes(path)` — a file's bytes, per row

```sql
SELECT ast_source_bytes('src/main.py');                    -- BLOB
SELECT fp, ast_source_bytes(fp) AS cblob
FROM (SELECT DISTINCT file_path AS fp FROM nodes);         -- the splice's blob relation
```

Returns the file's pristine bytes as a `BLOB`, or **NULL** when the path does
not exist — including the `'<inline>'` pseudo-path that `parse_ast` reports.
NULL rather than an error because its caller is the splice's validation chain,
whose "not readable as bytes" and "in-memory `parse_ast()` output" messages
carry instructions that a bare IO error would replace. A path that exists but
cannot be *read* still throws: that is a real fault, not an absent file.

The one-argument form has **no size limit**: it reads the whole file into
memory. To bound the memory one row takes, pass `max_bytes`:
`ast_source_bytes(path, 10 * 1024 * 1024)` raises an error for a larger file.

This exists because DuckDB table functions take only constant-foldable
arguments, so `read_blob(file_path)` over a node table is not expressible —
which is why `ast_unparse_exact_from` has to be handed a `files` literal
covering a path every row already names. `COPY ... TO (FORMAT ast)` cannot be
handed one: it sees a query, not a path. File access goes through the client
context's `FileSystem`, so `enable_external_access`, `allowed_directories` and
any registered file system apply exactly as they do to `read_blob`.

### `detect_language(file_path)`

**Language detection** - Detect programming language from a file path. Uses the same detection logic as `read_ast()`.

**Parameters:**
- `file_path` (VARCHAR): File path, filename, or URI

**Returns:** VARCHAR - language name, or NULL if not recognized

**Example:**
```sql
SELECT detect_language('src/main.py');     -- 'python'
SELECT detect_language('data.csv');        -- NULL (not a known language)
SELECT detect_language('lib/parser.rs');   -- 'rust'
```

---

## Semantic Type System

### Overview

The extension uses an **8-bit semantic taxonomy** for cross-language analysis. Each node has a `semantic_type` field (0-255) that provides universal semantic meaning regardless of the source language.

### Semantic Type Functions

#### `semantic_type_to_string(type_code)`
Converts semantic type code to human-readable name.

```sql
SELECT semantic_type_to_string(115);  -- Returns: 'DEFINITION_FUNCTION'
```

#### `get_super_kind(type_code)`
Returns the super kind (top-level category) for a semantic type.

```sql
SELECT get_super_kind(115);  -- Returns super kind for functions
```

#### `get_kind(type_code)`
Returns the kind (subcategory) for a semantic type.

```sql
SELECT get_kind(115);  -- Returns kind for functions
```

#### `is_definition(type_code)`
Checks if a semantic type represents a definition.

```sql
SELECT name FROM read_ast('main.py')
WHERE is_definition(semantic_type) AND name IS NOT NULL;
```

#### `is_call(type_code)`
Checks if a semantic type represents a function/method call.

```sql
SELECT COUNT(*) as call_count
FROM read_ast('script.js')
WHERE is_call(semantic_type);
```

#### `is_control_flow(type_code)`
Checks if a semantic type represents control flow.

```sql
SELECT type, COUNT(*) as control_flow_count
FROM read_ast('**/*.py', ignore_errors := true)
WHERE is_control_flow(semantic_type)
GROUP BY type;
```

#### `is_identifier(type_code)`
Checks if a semantic type represents an identifier.

```sql
SELECT DISTINCT name
FROM read_ast('main.py')
WHERE is_identifier(semantic_type) AND name IS NOT NULL;
```

### Complete Semantic Type Hierarchy

The 8-bit encoding follows this pattern: `[ss kk tt ll]`
- **ss (bits 6-7)**: Super Kind (4 major categories)
- **kk (bits 4-5)**: Kind (16 subcategories)  
- **tt (bits 2-3)**: Super Type (4 variants per kind)
- **ll (bits 0-1)**: Language-specific (reserved for future use)

#### Super Kinds and Kinds

| Super Kind | Code | Kinds | Description |
|------------|------|-------|-------------|
| **META_EXTERNAL** | 0x00-0x3F | PARSER_SPECIFIC, RESERVED, METADATA, EXTERNAL | Meta-information and language specifics |
| **DATA_STRUCTURE** | 0x40-0x7F | LITERAL, NAME, PATTERN, TYPE | Data representation and identification |
| **CONTROL_EFFECTS** | 0x80-0xBF | EXECUTION, FLOW_CONTROL, ERROR_HANDLING, ORGANIZATION | Program flow and effects |
| **COMPUTATION** | 0xC0-0xFF | OPERATOR, COMPUTATION_NODE, TRANSFORM, DEFINITION | Operations and definitions |

#### Detailed Type Reference

**META_EXTERNAL (0x00-0x3F)**

| Kind | Super Type | Code | Examples | Python | JavaScript | Java | C++ |
|------|------------|------|----------|--------|------------|------|-----|
| **PARSER_SPECIFIC** | CONSTRUCT | 0 | Unique constructs | `yield`, `with` | `yield*`, destructuring | annotations | templates, RAII |
| | DELIMITER | 4 | Language delimiters | `(`, `)`, `[`, `]` | `(`, `)`, `[`, `]` | `(`, `)`, `[`, `]` | `(`, `)`, `[`, `]` |
| | PUNCTUATION | 8 | Language punctuation | `:`, `,`, `;` | `:`, `,`, `;` | `:`, `,`, `;` | `:`, `,`, `;` |
| | SYNTAX | 12 | Syntax elements | indentation, newlines | braces, semicolons | braces, semicolons | braces, semicolons |
| **RESERVED** | FUTURE1 | 16 | Reserved for future | - | - | - | - |
| | FUTURE2 | 20 | Reserved for future | - | - | - | - |
| | FUTURE3 | 24 | Reserved for future | - | - | - | - |
| | FUTURE4 | 28 | Reserved for future | - | - | - | - |
| **METADATA** | COMMENT | 32 | Documentation | `# comment`, `"""docstring"""` | `// comment`, `/* comment */` | `// comment`, `/** javadoc */` | `// comment`, `/* comment */` |
| | ANNOTATION | 36 | Decorators/attributes | `@decorator` | `@decorator` | `@Annotation` | `[[attribute]]` |
| | DIRECTIVE | 40 | Preprocessor | `# type: ignore` | `// @ts-ignore` | N/A | `#include`, `#define` |
| | DEBUG | 44 | Debug information | breakpoints, traces | debugger statements | debug annotations | debug macros |
| **EXTERNAL** | IMPORT | 48 | Import statements | `import os`, `from x import y` | `import fs from 'fs'` | `import java.util.*` | `#include <iostream>` |
| | EXPORT | 52 | Export statements | N/A (implicit) | `export default`, `export {x}` | `public class` | `extern` |
| | FOREIGN | 56 | Foreign interfaces | `ctypes`, `cffi` | `WebAssembly` | `native` methods | `extern "C"` |
| | EMBED | 60 | Embedded code | SQL in strings | template literals | annotations | inline assembly |

**DATA_STRUCTURE (0x40-0x7F)**

| Kind | Super Type | Code | Examples | Python | JavaScript | Java | C++ |
|------|------------|------|----------|--------|------------|------|-----|
| **LITERAL** | NUMBER | 64 | Numeric values | `42`, `3.14` | `42`, `3.14` | `42`, `3.14f` | `42`, `3.14` |
| | STRING | 68 | String/text values | `"hello"`, `'world'` | `"hello"`, `'world'` | `"hello"` | `"hello"` |
| | ATOMIC | 72 | Boolean/null values | `True`, `False`, `None` | `true`, `false`, `null` | `true`, `false`, `null` | `true`, `false`, `nullptr` |
| | STRUCTURED | 76 | Collection literals | `[1,2,3]`, `{'a':1}` | `[1,2,3]`, `{a:1}` | `{1,2,3}` | `{1,2,3}` |
| **NAME** | IDENTIFIER | 80 | Simple names | `variable`, `func` | `variable`, `func` | `variable`, `method` | `variable`, `function` |
| | QUALIFIED | 84 | Dotted names | `obj.method` | `obj.method` | `obj.method` | `obj.method` |
| | SCOPED | 88 | Scope references | `self`, `@instance_var` | `this`, `super` | `this`, `super` | `this`, `::global` |
| | ATTRIBUTE | 92 | Decorative metadata | `@decorator` | `@decorator` | `@Override` | `[[attribute]]` |
| **PATTERN** | DESTRUCTURE | 96 | Breaking apart | `[a, b] = tuple`, `{x, y} = obj` | `{a, b} = obj`, `[x, ...rest]` | structured bindings | `auto [x, y] = pair` |
| | COLLECT | 100 | Gathering together | `*args`, `first, *rest = list` | `...args`, `[...array]` | varargs `Type...` | variadic templates |
| | TEMPLATE | 104 | Parameterized patterns | f-strings `f"{name}"` | template literals | generics `List<T>` | template parameters |
| | MATCH | 108 | Structured entities | regex `r'\d+'`, match patterns | regex `/\d+/`, destructure patterns | selector patterns | template specialization |
| **TYPE** | PRIMITIVE | 112 | Basic types | `int`, `str`, `bool` | `number`, `string` | `int`, `String` | `int`, `char` |
| | COMPOSITE | 116 | Complex types | `List[int]`, tuples | arrays, objects | `List<T>`, arrays | `std::vector<T>` |
| | REFERENCE | 120 | Type references | type hints | type annotations | class references | pointer types |
| | GENERIC | 124 | Generic types | `TypeVar`, `Generic` | generic interfaces | `<T>` parameters | template types |

**CONTROL_EFFECTS (0x80-0xBF)**

| Kind | Super Type | Code | Examples | Python | JavaScript | Java | C++ |
|------|------------|------|----------|--------|------------|------|-----|
| **EXECUTION** | STATEMENT | 128 | Expression statements | Expression as statement | Expression as statement | Expression as statement | Expression as statement |
| | DECLARATION | 132 | Declarations | `global`, `nonlocal` | `var`, `let`, `const` | field declarations | variable declarations |
| | INVOCATION | 136 | Function calls (effects) | `print()`, `obj.mutate()` | `console.log()`, `obj.mutate()` | `System.out.println()` | `std::cout << x` |
| | MUTATION | 140 | State changes | assignments, mutations | assignments, mutations | field updates | pointer operations |
| **FLOW_CONTROL** | CONDITIONAL | 144 | Conditional flow | `if`, `elif`, `else` | `if`, `else if`, `else` | `if`, `else if`, `switch` | `if`, `else if`, `switch` |
| | LOOP | 148 | Iteration | `for`, `while` | `for`, `while` | `for`, `while` | `for`, `while` |
| | JUMP | 152 | Control jumps | `break`, `continue`, `return` | `break`, `continue`, `return` | `break`, `continue`, `return` | `break`, `continue`, `return`, `goto` |
| | SYNC | 156 | Concurrency control | `async`, `await` | `async`, `await` | `synchronized` | `std::async` |
| **ERROR_HANDLING** | TRY | 160 | Try blocks | `try:` | `try {` | `try {` | `try {` |
| | CATCH | 164 | Exception handling | `except Exception:` | `catch (e) {` | `catch (Exception e) {` | `catch (std::exception& e) {` |
| | THROW | 168 | Exception throwing | `raise Exception()` | `throw new Error()` | `throw new Exception()` | `throw std::runtime_error()` |
| | FINALLY | 172 | Cleanup blocks | `finally:` | `finally {` | `finally {` | RAII destructors |
| **ORGANIZATION** | BLOCK | 176 | Code blocks | `if: block` | `{ block }` | `{ block }` | `{ block }` |
| | LIST | 180 | Parameter/argument lists | `(a, b, c)` | `(a, b, c)` | `(int a, int b)` | `(int a, int b)` |
| | SECTION | 184 | Code sections | modules, classes | modules, namespaces | packages, classes | namespaces, classes |
| | CONTAINER | 188 | Containers | comprehensions | array literals | collections | containers |

**COMPUTATION (0xC0-0xFF)**

| Kind | Super Type | Code | Examples | Python | JavaScript | Java | C++ |
|------|------------|------|----------|--------|------------|------|-----|
| **OPERATOR** | ARITHMETIC | 192 | Math operators | `+`, `-`, `*`, `**` | `+`, `-`, `*`, `**` | `+`, `-`, `*` | `+`, `-`, `*` |
| | LOGICAL | 196 | Logic operators | `and`, `or`, `not` | `&&`, `\|\|`, `!` | `&&`, `\|\|`, `!` | `&&`, `\|\|`, `!` |
| | COMPARISON | 200 | Comparison ops | `==`, `!=`, `in` | `===`, `!==`, `in` | `==`, `!=` | `==`, `!=` |
| | ASSIGNMENT | 204 | Assignment ops | `=`, `+=`, `:=` | `=`, `+=` | `=`, `+=` | `=`, `+=` |
| **COMPUTATION_NODE** | CALL | 208 | Function calls | `func()`, `obj.method()` | `func()`, `obj.method()` | `func()`, `obj.method()` | `func()`, `obj->method()` |
| | ACCESS | 212 | Member access | `obj.attr`, `arr[0]` | `obj.attr`, `arr[0]` | `obj.field`, `arr[0]` | `obj.member`, `arr[0]` |
| | EXPRESSION | 216 | Complex expressions | `a + b * c` | `a + b * c` | `a + b * c` | `a + b * c` |
| | LAMBDA | 220 | Anonymous functions | `lambda x: x+1` | `x => x+1` | `x -> x+1` | `[](int x){return x+1;}` |
| **TRANSFORM** | QUERY | 224 | Data queries | comprehensions | filter/map chains | stream operations | ranges/algorithms |
| | ITERATION | 228 | Iteration transforms | `map`, `filter` | `map`, `filter` | stream methods | STL algorithms |
| | PROJECTION | 232 | Data projection | dict comprehensions | object destructuring | field selection | member access |
| | AGGREGATION | 236 | Data aggregation | `sum`, `reduce` | `reduce`, `aggregate` | collectors | accumulate |
| **DEFINITION** | FUNCTION | 240 | Function definitions | `def func():` | `function func(){}` | `void func(){}` | `void func(){}` |
| | VARIABLE | 244 | Variable definitions | `x = 5` | `let x = 5` | `int x = 5` | `int x = 5` |
| | CLASS | 248 | Class definitions | `class MyClass:` | `class MyClass{}` | `class MyClass{}` | `class MyClass{}` |
| | MODULE | 252 | Module definitions | `import sys` | `import fs from 'fs'` | `package com.example` | `namespace example` |

#### Quick Reference - Most Common Types

| Code | Type | Description | Use Case |
|------|------|-------------|----------|
| 240 | DEFINITION_FUNCTION | Function definitions across all languages | API extraction, complexity analysis |
| 248 | DEFINITION_CLASS | Class/struct/interface definitions | Architecture analysis, OOP patterns |
| 208 | COMPUTATION_CALL | Function/method calls | Dependency analysis, call graphs |
| 144 | FLOW_CONDITIONAL | If/switch/match statements | Complexity metrics, control flow |
| 148 | FLOW_LOOP | For/while/do-while loops | Complexity metrics, performance analysis |
| 80 | NAME_IDENTIFIER | Simple identifiers and names | Variable/function name analysis, symbol extraction |
| 32 | METADATA_COMMENT | Comments and documentation | Documentation coverage, code quality |
| 48 | EXTERNAL_IMPORT | Import/include statements | Dependency mapping, module analysis |

### Universal Flags

In addition to semantic types, each node has a `flags` field that captures **orthogonal properties** - characteristics that can apply across multiple semantic types and languages.

#### Flag Values

The `flags` byte packs one single-bit property, one 2-bit field, and two more
single-bit properties. The authoritative definition is `src/include/node_config.hpp`.

| Bit(s) | Field | Mask | Meaning | Predicate(s) |
|--------|-------|------|---------|--------------|
| 0 | `IS_SYNTAX_ONLY` | `0x01` | **Set** = pure syntax token (keyword, punctuation, operator). **Clear** = semantic construct. | `is_syntax_only(flags)` (bit set); `is_construct(flags)` is its **inverse** — true when the bit is **clear** |
| 1–2 | `NAME_ROLE` | `0x06` | Mutually-exclusive name-binding role: `0x00` none · `0x02` reference · `0x04` declaration (no body) · `0x06` definition (with body) | `is_name_reference` (`0x02`), `is_name_declaration` (`0x04`), `is_name_definition` (`0x06`); `is_embodied` / `has_body` = definition (`0x06`) |
| 3 | `IS_SCOPE` | `0x08` | Node creates a scope boundary | `is_scope(flags)` |
| 4 | `IS_EXPORTED` | `0x10` | Visible outside its file/module | `is_exported(flags)` |
| 5 | `IS_CONSTITUENT` | `0x20` | A meaningful sub-part of a larger construct that already represents the whole (a string's content, an import's specifier, a function's declarator). Carries payload but is subordinate — unlike `IS_SYNTAX_ONLY`, which is a valueless grammar token. Class selectors (`.str`/`.import`/`.fn` …) skip it and return the enclosing construct. | `is_constituent(flags)` |
| 6–7 | (reserved) | `0x40`–`0x80` | Reserved for future use | — |

> **⚠️ Bit 0 is `IS_SYNTAX_ONLY`, not "`IS_CONSTRUCT`".** The construct property is stored
> *inverted*: the bit is **set** on syntax-only tokens, and `is_construct(flags)` returns the
> **inverse** of the bit. A definition such as `function_item` (`flags = 30`, i.e. bits 1–4)
> has bit 0 **clear** and *is* a construct; the bare `fn` keyword (`flags = 1`) has bit 0
> **set** and is syntax-only. To list definitions, filter with `is_construct(flags)` — never
> with `flags & 0x01`, which selects the opposite set.

#### Flag Helper Functions

```sql
-- is_construct(flags) -> BOOLEAN
-- Returns true if node is a semantic language construct
SELECT is_construct(flags) FROM read_ast('file.py');

-- is_embodied(flags) -> BOOLEAN
-- Returns true if node has a body/implementation
SELECT is_embodied(flags) FROM read_ast('file.cpp');

-- has_body(flags) -> BOOLEAN
-- Alias for is_embodied - more intuitive name
SELECT has_body(flags) FROM read_ast('file.cpp');
```

#### Flag Usage Examples

```sql
-- Find all semantic constructs (not punctuation/tokens)
SELECT DISTINCT type, peek, language
FROM read_ast('**/*.*', ignore_errors := true)
WHERE is_construct(flags)
ORDER BY language, type;

-- Distinguish function definitions from declarations
SELECT
    type,
    name,
    CASE WHEN is_embodied(flags) THEN 'Definition (has body)'
         ELSE 'Declaration (no body)' END as node_kind
FROM read_ast('**/*.cpp', ignore_errors := true)
WHERE semantic_type = 240  -- DEFINITION_FUNCTION
  AND name IS NOT NULL
ORDER BY file_path, start_line;

-- Count definitions vs declarations
SELECT
    CASE WHEN has_body(flags) THEN 'definition' ELSE 'declaration' END as kind,
    COUNT(*) as count
FROM read_ast('src/**/*.cpp', ignore_errors := true)
WHERE type IN ('function_definition', 'function_declarator')
GROUP BY kind;
```

#### Combining Semantic Types and Flags

```sql
-- Find only function definitions (with implementation), not declarations
SELECT file_path, name, start_line
FROM read_ast('**/*.cpp', ignore_errors := true)
WHERE semantic_type = 'DEFINITION_FUNCTION'
  AND has_body(flags)               -- Has implementation body
  AND name IS NOT NULL
ORDER BY file_path, start_line;

-- Find forward declarations only (no body)
SELECT file_path, name, type
FROM read_ast('**/*.{h,hpp}', ignore_errors := true)
WHERE semantic_type = 'DEFINITION_FUNCTION'
  AND NOT has_body(flags)           -- Declaration only
  AND name IS NOT NULL;

-- Analyze definitions vs declarations by file type
SELECT
    CASE WHEN file_path LIKE '%.h' OR file_path LIKE '%.hpp' THEN 'header' ELSE 'source' END as file_type,
    CASE WHEN is_embodied(flags) THEN 'definition' ELSE 'declaration' END as node_kind,
    COUNT(*) as count
FROM read_ast('**/*.{cpp,hpp,h}', ignore_errors := true)
WHERE semantic_type = 'DEFINITION_FUNCTION'
GROUP BY file_type, node_kind
ORDER BY file_type, node_kind;
```

#### Using Semantic Type Convenience Functions

```sql
-- Convert semantic type codes to readable names
SELECT 
    semantic_type,
    semantic_type_to_string(semantic_type) as type_name,
    get_super_kind(semantic_type) as super_kind,
    get_kind(semantic_type) as kind
FROM read_ast('main.py') 
LIMIT 5;

-- Find all function definitions using semantic predicates
SELECT file_path, name, start_line
FROM read_ast('**/*.py')
WHERE is_definition(semantic_type) AND is_call(semantic_type) = false;

-- Group by semantic categories
SELECT 
    get_super_kind(semantic_type) as category,
    semantic_type_to_string(semantic_type) as type_name,
    COUNT(*) as count
FROM read_ast('**/*.*', ignore_errors := true)
GROUP BY semantic_type
ORDER BY count DESC;

-- Find control flow complexity
SELECT 
    file_path,
    COUNT(*) as control_flow_nodes
FROM read_ast('**/*.py')
WHERE is_control_flow(semantic_type)
GROUP BY file_path
ORDER BY control_flow_nodes DESC;
```

---

## Language Support

Currently supports **27 programming languages** with full semantic analysis:

| Category | Languages | Extensions |
|----------|-----------|------------|
| **Web** | JavaScript | `.js`, `.jsx` |
| | TypeScript | `.ts` |
| | TSX (TypeScript with JSX) | `.tsx` |
| | HTML | `.html`, `.htm` |
| | CSS | `.css` |
| **Systems** | C | `.c`, `.h` |
| | C++ | `.cpp`, `.hpp`, `.cc`, `.cxx` |
| | Go | `.go` |
| | Rust | `.rs` |
| | Zig | `.zig` |
| **Scripting** | Python | `.py` |
| | Ruby | `.rb` |
| | PHP | `.php` |
| | Lua | `.lua` |
| | R | `.r`, `.R` |
| | Bash | `.sh`, `.bash` |
| **Enterprise** | Java | `.java` |
| | C# | `.cs` |
| | Kotlin | `.kt`, `.kts` |
| | Swift | `.swift` |
| **Mobile** | Dart | `.dart` |
| **Infrastructure** | HCL (Terraform) | `.hcl`, `.tf`, `.tfvars` |
| | JSON | `.json` |
| | TOML | `.toml` |
| | GraphQL | `.graphql`, `.gql` |
| **Documentation** | SQL | `.sql` |
| | Markdown | `.md`, `.markdown` |

### Language Detection

The extension automatically detects languages based on file extensions. For files without extensions or non-standard extensions, you can specify the language explicitly:

```sql
-- Auto-detection
SELECT * FROM read_ast('script.py');  -- Detects Python

-- Explicit language
SELECT * FROM read_ast('Makefile', 'bash');  -- Force specific language
```

---

## Runtime Language Registration

Beyond the built-in languages, you can register additional tree-sitter grammars at runtime from a compiled shared library. This loads a grammar the extension was not built with, gives it a name and file extensions, and optionally attaches a semantic config so its nodes map into the semantic type system.

### `register_language(name, lib_path, [symbol], [config], [extensions], [aliases], [overwrite])`

**Grammar registration function** - Loads a tree-sitter grammar from a shared library and registers it under a new language name.

#### Parameters

- `name` (VARCHAR): Language name to register. Must match `[a-z][a-z0-9_]*` (lowercase letter first, then lowercase letters, digits, or underscores).
- `lib_path` (VARCHAR): Path to the compiled grammar shared library (`.so`, `.dylib`, or `.dll`).
- `symbol` (VARCHAR, optional): Name of the exported parser function to load from the library. Defaults to `tree_sitter_<name>`. Override this when the library's symbol does not match the name you are registering under.
- `config` (VARCHAR, optional): Path to a JSON semantic config file (see [JSON semantic config](#json-semantic-config)). Without it, nodes fall back to default classification.
- `extensions` (VARCHAR[], optional): File extensions that should auto-detect as this language, for example `['jsond']`.
- `aliases` (VARCHAR[], optional): Alternate names that resolve to this language.
- `overwrite` (BOOLEAN, optional): Replace an existing dynamic registration with the same name. Default `false`. Attempting to register an already-registered name without this errors.

#### Returns

A single summary row.

| Column | Type | Description |
|--------|------|-------------|
| `language` | VARCHAR | The registered language name |
| `abi_version` | INTEGER | The grammar's tree-sitter ABI version |
| `node_type_count` | INTEGER | Number of node types loaded from the config (`0` when no config is given) |
| `status` | VARCHAR | `registered` on success |

#### Example

```sql
-- Register a grammar under 'jsond' from a library that exports tree_sitter_json
SELECT language, abi_version, node_type_count, status
FROM register_language(
    'jsond',
    '/path/to/libjson_dyn.so',
    symbol := 'tree_sitter_json',
    config := 'jsond_types.json',
    extensions := ['jsond'],
    aliases := ['jsondyn']
);
```

Registration fails with a clear error when the name is invalid, the name or an alias collides with a built-in language, the library cannot be loaded, or the symbol cannot be resolved.

### Building a Grammar Library

The library must export a parser function named `tree_sitter_<name>()` (or whatever you pass as `symbol`) that returns a `TSLanguage *`. The simplest way to produce one is the tree-sitter CLI:

```sh
tree-sitter build --output libmylang.so
```

You can also compile the generated `parser.c` (plus `scanner.c` if the grammar has an external scanner) directly:

```sh
cc -shared -fPIC -I src src/parser.c src/scanner.c -o libmylang.so
```

The resulting library is specific to the OS and CPU architecture it was built on.

### JSON Semantic Config

The optional `config` file maps raw tree-sitter node types onto the semantic type system. Its top level is a JSON object.

| Key | Required | Description |
|-----|----------|-------------|
| `language` | No | If present, must equal the `name` you are registering under. |
| `node_types` | Yes | Object whose keys are raw tree-sitter node types and whose values are node-config objects. |

Each entry under `node_types` accepts these keys:

| Key | Required | Accepted values |
|-----|----------|-----------------|
| `semantic_type` | Yes | Any semantic type name from the [semantic type system](#semantic-type-system), for example `DEFINITION_VARIABLE` or `LITERAL_STRUCTURED`. |
| `refinement` | No | Integer `0`-`3`, OR'd into the low bits of the semantic type. |
| `name_strategy` | No | How to extract the node's name. One of `NONE` (default), `NODE_TEXT`, `FIRST_CHILD`, `FIND_IDENTIFIER`, `FIND_PROPERTY`, `FIND_ASSIGNMENT_TARGET`, `FIND_QUALIFIED_IDENTIFIER`, `FIND_IN_DECLARATOR`, `FIND_CALL_TARGET`. Names are case-insensitive, so the lowercase forms shown by `ast_type_map()` also work. `CUSTOM` is rejected because it needs native code. |
| `native_strategy` | No | Rejected. Native context extraction requires compiled-in language support and never runs for runtime-registered languages. |
| `flags` | No | Array of flag names: `IS_SYNTAX_ONLY`, `NAME_REFERENCE`, `NAME_DECLARATION`, `NAME_DEFINITION`, `IS_SCOPE`, `IS_EXPORTED`, `IS_CONSTITUENT`. |

Any unknown key, unknown value name, or out-of-range refinement is rejected with an error naming the offending node type.

#### Example Config

```json
{
  "language": "jsond",
  "node_types": {
    "document": {
      "semantic_type": "DEFINITION_MODULE",
      "flags": ["IS_SCOPE"]
    },
    "object": {
      "semantic_type": "LITERAL_STRUCTURED",
      "refinement": 2
    },
    "pair": {
      "semantic_type": "DEFINITION_VARIABLE",
      "name_strategy": "FIRST_CHILD",
      "flags": ["NAME_DEFINITION"]
    },
    "string": {
      "semantic_type": "LITERAL_STRING",
      "name_strategy": "NODE_TEXT"
    }
  }
}
```

### Behavior Without a Config

A grammar registered without a config still parses. Every node type it produces is classified as `PARSER_CONSTRUCT`, and name extraction falls back to heuristics: the node's `name` field if the grammar exposes one, otherwise the first identifier child for definition and declaration nodes. Node types that carry their name elsewhere resolve to a `NULL` name until you supply a config.

### Caveats

- `register_language()` loads a shared library and calls into it, so the grammar runs as native code inside the DuckDB process with the privileges of the session. A malicious or broken library can do anything that process can. Only register libraries you built or trust.
- Because of that, it is off by default. Enable it per session with `SET sitting_duck_enable_runtime_grammars = true`; otherwise the function errors with a permission message. The `lib_path` is also subject to DuckDB's filesystem restrictions: when `enable_external_access` is off, the library must sit within an `allowed_directories`/`allowed_paths` entry or the load is rejected before `dlopen`.
- A registration is process-global and non-transactional. It takes effect immediately for every connection on the database, is not rolled back if the surrounding transaction aborts, and is not persisted. Re-run `register_language()` in each new session, for example from an init script.
- There is no unregister function. Use `overwrite := true` to replace an existing dynamic registration.
- The library must be built for the current operating system and CPU architecture.
- The grammar's ABI version must fall within the tree-sitter ABI range this extension supports.

### Auto-Detection and Introspection

Once registered, a dynamic language behaves like a built-in one:

```sql
-- Extensions feed auto-detection
SELECT detect_language('some/file.jsond');   -- 'jsond'

-- read_ast auto-detects from the extension, or takes the language explicitly
SELECT * FROM read_ast('data/config.jsond');
SELECT * FROM read_ast('data/*.jsond', 'jsond');

-- Dynamic languages appear in the language catalog with a distinct parser_type
SELECT language, extensions, parser_type, node_type_count
FROM ast_supported_languages()
WHERE language = 'jsond';
-- jsond  [jsond]  tree-sitter (dynamic)  ...
```

Dynamic registrations report a `parser_type` of `tree-sitter (dynamic)` in `ast_supported_languages()`, distinguishing them from the compiled-in grammars.

---

## Common Usage Patterns

### Basic Code Analysis

```sql
-- Get overview of a codebase using glob patterns
SELECT 
    language,
    COUNT(DISTINCT file_path) as files,
    COUNT(*) as total_nodes,
    COUNT(CASE WHEN semantic_type = 240 THEN 1 END) as functions,
    COUNT(CASE WHEN semantic_type = 248 THEN 1 END) as classes
FROM read_ast('**/*.*', ignore_errors := true)
GROUP BY language
ORDER BY total_nodes DESC;

-- Same analysis using DuckDB-style pattern arrays (NEW!)
SELECT 
    language,
    COUNT(DISTINCT file_path) as files,
    COUNT(*) as total_nodes,
    COUNT(CASE WHEN semantic_type = 240 THEN 1 END) as functions,
    COUNT(CASE WHEN semantic_type = 248 THEN 1 END) as classes
FROM read_ast([
    'src/**/*.py',     -- Python source
    'src/**/*.js',     -- JavaScript source  
    'src/**/*.ts',     -- TypeScript source
    'lib/**/*.cpp',    -- C++ libraries
    'include/**/*.hpp' -- C++ headers
], ignore_errors := true)
GROUP BY language
ORDER BY total_nodes DESC;
```

### Finding Specific Constructs

```sql
-- Find all function definitions with their complexity
SELECT 
    file_path,
    name,
    start_line,
    descendant_count as complexity_score
FROM read_ast('src/**/*.py', ignore_errors := true)
WHERE semantic_type = 240 AND name IS NOT NULL
ORDER BY complexity_score DESC;

-- Find all imports/includes across languages (pattern array approach)
SELECT 
    file_path,
    type,
    peek as import_statement,
    language
FROM read_ast([
    '**/*.py',    -- Python imports
    '**/*.js',    -- JavaScript imports  
    '**/*.ts',    -- TypeScript imports
    '**/*.java',  -- Java imports
    '**/*.cpp',   -- C++ includes
    '**/*.hpp'    -- C++ header includes
], ignore_errors := true)
WHERE semantic_type = 48  -- EXTERNAL_IMPORT (more precise than text matching)
ORDER BY file_path;
```

### Cross-Language Analysis

```sql
-- Compare function complexity across languages
SELECT 
    language,
    COUNT(*) as function_count,
    AVG(descendant_count) as avg_complexity,
    MAX(descendant_count) as max_complexity
FROM read_ast('**/*.*', ignore_errors := true)
WHERE semantic_type = 240
GROUP BY language
ORDER BY avg_complexity DESC;

-- Find similar patterns across languages using semantic types
SELECT 
    semantic_type,
    semantic_type_to_string(semantic_type) as semantic_name,
    COUNT(*) as occurrence_count,
    COUNT(DISTINCT language) as languages_used
FROM read_ast('**/*.*', ignore_errors := true)
GROUP BY semantic_type
HAVING COUNT(DISTINCT language) > 1
ORDER BY occurrence_count DESC;
```

### Performance and Filtering

```sql
-- Efficient filtering using semantic types
SELECT file_path, name, type
FROM read_ast('**/*.{py,js}', ignore_errors := true)
WHERE (semantic_type & 0xF0) = 112  -- All DEFINITION types
  AND name IS NOT NULL;

-- Find code complexity hotspots
SELECT 
    file_path,
    name,
    depth,
    descendant_count,
    start_line
FROM read_ast('**/*.*', ignore_errors := true)
WHERE semantic_type = 240  -- Functions only
  AND depth > 5  -- Deeply nested
  AND descendant_count > 100  -- Complex
ORDER BY descendant_count DESC;
```

### Error Handling and Robustness

```sql
-- Robust analysis of potentially problematic codebases
SELECT 
    language,
    COUNT(DISTINCT file_path) as processed_files,
    SUM(CASE WHEN name IS NOT NULL THEN 1 ELSE 0 END) as named_constructs
FROM read_ast('**/*.*', ignore_errors := true)
WHERE semantic_type IN (115, 119, 123)  -- Functions, classes, variables
GROUP BY language;

-- Check for files that might have parsing issues
WITH file_stats AS (
    SELECT 
        file_path,
        language,
        COUNT(*) as node_count,
        COUNT(CASE WHEN semantic_type = 240 THEN 1 END) as function_count
    FROM read_ast('**/*.*', ignore_errors := true)
    GROUP BY file_path, language
)
SELECT file_path, language, node_count, function_count
FROM file_stats
WHERE node_count < 5  -- Suspiciously few nodes (might indicate parsing issues)
ORDER BY node_count;
```

---

## Performance Notes

- **Streaming**: Files are processed one-by-one, so results appear incrementally
- **Memory efficient**: Only one file's AST is in memory at a time
- **Pattern arrays**: File deduplication and sorting are handled efficiently at the C++ level
- **Glob patterns**: Use `**/*.ext` for recursive searches, arrays for precise control
- **Error handling**: Use `ignore_errors := true` for robust large-codebase analysis
- **Semantic filtering**: Use semantic types for efficient cross-language queries

### Array Performance Tips
```sql
-- Efficient: Specific patterns reduce file system traversal
SELECT * FROM read_ast(['src/**/*.py', 'lib/**/*.js']);

-- Less efficient: Broad patterns require more file system work
SELECT * FROM read_ast('**/*.*', ignore_errors := true);

-- Most efficient: Direct file lists when you know exactly what to parse
SELECT * FROM read_ast(['main.py', 'utils.js', 'config.cpp']);
```

---

*This API reference reflects the current implementation of the Sitting Duck extension. For conceptual information and AI agent usage patterns, see [AI_AGENT_GUIDE.md](AI_AGENT_GUIDE.md).*