# Rendering Code as Documents (`ast_to_blocks`)

`ast_to_blocks` converts a parsed AST into **duck_blocks**: the document-element
STRUCT spec that the markdown, webbed and duck_block_utils extensions share.
Definitions become headings, definition bodies become code blocks, and each file
starts with a YAML metadata block.

duck_blocks is a spec, not a dependency. The macros emit conforming STRUCTs with
no other extension loaded.

## The three macros

| Macro | Input | Output |
|-------|-------|--------|
| `ast_to_blocks(path, ...)` | file path, glob or list of paths | one row per block: `file_path`, `element_order`, `block` |
| `ast_to_blocks_list(path, ...)` | file path, glob or list of paths | one row per file: `file_path`, `blocks` (`LIST` of blocks) |
| `ast_to_blocks_from(table_name, ...)` | name of a `read_ast` table | one row per block, as `ast_to_blocks` |

`ast_to_blocks` and `ast_to_blocks_list` parse with `peek := 'full'`. They also
take `language`.

```sql
LOAD sitting_duck;

SELECT element_order, block.element_type, block.content
FROM ast_to_blocks('test/data/python/macros/blocks_demo.py')
ORDER BY element_order;
```

## Parameters

| Parameter | Default | Meaning |
|-----------|---------|---------|
| `style` | `'outline'` | One of the four styles below. An unknown value is an error. |
| `include_bodies` | `true` | `false` removes the code blocks. With `style := 'source'` it is an error. |
| `include_metadata` | `true` | The leading per-file `metadata` block (YAML: file_path, language, definition counts). |
| `base_heading_level` | `1` | The heading level of a top-level definition. |
| `max_heading_level` | `6` | A definition nested deeper than this level gets this level. |
| `inlines` | `'none'` | `'tree'` splits the file into one inline element per AST node. It needs `style := 'source'`. See [Inlines 'tree'](#inlines-tree-every-ast-node-an-element). An unknown value is an error. |

## The four styles

| Style | Headings | Code blocks | Body text from |
|-------|----------|-------------|----------------|
| `'outline'` | nested, by definition depth | the body of each leaf definition (a definition with no nested definitions) | `peek` |
| `'summary'` | nested, with a one-line signature paragraph | none | n/a |
| `'flat'` | every definition at one level | the body of every definition, so a class body repeats its methods | `peek` |
| `'source'` | the same headings as `'outline'` | every line of the file, in whole-line tiles | the file on disk |

```sql
SELECT block.element_type, count(*) AS blocks
FROM ast_to_blocks('test/data/python/macros/blocks_demo.py', style := 'summary')
GROUP BY ALL
ORDER BY 1;
```

### Body text from `peek` (`'outline'`, `'flat'`)

`peek` is a presentation column, and these styles are a presentation feature.
For `ast_to_blocks_from`, the bodies follow the input table's extraction
settings:

- `peek := 'smart'` truncates long definitions. A row does not show that it is
  truncated. Parse with `peek := 'full'` for complete bodies.
- An all-NULL `peek` column (`peek := 'none'`) is an error with a re-parse hint.

## Style `'source'`: the file, tiled

Style `'source'` puts every line of the file into whole-line code blocks
("tiles"). Each line is in exactly one tile, in file order. The tiles,
concatenated in `element_order`, are the file byte for byte. A last line without
a newline stays without one.

The headings are the same as in `'outline'`. Each heading comes just before the
tile that starts on the definition's first line.

### The round-trip property

```
md5(string_agg(code blocks ORDER BY element_order)) = md5(file)
```

This query checks it for one file. It returns `true`:

```sql
SELECT md5(coalesce(string_agg(block.content, '' ORDER BY element_order), ''))
       = (SELECT md5(content)
          FROM read_text('test/data/python/macros/blocks_demo.py')) AS round_trip
FROM ast_to_blocks('test/data/python/macros/blocks_demo.py', style := 'source')
WHERE block.element_type = 'code';
```

`test/sql/duck_blocks_source.test` checks this property for one file in each of
28 languages.

### How lines go into tiles

- A line belongs to the innermost definition whose lines include it. A line that
  no definition includes belongs to the file.
- A blank line joins the tile above it.
- A tile is a run of lines with one owner. So a class's header line, the lines
  between its methods, and its closing line are tiles of their own.
- A comment or decorator line directly above a definition is not in the
  definition's lines. It goes in the tile **before** the definition's heading,
  not in the definition's tile.
- Two definitions on the same line cannot be split by whole lines. The line goes
  to the later definition.

```sql
SELECT element_order, block.element_type,
       block.attributes['start_line'] AS first_line,
       block.attributes['end_line']   AS last_line
FROM ast_to_blocks('test/data/python/macros/blocks_demo.py', style := 'source')
ORDER BY element_order;
```

### From a parsed table

Style `'source'` cuts tiles by line numbers only, so any `read_ast` table works.
It does not need `source := 'full'` or `peek := 'full'`.

```sql
CREATE TABLE demo AS
SELECT * FROM read_ast('test/data/python/macros/blocks_demo.py');

SELECT count(*) AS tiles
FROM ast_to_blocks_from('demo', style := 'source')
WHERE block.element_type = 'code';
```

### Limits of `'source'`

- **A readable file is read again** with `ast_source_bytes(file_path)`. The
  text in the rows is not used.
- **`parse_ast` output has no file, so the rows give the text.** Use
  `parse_ast(text, language, peek := 'full')`. The macro uses the rows only when
  the root row has `peek_is_input` true (see
  [`output-schema`](output-schema.md#input_bytes--peek_is_input)). Otherwise the
  error says `the rows do not hold the whole text`. `'<inline>'` is never read as
  a file.
- **Some `parse_ast` text is refused.** The flag is false when the text starts
  with a blank line or a byte order mark (Python, YAML), when the parser stops
  before the end of the input (some malformed YAML), and for language `duckdb`
  (the flag is NULL). Parse such text from a file.
- **A `read_ast` table whose file is gone is an error** (`was not readable`),
  with any options. See [#448](https://github.com/teaguesterling/sitting_duck/issues/448).
- **One parse for each `file_path`.** All `parse_ast` results are `<inline>`, so
  a table with two of them is an error (`more than one root row`).
- **A changed file is refused.** If the file's line count is not the parse's
  line count, the error says `the file changed since it was parsed`. Parse the
  file again.
- **The byte size is checked too, when the parse has it.** `ast_to_blocks`
  parses with `source := 'full'`, so the root row has `end_byte`. A file that
  keeps its line count but changes its size gives `does not have the byte size
  of its parse`. A table for `ast_to_blocks_from` has `end_byte` only if you
  parsed it with `source := 'full'`; without it, only the line count is
  checked. A change that keeps both the line count and the byte size is not
  seen by either check.
- **The table must hold each file's root row** (`depth = 0`). A filtered table
  without it is an error.
- **`include_bodies := false` is an error.** The tiles are the style.
- **An empty file gives no tiles.** The output is the metadata block only, so
  `string_agg` over the code blocks is `NULL`, not `''`. Wrap it in
  `coalesce(..., '')`, as in the round-trip query above.
- **A file that is not UTF-8 is refused** with DuckDB's own `decode` error:
  `Conversion Error: Failure in decode: could not convert blob to UTF8 string`.

## Inlines `'tree'`: every AST node an element

With `style := 'source', inlines := 'tree'`, each file becomes one `code` block.
The children of that block are the whole AST, as inline elements:

- Each `read_ast` row is one `span`, in pre-order, at `level` = `depth + 2`.
  The `code` block is at level 1.
- The text between a node's children, and the text before and after the root,
  is a `text` element one level below the node. This document calls it a gap.
- A leaf span's `content` is its text. An internal span has `content` NULL. A
  zero-length leaf also has `content` NULL.
- There are no headings. A class covers several tiles, and an inline element
  cannot cross from one code block to the next. The definition roles below
  give the outline instead.

The leaf texts and the gaps, in `element_order`, are the file byte for byte.
This query returns `true`:

```sql
SELECT md5(string_agg(block.content, '' ORDER BY element_order))
       = (SELECT md5(content)
          FROM read_text('test/data/python/macros/blocks_demo.py')) AS round_trip
FROM ast_to_blocks('test/data/python/macros/blocks_demo.py',
                   style := 'source', inlines := 'tree')
WHERE block.kind = 'inline';
```

### The AST table is in the blocks

Each span stores 10 `read_ast` columns as attributes. A key is absent when the
column is empty: `''` for `name`, `[]` for `parameters` and `modifiers`, NULL
for the others.

| Attribute | Column | Form |
|---|---|---|
| `x-sd-type` | `type` | text |
| `x-sd-semantic-type` | `semantic_type` | the decimal code (lossless; the name drops refinement bits) |
| `x-sd-flags` | `flags` | decimal |
| `x-sd-name` | `name` | text |
| `x-sd-qualified-name` | `qualified_name` | DuckDB text form |
| `x-sd-signature-type` | `signature_type` | text |
| `x-sd-parameters` | `parameters` | DuckDB text form |
| `x-sd-modifiers` | `modifiers` | DuckDB text form |
| `x-sd-annotations` | `annotations` | text |
| `x-sd-receiver` | `receiver` | text |

The list columns use DuckDB's own text form: cast the value back, for example
`attributes['x-sd-modifiers']::VARCHAR[]`. It needs no json extension.

`x-sd-semantic-type` is the code, not the name. `semantic_type::VARCHAR` gives
one name to several refined codes: 246 and 247 both print
`DEFINITION_VARIABLE`.

The other 16 columns follow from the blocks. `node_id` is the span's pre-order
index. `parent_id`, `depth`, `sibling_index`, `children_count` and
`descendant_count` follow from the nesting. The byte, line and column positions
follow from the text before the span. `peek` is the text of the span's subtree.
`scope` follows from the enclosing spans that have the `IS_SCOPE` flag.
`file_path` and `language` come from the document and the code block.

`test/sql/duck_blocks_tree.test` rebuilds the whole `read_ast` table from the
blocks alone, for 31 files in 28 languages. Every row and every column is equal.

### Roles

A span can have `attributes['role']`, with the span roles of duck_blocks spec
1.6. A span with no role has no `role` key.

| Role | Span |
|---|---|
| `comment` | a comment |
| `keyword` | a syntax-only leaf that is not punctuation or an operator: `def`, `return` |
| `string` | a string literal, and its quotes and parts |
| `number` | a numeric literal |
| `constant` | another literal leaf: `None`, `true` |
| `name.parameter` | a name that binds a parameter |
| `name.definition` | a name that binds anything else |
| `name` | any other name: a use, a call |
| `type.ref` | a type: a leaf, or a whole type such as an annotation |
| `operator` | an operator leaf, word operators included: `in`, `not` |
| `punctuation` | other syntax leaves: brackets, commas |
| `function`, `class`, `variable`, `module`, `type` | a definition that `style := 'outline'` gives a heading |

A name **binds** in one of two ways:

1. A definition binds the first name leaf in its subtree whose text is the
   definition's `name`, in source order. The name leaf of `def f()` keeps
   NAME_ROLE 2 (reference) in `x-sd-flags`. The definition makes it
   `name.definition`. In `x = x`, only the left `x` binds. In
   `def f(): return f()`, the inner `f` is a reference.
2. Its own flags have NAME_ROLE 6 (definition), as for a loop variable.

A binding name is `name.parameter` when its binder is in a list that belongs to
a function: `self`, `x` in `x: int`, `times` in `times=2`. A struct field is in
a list that belongs to a class, so it is `name.definition`.

A binding is local to its subtree. `x = 2; x = 3` has two `name.definition`
spans for `x`. That is correct.

```sql
SELECT block.content AS token, block.attributes['role'] AS role
FROM ast_to_blocks('test/data/python/macros/blocks_demo.py',
                   style := 'source', inlines := 'tree')
WHERE block.element_type = 'span' AND block.content IS NOT NULL
ORDER BY element_order
LIMIT 8;
```

### Limits of `'tree'`

- **It needs byte offsets.** `ast_to_blocks` parses with `source := 'full'`.
  For `ast_to_blocks_from`, parse with `read_ast(..., source := 'full')`.
  Without them the error says `needs byte offsets`.
- **The table must be a whole tree.** A filtered table is an error, because the
  missing rows would go into the gaps without notice.
- **The limits of `'source'` apply:** the text comes from the file, or from
  `parse_ast` rows, in the same way, and a changed file or one that is not UTF-8
  is refused.
- **It is large.** `sample_app.py` (4155 bytes) gives 1568 elements, and
  `simple.cpp` gives 681.
- **Rendering needs duck_block_utils with spec 1.6.** Its ANSI renderer
  draws the code block from the inline text, without colour by role.
  Earlier versions read the code block's `content` only, which is NULL here.
- **A zero-length node is an empty span.** `duck_blocks_lint` reports it at
  severity `info` (11 in the markdown fixture).
- **The role rule is measured on Python and C++ only.** It is not checked for
  the other languages. Two known cases: a C++ `reference_declarator` (`& item`)
  has the type `TYPE_REFERENCE`, so it gets `type.ref` around the parameter
  name. The braces of an f-string interpolation get `string`.
- **The binding rule matches text, not scope.** A definition whose name first
  appears in its subtree somewhere other than the binding position binds that
  leaf instead. This rule is not checked beyond the test fixtures. Two
  guards apply: a call's callee never binds, and a class or type whose own
  name is a type leaf (Kotlin `class Calculator`, Swift `struct Rectangle`)
  binds that leaf.
- **The cost grows faster than the row count.** Measured on a Release build: files
  of 12-15 k read_ast rows take about 2 s; a file of 22.9 k rows takes 37-76 s,
  where `style := 'source'` without `inlines` takes 0.69 s.

## Block shape

Each block is a duck_blocks STRUCT:

```
STRUCT(kind VARCHAR, element_type VARCHAR, content VARCHAR, level INTEGER,
       encoding VARCHAR, attributes MAP(VARCHAR, VARCHAR),
       element_order INTEGER)
```

- `kind` is `'block'`, and `level` is `1`. With `inlines := 'tree'`, the
  spans and gaps have `kind` `'inline'` and deeper levels.
- A heading's level is in `attributes['heading_level']`, as a string.
- A code block has `attributes['language']`.
- Headings and code blocks have `attributes['start_line']` and
  `attributes['end_line']`: file line numbers, 1-based and inclusive. The
  metadata block and summary paragraphs have neither key.
- `element_order` starts at 0 for each file.

## Rendering in the terminal

With the `duck_block_utils` extension loaded, one query renders a file:

```sql
LOAD duck_block_utils;
PRAGMA duck_block_render;

SELECT db_render_blocks(blocks)
FROM ast_to_blocks_list('test/data/python/macros/blocks_demo.py');
```
