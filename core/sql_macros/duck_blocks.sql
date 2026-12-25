-- =============================================================================
-- Duck Blocks Interop: render code structure as document elements
-- =============================================================================
--
-- ast_to_blocks converts parsed ASTs into duck_blocks — the document-element
-- STRUCT spec shared by the markdown / webbed / duck_block_utils extensions
-- (duck_block_utils SPEC_VERSION 1.4; vendored vocabulary + conformance macros
-- in third_party/duck_block_utils/, validated by test/sql/duck_blocks_conformance.test).
--
-- duck_blocks is a SPEC, not a dependency: these macros emit conforming
-- STRUCTs and require nothing to be loaded. If duck_block_utils IS loaded,
-- terminal rendering is one call away:
--
--   LOAD duck_block_utils;
--   PRAGMA duck_block_render;
--   SELECT db_render_blocks(blocks) FROM ast_to_blocks_list('src/main.py');
--
-- Element shape (SPEC_VERSION 1.4):
--   STRUCT(kind VARCHAR, element_type VARCHAR, content VARCHAR, level INTEGER,
--          encoding VARCHAR, attributes MAP(VARCHAR, VARCHAR),
--          element_order INTEGER)
--
-- Spec fine print this producer honors:
--   * kind is 'block', except under inlines := 'tree' (below), whose spans
--     and texts are 'inline'.
--   * A heading's semantic level lives in attributes['heading_level'] as a
--     STRING ('1'..'6'), NOT in the `level` field. `level` is structural
--     nesting depth: required >= 1 for every element since internal 3.0
--     (no NULLs, never semantic). This outline is flat — no section/div
--     containers — so every block we emit is a top-level sibling at level 1.
--   * code blocks carry attributes['language']; metadata uses encoding 'yaml'.
--   * Source positions (agreed with duckeye, 2026-11-11, duckeye#14):
--     attributes['start_line'] and attributes['end_line'] are file line
--     numbers, 1-based and inclusive, as plain decimal digits (no sign,
--     padding, separator or whitespace: DuckDB's ::INTEGER cast is lenient, so
--     a reader cannot rely on it to reject a malformed value).
--       heading: the definition's extent, from its AST node.
--       code:    start_line is the first line; end_line is counted from the
--                content, a final newline excluded.
--     A block with no source position (metadata, summary paragraphs, a row
--     with NULL lines) carries NEITHER key -- never an empty value. Readers
--     must treat both keys as optional.
--   * element_order starts at 0 and increases in document order, restarting
--     per file (each file's element list is a document of its own; when
--     composing multiple files, order by (file_path, element_order)).
--
-- Mapping (style := 'outline', the default):
--   file        -> one leading 'metadata' block (yaml: file_path, language,
--                  definition counts). Files with no definitions yield just
--                  this block (or zero rows with include_metadata := false).
--   definition  -> 'heading' block. heading_level = base_heading_level +
--                  definition-ancestor nesting depth (a top-level def is at
--                  the base), capped at max_heading_level — deeper defs
--                  demote to the cap rather than overflow h6. Content is the
--                  name plus signature when extracted (parameters / return
--                  type from native extraction).
--   body        -> 'code' block. attributes['language'] = source language.
--                  In outline style only LEAF definitions (no nested defs)
--                  get code blocks: a class's body already appears under its
--                  methods' headings, so repeating it would duplicate text.
--
-- Mapping (style := 'source', the reversible tiling):
--   file        -> the same metadata block, then EVERY line of the file in
--                  whole-line 'code' blocks ("tiles"). The tiles, concatenated
--                  in element_order, are the file byte for byte: no rtrim, a
--                  last line without a newline stays without one
--                  (test/sql/duck_blocks_source.test checks md5 in 28 languages).
--   definition  -> the same heading as outline, placed just before the tile
--                  that starts on the definition's first line.
--   tiles       -> a line belongs to the innermost definition whose lines
--                  cover it, or to the file; a blank line joins the tile above
--                  it; a tile is a run of lines with one owner. So a class's
--                  header lines, the lines between its methods, and its
--                  closing line are tiles of their own. A comment or decorator
--                  line above a definition is outside the definition's lines,
--                  so it ends the tile above rather than starting the next.
--   A readable file is re-read (ast_source_bytes(file_path)) and the rows' text
--   is not used. The file must still have the parse's line count, or the macro
--   errors (#89); a table with byte columns is also checked by byte size
--   (#406). The tiles are cut by line numbers only, so any read_ast table works
--   while its file is there, but it must hold exactly one root row per
--   file_path. Only parse_ast output ('<inline>') is cut from the rows, and
--   only when its root row says peek_is_input IS TRUE (parse_ast(...,
--   peek := 'full'); #413, #448). '<inline>' is never looked up as a file.
--   Two definitions that share a line cannot be split by a whole-line cut:
--   the line goes to the later one. Not served: a read_ast table whose file
--   is gone, parse_ast text whose root peek is not the input (it starts with
--   blank space or a byte order mark, or the parser stopped early, as YAML
--   does), parse_ast with language duckdb (no flag), and non-UTF-8 files.
--
-- Mapping (style := 'source', inlines := 'tree'; design D2-D4, 2026-12-03):
--   file        -> the same metadata block, then ONE code block (level 1,
--                  content NULL, the file's language and lines). A class
--                  spans several tiles and an inline cannot cross from one
--                  code block to the next, so the tree has one block and no
--                  headings; the definition roles below rebuild the outline.
--   node        -> every read_ast row is a 'span' inline at level depth + 2,
--                  in pre-order. A leaf's content is its text (NULL when it
--                  has none); an internal span's content is NULL.
--   gap         -> the bytes between a node's children, and before and after
--                  the root, are 'text' inlines one level below the node.
--   So string_agg(inline.content ORDER BY element_order) is the file byte
--   for byte, and every element's text is the concatenation of its subtree.
--   attributes  -> 10 read_ast columns, where not empty: x-sd-type,
--                  x-sd-semantic-type (the decimal code: the VARCHAR cast
--                  drops refinement bits), x-sd-flags, x-sd-name,
--                  x-sd-qualified-name, x-sd-parameters, x-sd-modifiers (DuckDB
--                  text form, read back with a cast),
--                  x-sd-signature-type, x-sd-annotations, x-sd-receiver. The
--                  other 16 columns follow from nesting, order and text
--                  (test/sql/duck_blocks_tree.test rebuilds the whole table).
--   role        -> attributes['role'], duck_blocks spec 1.6 span roles. Absent
--                  when there is none (the spec has no role 'none'). A
--                  definition's name leaf keeps NAME_ROLE 2 in x-sd-flags
--                  (D4); its role comes from the definition: the first NAME
--                  leaf in its subtree with the definition's name binds.
--                  "Binds" is local to the binding's subtree: `x = 2; x = 3`
--                  gives two name.definition leaves, which is right.
--   Needs byte offsets (read_ast(..., source := 'full')) and an unfiltered
--   table; ast_to_blocks parses so. The bytes come as for 'source' (#413), with
--   the same limits.
--
-- Body content (outline, flat) is the definition's WHOLE source lines start_line..end_line,
-- widened up to the doc comments and annotations directly above it (see the leads CTE),
-- cut from the file's root-node text when the table holds the root row
-- (depth 0). Whole lines keep the first line's indent, which a node's own
-- peek loses because it begins at the node's column (duckeye#14). A table
-- without the root row (e.g. only the selected nodes) falls back to the
-- node's own peek: the line numbers stay right; only that first-line indent
-- is lost. Either way the text comes from FULL PEEK. Peek is a presentation substrate, and
-- ast_to_blocks is a presentation feature — this is the sanctioned pairing
-- (peek remains off-limits for correctness features: patching, unparse,
-- fidelity claims). No extraction configuration retains per-node source
-- text: source := 'none'/'path'/'lines'/'full' controls *location* columns
-- only ('full' adds start_column/end_column/start_byte/end_byte). Exact
-- source is available by slicing the file with those byte offsets, which is
-- what ast_unparse_exact / ast_unparse_exact_from do; style 'source' uses
-- that route through ast_source_bytes, except for parse_ast rows (#413).
-- Outline and flat still cut from peek.
-- Consequences:
--   * ast_to_blocks parses internally with peek := 'full'.
--   * ast_to_blocks_from requires the table to carry peek text when bodies
--     are requested; an all-NULL peek column (peek := 'none') raises a
--     targeted error with a re-parse hint rather than rendering empty
--     bodies.
--   * Body fidelity follows the input's extraction config: peek := 'smart'
--     truncates long definitions, and truncated-vs-full peek is not
--     detectable per row — parse with peek := 'full' for complete bodies.
--     (Exact source per node: ast_unparse_exact*, or source := 'full'
--     byte offsets.) Style 'source' takes a root's peek only for parse_ast rows
--     that hold the whole text, so none of this applies to it.

-- =============================================================================
-- ast_to_blocks_from: the converter engine, operates on a pre-parsed AST
-- table (name resolved via query_table). Parse once with
-- read_ast(..., peek := 'full'), convert many times with different styles.
-- =============================================================================
CREATE OR REPLACE MACRO ast_to_blocks_from(
    source,
    style := 'outline',
    include_bodies := true,
    include_metadata := true,
    base_heading_level := 1,
    max_heading_level := 6,
    inlines := 'none'
) AS TABLE
    WITH
        -- Parameter validation (issue #89 principle: unknown parameter values
        -- must ERROR loudly, never silently render something else).
        params_validation AS (
            SELECT CASE
                WHEN style NOT IN ('outline', 'summary', 'flat', 'source') THEN error(
                    'ast_to_blocks: unknown style ''' || style::VARCHAR ||
                    '''. Valid styles: outline, summary, flat, source.')
                WHEN style = 'source' AND NOT include_bodies THEN error(
                    'ast_to_blocks: style ''source'' tiles the whole file into code blocks, '
                    'so include_bodies := false contradicts it. Use style := ''outline'' '
                    'or ''summary'' for headings without code.')
                WHEN inlines NOT IN ('none', 'tree') THEN error(
                    'ast_to_blocks: unknown inlines ''' || inlines::VARCHAR ||
                    '''. Valid values: none, tree.')
                WHEN inlines = 'tree' AND style <> 'source' THEN error(
                    'ast_to_blocks: inlines := ''tree'' needs style := ''source'': the tree '
                    'splits the file''s code into inline elements, and only ''source'' holds '
                    'the whole file.')
                WHEN base_heading_level < 1 OR base_heading_level > 6 THEN error(
                    'ast_to_blocks: base_heading_level must be between 1 and 6 (got ' ||
                    base_heading_level::VARCHAR || ').')
                WHEN max_heading_level < 1 OR max_heading_level > 6 THEN error(
                    'ast_to_blocks: max_heading_level must be between 1 and 6 (got ' ||
                    max_heading_level::VARCHAR || ').')
                ELSE true
            END AS ok
        ),
        ast AS (
            SELECT * FROM query_table(source)
        ),
        files AS (
            SELECT file_path, any_value(language) AS language
            FROM ast
            GROUP BY file_path
        ),
        -- The file's text, for cutting whole lines: the root node's peek.
        roots AS (
            SELECT file_path, any_value(peek) AS root_text, any_value(start_line) AS root_start
            FROM ast
            WHERE depth = 0 AND peek IS NOT NULL
            GROUP BY file_path
        ),
        -- Named definition constructs. The full filter chain (is_definition +
        -- is_construct + non-empty name) is required to exclude keyword tokens
        -- that share their parent's semantic type — see ast_definitions.
        -- Function-scoped variable definitions (parameters, locals) are
        -- implementation detail, not document structure — a function's
        -- parameters already appear in its heading signature, so they are
        -- excluded here (scope.function != 0 means "inside a function").
        -- The root is excluded too, as in ast_definitions_from: it is named by
        -- its path (#186), and the metadata block already says which file
        -- this is. As a heading it would also become every definition's
        -- ancestor and push each heading one level deeper.
        defs AS (
            SELECT
                a.file_path,
                a.language,
                a.node_id,
                a.parent_id,
                a.name,
                a.semantic_type,
                a.start_line,
                a.end_line,
                a.descendant_count,
                a.peek,
                a.signature_type,
                a.parameters,
                CASE
                    WHEN is_function_definition(a.semantic_type) THEN 'function'
                    -- alias before class: an alias is also a class (#467)
                    WHEN is_type_definition(a.semantic_type) THEN 'type'
                    WHEN is_class_definition(a.semantic_type) THEN 'class'
                    WHEN is_variable_definition(a.semantic_type) THEN 'variable'
                    WHEN is_module_definition(a.semantic_type) THEN 'module'
                    ELSE 'other'
                END AS definition_kind
            FROM ast a
            WHERE is_definition(a.semantic_type)
              AND is_construct(a.flags)
              -- #360: a constituent is part of a larger definition, such as
              -- the function_declarator of a C++ function_definition. As a
              -- heading it repeated the definition's heading.
              AND NOT is_constituent(a.flags)
              AND a.name IS NOT NULL AND a.name != ''
              AND a.parent_id IS NOT NULL
              AND NOT (is_variable_definition(a.semantic_type)
                       AND coalesce(a.scope.function, 0) != 0)
        ),
        -- Bodies come from peek; a table whose peek column was never
        -- materialized (peek := 'none' — every row NULL) can only render
        -- empty code blocks. Materialized peek is never NULL, so all-NULL
        -- means a mis-parsed table, not intent: raise a targeted error with
        -- a re-parse hint (precedent: ast_select's peek_filter_validation;
        -- principle: issue #89). Note this guard cannot distinguish smart
        -- (truncated) from full peek — that difference is documented, not
        -- detectable.
        peek_validation AS (
            SELECT CASE
                WHEN include_bodies AND style IN ('outline', 'flat')
                     AND EXISTS (SELECT 1 FROM defs)
                     AND NOT EXISTS (SELECT 1 FROM defs WHERE peek IS NOT NULL)
                THEN error(
                    'ast_to_blocks: bodies requested but the source has no peek text '
                    '(the peek column is entirely NULL — parsed with peek := ''none''?). '
                    'Re-parse with read_ast(..., peek := ''full''), or pass '
                    'include_bodies := false.')
                ELSE true
            END AS ok
        ),
        -- The lines above a definition that belong to it: doc comments and
        -- annotations (Rust `///` and `#[...]`, Go `//` docs, Java `/** */`,
        -- Python decorators). The parsers put these BESIDE the definition, as
        -- siblings before it, or (Python) in a wrapper node whose child the
        -- definition is, so start_line..end_line alone cut them off.
        --
        -- The anchor is the definition, or its parent when that parent is an
        -- annotation wrapper (Python's decorated_definition) or starts on the
        -- definition's own line (Go's `const X = 1`, whose comment sits
        -- beside the const_declaration; JavaScript's `export function`). Only
        -- one level is climbed, with one exception: an annotation wrapper that
        -- opens its parent (the first, decorated member of a Python class)
        -- climbs to that parent too, because the grammar puts the comment
        -- above it beside the class body, not in it. A leading line is any
        -- comment or annotation sibling before the anchor such that, from its
        -- first line down to the anchor:
        --   * no other kind of sibling, a decorated definition included, ends
        --     on or after that line (so a trailing `x = 1  # note` on the line
        --     above stays with x),
        --   * no line is blank (a blank line ends the run, as it does for
        --     rustdoc and go doc; spaces, tabs and the \r of CRLF are blank),
        --     and
        --   * no line is an inner doc or shebang (`//!`, `/*!`, `#!`), which
        --     document the enclosing module, not the next item.
        -- The checks read the file's lines, so they need the root row (see
        -- roots); without it a body is the definition's own peek, as before.
        -- Headings keep the definition's own extent; only the body grows.
        anchors AS (
            SELECT
                d.file_path,
                d.node_id,
                coalesce(g.node_id, w.node_id, d.node_id) AS anchor_id,
                CASE WHEN g.node_id IS NOT NULL THEN g.parent_id
                     WHEN w.node_id IS NOT NULL THEN w.parent_id
                     ELSE d.parent_id END AS anchor_parent,
                coalesce(g.start_line, w.start_line, d.start_line) AS anchor_line
            FROM defs d
            LEFT JOIN ast w ON w.file_path = d.file_path AND w.node_id = d.parent_id
                           AND w.parent_id IS NOT NULL
                           AND (is_annotation(w.semantic_type) AND w.start_line <= d.start_line
                                OR w.start_line = d.start_line)
            LEFT JOIN ast g ON g.file_path = w.file_path AND g.node_id = w.parent_id
                           AND g.parent_id IS NOT NULL
                           AND is_annotation(w.semantic_type)
                           AND g.start_line = w.start_line
        ),
        -- The cost must stay near-linear in definitions plus lines, so nothing
        -- below pairs a definition with every earlier sibling or splits the
        -- file once per definition: each file is split once, a running maximum
        -- and an ASOF join find where each run has to stop, and a second ASOF
        -- join picks the first comment after that point.
        --
        -- The numbers of the lines that end a run. The list is built before
        -- the unnest (MATERIALIZED), because an unnest next to root_text
        -- copies the whole text onto every line.
        stop_lists AS MATERIALIZED (
            SELECT file_path,
                   list_filter(
                       list_transform(string_split(root_text, chr(10)), lambda l, i:
                           CASE WHEN trim(l, ' ' || chr(9) || chr(13)) = ''
                                     OR starts_with(ltrim(l), '//!')
                                     OR starts_with(ltrim(l), '/*!')
                                     OR starts_with(ltrim(l), '#!')
                                THEN i END),
                       lambda i: i IS NOT NULL) AS stops,
                   root_start
            FROM roots
        ),
        stop_lines AS (
            SELECT file_path, unnest(stops) + root_start - 1 AS line
            FROM stop_lists
        ),
        -- The anchors' siblings. is_lead says which of them may lead a block:
        --   * a comment;
        --   * an annotation that is a keyword token (`pub`, `static`): one
        --     word, so it cannot hold code;
        --   * an annotation of a type listed below: a decorator-like marker or
        --     a modifier that belongs to the declaration after it.
        -- Every other node ends a run like any other code. The annotation class
        -- also holds whole code (Python's decorated_definition, C and C++
        -- linkage_specification, Zig's comptime_statement) and statements of
        -- their own (Python global and nonlocal, Rust `#![...]`, Kotlin
        -- `@file:`), so a type is a lead only when it is listed: a type we
        -- have not looked at cannot swallow the code above a definition.
        -- The test is on the node itself, because a selection can hold a
        -- wrapper without the definition in it.
        -- other_end: the last line that any earlier sibling other than a
        -- leading one reaches.
        siblings AS (
            SELECT file_path, parent_id, node_id, start_line, is_lead,
                   max(CASE WHEN NOT is_lead THEN end_line END)
                       OVER (PARTITION BY file_path, parent_id ORDER BY node_id
                             ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS other_end
            FROM (SELECT s.file_path, s.parent_id, s.node_id, s.start_line, s.end_line,
                         is_comment(s.semantic_type)
                         OR is_annotation(s.semantic_type)
                            AND (is_syntax_only(s.flags)
                                 OR s.type IN (
                                     -- annotations and attributes
                                     'annotation', 'marker_annotation', 'attribute',
                                     'attribute_item', 'attribute_list',
                                     'attribute_declaration', 'attribute_specifier',
                                     '__attribute__', '__declspec',
                                     -- modifiers
                                     'modifiers', 'visibility_modifier',
                                     'accessibility_modifier', 'override_modifier',
                                     'static_modifier', 'final_modifier',
                                     'abstract_modifier', 'mutation_modifier',
                                     'mutable_specifier', 'virtual_specifier',
                                     'explicit_function_specifier',
                                     'storage_class_specifier', 'type_qualifier',
                                     'alignas_qualifier', 'gnu_asm_qualifier',
                                     'ms_declspec_modifier', 'ms_restrict_modifier',
                                     'ms_pointer_modifier', 'ms_call_modifier',
                                     '__forceinline', '__stdcall')) AS is_lead
                  FROM ast s
                  SEMI JOIN anchors an
                         ON an.file_path = s.file_path AND an.anchor_parent = s.parent_id)
        ),
        -- barrier: a leading line must come after it.
        barriers AS (
            SELECT an.file_path, an.node_id, an.anchor_parent, an.anchor_line,
                   greatest(coalesce(s.other_end, 0), coalesce(f.line, 0)) AS barrier
            FROM anchors an
            SEMI JOIN stop_lists r ON r.file_path = an.file_path
            JOIN siblings s ON s.file_path = an.file_path AND s.node_id = an.anchor_id
            -- the nearest stop line above the anchor, if any
            ASOF LEFT JOIN stop_lines f
              ON f.file_path = an.file_path AND an.anchor_line > f.line
        ),
        lead_lines AS (
            SELECT b.file_path, b.node_id, c.start_line AS first_line
            FROM barriers b
            ASOF JOIN (SELECT file_path, parent_id, start_line FROM siblings WHERE is_lead) c
              ON c.file_path = b.file_path
             AND c.parent_id = b.anchor_parent
             AND b.barrier < c.start_line
            WHERE c.start_line < b.anchor_line
        ),
        leads AS (
            SELECT an.file_path, an.node_id,
                   least(an.anchor_line, coalesce(l.first_line, an.anchor_line)) AS lead_line
            FROM anchors an
            LEFT JOIN lead_lines l ON l.file_path = an.file_path AND l.node_id = an.node_id
        ),
        def_info AS (
            SELECT
                d.*,
                -- The body's first line: the definition's, or its first
                -- leading doc comment or annotation line (see leads).
                CASE WHEN r.root_text IS NOT NULL THEN coalesce(ld.lead_line, d.start_line)
                     ELSE d.start_line END AS body_start,
                -- Definition-ancestor nesting depth via DFS pre-order
                -- containment: ancestors are defs whose [node_id,
                -- node_id + descendant_count] range covers this node.
                (SELECT count(*)
                 FROM defs anc
                 WHERE anc.file_path = d.file_path
                   AND anc.node_id < d.node_id
                   AND d.node_id <= anc.node_id + anc.descendant_count) AS nest_depth,
                -- Leaf = contains no nested definitions (same range trick).
                NOT EXISTS (
                    SELECT 1
                    FROM defs child
                    WHERE child.file_path = d.file_path
                      AND child.node_id > d.node_id
                      AND child.node_id <= d.node_id + d.descendant_count) AS is_leaf,
                -- Heading text: name + signature when native extraction
                -- provides one. Functions always show parens; the annotated
                -- type reads ' -> T' for functions, ': T' otherwise. A
                -- signature_type that merely restates the definition kind
                -- (e.g. 'class' on a class) adds nothing and is dropped.
                d.name ||
                CASE WHEN is_function_definition(d.semantic_type)
                     THEN '(' || coalesce(array_to_string(list_transform(d.parameters, lambda p:
                              CASE WHEN p.name IS NULL OR p.name = '' THEN coalesce(p.type, '')
                                   WHEN p.type IS NULL OR p.type = '' THEN p.name
                                   ELSE p.name || ': ' || p.type
                              END), ', '), '') || ')'
                     ELSE '' END ||
                CASE WHEN d.signature_type IS NOT NULL AND d.signature_type != ''
                          AND lower(d.signature_type) != d.definition_kind
                     THEN CASE WHEN is_function_definition(d.semantic_type)
                               THEN ' -> ' ELSE ': ' END || d.signature_type
                     ELSE '' END AS signature,
                -- Whole source lines (see the header); a trailing empty line, from
                -- a node that ends at column 0 of the next line, is not body.
                CASE WHEN r.root_text IS NOT NULL AND d.start_line IS NOT NULL AND d.end_line IS NOT NULL
                     THEN rtrim(array_to_string(
                              string_split(r.root_text, chr(10))[coalesce(ld.lead_line, d.start_line) - r.root_start + 1
                                                                : d.end_line - r.root_start + 1],
                              chr(10)), chr(10))
                     ELSE d.peek END AS body,
                -- The definition's extent, for its heading. Omitted, not NULL,
                -- when the source has no lines.
                CASE WHEN d.start_line IS NOT NULL AND d.end_line IS NOT NULL
                     THEN MAP {'start_line': d.start_line::VARCHAR,
                               'end_line': d.end_line::VARCHAR}
                     ELSE MAP([], [])::MAP(VARCHAR, VARCHAR) END AS extent_attrs
            FROM defs d
            LEFT JOIN roots r ON r.file_path = d.file_path
            LEFT JOIN leads ld ON ld.file_path = d.file_path AND ld.node_id = d.node_id
        ),
        -- ---------------------------------------------------------------------
        -- Style 'source': the whole file, tiled into whole-line code blocks.
        -- Every CTE below yields no rows for the other styles.
        -- ---------------------------------------------------------------------
        -- The file's bytes: re-read with ast_source_bytes (the substrate the
        -- byte-exact unparse uses); parse_ast rows have no file and give their
        -- own text (#413, below). root_end_line is the parse's line count:
        -- tree-sitter's root ends at EOF, so its end_line is the file's newline
        -- count + 1 (measured on an empty file, a no-trailing-newline file and
        -- simple.cpp). root_end_byte is the parse's byte size, for the same
        -- reason (#406). Only a table parsed with source := 'full' has
        -- end_byte; the UNION ALL BY NAME gives every other table the column,
        -- all NULL, so the check below falls back to the line count alone.
        -- n_roots > 1 is an error below, so any_value() never chooses between
        -- two parses in any output.
        source_roots AS (
            SELECT file_path, count(*) AS n_roots,
                   any_value(end_line) AS root_end_line,
                   any_value(end_byte)::BIGINT AS root_end_byte,
                   any_value(peek) AS root_peek,
                   bool_and(coalesce(peek_is_input, false)) AS root_peek_is_input
            FROM (SELECT * FROM ast WHERE depth = 0
                  UNION ALL BY NAME
                  SELECT NULL::BIGINT AS end_byte, NULL::BOOLEAN AS peek_is_input WHERE false)
            GROUP BY file_path
        ),
        -- #413: rows are the text only for parse_ast output ('<inline>') whose
        -- root row says so (#448): peek_is_input IS TRUE means the root peek is
        -- the whole input, unaltered. Nothing else is read to decide it: not the
        -- byte offsets (a YAML root can end before the input does) and not a
        -- file, so a file named '<inline>' is never looked up. A read_ast table
        -- is never served from its rows, as its file is there to re-read.
        source_rows_text AS (
            SELECT file_path, root_peek
            FROM source_roots
            WHERE file_path = '<inline>' AND root_peek_is_input
        ),
        source_files AS (
            -- cblob: the bytes as a BLOB, which inlines := 'tree' cuts by
            -- byte offset.
            SELECT file_path, cblob, decode(cblob) AS text, octet_length(cblob) AS n_bytes,
                   root_end_line, root_end_byte, from_rows
            FROM (SELECT f.file_path,
                         CASE WHEN f.file_path = '<inline>' THEN encode(rt.root_peek)
                              ELSE ast_source_bytes(f.file_path) END AS cblob,
                         r.root_end_line, r.root_end_byte,
                         rt.file_path IS NOT NULL AS from_rows
                  FROM files f
                  LEFT JOIN source_roots r ON r.file_path = f.file_path
                  LEFT JOIN source_rows_text rt ON rt.file_path = f.file_path
                  WHERE style = 'source')
        ),
        -- Honest failure (#89): no tiles from a partial or stale table. Line
        -- positions are the only link between the definitions and the bytes,
        -- and every column used here exists at every source := level.
        source_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM source_files WHERE root_end_line IS NULL) THEN error(
                    'ast_to_blocks: style ''source'' needs each file''s root row (depth 0) to '
                    'check the file against the parse; ''' ||
                    (SELECT min(file_path) FROM source_files WHERE root_end_line IS NULL) ||
                    ''' has none. Pass unfiltered read_ast output.')
                WHEN style = 'source' AND EXISTS (SELECT 1 FROM source_roots WHERE n_roots > 1) THEN error(
                    'ast_to_blocks: style ''source'' found more than one root row (depth 0) for ''' ||
                    (SELECT min(file_path) FROM source_roots WHERE n_roots > 1) ||
                    ''': the table holds several parses under one file_path (all parse_ast '
                    'results are ''<inline>''). Convert one parse at a time.')
                WHEN EXISTS (SELECT 1 FROM source_files WHERE text IS NULL AND file_path = '<inline>') THEN error(
                    'ast_to_blocks: style ''source'' takes parse_ast text from the rows, and '
                    '''<inline>'' was not readable: the rows do not hold the whole text. Use '
                    'parse_ast(text, language, peek := ''full''). Text that starts with blank '
                    'space or a byte order mark, and YAML that does not parse whole, is not '
                    'held whole; parse it from a file.')
                WHEN EXISTS (SELECT 1 FROM source_files WHERE text IS NULL) THEN error(
                    'ast_to_blocks: style ''source'' re-reads the file, and ''' ||
                    (SELECT min(file_path) FROM source_files WHERE text IS NULL) ||
                    ''' was not readable (parse_ast output has no file). '
                    'Parse from a file with read_ast.')
                WHEN EXISTS (SELECT 1 FROM source_files
                             WHERE NOT from_rows AND len(string_split(text, chr(10))) <> root_end_line) THEN error(
                    'ast_to_blocks: ''' ||
                    (SELECT min(file_path) FROM source_files
                     WHERE NOT from_rows AND len(string_split(text, chr(10))) <> root_end_line) ||
                    ''' does not have the line count of its parse: the file changed since it '
                    'was parsed. Re-parse, or call ast_to_blocks(path, style := ''source''), '
                    'which parses and reads in one statement.')
                -- #406: a change that keeps the line count. Checked only when
                -- the parse recorded its byte size (source := 'full').
                WHEN EXISTS (SELECT 1 FROM source_files
                             WHERE NOT from_rows AND n_bytes <> root_end_byte) THEN error(
                    'ast_to_blocks: ''' ||
                    (SELECT min(file_path) FROM source_files WHERE NOT from_rows AND n_bytes <> root_end_byte) ||
                    ''' does not have the byte size of its parse: the file changed since it '
                    'was parsed. Re-parse, or call ast_to_blocks(path, style := ''source''), '
                    'which parses and reads in one statement.')
                ELSE true
            END AS ok
        ),
        -- One row per line, newline included; the last line has none when the
        -- file does not end in one. A file that ends in a newline splits into a
        -- final empty piece, which is not a line and is dropped.
        source_lines AS (
            SELECT file_path, line_no,
                   piece || CASE WHEN line_no < n_pieces THEN chr(10) ELSE '' END AS text
            FROM (SELECT file_path,
                         unnest(string_split(text, chr(10))) AS piece,
                         unnest(range(1, len(string_split(text, chr(10))) + 1)) AS line_no,
                         len(string_split(text, chr(10))) AS n_pieces
                  FROM source_files)
            WHERE NOT (line_no = n_pieces AND piece = '')
        ),
        -- A line's owner is the innermost definition whose lines cover it: the
        -- largest node_id, as a nested definition follows its ancestor in
        -- pre-order (and of two definitions sharing a line, the later one
        -- wins). -1 is file level.
        source_line_owner AS (
            SELECT l.file_path, l.line_no, l.text,
                   coalesce(max(d.node_id)::BIGINT, -1) AS owner,
                   trim(l.text, chr(32) || chr(9) || chr(13) || chr(10)) = '' AS is_blank
            FROM source_lines l
            LEFT JOIN defs d
              ON d.file_path = l.file_path
             AND d.start_line <= l.line_no AND l.line_no <= d.end_line
            GROUP BY l.file_path, l.line_no, l.text
        ),
        -- A blank line joins the tile above it (the last non-blank line's
        -- owner), so spacing does not cut tiles. Leading blank lines keep their
        -- own owner. A tile is then a run of lines with one owner.
        source_runs AS (
            SELECT *,
                   sum(CASE WHEN tile_owner <> prev_owner THEN 1 ELSE 0 END)
                       OVER (PARTITION BY file_path ORDER BY line_no) AS run_no
            FROM (SELECT *,
                         lag(tile_owner) OVER (PARTITION BY file_path ORDER BY line_no) AS prev_owner
                  FROM (SELECT *,
                               coalesce(last_value(CASE WHEN NOT is_blank THEN owner END IGNORE NULLS)
                                            OVER (PARTITION BY file_path ORDER BY line_no
                                                  ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW),
                                        owner) AS tile_owner
                        FROM source_line_owner))
        ),
        source_tiles AS (
            SELECT file_path,
                   any_value(tile_owner) AS tile_owner,
                   min(line_no) AS start_line,
                   max(line_no) AS end_line,
                   string_agg(text, '' ORDER BY line_no) AS content
            FROM source_runs
            GROUP BY file_path, run_no
        ),
        -- ---------------------------------------------------------------------
        -- inlines := 'tree' (needs style 'source'): ONE code block per file,
        -- whose inline children are the whole AST. Every read_ast row is a
        -- 'span' at level depth + 2 (the code block is level 1); the bytes
        -- between a node's children, and around the root, are 'text'
        -- inlines one level below the node. A leaf span's content is its
        -- text; an internal span's content is NULL (spec: content only for a
        -- single text child). So, as in style 'source':
        --   string_agg(inline.content ORDER BY element_order) = the file
        -- Every CTE below yields no rows unless inlines = 'tree'.
        -- ---------------------------------------------------------------------
        -- A default read_ast table has no byte columns at all. The zero-row
        -- branch adds them as NULL, so this macro still binds on such a
        -- table, and tree_validation can say what is missing.
        tree_ast AS (
            SELECT * FROM (SELECT NULL::UINTEGER AS start_byte, NULL::UINTEGER AS end_byte
                           WHERE false)
            UNION ALL BY NAME
            SELECT * FROM ast
        ),
        tree_nodes AS (
            SELECT t.*, sf.cblob, octet_length(sf.cblob) AS nbytes
            FROM tree_ast t
            JOIN source_files sf ON sf.file_path = t.file_path
            WHERE inlines = 'tree'
        ),
        -- The bytes before each node: from the previous sibling's end, or
        -- the parent's start for a first child, or byte 0 for the root.
        tree_lead_gaps AS (
            SELECT n.file_path, n.node_id, n.depth,
                   coalesce(lag(n.end_byte) OVER (PARTITION BY n.file_path, n.parent_id
                                                  ORDER BY n.node_id),
                            p.start_byte, 0) AS gap_start,
                   n.start_byte AS gap_end,
                   n.cblob
            FROM tree_nodes n
            LEFT JOIN tree_nodes p ON p.file_path = n.file_path AND p.node_id = n.parent_id
        ),
        -- The bytes after a node's last child, up to the node's own end; and
        -- after the root, up to the end of the file (depth -1: the file).
        tree_trail_gaps AS (
            SELECT p.file_path, p.node_id + p.descendant_count AS last_node, p.depth,
                   arg_max(c.end_byte, c.node_id) AS gap_start, p.end_byte AS gap_end,
                   any_value(p.cblob) AS cblob
            FROM tree_nodes p
            JOIN tree_nodes c ON c.file_path = p.file_path AND c.parent_id = p.node_id
            GROUP BY p.file_path, p.node_id, p.descendant_count, p.depth, p.end_byte
            UNION ALL
            SELECT file_path, node_id + descendant_count, -1, end_byte, nbytes, cblob
            FROM tree_nodes WHERE depth = 0
        ),
        -- Honest failure (#89), checked once per file. source_validation has
        -- already checked the root row and the line count.
        tree_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM tree_nodes WHERE start_byte IS NULL OR end_byte IS NULL) THEN error(
                    'ast_to_blocks: inlines := ''tree'' needs byte offsets, and ''' ||
                    (SELECT min(file_path) FROM tree_nodes WHERE start_byte IS NULL OR end_byte IS NULL) ||
                    ''' was parsed without them. Parse with read_ast(..., source := ''full''), '
                    'or call ast_to_blocks(path, style := ''source'', inlines := ''tree'').')
                WHEN EXISTS (SELECT 1 FROM tree_nodes r WHERE r.depth = 0
                             AND r.descendant_count + 1 <> (SELECT count(*) FROM tree_nodes n
                                                            WHERE n.file_path = r.file_path)) THEN error(
                    'ast_to_blocks: the table for ''' ||
                    (SELECT min(r.file_path) FROM tree_nodes r WHERE r.depth = 0
                     AND r.descendant_count + 1 <> (SELECT count(*) FROM tree_nodes n
                                                    WHERE n.file_path = r.file_path)) ||
                    ''' is not a complete tree, so inlines := ''tree'' cannot place every row. '
                    'Pass unfiltered read_ast(..., source := ''full'') output.')
                WHEN EXISTS (SELECT 1 FROM tree_nodes WHERE depth = 0 AND end_byte <> nbytes) THEN error(
                    'ast_to_blocks: ''' ||
                    (SELECT min(file_path) FROM tree_nodes WHERE depth = 0 AND end_byte <> nbytes) ||
                    ''' does not have the byte length of its parse: the file changed since it '
                    'was parsed. Re-parse.')
                WHEN EXISTS (SELECT 1 FROM tree_lead_gaps WHERE gap_end < gap_start)
                  OR EXISTS (SELECT 1 FROM tree_trail_gaps WHERE gap_end < gap_start) THEN error(
                    'ast_to_blocks: two nodes overlap in ''' ||
                    coalesce((SELECT min(file_path) FROM tree_lead_gaps WHERE gap_end < gap_start),
                             (SELECT min(file_path) FROM tree_trail_gaps WHERE gap_end < gap_start)) ||
                    ''', so no tree of inlines can hold each byte once.')
                ELSE true
            END AS ok
        ),
        -- Each node with its text (leaves only), its parent, and the parent's
        -- parent and the one above, for the role rule.
        tree_leaf_text AS (
            -- A zero-length leaf (markdown's block_continuation) has no text:
            -- NULL, as read_ast's own peek has it, and as the spec prefers.
            SELECT n.*,
                   CASE WHEN n.descendant_count = 0
                        THEN nullif(decode(n.cblob[n.start_byte + 1 : n.end_byte]), '') END AS leaf_text
            FROM tree_nodes n
        ),
        -- The D4 binding path. A definition's name leaf keeps NAME_ROLE 2, so
        -- the definition decides: among the NAME leaves in its subtree whose
        -- text is its name, the FIRST in source order (pre-order) binds. So
        -- in `x = x` only the left x binds, and in `def f(): return f()` the
        -- inner f is a reference. A leaf first for several definitions takes
        -- the nearest (innermost) one as its binder.
        --   * A callee never binds: a leaf whose parent is a call is skipped,
        --     unless that call is the definition's own child (Lua's
        --     `function M:init` names itself in a method_index_expression,
        --     which read_ast classes as a call).
        --   * A class or type definition may bind a TYPE-kind leaf that is its
        --     own child (Kotlin `class Calculator`, Swift `struct Rectangle`
        --     name themselves with a type_identifier), so a later call of the
        --     same name cannot take the binding. A Rust impl_item is left out:
        --     read_ast classes it DEFINITION_CLASS, but it defines no type,
        --     and its name is a type defined elsewhere (`impl T for X`), so
        --     each of its TYPE leaves stays type.ref. read_ast has no column
        --     for the tree-sitter field (`name:` vs `type:`/`trait:`), so the
        --     node type is the only mark.
        --     A C or C++ struct, union, enum or class specifier with no body
        --     (no list child: `struct reader *r`, `offsetof(struct S, b)`) is
        --     a type use, so its TYPE leaf stays type.ref too. This is for the
        --     C specifiers only: a Rust unit struct (`struct Foo;`) has no
        --     body and is still a definition.
        tree_binders AS (
            SELECT file_path, leaf_id, max(def_id) AS binder_id
            FROM (SELECT d.file_path, d.node_id AS def_id, min(l.node_id) AS leaf_id
                  FROM tree_nodes d
                  JOIN tree_leaf_text l
                    ON l.file_path = d.file_path
                   AND l.node_id > d.node_id AND l.node_id <= d.node_id + d.descendant_count
                   AND l.leaf_text = d.name
                  JOIN tree_nodes lp ON lp.file_path = l.file_path AND lp.node_id = l.parent_id
                  WHERE is_definition(d.semantic_type) AND NOT is_syntax_only(d.flags)
                    AND d.name <> ''
                    AND l.descendant_count = 0
                    AND (get_kind(l.semantic_type) = 'NAME'
                         OR (get_kind(l.semantic_type) = 'TYPE' AND l.parent_id = d.node_id
                             AND d.type <> 'impl_item'
                             AND NOT (d.type IN ('struct_specifier', 'union_specifier',
                                                 'enum_specifier', 'class_specifier')
                                      AND NOT EXISTS (SELECT 1 FROM tree_nodes body
                                                      WHERE body.file_path = d.file_path
                                                        AND body.parent_id = d.node_id
                                                        AND is_list(body.semantic_type)))
                             AND (is_class_definition(d.semantic_type)
                                  OR is_type_definition(d.semantic_type))))
                    AND NOT (is_function_call(lp.semantic_type) AND lp.parent_id <> d.node_id)
                  GROUP BY d.file_path, d.node_id)
            GROUP BY file_path, leaf_id
        ),
        -- Roles (D3, duck_blocks spec 1.6 names). Token roles go on leaves;
        -- string, comment and type.ref also on a whole literal, comment or
        -- type. A NAME leaf BINDS by the D4 path above (tree_binders) or
        -- when its own flags say definition (NAME_ROLE 6). It is a parameter
        -- when the binder sits in a list that belongs to a function. A
        -- definition role marks the outline's definitions (defs).
        tree_roles AS (
            SELECT n.file_path, n.node_id,
                   CASE
                       WHEN is_comment(n.semantic_type) THEN 'comment'
                       WHEN n.descendant_count = 0 AND is_syntax_only(n.flags)
                            AND get_kind(n.semantic_type) NOT IN ('PARSER_SPECIFIC', 'OPERATOR')
                            THEN 'keyword'
                       WHEN is_string_literal(n.semantic_type) THEN 'string'
                       WHEN n.descendant_count = 0 AND is_string_literal(p.semantic_type)
                            AND (get_kind(n.semantic_type) = 'PARSER_SPECIFIC' OR is_constituent(n.flags))
                            THEN 'string'
                       WHEN n.descendant_count = 0 AND is_number_literal(n.semantic_type) THEN 'number'
                       WHEN n.descendant_count = 0 AND get_kind(n.semantic_type) = 'LITERAL' THEN 'constant'
                       WHEN n.descendant_count = 0 AND get_kind(n.semantic_type) = 'NAME' THEN
                           CASE
                               WHEN b.binder_id IS NOT NULL
                                   THEN CASE WHEN is_list(bp.semantic_type)
                                                  AND is_function_definition(bg.semantic_type)
                                             THEN 'name.parameter' ELSE 'name.definition' END
                               WHEN is_name_definition(n.flags)
                                   THEN CASE WHEN is_list(p.semantic_type)
                                                  AND is_function_definition(g.semantic_type)
                                             THEN 'name.parameter' ELSE 'name.definition' END
                               ELSE 'name'
                           END
                       -- A class's own TYPE-kind name leaf, bound above.
                       WHEN n.descendant_count = 0 AND b.binder_id IS NOT NULL THEN 'name.definition'
                       WHEN get_kind(n.semantic_type) = 'TYPE' THEN 'type.ref'
                       WHEN n.descendant_count = 0 AND get_kind(n.semantic_type) = 'OPERATOR' THEN 'operator'
                       WHEN n.descendant_count = 0 AND get_kind(n.semantic_type) = 'PARSER_SPECIFIC'
                            THEN 'punctuation'
                       WHEN d.definition_kind <> 'other' THEN d.definition_kind
                   END AS role
            FROM tree_leaf_text n
            LEFT JOIN tree_nodes p  ON p.file_path  = n.file_path AND p.node_id  = n.parent_id
            LEFT JOIN tree_nodes g  ON g.file_path  = n.file_path AND g.node_id  = p.parent_id
            LEFT JOIN tree_binders b ON b.file_path = n.file_path AND b.leaf_id = n.node_id
            LEFT JOIN tree_nodes bd ON bd.file_path = n.file_path AND bd.node_id = b.binder_id
            LEFT JOIN tree_nodes bp ON bp.file_path = n.file_path AND bp.node_id = bd.parent_id
            LEFT JOIN tree_nodes bg ON bg.file_path = n.file_path AND bg.node_id = bp.parent_id
            LEFT JOIN defs d ON d.file_path = n.file_path AND d.node_id = n.node_id
        ),
        -- The span's attributes: 10 read_ast columns, stored where not
        -- empty, plus the role. semantic_type is its decimal code: the
        -- VARCHAR cast prints one name for several refined codes (246 and
        -- 247 both print DEFINITION_VARIABLE), so the name would not round
        -- trip. The list columns are DuckDB's own text form (::VARCHAR, read
        -- back with a cast), not JSON: to_json needs the json extension, and
        -- this macro binds it for every style.
        tree_spans AS (
            SELECT n.file_path, n.node_id, n.depth, n.leaf_text,
                   map_from_entries(list_filter([
                       {'key': 'x-sd-type',           'value': n.type},
                       {'key': 'x-sd-semantic-type',  'value': n.semantic_type::UTINYINT::VARCHAR},
                       {'key': 'x-sd-flags',          'value': n.flags::VARCHAR},
                       {'key': 'x-sd-name',           'value': n.name},
                       {'key': 'x-sd-qualified-name', 'value': CASE WHEN len(n.qualified_name) > 0
                                                               THEN list_transform(n.qualified_name, lambda q: {
                                                                   'semantic_type': q.semantic_type::UTINYINT,
                                                                   'name': q.name, 'index': q.index})::VARCHAR END},
                       {'key': 'x-sd-signature-type', 'value': n.signature_type},
                       {'key': 'x-sd-parameters',     'value': CASE WHEN len(n.parameters) > 0
                                                               THEN n.parameters::VARCHAR END},
                       {'key': 'x-sd-modifiers',      'value': CASE WHEN len(n.modifiers) > 0
                                                               THEN n.modifiers::VARCHAR END},
                       {'key': 'x-sd-annotations',    'value': n.annotations},
                       {'key': 'x-sd-receiver',       'value': n.receiver},
                       {'key': 'role',                'value': r.role}
                   ], lambda e: e.value IS NOT NULL AND e.value <> '')) AS attributes
            FROM tree_leaf_text n
            JOIN tree_roles r ON r.file_path = n.file_path AND r.node_id = n.node_id
        ),
        elements AS (
            -- One metadata block per file (before any definition: sort_node -1).
            SELECT
                f.file_path,
                0 AS sort_line,
                CAST(-1 AS BIGINT) AS sort_node,
                0 AS sort_part,
                'metadata' AS element_type,
                'file_path: ' || f.file_path || chr(10) ||
                'language: ' || coalesce(f.language, 'unknown') || chr(10) ||
                'definitions: ' || (SELECT count(*) FROM defs d
                                    WHERE d.file_path = f.file_path)::VARCHAR || chr(10) ||
                'functions: ' || (SELECT count(*) FROM defs d
                                  WHERE d.file_path = f.file_path
                                    AND is_function_definition(d.semantic_type))::VARCHAR || chr(10) ||
                'classes: ' || (SELECT count(*) FROM defs d
                                WHERE d.file_path = f.file_path
                                  AND is_class_definition(d.semantic_type))::VARCHAR AS content,
                1 AS level,
                'yaml' AS encoding,
                MAP([], [])::MAP(VARCHAR, VARCHAR) AS attributes
            FROM files f
            WHERE include_metadata

            UNION ALL

            -- One heading per definition. Semantic level goes in
            -- attributes['heading_level'] (string) per spec; structural level
            -- is 1 (flat outline — headings are leaf blocks, not containers).
            SELECT
                d.file_path,
                CASE WHEN style = 'source' THEN d.start_line ELSE 0 END,
                d.node_id,
                0,
                'heading',
                d.signature,
                1,
                'text',
                map_concat(
                    MAP {'heading_level':
                         CASE WHEN style = 'flat'
                              THEN LEAST(base_heading_level, max_heading_level)
                              ELSE LEAST(base_heading_level + d.nest_depth,
                                         max_heading_level)
                         END::VARCHAR},
                    d.extent_attrs)
            FROM def_info d
            WHERE inlines = 'none'

            UNION ALL

            -- Summary style: one-line signature paragraph instead of a body.
            SELECT
                d.file_path,
                0,
                d.node_id,
                1,
                'paragraph',
                d.definition_kind || ' ' || d.signature ||
                    ' (lines ' || d.start_line::VARCHAR || '-' || d.end_line::VARCHAR || ')',
                1,
                'text',
                MAP([], [])::MAP(VARCHAR, VARCHAR)
            FROM def_info d
            WHERE style = 'summary'

            UNION ALL

            -- Code bodies: leaf defs in outline, every def in flat, never in
            -- summary, never with include_bodies := false. Content is the
            -- definition's whole source lines (see the header). end_line is
            -- counted from that content, a final newline excluded.
            SELECT
                d.file_path,
                0,
                d.node_id,
                2,
                'code',
                d.body,
                1,
                'text',
                map_concat(
                    MAP {'language': coalesce(d.language, 'unknown')},
                    CASE WHEN d.start_line IS NOT NULL AND d.body IS NOT NULL
                         THEN MAP {'start_line': d.body_start::VARCHAR,
                                   'end_line': (d.body_start + len(string_split(
                                       CASE WHEN suffix(d.body, chr(10)) THEN d.body[1:-2]
                                            ELSE d.body END, chr(10))) - 1)::VARCHAR}
                         ELSE MAP([], [])::MAP(VARCHAR, VARCHAR) END)
            FROM def_info d
            WHERE include_bodies
              AND (style = 'flat' OR (style = 'outline' AND d.is_leaf))

            UNION ALL

            -- Source style: the tiles, in line order. A heading sorts before
            -- the tile that starts on its definition's first line: that tile's
            -- owner is the definition or one nested in it, so its node_id is
            -- not smaller. The other styles put every row at sort_line 0, so
            -- their order is unchanged.
            SELECT
                t.file_path,
                t.start_line,
                t.tile_owner,
                2,
                'code',
                t.content,
                1,
                'text',
                MAP {'language': coalesce(f.language, 'unknown'),
                     'start_line': t.start_line::VARCHAR,
                     'end_line': t.end_line::VARCHAR}
            FROM source_tiles t
            JOIN files f ON f.file_path = t.file_path
            WHERE inlines = 'none'

            UNION ALL

            -- Tree: the one code block, which holds every inline below. Its
            -- content is NULL (spec: a container with children has none);
            -- its lines are the file's.
            SELECT
                f.file_path,
                1,
                CAST(-1 AS BIGINT),
                0,
                'code',
                NULL,
                1,
                'text',
                map_concat(
                    MAP {'language': coalesce(f.language, 'unknown')},
                    CASE WHEN l.n_lines > 0
                         THEN MAP {'start_line': '1', 'end_line': l.n_lines::VARCHAR}
                         ELSE MAP([], [])::MAP(VARCHAR, VARCHAR) END)
            FROM files f
            LEFT JOIN (SELECT file_path, max(line_no) AS n_lines
                       FROM source_lines GROUP BY file_path) l ON l.file_path = f.file_path
            WHERE inlines = 'tree'

            UNION ALL

            -- Tree: one span per node, in pre-order, sorted on its node_id.
            SELECT s.file_path, 1, s.node_id, 1,
                   'span', s.leaf_text, (s.depth + 2)::INTEGER, 'text', s.attributes
            FROM tree_spans s

            UNION ALL

            -- Tree: a gap before a node sorts just before that node.
            SELECT g.file_path, 1, g.node_id, 0,
                   'text', decode(g.cblob[g.gap_start + 1 : g.gap_end]), (g.depth + 2)::INTEGER,
                   'text', MAP([], [])::MAP(VARCHAR, VARCHAR)
            FROM tree_lead_gaps g
            WHERE g.gap_end > g.gap_start

            UNION ALL

            -- Tree: a gap after a node's last child sorts after the node's
            -- last descendant, and inner nodes' gaps before outer ones'.
            SELECT g.file_path, 1, g.last_node, 2 + (100000 - g.depth)::INTEGER,
                   'text', decode(g.cblob[g.gap_start + 1 : g.gap_end]), (g.depth + 3)::INTEGER,
                   'text', MAP([], [])::MAP(VARCHAR, VARCHAR)
            FROM tree_trail_gaps g
            WHERE g.gap_end > g.gap_start
        ),
        ordered AS (
            SELECT
                e.*,
                CAST(row_number() OVER (
                    PARTITION BY e.file_path
                    ORDER BY e.sort_line, e.sort_node, e.sort_part) - 1 AS INTEGER) AS element_order
            FROM elements e
            WHERE (SELECT ok FROM params_validation)
              AND (SELECT ok FROM peek_validation)
              AND (SELECT ok FROM source_validation)
              AND (SELECT ok FROM tree_validation)
        )
    SELECT
        o.file_path,
        o.element_order,
        {
            'kind': CASE WHEN o.element_type IN ('span', 'text') THEN 'inline' ELSE 'block' END,
            'element_type': o.element_type,
            'content': o.content,
            'level': o.level,
            'encoding': o.encoding,
            'attributes': o.attributes,
            'element_order': o.element_order
        } AS block
    FROM ordered o
    ORDER BY o.file_path, o.element_order;

-- =============================================================================
-- ast_to_blocks: convenience wrapper that parses source files (with the
-- peek := 'full' that complete bodies require) and delegates to the
-- converter engine. Same CTE-delegation pattern as
-- ast_select -> ast_select_from.
-- =============================================================================
CREATE OR REPLACE MACRO ast_to_blocks(
    source,
    language := NULL,
    style := 'outline',
    include_bodies := true,
    include_metadata := true,
    base_heading_level := 1,
    max_heading_level := 6,
    inlines := 'none'
) AS TABLE
    WITH __ast_blocks_src AS (
        -- source := 'full' gives the root its end_byte, so style 'source'
        -- checks the re-read by byte size and not by line count only (#406).
        SELECT * FROM read_ast(source, language, peek := 'full', source := 'full')
    )
    SELECT * FROM ast_to_blocks_from('__ast_blocks_src',
        style := style,
        include_bodies := include_bodies,
        include_metadata := include_metadata,
        base_heading_level := base_heading_level,
        max_heading_level := max_heading_level,
        inlines := inlines);

-- =============================================================================
-- ast_to_blocks_list: one row per file with the blocks pre-aggregated into a
-- LIST(duck_block) ready for consumers that take a whole document, e.g.
-- duck_block_utils rendering:
--
--   SELECT db_render_blocks(blocks) FROM ast_to_blocks_list('src/main.py');
--
-- Equivalent to the general idiom over the row-shaped macro:
--   list(block ORDER BY element_order) ... GROUP BY file_path
-- =============================================================================
CREATE OR REPLACE MACRO ast_to_blocks_list(
    source,
    language := NULL,
    style := 'outline',
    include_bodies := true,
    include_metadata := true,
    base_heading_level := 1,
    max_heading_level := 6,
    inlines := 'none'
) AS TABLE
    SELECT
        file_path,
        list(block ORDER BY element_order) AS blocks
    FROM ast_to_blocks(source,
        language := language,
        style := style,
        include_bodies := include_bodies,
        include_metadata := include_metadata,
        base_heading_level := base_heading_level,
        max_heading_level := max_heading_level,
        inlines := inlines)
    GROUP BY file_path
    ORDER BY file_path;
