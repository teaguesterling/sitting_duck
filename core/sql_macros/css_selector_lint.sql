-- =============================================================================
-- ast_select_lint: report what is wrong with a selector, before it runs
-- =============================================================================
--
-- ast_select treats a node type that no node has as "no match" (#313). That is
-- right for a true negative and wrong for a typo, and the engine cannot tell the
-- two apart at query time. This macro is the separate check (design:
-- tracker/features/060). It parses the selector with the same css grammar as
-- the engine and returns one row per finding. It never changes what ast_select
-- returns.
--
-- Zero rows means "no finding", NOT "valid": only the checks below run.
--
-- Group A (always):
--   syntax                  error    ERROR / MISSING node, or text the parse does not cover
--   unknown-pseudo-class    error    not a pseudo-class the engine knows (or :scope, #184)
--   unknown-pseudo-element  error    not a ::pseudo-element the engine knows (#89)
--   unknown-attribute       error    not an [attribute] the engine knows (#89)
--   unknown-class-alias     error    not a .class alias nor a semantic type name (#188)
--   unsupported-form        error    a form the engine refuses: a combinator chain of
--                                    more than two steps (#127); an attribute or a
--                                    combinator in :not() (#330); an attribute, a
--                                    pseudo-class or a combinator in :has() (#89); an
--                                    :nth-child(), :nth-of-type() or :Nth() argument
--                                    that is not An+B (#337, #359); a
--                                    selector argument to :calls()/:called-by() (#191);
--                                    a selector-list item that is not type/.class/#id (#330)
-- Group B (only when `language` is given):
--   unknown-node-type       warning  the grammar of `language` has no such type
--   not-of-unknown          warning  that unknown type is a :not() argument, so the
--                                    :not() excludes nothing
--   class-alias-empty       warning  the .class alias maps to no type of `language`
--   no-type-list            info     no grammar type list for `language` (duckdb wraps
--                                    DuckDB's own parser): types were not checked
--
-- Columns are 1-based, half-open byte offsets in the selector string, as
-- parse_ast(..., source := 'full') gives them. A finding with no offending text
-- (no-type-list) has NULL item and column columns.
--
-- MIRROR: the name lists below copy the ones in css_selectors.sql
-- (known_pseudo_class_names, known_pseudo_element_names, known_attribute_names),
-- which stays the source of truth. A change there must be made here too. Sharing
-- one definition means changing the engine macro, which is phase 2 of design 060.
--
-- Not a CTE of ast_select_from: the engine's planning cost is the known DuckDB
-- 2.0 hot path (tracker/bugs/040); the linter must not add to it.
--
-- parse_ast is a table function, so `selector` and `language` must be constants.
--
-- Usage:
--   SELECT * FROM ast_select_lint('function_defintion:not(zzz)', language := 'python');
-- =============================================================================
CREATE OR REPLACE MACRO ast_select_lint(selector, language := NULL) AS TABLE
    WITH
        -- The parse. ` {}` makes the selector a whole css rule: a bare selector
        -- always parses under an ERROR node (design 060, section 8, finding 1).
        -- Offsets are bytes. DuckDB's substr() and length() count characters,
        -- so a node's text is its full peek (cut by bytes in the extension),
        -- not a substr() of the selector.
        sel AS (
            SELECT node_id, type, name, parent_id, descendant_count, sibling_index,
                   start_byte, end_byte,
                   CAST(start_column AS INTEGER) AS start_column,
                   CAST(end_column AS INTEGER) AS end_column,
                   peek AS text
            FROM parse_ast(selector || ' {}', 'css', source := 'full', peek := 'full')
        ),
        sel_parent AS (
            SELECT c.*, p.type AS parent_type
            FROM sel c LEFT JOIN sel p ON p.node_id = c.parent_id
        ),

        -- The items of a selector list (`A, B`), numbered from 1.
        list_items AS (
            SELECT node_id, descendant_count, text,
                   CAST(row_number() OVER (ORDER BY sibling_index) AS INTEGER) AS item_index
            FROM sel_parent
            WHERE parent_type = 'selectors' AND type <> ','
        ),

        -- Each pseudo-class: its name node and, if written, its arguments block.
        pseudo_names AS (
            SELECT node_id, parent_id AS pcs_id, name, text, start_column, end_column
            FROM sel_parent
            WHERE type = 'class_name' AND parent_type = 'pseudo_class_selector'
        ),
        arg_blocks AS (
            SELECT a.node_id, a.descendant_count, a.start_byte, a.end_byte,
                   a.start_column, a.end_column, a.text, pn.name AS pseudo_name
            FROM sel_parent a
            JOIN pseudo_names pn ON pn.pcs_id = a.parent_id
            WHERE a.type = 'arguments' AND a.parent_type = 'pseudo_class_selector'
        ),
        arg_items AS (
            SELECT i.*, ab.pseudo_name
            FROM sel i JOIN arg_blocks ab ON i.parent_id = ab.node_id
            WHERE i.type NOT IN ('(', ')', ',')
        ),
        -- For every node inside an arguments block: the pseudo-class of the
        -- innermost block that holds it.
        innermost_pseudo AS (
            SELECT n.node_id, ab.pseudo_name
            FROM sel n
            JOIN arg_blocks ab
              ON n.node_id > ab.node_id AND n.node_id <= ab.node_id + ab.descendant_count
            QUALIFY row_number() OVER (PARTITION BY n.node_id ORDER BY ab.node_id DESC) = 1
        ),

        -- The name of a ::pseudo-element is its LAST tag_name child, as in the engine.
        pseudo_element_names AS (
            SELECT t.node_id, t.name, t.start_column, t.end_column
            FROM sel_parent t
            WHERE t.type = 'tag_name' AND t.parent_type = 'pseudo_element_selector'
            QUALIFY row_number() OVER (PARTITION BY t.parent_id ORDER BY t.sibling_index DESC) = 1
        ),

        combinator_types(type) AS (
            VALUES ('child_selector'), ('descendant_selector'),
                   ('sibling_selector'), ('adjacent_sibling_selector')
        ),

        -- MIRROR of css_selectors.sql known_pseudo_class_names.
        known_pseudo_class_names(name) AS (
            VALUES ('first-child'), ('last-child'), ('nth-child'), ('empty'), ('root'),
                   ('nth-of-type'), ('first-of-type'), ('last-of-type'),
                   ('named'), ('syntax'),
                   ('definition'), ('reference'), ('declaration'),
                   ('async'), ('static'), ('abstract'), ('const'),
                   ('public'), ('private'), ('protected'),
                   ('decorated'), ('typed'), ('void'), ('variadic'),
                   ('calls'), ('called-by'), ('is-called'), ('is-referenced'), ('exported'),
                   ('match'), ('contains'),
                   ('is-scope'), ('in-scope'), ('precedes'), ('follows')
            -- #359: :Nth, :nth-seen, :nth-in-doc come from css_selectors.sql's one list.
            UNION ALL SELECT unnest(ast_selector_doc_order_names())
        ),
        -- MIRROR of css_selectors.sql known_pseudo_element_names.
        known_pseudo_element_names(name) AS (
            VALUES ('parent'), ('parent-definition'), ('scope'),
                   ('next-sibling'), ('prev-sibling'), ('previous-sibling'),
                   ('callers'), ('callees'), ('call-sites')
        ),
        -- MIRROR of css_selectors.sql known_attribute_names.
        known_attribute_names(name) AS (
            VALUES ('name'), ('type'), ('language'), ('semantic'),
                   ('modifier'), ('annotation'), ('qualified'), ('signature'),
                   ('params'), ('peek'), ('receiver'), ('file'), ('line')
        ),

        -- =====================================================================
        -- Group A
        -- =====================================================================
        f_syntax_raw AS (
            -- An ERROR or MISSING node. tree-sitter-css splits a negative B
            -- (`3n-1`) into a value and an ERROR inside :nth-child(); the
            -- engine reads that argument as text, so that ERROR is not a finding.
            SELECT n.node_id, n.text, n.start_column, n.end_column
            FROM sel_parent n
            WHERE n.type IN ('ERROR', 'MISSING')
              AND NOT (n.type = 'ERROR'
                       AND n.parent_id IN (SELECT node_id FROM arg_blocks
                                           WHERE pseudo_name IN ('nth-child', 'nth-of-type')
                                              OR list_contains(ast_selector_doc_order_names(), pseudo_name)))
            UNION ALL
            -- A token tree-sitter inserted to recover (`[name=foo` gets its `]`):
            -- it has no width.
            SELECT n.node_id, n.text, n.start_column, n.end_column
            FROM sel n
            WHERE n.start_byte = n.end_byte AND n.descendant_count = 0
            UNION ALL
            -- Text the selector list does not cover. strlen() counts bytes, as
            -- start_byte and end_byte do. The whitespace around the list is
            -- what tree-sitter-css skips: ASCII tab, LF, VT, FF, CR and space
            -- (#402). Not ltrim()/rtrim(): they strip U+00A0, which the
            -- grammar reads as part of a name, and keep a tab. A leading U+FEFF
            -- (a byte order mark) is skipped too (#441), as ast_select does.
            SELECT NULL, NULL, NULL, NULL
            WHERE NOT EXISTS (
                SELECT 1 FROM sel s
                WHERE s.type = 'selectors'
                  AND s.start_byte = strlen(regexp_extract(selector, '^(\x{FEFF}|[\t\n\x0B\f\r ])*'))
                  AND s.end_byte = strlen(selector)
                                   - strlen(regexp_extract(selector, '[\t\n\x0B\f\r ]*$')))
        ),
        -- One finding per fault: an ERROR inside another ERROR is the same
        -- fault, and the coverage row only adds news when nothing else fired.
        f_syntax AS (
            SELECT r.*
            FROM f_syntax_raw r
            WHERE r.node_id IS NOT NULL
              AND NOT EXISTS (
                  SELECT 1 FROM sel o
                  WHERE o.type = 'ERROR'
                    AND r.node_id > o.node_id
                    AND r.node_id <= o.node_id + o.descendant_count)
            UNION ALL
            SELECT r.*
            FROM f_syntax_raw r
            WHERE r.node_id IS NULL
              AND NOT EXISTS (SELECT 1 FROM f_syntax_raw x WHERE x.node_id IS NOT NULL)
        ),
        f_unknown_pseudo_class AS (
            SELECT pn.node_id, pn.name AS text, pn.start_column, pn.end_column
            FROM pseudo_names pn
            -- :has and :not are structural: the engine reads them apart from the
            -- list (pseudo_classes_raw skips them), so they are known here too.
            WHERE pn.name NOT IN ('has', 'not')
              AND pn.name NOT IN (SELECT name FROM known_pseudo_class_names)
              AND NOT EXISTS (
                  SELECT 1 FROM duckdb_functions()
                  WHERE function_name = 'ast_selector_predicate_' || pn.name)
        ),
        f_unknown_pseudo_element AS (
            SELECT node_id, name AS text, start_column, end_column
            FROM pseudo_element_names
            WHERE name NOT IN (SELECT name FROM known_pseudo_element_names)
        ),
        f_unknown_attribute AS (
            SELECT node_id, name AS text, start_column, end_column
            FROM sel
            WHERE type = 'attribute_name'
              AND name NOT IN (SELECT name FROM known_attribute_names)
        ),
        class_aliases AS (
            -- A .class written in the selector, resolved as the engine resolves it:
            -- an alias, or a full semantic type name (exact match).
            SELECT cn.node_id, cn.name, cn.start_column, cn.end_column,
                   COALESCE(a.code, semantic_type_code(UPPER(cn.name))) AS code,
                   CASE WHEN a.code IS NOT NULL THEN a.mask
                        WHEN semantic_type_code(UPPER(cn.name)) IS NOT NULL THEN 255 END AS mask
            FROM sel_parent cn
            LEFT JOIN ast_semantic_aliases() a ON a.alias = UPPER(cn.name)
            WHERE cn.type = 'class_name' AND cn.parent_type = 'class_selector'
        ),
        f_unknown_class_alias AS (
            SELECT node_id, name AS text, start_column, end_column
            FROM class_aliases WHERE code IS NULL
        ),
        f_unsupported_form AS (
            -- A combinator chain of more than two steps: report the outermost link.
            SELECT c.node_id, c.text, c.start_column, c.end_column
            FROM sel_parent c
            WHERE c.type IN (SELECT type FROM combinator_types)
              AND COALESCE(c.parent_type, '') NOT IN (SELECT type FROM combinator_types)
              AND EXISTS (SELECT 1 FROM sel k
                          WHERE k.parent_id = c.node_id
                            AND k.type IN (SELECT type FROM combinator_types))
            UNION ALL
            -- An attribute filter or a combinator as a :not() argument.
            SELECT i.node_id, i.text, i.start_column, i.end_column
            FROM arg_items i
            WHERE i.pseudo_name = 'not'
              AND (i.type = 'attribute_selector'
                   OR i.type IN (SELECT type FROM combinator_types))
            UNION ALL
            -- An attribute filter, a pseudo-class or a combinator inside :has().
            SELECT n.node_id, n.text, n.start_column, n.end_column
            FROM sel n JOIN innermost_pseudo ip ON ip.node_id = n.node_id
            WHERE ip.pseudo_name = 'has'
              AND (n.type IN ('attribute_selector', 'pseudo_class_selector')
                   OR n.type IN (SELECT type FROM combinator_types))
            UNION ALL
            -- An :nth-child() argument that is not An+B: the text inside the parentheses.
            -- :nth-of-type() and :Nth() take the same argument (#359).
            SELECT ab.node_id, substr(ab.text, 2, length(ab.text) - 2),
                   ab.start_column + 1, ab.end_column - 1
            FROM arg_blocks ab
            WHERE (ab.pseudo_name IN ('nth-child', 'nth-of-type')
                   OR list_contains(ast_selector_doc_order_names(), ab.pseudo_name))
              AND NOT regexp_full_match(
                      lower(regexp_replace(substr(ab.text, 2, length(ab.text) - 2), '\s', '', 'g')),
                      'odd|even|[+-]?[0-9]+|[+-]?[0-9]*n([+-][0-9]+)?')
            UNION ALL
            -- :nth-seen(), :Nth() and :nth-in-doc() count from 1: ast_select raises
            -- an error for a position of 0 or less (#443).
            SELECT ab.node_id, substr(ab.text, 2, length(ab.text) - 2),
                   ab.start_column + 1, ab.end_column - 1
            FROM arg_blocks ab
            WHERE list_contains(ast_selector_doc_order_names(), ab.pseudo_name)
              AND regexp_full_match(
                      regexp_replace(substr(ab.text, 2, length(ab.text) - 2), '\s', '', 'g'),
                      '\+?0+|-[0-9]+')
            UNION ALL
            -- A selector, not a bare name, as the argument of :calls() / :called-by().
            SELECT i.node_id, i.text, i.start_column, i.end_column
            FROM arg_items i
            WHERE i.pseudo_name IN ('calls', 'called-by')
              AND i.type NOT IN ('tag_name', 'identifier', 'string_value', 'plain_value')
            UNION ALL
            -- A selector-list item that is not a type, .class or #id compound.
            SELECT li.node_id, li.text, it.start_column, it.end_column
            FROM list_items li JOIN sel it ON it.node_id = li.node_id
            WHERE (SELECT count(*) FROM list_items) > 1
              AND EXISTS (
                  SELECT 1 FROM sel n
                  WHERE n.node_id >= li.node_id
                    AND n.node_id <= li.node_id + li.descendant_count
                    AND n.type NOT IN ('tag_name', 'identifier', 'class_selector', 'class_name',
                                       'id_selector', 'id_name', '.', '#'))
        ),

        -- =====================================================================
        -- Group B: only with a language
        -- =====================================================================
        -- The canonical name of `language`: ast_type_map takes canonical names
        -- only, so an alias (`py`) is resolved here by name or file extension.
        canonical_language AS (
            SELECT COALESCE(
                       (SELECT s.language FROM ast_supported_languages() s
                        WHERE s.language = lower(language)
                           OR list_contains(s.extensions, lower(language))
                           OR list_contains(s.extensions, '.' || lower(language))
                        ORDER BY s.language <> lower(language), s.language
                        LIMIT 1),
                       lower(language)) AS name
            WHERE language IS NOT NULL
        ),
        lang AS (
            SELECT c.name,
                   ast_grammar_node_types(language) AS types,
                   c.name = 'html' AS is_html
            FROM canonical_language c
        ),
        -- Types written in the selector. Not a type: the name of a
        -- ::pseudo-element, the argument of :calls()/:called-by() (a function
        -- name), :match()/:contains() code, and the keyword argument of
        -- :is-scope()/:in-scope().
        type_refs AS (
            SELECT t.node_id, t.name, t.start_column, t.end_column, ip.pseudo_name
            FROM sel t
            LEFT JOIN innermost_pseudo ip ON ip.node_id = t.node_id
            WHERE t.type = 'tag_name'
              AND t.node_id NOT IN (SELECT node_id FROM pseudo_element_names)
              AND COALESCE(ip.pseudo_name, '') NOT IN ('calls', 'called-by', 'match', 'contains')
              AND NOT (COALESCE(ip.pseudo_name, '') IN ('is-scope', 'in-scope')
                       AND t.name IN ('function', 'class', 'module'))
        ),
        unknown_types AS (
            SELECT r.*
            FROM type_refs r, lang l
            WHERE l.types IS NOT NULL AND NOT l.is_html
              AND NOT list_contains(l.types, r.name)
        ),
        f_unknown_node_type AS (
            SELECT node_id, name AS text, start_column, end_column FROM unknown_types
        ),
        f_not_of_unknown AS (
            SELECT u.node_id, u.name AS text, u.start_column, u.end_column
            FROM unknown_types u
            WHERE u.pseudo_name = 'not'
              AND u.node_id IN (SELECT node_id FROM arg_items WHERE pseudo_name = 'not')
        ),
        type_map AS (
            SELECT semantic_type_code(m.semantic_type) AS code
            FROM ast_type_map() m JOIN canonical_language c ON m.language = c.name
        ),
        f_class_alias_empty AS (
            -- Skipped when the language has no type map at all (duckdb): then the
            -- map cannot tell an empty alias from an unmapped language.
            SELECT c.node_id, c.name AS text, c.start_column, c.end_column
            FROM class_aliases c
            WHERE c.code IS NOT NULL
              AND EXISTS (SELECT 1 FROM type_map)
              AND NOT EXISTS (SELECT 1 FROM type_map m
                              WHERE (m.code & c.mask) = (c.code & c.mask))
        ),
        f_no_type_list AS (
            SELECT format('node types are not checked for {}: it has no tree-sitter grammar '
                          'type list', l.name) AS message
            FROM lang l WHERE l.types IS NULL AND NOT l.is_html
        ),

        findings AS (
            SELECT 'error' AS severity, 'syntax' AS code,
                   CASE WHEN text IS NULL OR text = ''
                        THEN 'the selector does not parse: check brackets, quotes and pseudo-class syntax'
                        ELSE format('the selector does not parse near "{}"', text) END AS message,
                   node_id, text, start_column, end_column
            FROM f_syntax
            UNION ALL
            SELECT 'error', 'unknown-pseudo-class',
                   CASE WHEN text = 'scope'
                        THEN '":scope" is retired (#184): use ::scope, :is-scope or :in-scope'
                        ELSE format('unknown pseudo-class ":{}"', text) END,
                   node_id, text, start_column, end_column
            FROM f_unknown_pseudo_class
            UNION ALL
            SELECT 'error', 'unknown-pseudo-element', format('unknown pseudo-element "::{}"', text),
                   node_id, text, start_column, end_column
            FROM f_unknown_pseudo_element
            UNION ALL
            SELECT 'error', 'unknown-attribute', format('unknown attribute "[{}]"', text),
                   node_id, text, start_column, end_column
            FROM f_unknown_attribute
            UNION ALL
            SELECT 'error', 'unknown-class-alias',
                   format('unknown class ".{}": not an alias in ast_semantic_aliases() '
                          'nor a semantic type name', text),
                   node_id, text, start_column, end_column
            FROM f_unknown_class_alias
            UNION ALL
            SELECT 'error', 'unsupported-form',
                   format('"{}" is a form ast_select does not support', text),
                   node_id, text, start_column, end_column
            FROM f_unsupported_form
            UNION ALL
            SELECT 'warning', 'unknown-node-type',
                   format('"{}" is not a node type of {}: the selector matches nothing there',
                          text, language),
                   node_id, text, start_column, end_column
            FROM f_unknown_node_type
            UNION ALL
            SELECT 'warning', 'not-of-unknown',
                   format(':not({}) excludes nothing: "{}" is not a node type of {}',
                          text, text, language),
                   node_id, text, start_column, end_column
            FROM f_not_of_unknown
            UNION ALL
            SELECT 'warning', 'class-alias-empty',
                   format('".{}" maps to no node type of {}: it matches nothing there',
                          text, language),
                   node_id, text, start_column, end_column
            FROM f_class_alias_empty
            UNION ALL
            SELECT 'info', 'no-type-list', message, NULL, NULL, NULL, NULL
            FROM f_no_type_list
        )
    SELECT f.severity,
           f.code,
           f.message,
           li.item_index,
           li.text AS item,
           f.text,
           f.start_column,
           f.end_column
    FROM findings f
    LEFT JOIN list_items li
      ON f.node_id >= li.node_id AND f.node_id <= li.node_id + li.descendant_count
    ORDER BY f.start_column NULLS LAST, f.code;
