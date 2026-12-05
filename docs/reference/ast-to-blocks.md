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

- **It reads the file again.** The bytes come from `ast_source_bytes(file_path)`,
  not from `peek`. The file must be on disk at `file_path` when the macro runs.
- **`parse_ast` output is refused.** It has no file to read. The error is
  `style 'source' re-reads the file, and '<inline>' was not readable (parse_ast
  output has no file). Parse from a file with read_ast.`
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

## Block shape

Each block is a duck_blocks STRUCT:

```
STRUCT(kind VARCHAR, element_type VARCHAR, content VARCHAR, level INTEGER,
       encoding VARCHAR, attributes MAP(VARCHAR, VARCHAR),
       element_order INTEGER)
```

- `kind` is always `'block'`, and `level` is always `1`.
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
