-- =============================================================================
-- CSS Selector Query Language for AST (ast_select)
-- =============================================================================
--
-- Bootstraps CSS selector parsing using tree-sitter-css grammar via parse_ast().
-- The parsed selector AST is walked to build SQL conditions against the target AST.
--
-- Supported syntax:
--   type                          - Match by AST node type
--   type#name                     - Match by type + node name
--   .semantic                     - Match by semantic type (e.g., .function, .CALL)
--   A B                           - B is a descendant of A
--   A > B                         - B is a direct child of A
--   A ~ B                         - B is a general sibling after A
--   A + B                         - B immediately follows A
--                                   Combinators take exactly TWO steps. Each step
--                                   may carry a type, a .class alias and a #id;
--                                   [attr] and :pseudo apply to the last step only.
--                                   Longer chains, and [attr] / :pseudo on an
--                                   earlier step, raise an error (issue #127).
--   :has(selector)                - Contains a descendant matching selector
--   :not(:has(selector))          - Does NOT contain a descendant matching selector
--   [name=value]                  - Attribute filter. Supported attributes:
--                                     name, type, language, semantic, peek,
--                                     qualified, signature, params, modifier,
--                                     annotation, receiver, file, line.
--                                     receiver is the object a method is invoked
--                                     on: .call[receiver=con] matches con.execute();
--                                     NULL (no match) on bare calls and ambiguous
--                                     chained receivers.
--                                     file is the node's file_path as read_ast
--                                     stored it (so [file$="app.py"] is the
--                                     portable form); line is its start_line.
--                                     Together they address one node exactly:
--                                     .call#execute[file$="app.py"][line=42].
--                                     Operators = *= ^= $= are
--                                     supported for name, annotation, qualified,
--                                     signature, receiver, peek, file. type/language/semantic/params/line take
--                                     = only; modifier takes = or *= (both mean
--                                     "has this modifier"). Unknown attributes
--                                     and unsupported operator combinations
--                                     raise an error (issue #89) instead of
--                                     silently returning wrong/empty results.
--                                     Example: .func[signature^=int] matches
--                                     functions whose return type starts with "int"
--   Compound: type#name:has(...)  - Multiple conditions on same element
--
-- NULL semantics (BEHAVIOR CHANGE, issue #81): attribute filters and
-- pseudo-classes are NULL-definite. A filter or pseudo-class evaluated over a
-- NULL column (e.g. [signature=int] where signature_type is NULL, or :async
-- where modifiers is NULL) matches NOTHING; its :not() form matches the node.
-- Previously a NULL comparison silently matched EVERYTHING. Consequence for
-- reduced-context tables fed to ast_select_from: if the table was parsed
-- without native context or peek, filters over those columns now return zero
-- rows instead of all rows. [peek...] against a table with no peek text at all
-- raises an error with a re-parse hint (see peek_filter_validation below);
-- other columns cannot be guarded that way because all-NULL is a legitimate
-- state for them (untyped / undecorated / unmodified code).
--
-- Usage:
--   SELECT * FROM ast_select('src/**/*.py', '.function:has(return_statement)');
--   SELECT * FROM ast_select('src/*.js', 'class_body > method_definition');
--   SELECT * FROM ast_select('src/*.py', '.function:has(.call#execute):not(:has(try_statement))');
--
-- For repeated queries against the same source, parse once and use ast_select_from:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_select_from('my_ast', '.class:named');
--   SELECT * FROM ast_select_from('my_ast', '.func:has(return_statement)');
-- =============================================================================

-- =============================================================================
-- ast_select_from_legacy: Internal and deprecated. The SQL macro that the C++ table function ast_select_from replaced.
--
-- Kept, undocumented for users, until the removal release (#160 phase 1b). It runs checks
-- 1-16 in SQL; ast_select_from_unguarded (select_unguarded.sql, generated from the text
-- below) runs 15-16 only. The selector engine, operates on a pre-parsed AST table.
-- The `source` parameter is a table name (string) resolved via query_table().
-- This separates parsing (expensive) from querying (cheap), enabling callers
-- to parse once and query many times with different selectors.
-- =============================================================================
-- TODO(v2.0.0): slated for replacement by the C++ selector compiler.
-- tracker/features/043 records the reason: on the DuckDB 2.0 line the cost is
-- entirely in PLANNING this macro body (~52KB), not in executing it -- measured
-- ~24x per call and ~124x for EXPLAIN alone, and PREPARE does not amortise it
-- (tracker/bugs/040, upstream duckdb/duckdb#26036). A C++ implementation makes
-- the macro body, and therefore the regression, moot.
-- #359: the pseudo-classes that count matches in document order, per file.
-- These lists are the one place that names them: a rename or an alias is a
-- change to one line. ast_select_lint reads them too. Teague, 2026-12-05:
-- "Both, :Nth = :nth-seen".
--   :nth-seen(N)    the Nth match of the whole selector so far
--   :nth-in-doc(N)  the Nth node that matches the last compound alone; the
--                   combinator check applies after the count
CREATE OR REPLACE MACRO ast_selector_nth_seen_names() AS ['nth-seen', 'Nth'];
CREATE OR REPLACE MACRO ast_selector_nth_in_doc_names() AS ['nth-in-doc'];
CREATE OR REPLACE MACRO ast_selector_doc_order_names() AS
    list_concat(ast_selector_nth_seen_names(), ast_selector_nth_in_doc_names());

CREATE OR REPLACE MACRO ast_select_from_legacy(
    source,
    selector
) AS TABLE
    WITH
        -- Parse the CSS selector FIRST (before source, so DuckDB can evaluate it early).
        -- Uses parse_ast_list_table (table macro wrapping parse_ast_list scalar) instead
        -- of parse_ast (table function) so that `selector` can be a column reference,
        -- not just a literal — required for ast_select_rules to dispatch one ast_select
        -- call per rule via lateral join.
        sel AS (
            SELECT * FROM parse_ast_list_table(selector, 'css')
        ),

        -- =====================================================================
        -- Typed views over `sel`, one per node type the macro cares about.
        -- These exist so downstream CTEs can join different node types as
        -- separate relations rather than self-correlating two aliases of `sel`
        -- (which trips a DuckDB planner bug when ast_select is called with a
        -- column-valued selector — see commit 86587bc for details).
        -- Each typed CTE references `sel` exactly once.
        -- =====================================================================
        sel_tag_names AS (
            SELECT node_id, parent_id, name, depth, descendant_count, sibling_index
            FROM sel WHERE type = 'tag_name'
        ),
        sel_class_names AS (
            SELECT node_id, parent_id, name, depth, descendant_count, sibling_index
            FROM sel WHERE type = 'class_name'
        ),
        sel_id_names AS (
            SELECT node_id, parent_id, name, depth, descendant_count, sibling_index
            FROM sel WHERE type = 'id_name'
        ),
        sel_class_selectors AS (
            SELECT node_id, parent_id, name, depth, descendant_count, sibling_index
            FROM sel WHERE type = 'class_selector'
        ),
        sel_pseudo_classes AS (
            SELECT node_id, parent_id, name, depth, descendant_count, sibling_index
            FROM sel WHERE type = 'pseudo_class_selector'
        ),
        sel_pseudo_elements AS (
            SELECT node_id, parent_id, name, depth, descendant_count, sibling_index
            FROM sel WHERE type = 'pseudo_element_selector'
        ),
        sel_arg_blocks AS (
            SELECT node_id, parent_id, descendant_count
            FROM sel WHERE type = 'arguments'
        ),
        sel_attribute_selectors AS (
            SELECT node_id, parent_id, descendant_count, sibling_index
            FROM sel WHERE type = 'attribute_selector'
        ),
        sel_attribute_names AS (
            SELECT node_id, parent_id, name
            FROM sel WHERE type = 'attribute_name'
        ),
        sel_integer_values AS (
            SELECT node_id, parent_id, name
            FROM sel WHERE type = 'integer_value'
        ),
        sel_string_values AS (
            SELECT node_id, parent_id, name
            FROM sel WHERE type = 'string_value'
        ),
        sel_plain_values AS (
            SELECT node_id, parent_id, name
            FROM sel WHERE type = 'plain_value'
        ),
        -- Every node type that can BE a step of a combinator (#127), so the
        -- combinator CTEs read sel_root's children through a typed view.
        sel_step_candidates AS (
            SELECT node_id, parent_id, type, descendant_count, sibling_index
            FROM sel WHERE type IN ('tag_name', 'class_selector', 'id_selector',
                                    'attribute_selector', 'pseudo_class_selector',
                                    'universal_selector', 'child_selector',
                                    'descendant_selector', 'sibling_selector',
                                    'adjacent_sibling_selector')
        ),
        sel_attr_op_starswith AS (  -- *=
            SELECT node_id, parent_id FROM sel WHERE type = '*='
        ),
        sel_attr_op_caret AS (       -- ^=
            SELECT node_id, parent_id FROM sel WHERE type = '^='
        ),
        sel_attr_op_dollar AS (      -- $=
            SELECT node_id, parent_id FROM sel WHERE type = '$='
        ),

        -- The pre-parsed AST table. Native context columns (modifiers, annotations,
        -- signature_type, parameters, qualified_name) are needed for attribute
        -- filters and pseudo-classes like :decorated, :typed, :async, etc.
        -- NOTE: attribute filters are NULL-definite — a filter over a column that
        -- is NULL in this table matches NOTHING (see the COALESCE in the attribute
        -- filter below). In particular, [peek...] requires a materialized peek
        -- column (read_ast(..., peek := 'full')); against a table parsed with
        -- peek := 'none' it raises an error with a re-parse hint. The ast_select
        -- wrapper materializes peek automatically when the selector needs it.
        --
        -- HTML elements match by tag and id, as in CSS: `section#week` selects
        -- <section id="week">. Inside this macro only, an HTML element's `type`
        -- is its tag (read_ast names an element by its tag) and its `name` is its
        -- id attribute (from `parameters`; NULL when it has none). Every matching
        -- path -- simple, combinator, :has(), :not() -- then sees CSS semantics
        -- with no HTML case of its own. The source's own type and name ride along
        -- as __src_type/__src_name and are put back on the rows returned, so
        -- output columns keep read_ast's values (type = 'element').
        ast AS (
            SELECT * REPLACE (
                       CASE WHEN language = 'html'
                                 AND type IN ('element', 'script_element', 'style_element')
                                 AND name IS NOT NULL AND name != ''
                            THEN name ELSE type END AS type,
                       CASE WHEN language = 'html'
                                 AND type IN ('element', 'script_element', 'style_element')
                            THEN list_filter(parameters, lambda p: p.name = 'id')[1].type
                            ELSE name END AS name),
                   type AS __src_type,
                   name AS __src_name
            FROM query_table(source)
        ),

        -- Find the top-level selector node (skip stylesheet, ERROR, and pseudo_element wrappers)
        -- Note: bare words like "function_definition" parse as 'identifier' in CSS,
        -- not 'tag_name'. We treat 'identifier' at the root as equivalent to 'tag_name'.
        -- pseudo_element_selector wraps the real selector — unwrap to its first child.
        sel_root_raw AS (
            SELECT node_id, type, name, descendant_count
            FROM sel
            WHERE type NOT IN ('stylesheet', 'ERROR')
              AND depth = (
                  SELECT MIN(depth) FROM sel
                  WHERE type NOT IN ('stylesheet', 'ERROR')
              )
            LIMIT 1
        ),
        -- For pseudo_element_selector roots, we need to "unwrap" to the inner
        -- selector child. Precompute the chosen child node for any pseudo-element
        -- root via a window function so sel_root can do a simple JOIN instead of
        -- correlated LIMIT 1 scalar subqueries.
        sel_pseudo_element_unwrap AS (
            SELECT c.parent_id AS pe_node_id,
                   c.node_id,
                   row_number() OVER (
                       PARTITION BY c.parent_id
                       ORDER BY
                           -- Prefer non-tag, non-syntax children (id_selector, class_selector, etc.)
                           CASE WHEN c.type NOT IN ('::', 'tag_name', 'pseudo_element_selector') THEN 0
                                WHEN c.type = 'tag_name' THEN 1
                                ELSE 2 END,
                           c.sibling_index
                   ) AS rn
            FROM sel c
            WHERE c.parent_id IN (
                SELECT node_id FROM sel_root_raw WHERE type = 'pseudo_element_selector'
            )
              AND c.type NOT IN ('::', 'pseudo_element_selector')
        ),
        -- When the CSS parser wraps a combinator selector inside a
        -- pseudo_class_selector (e.g., "A > B:has(X)" parses as
        -- pseudo_class_selector(child_selector(A,B), :has(X))), unwrap to the
        -- combinator so the combinator CASE branches fire. The :has / :not /
        -- pseudo-class filters still apply because they iterate over all sel
        -- nodes, not just sel_root.
        --
        -- Handles nested pcs wraps too: "A > B:has(X):not(Y):first-child"
        -- parses as pcs(pcs(pcs(child_selector, :has), :not), :first-child),
        -- so the combinator is deep inside. We find ANY combinator that is a
        -- descendant of sel_root_raw AND is outside any arguments block
        -- (i.e., not inside a :has(...) / :not(...) arg, which is where we
        -- DON'T want to re-root). The shallowest such combinator is the one
        -- the user wrote as the base of the selector.
        --
        -- When sel_root_raw isn't a pseudo_class_selector, or when the pcs
        -- has no combinator in its base chain (e.g., plain type:has(...)),
        -- this CTE is empty and sel_root stays as-is.
        -- The same re-rooting applies to #id, [attr] and .class wrappers (#127):
        -- a modifier written after the LAST step of a combinator wraps the whole
        -- combinator -- "A B#x" parses as id_selector(descendant_selector(A, B), #x)
        -- -- and in CSS it constrains that last step, not the pair.
        sel_pseudo_class_unwrap AS (
            SELECT c.node_id
            FROM sel c
            LEFT JOIN sel_arg_blocks a
              ON c.node_id > a.node_id
             AND c.node_id <= a.node_id + a.descendant_count
            WHERE c.type IN ('child_selector', 'descendant_selector',
                             'sibling_selector', 'adjacent_sibling_selector')
              AND a.node_id IS NULL
              AND c.node_id > (SELECT node_id FROM sel_root_raw
                               WHERE type IN ('pseudo_class_selector', 'id_selector',
                                             'attribute_selector', 'class_selector'))
              AND c.node_id <= (SELECT node_id + descendant_count FROM sel_root_raw
                                WHERE type IN ('pseudo_class_selector', 'id_selector',
                                             'attribute_selector', 'class_selector'))
            QUALIFY row_number() OVER (ORDER BY c.depth ASC, c.node_id ASC) = 1
        ),
        -- Resolve the chosen_id for each raw root: a combinator descendant of
        -- a pseudo_class_selector takes precedence (handles nested pcs wraps
        -- like "A > B:has(X):not(Y)"), then the unwrapped child of a
        -- pseudo_element_selector, then the raw node itself.
        -- sel_pseudo_class_unwrap is a zero-or-one-row CTE, so CROSS JOIN with
        -- it would be fine; we use LEFT JOIN (... ON true) instead so it's
        -- absent-safe.
        sel_root_resolved AS (
            SELECT raw.node_id AS raw_id,
                   COALESCE(pcu.node_id, u.node_id, raw.node_id) AS chosen_id
            FROM sel_root_raw raw
            LEFT JOIN sel_pseudo_class_unwrap pcu ON true
            LEFT JOIN sel_pseudo_element_unwrap u
              ON u.pe_node_id = raw.node_id AND u.rn = 1
        ),
        sel_root AS (
            SELECT s.node_id,
                   CASE WHEN s.type = 'identifier' THEN 'tag_name' ELSE s.type END as type,
                   s.name,
                   s.descendant_count
            FROM sel s
            JOIN sel_root_resolved r ON s.node_id = r.chosen_id
            LIMIT 1
        ),

        -- =====================================================================
        -- Extract selector components from the parsed CSS AST
        -- =====================================================================

        -- The root selector type determines the query strategy
        root_type AS (
            SELECT type FROM sel_root
        ),

        -- Combinators (#127). A combinator has exactly two step children, and
        -- tree-sitter-css nests longer chains left-associatively: "A > B > C" is
        -- child_selector(child_selector(A, B), C). A step may be compound --
        -- id_selector(tag_name, #id), attribute_selector(tag_name, [...]),
        -- pseudo_class_selector(tag_name, :has(...)) -- or a bare .class, which
        -- has no tag_name at all.
        --
        -- The previous version took left/right as the first/last *tag_name*
        -- child of sel_root. A .class step has none, a compound step's tag_name is
        -- not a direct child, and a nested chain leaves only one -- so all three
        -- collapsed to "X X" and silently matched nothing.
        --
        -- Constraints are split by side. 'left' is everything inside the left
        -- step. 'right' is everything else outside any arguments block: the right
        -- step AND any wrapper around the whole combinator, which constrains the
        -- subject.
        combinator_steps AS (
            SELECT c.node_id, c.type, c.descendant_count,
                   row_number() OVER (ORDER BY c.sibling_index ASC)  AS first_rn,
                   row_number() OVER (ORDER BY c.sibling_index DESC) AS last_rn
            FROM sel_step_candidates c
            WHERE c.parent_id = (SELECT node_id FROM sel_root)
              AND (SELECT type FROM sel_root) IN ('child_selector', 'descendant_selector',
                                                  'sibling_selector', 'adjacent_sibling_selector')
        ),
        combinator_left AS (
            SELECT node_id, type, node_id + descendant_count AS last_id
            FROM combinator_steps WHERE first_rn = 1
        ),
        combinator_right AS (
            SELECT node_id, type FROM combinator_steps WHERE last_rn = 1
        ),
        combinator_tags AS (
            SELECT CASE WHEN t.node_id BETWEEN (SELECT node_id FROM combinator_left)
                                           AND (SELECT last_id FROM combinator_left)
                        THEN 'left' ELSE 'right' END AS side,
                   t.node_id, t.name
            FROM sel_tag_names t
            LEFT JOIN sel_arg_blocks a
              ON t.node_id > a.node_id
             AND t.node_id <= a.node_id + a.descendant_count
            WHERE a.node_id IS NULL
              AND EXISTS (SELECT 1 FROM combinator_left)
        ),
        combinator_classes AS (
            SELECT CASE WHEN cs.node_id BETWEEN (SELECT node_id FROM combinator_left)
                                            AND (SELECT last_id FROM combinator_left)
                        THEN 'left' ELSE 'right' END AS side,
                   cn.node_id, cn.name
            FROM sel_class_names cn
            INNER JOIN sel_class_selectors cs ON cs.node_id = cn.parent_id
            LEFT JOIN sel_arg_blocks a
              ON cs.node_id > a.node_id
             AND cs.node_id <= a.node_id + a.descendant_count
            WHERE a.node_id IS NULL
              AND EXISTS (SELECT 1 FROM combinator_left)
        ),
        combinator_ids AS (
            SELECT CASE WHEN i.node_id BETWEEN (SELECT node_id FROM combinator_left)
                                           AND (SELECT last_id FROM combinator_left)
                        THEN 'left' ELSE 'right' END AS side,
                   i.node_id, i.name
            FROM sel_id_names i
            LEFT JOIN sel_arg_blocks a
              ON i.node_id > a.node_id
             AND i.node_id <= a.node_id + a.descendant_count
            WHERE a.node_id IS NULL
              AND EXISTS (SELECT 1 FROM combinator_left)
        ),
        combinator_parts AS (
            SELECT
                (SELECT arg_min(name, node_id) FROM combinator_tags    WHERE side = 'left')  AS left_type,
                (SELECT arg_min(name, node_id) FROM combinator_tags    WHERE side = 'right') AS right_type,
                (SELECT arg_min(name, node_id) FROM combinator_classes WHERE side = 'left')  AS left_class,
                (SELECT arg_min(name, node_id) FROM combinator_classes WHERE side = 'right') AS right_class,
                (SELECT arg_min(name, node_id) FROM combinator_ids     WHERE side = 'left')  AS left_id,
                (SELECT arg_min(name, node_id) FROM combinator_ids     WHERE side = 'right') AS right_id
        ),
        -- Refuse what the two-step matcher cannot honor, rather than returning 0
        -- rows that mean "can't answer" (#89).
        combinator_validation AS (
            SELECT CASE
                WHEN NOT EXISTS (SELECT 1 FROM combinator_left) THEN NULL
                WHEN (SELECT type FROM combinator_left) IN ('child_selector', 'descendant_selector',
                                                            'sibling_selector', 'adjacent_sibling_selector')
                  OR (SELECT type FROM combinator_right) IN ('child_selector', 'descendant_selector',
                                                             'sibling_selector', 'adjacent_sibling_selector')
                THEN (
                    'ast_select: combinator chains of more than two steps (e.g. "A B C" or '
                    '"A > B > C") are not supported yet and would match nothing (issue #127). '
                    'Split the chain across ast_select calls, or express the inner step with :has().'
                )
                WHEN EXISTS (
                        SELECT 1 FROM sel_attribute_selectors s
                        LEFT JOIN sel_arg_blocks a
                          ON s.node_id > a.node_id
                         AND s.node_id <= a.node_id + a.descendant_count
                        WHERE a.node_id IS NULL
                          AND s.node_id BETWEEN (SELECT node_id FROM combinator_left)
                                            AND (SELECT last_id FROM combinator_left))
                  OR EXISTS (
                        SELECT 1 FROM sel_pseudo_classes s
                        LEFT JOIN sel_arg_blocks a
                          ON s.node_id > a.node_id
                         AND s.node_id <= a.node_id + a.descendant_count
                        WHERE a.node_id IS NULL
                          AND s.node_id BETWEEN (SELECT node_id FROM combinator_left)
                                            AND (SELECT last_id FROM combinator_left))
                THEN (
                    'ast_select: attribute and pseudo-class filters are only supported on the last '
                    'step of a combinator ("A B[name=x]", "A B:has(C)"), not on an earlier step '
                    '("A[name=x] B") (issue #127).'
                )
                WHEN ((SELECT type FROM combinator_left) <> 'universal_selector'
                      AND (SELECT left_type FROM combinator_parts) IS NULL
                      AND (SELECT left_class FROM combinator_parts) IS NULL
                      AND (SELECT left_id FROM combinator_parts) IS NULL)
                  OR ((SELECT type FROM combinator_right) <> 'universal_selector'
                      AND (SELECT right_type FROM combinator_parts) IS NULL
                      AND (SELECT right_class FROM combinator_parts) IS NULL
                      AND (SELECT right_id FROM combinator_parts) IS NULL)
                THEN (
                    'ast_select: could not resolve a type, .class or #id for a combinator step; '
                    'refusing to match every node (issue #127).'
                )
            END AS msg
        ),

        -- For simple/compound selectors: extract type, #name, .class filters.
        -- Type filter: find the tag_name in the selector tree (may be nested in compound selectors).
        -- Exclude tag_names inside :has()/:not() arguments — those are descendant filters, not the base type.
        --
        -- Implementation notes:
        --   * Uses sel_tag_names and sel_arg_blocks (typed views over sel) so we
        --     don't self-correlate `sel` — that pattern hits a DuckDB planner bug
        --     when ast_select is called with a column-valued selector.
        --   * `simple_type_candidates` ranks valid tag_names by depth (shallowest
        --     first) so we can pick the rank-1 row with an UNCORRELATED scalar
        --     subquery (`WHERE rn = 1`) instead of a correlated `LIMIT 1`.
        simple_type_candidates AS (
            SELECT t.name, t.depth,
                   row_number() OVER (ORDER BY t.depth ASC, t.node_id ASC) AS rn
            FROM sel_tag_names t
            LEFT JOIN sel_arg_blocks a
              ON t.node_id > a.node_id
             AND t.node_id <= a.node_id + a.descendant_count
            WHERE t.node_id >= (SELECT node_id FROM sel_root)
              AND t.node_id <= (SELECT node_id + descendant_count FROM sel_root)
              AND a.node_id IS NULL  -- not contained in any arguments block
        ),
        simple_type AS (
            SELECT COALESCE(
                (SELECT name FROM simple_type_candidates WHERE rn = 1),
                -- Root IS a tag_name (bare type selector)
                CASE WHEN (SELECT type FROM root_type) = 'tag_name'
                     THEN (SELECT name FROM sel_root) END
            ) as type_filter
        ),

        -- #id name filter
        -- Top-level #id (not inside :has()/:not() arguments).
        -- Same shape as simple_type: rank candidates by node order, pick rn=1 via
        -- an uncorrelated subquery so we don't self-correlate `sel`.
        simple_id_candidates AS (
            SELECT i.name,
                   row_number() OVER (ORDER BY i.node_id ASC) AS rn
            FROM sel_id_names i
            LEFT JOIN sel_arg_blocks a
              ON i.node_id > a.node_id
             AND i.node_id <= a.node_id + a.descendant_count
            WHERE i.node_id > (SELECT node_id FROM sel_root)
              AND i.node_id <= (SELECT node_id + descendant_count FROM sel_root)
              AND a.node_id IS NULL  -- not inside any arguments block
        ),
        simple_id AS (
            SELECT (SELECT name FROM simple_id_candidates WHERE rn = 1) as name_filter
        ),

        -- .class semantic filter: a class_name whose parent is a class_selector
        -- (not a pseudo_class_selector — :has, :not, etc. also have class_name children).
        -- Anti-joins sel_arg_blocks so .class inside :has(.foo) / :not(.foo)
        -- doesn't leak into the top-level class_filter. Joins typed views
        -- instead of self-correlating sel.
        simple_class_candidates AS (
            SELECT cn.name,
                   row_number() OVER (ORDER BY cn.node_id ASC) AS rn
            FROM sel_class_names cn
            INNER JOIN sel_class_selectors cs ON cs.node_id = cn.parent_id
            LEFT JOIN sel_arg_blocks a
              ON cs.node_id > a.node_id
             AND cs.node_id <= a.node_id + a.descendant_count
            WHERE a.node_id IS NULL  -- not inside any arguments block
        ),
        simple_class AS (
            SELECT (SELECT name FROM simple_class_candidates WHERE rn = 1) as class_filter
        ),

        -- =====================================================================
        -- Helper CTEs for pseudo-class / attribute extraction.
        -- These precompute "first child of type X inside the args of pcs Y"
        -- relationships so the downstream CTEs can use flat LEFT JOINs instead
        -- of correlated LIMIT 1 scalar subqueries (which trip the planner bug
        -- when ast_select is called with a column-valued selector).
        -- =====================================================================

        -- For each pseudo_class_selector pcs, the (single) arguments block under it.
        sel_pcs_to_args AS (
            SELECT pcs.node_id AS pcs_id,
                   a.node_id AS args_id,
                   a.descendant_count AS args_descendants
            FROM sel_pseudo_classes pcs
            JOIN sel_arg_blocks a ON a.parent_id = pcs.node_id
        ),

        -- Every sel node, for the per-item CTEs below and the selector-list
        -- CTEs (#330). References `sel` once (planner-bug workaround).
        sel_nodes_flat AS (
            SELECT node_id, parent_id, type, name, descendant_count FROM sel
        ),

        -- Items of a pseudo-class's argument list (#330): ":has(A, B)" and
        -- ":not(A, B)" hold their items as direct children of `arguments`,
        -- separated by `,` and bracketed by `(` `)`. One row per item, with the
        -- same three filters a selector-list item uses, and whether the item is
        -- a plain type / .class / #id compound (`simple`).
        sel_arg_item_filters AS (
            SELECT pa.pcs_id, i.node_id AS item_id, i.type AS item_type, i.name AS item_text,
                   arg_min(n.name, n.node_id) FILTER (WHERE n.type = 'tag_name') AS type_filter,
                   arg_min(n.name, n.node_id) FILTER (WHERE n.type = 'id_name') AS name_filter,
                   arg_min(n.name, n.node_id) FILTER (WHERE n.type = 'class_name') AS class_filter,
                   bool_and(n.type IN ('tag_name', 'identifier', 'class_selector', 'class_name',
                                       'id_selector', 'id_name', '.', '#')) AS simple
            FROM sel_pcs_to_args pa
            JOIN sel_nodes_flat i
              ON i.parent_id = pa.args_id AND i.type NOT IN ('(', ')', ',')
            JOIN sel_nodes_flat n
              ON n.node_id >= i.node_id
             AND n.node_id <= i.node_id + i.descendant_count
            GROUP BY pa.pcs_id, i.node_id, i.type, i.name
        ),

        -- First id_name in each pcs's args block
        sel_pcs_first_id_name AS (
            SELECT pcs_id, name FROM (
                SELECT pa.pcs_id, i.name,
                       row_number() OVER (PARTITION BY pa.pcs_id ORDER BY i.node_id) AS rn
                FROM sel_pcs_to_args pa
                JOIN sel_id_names i
                  ON i.node_id > pa.args_id
                 AND i.node_id <= pa.args_id + pa.args_descendants
            ) WHERE rn = 1
        ),

        -- First .class (class_name whose parent is a class_selector) in each pcs's args
        sel_pcs_first_class_name AS (
            SELECT pcs_id, name FROM (
                SELECT pa.pcs_id, cn.name,
                       row_number() OVER (PARTITION BY pa.pcs_id ORDER BY cs.node_id) AS rn
                FROM sel_pcs_to_args pa
                JOIN sel_class_selectors cs
                  ON cs.node_id > pa.args_id
                 AND cs.node_id <= pa.args_id + pa.args_descendants
                JOIN sel_class_names cn ON cn.parent_id = cs.node_id
            ) WHERE rn = 1
        ),

        -- First (tag_name OR integer_value) in each pcs's args — for pseudo_classes pseudo_arg
        sel_pcs_first_tag_or_int AS (
            SELECT pcs_id, name FROM (
                SELECT pa.pcs_id, n.name,
                       row_number() OVER (PARTITION BY pa.pcs_id ORDER BY n.node_id) AS rn
                FROM sel_pcs_to_args pa
                JOIN (
                    SELECT node_id, name FROM sel_tag_names
                    UNION ALL
                    SELECT node_id, name FROM sel_integer_values
                ) n
                  ON n.node_id > pa.args_id
                 AND n.node_id <= pa.args_id + pa.args_descendants
            ) WHERE rn = 1
        ),

        -- First string_value (trimmed) in each pcs's args — for pseudo_classes pseudo_arg
        sel_pcs_first_string AS (
            SELECT pcs_id, trim(name, '"''') AS name FROM (
                SELECT pa.pcs_id, sv.name,
                       row_number() OVER (PARTITION BY pa.pcs_id ORDER BY sv.node_id) AS rn
                FROM sel_pcs_to_args pa
                JOIN sel_string_values sv
                  ON sv.node_id > pa.args_id
                 AND sv.node_id <= pa.args_id + pa.args_descendants
            ) WHERE rn = 1
        ),

        -- First plain_value in each pcs's args. The tree-sitter-css grammar lumps an
        -- unquoted compound like `function#foo` into a single plain_value (it only
        -- splits the `.class#id` form), so this is how :scope/:in-scope detect and
        -- reject a #name filter written on the keyword/type form (scope_arg_validation).
        sel_pcs_first_plain_value AS (
            SELECT pcs_id, name FROM (
                SELECT pa.pcs_id, pv.name,
                       row_number() OVER (PARTITION BY pa.pcs_id ORDER BY pv.node_id) AS rn
                FROM sel_pcs_to_args pa
                JOIN sel_plain_values pv
                  ON pv.node_id > pa.args_id
                 AND pv.node_id <= pa.args_id + pa.args_descendants
            ) WHERE rn = 1
        ),

        -- :not() argument blocks (the args block of any pseudo_class_selector named 'not')
        sel_not_arg_blocks AS (
            SELECT a.node_id, a.descendant_count
            FROM sel_arg_blocks a
            JOIN sel_pseudo_classes np ON np.node_id = a.parent_id
            JOIN sel_class_names ncn ON ncn.parent_id = np.node_id AND ncn.name = 'not'
        ),

        -- pcs nodes NOT inside any :not() arg block (anti-join helper)
        sel_pcs_outside_not_args AS (
            SELECT pcs.node_id AS pcs_id
            FROM sel_pseudo_classes pcs
            LEFT JOIN sel_not_arg_blocks na
              ON pcs.node_id > na.node_id
             AND pcs.node_id <= na.node_id + na.descendant_count
            GROUP BY pcs.node_id
            HAVING max(na.node_id) IS NULL
        ),

        -- pcs nodes NOT inside ANY arg block (anti-join helper for top-level only)
        sel_pcs_outside_any_args AS (
            SELECT pcs.node_id AS pcs_id
            FROM sel_pseudo_classes pcs
            LEFT JOIN sel_arg_blocks a
              ON pcs.node_id > a.node_id
             AND pcs.node_id <= a.node_id + a.descendant_count
            GROUP BY pcs.node_id
            HAVING max(a.node_id) IS NULL
        ),

        -- attribute_selectors NOT inside any arg block (anti-join helper)
        sel_attr_outside_args AS (
            SELECT s.node_id AS attr_id
            FROM sel_attribute_selectors s
            LEFT JOIN sel_arg_blocks a
              ON s.node_id > a.node_id
             AND s.node_id <= a.node_id + a.descendant_count
            GROUP BY s.node_id
            HAVING max(a.node_id) IS NULL
        ),

        -- For each attribute_selector, look up its child attr_name / value / op
        sel_attr_first_name AS (
            SELECT parent_id AS attr_id, name FROM (
                SELECT an.parent_id, an.name,
                       row_number() OVER (PARTITION BY an.parent_id ORDER BY an.node_id) AS rn
                FROM sel_attribute_names an
            ) WHERE rn = 1
        ),
        sel_attr_first_plain AS (
            SELECT parent_id AS attr_id, name FROM (
                SELECT pv.parent_id, pv.name,
                       row_number() OVER (PARTITION BY pv.parent_id ORDER BY pv.node_id) AS rn
                FROM sel_plain_values pv
            ) WHERE rn = 1
        ),
        sel_attr_first_int AS (
            SELECT parent_id AS attr_id, name FROM (
                SELECT iv.parent_id, iv.name,
                       row_number() OVER (PARTITION BY iv.parent_id ORDER BY iv.node_id) AS rn
                FROM sel_integer_values iv
            ) WHERE rn = 1
        ),
        -- Quoted attribute values: [name="foo"]. The string_value node carries the
        -- surrounding quotes, so trim them (mirrors sel_pcs_first_string).
        sel_attr_first_str AS (
            SELECT parent_id AS attr_id, trim(name, '"''') AS name FROM (
                SELECT sv.parent_id, sv.name,
                       row_number() OVER (PARTITION BY sv.parent_id ORDER BY sv.node_id) AS rn
                FROM sel_string_values sv
            ) WHERE rn = 1
        ),

        -- :has() — pseudo_class_selectors named 'has' that are NOT inside :not() args.
        -- One row per argument item (#330): ":has(A, B)" holds when ANY item has a
        -- matching descendant, and each :has() must hold. Before, the first type,
        -- #id and .class anywhere in the arguments were taken, mixing the items.
        has_conditions AS (
            SELECT pcs.node_id AS has_id,
                   f.type_filter AS has_type,
                   f.name_filter AS has_name,
                   f.class_filter AS has_class
            FROM sel_pseudo_classes pcs
            JOIN sel_class_names cn ON cn.parent_id = pcs.node_id AND cn.name = 'has'
            JOIN sel_pcs_outside_not_args nn ON nn.pcs_id = pcs.node_id
            LEFT JOIN sel_arg_item_filters f ON f.pcs_id = pcs.node_id
        ),

        -- :not(:has()) conditions — for each :not()'s args block, find a :has() inside it.
        sel_not_to_has AS (
            -- (not_pcs_id, has_pcs_id) pairs: a :has() inside the args of a :not()
            SELECT not_pcs.node_id AS not_pcs_id,
                   has_pcs.node_id AS has_pcs_id
            FROM sel_pseudo_classes not_pcs
            JOIN sel_class_names not_cn ON not_cn.parent_id = not_pcs.node_id AND not_cn.name = 'not'
            JOIN sel_arg_blocks not_args ON not_args.parent_id = not_pcs.node_id
            JOIN sel_pseudo_classes has_pcs
              ON has_pcs.node_id > not_args.node_id
             AND has_pcs.node_id <= not_args.node_id + not_args.descendant_count
            JOIN sel_class_names has_cn ON has_cn.parent_id = has_pcs.node_id AND has_cn.name = 'has'
        ),
        not_has_conditions AS (
            SELECT nh.not_pcs_id AS not_id,
                   f.type_filter AS not_has_type,
                   f.name_filter AS not_has_name,
                   f.class_filter AS not_has_class
            FROM sel_not_to_has nh
            LEFT JOIN sel_arg_item_filters f ON f.pcs_id = nh.has_pcs_id
        ),

        -- :not(A, B) with plain type / .class / #id items (#330). Before, these
        -- items were silently dropped: .func:not(#a) returned every function.
        -- Only top-level :not() counts. A node is excluded if it matches any item.
        not_simple_conditions AS (
            SELECT f.type_filter, f.name_filter, f.class_filter
            FROM sel_arg_item_filters f
            JOIN sel_class_names cn ON cn.parent_id = f.pcs_id AND cn.name = 'not'
            JOIN sel_pcs_outside_any_args outside ON outside.pcs_id = f.pcs_id
            WHERE f.simple
        ),

        -- [attr op value] conditions — supports =, *=, ^=, $= operators.
        -- Uses precomputed sel_attr_* helpers for value/op detection so there are
        -- no correlated subqueries.
        attr_conditions AS (
            -- attr_value_esc escapes LIKE metacharacters (\ % _) in the value so the
            -- *=/^=/$= arms can use `LIKE ... ESCAPE '\'` and match literally (e.g.
            -- [name^=_] means "starts with underscore", not "any char"). Computed in an
            -- outer SELECT because a sibling alias (attr_value) isn't visible in the same one.
            SELECT attr_name, attr_value, attr_op,
                   replace(replace(replace(attr_value, '\', '\\'), '%', '\%'), '_', '\_')
                       AS attr_value_esc
            FROM (
                SELECT fname.name AS attr_name,
                       COALESCE(fplain.name, fstr.name, fint.name) AS attr_value,
                       CASE
                           WHEN starswith.attr_id IS NOT NULL THEN '*='
                           WHEN caret.attr_id    IS NOT NULL THEN '^='
                           WHEN dollar.attr_id   IS NOT NULL THEN '$='
                           ELSE '='
                       END AS attr_op
                FROM sel_attribute_selectors s
                JOIN sel_attr_outside_args outside ON outside.attr_id = s.node_id
                LEFT JOIN sel_attr_first_name  fname  ON fname.attr_id  = s.node_id
                LEFT JOIN sel_attr_first_plain fplain ON fplain.attr_id = s.node_id
                LEFT JOIN sel_attr_first_str   fstr   ON fstr.attr_id   = s.node_id
                LEFT JOIN sel_attr_first_int   fint   ON fint.attr_id   = s.node_id
                LEFT JOIN (
                    SELECT DISTINCT parent_id AS attr_id FROM sel_attr_op_starswith
                ) starswith ON starswith.attr_id = s.node_id
                LEFT JOIN (
                    SELECT DISTINCT parent_id AS attr_id FROM sel_attr_op_caret
                ) caret ON caret.attr_id = s.node_id
                LEFT JOIN (
                    SELECT DISTINCT parent_id AS attr_id FROM sel_attr_op_dollar
                ) dollar ON dollar.attr_id = s.node_id
            )
        ),

        -- =====================================================================
        -- Additional pseudo-class extraction
        -- =====================================================================

        -- Extract all pseudo-class names for boolean/positional checks
        -- (excludes :has, :not(:has) which are handled separately above).
        -- Includes pseudo-classes wrapped by :not() with negated=true.
        --
        -- Refactored to use precomputed helper CTEs (sel_pcs_first_tag_or_int,
        -- sel_pcs_first_string, sel_pcs_outside_*) instead of correlated LIMIT 1
        -- scalar subqueries on sel.
        pseudo_classes_raw AS (
            -- Top-level pseudo-classes (not negated)
            SELECT cn.name as pseudo_name,
                   COALESCE(ftoi.name, fstr.name) AS pseudo_arg,
                   fcn.name AS pseudo_arg_class,   -- a `.class` inside the args (e.g. :is-scope(.fn))
                   fin.name AS pseudo_arg_name,    -- a `#name` inside the args (e.g. :is-scope(.fn#foo))
                   fpv.name AS pseudo_arg_plain,   -- an unquoted plain_value (e.g. the `function#foo` footgun)
                   pargs.args_id IS NOT NULL AS has_arg_block,  -- `:calls()` vs bare `:calls` (#191)
                   -- #337: the whole :nth-child() argument text (An+B is one plain_value,
                   -- or a plain_value plus more nodes for the unsupported "of S" form).
                   -- #359: :nth-of-type() and its short form :Nth() take the same An+B.
                   CASE WHEN cn.name IN ('nth-child', 'nth-of-type')
                          OR list_contains(ast_selector_doc_order_names(), cn.name)
                        THEN regexp_extract(pcs.name, '.*:' || cn.name || '\(([^()]*)\)$', 1) END AS nth_arg,
                   false as negated
            FROM sel_pseudo_classes pcs
            JOIN sel_class_names cn ON cn.parent_id = pcs.node_id
            JOIN sel_pcs_outside_any_args outside ON outside.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_tag_or_int ftoi ON ftoi.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_string     fstr ON fstr.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_class_name fcn  ON fcn.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_id_name    fin  ON fin.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_plain_value fpv ON fpv.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_to_args pargs ON pargs.pcs_id = pcs.node_id
            WHERE cn.name NOT IN ('has', 'not')

            UNION ALL

            -- Pseudo-classes inside a top-level :not() (negated)
            -- :not(:has(...)) is still handled by not_has_conditions, so exclude :has here.
            SELECT cn.name as pseudo_name,
                   COALESCE(ftoi.name, fstr.name) AS pseudo_arg,
                   fcn.name AS pseudo_arg_class,
                   fin.name AS pseudo_arg_name,
                   fpv.name AS pseudo_arg_plain,
                   pargs.args_id IS NOT NULL AS has_arg_block,
                   CASE WHEN cn.name IN ('nth-child', 'nth-of-type')
                          OR list_contains(ast_selector_doc_order_names(), cn.name)
                        THEN regexp_extract(pcs.name, '.*:' || cn.name || '\(([^()]*)\)$', 1) END AS nth_arg,
                   true as negated
            FROM sel_pseudo_classes pcs
            JOIN sel_class_names cn ON cn.parent_id = pcs.node_id
            -- The inner pseudo-class must be a direct child of :not()'s arguments
            JOIN sel_arg_blocks not_args ON not_args.node_id = pcs.parent_id
            JOIN sel_pseudo_classes not_pcs ON not_pcs.node_id = not_args.parent_id
            JOIN sel_class_names not_cn ON not_cn.parent_id = not_pcs.node_id AND not_cn.name = 'not'
            -- The enclosing :not() must be top-level
            JOIN sel_pcs_outside_any_args outside ON outside.pcs_id = not_pcs.node_id
            LEFT JOIN sel_pcs_first_tag_or_int ftoi ON ftoi.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_string     fstr ON fstr.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_class_name fcn  ON fcn.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_id_name    fin  ON fin.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_first_plain_value fpv ON fpv.pcs_id = pcs.node_id
            LEFT JOIN sel_pcs_to_args pargs ON pargs.pcs_id = pcs.node_id
            WHERE cn.name != 'has'
        ),

        -- #184 follow-up: accept `#name` on the KEYWORD and BARE-TYPE argument forms,
        -- not only on the `.class` form.
        --
        -- The CSS grammar cannot split `function#foo`: there is no `.` to break the
        -- token, so tree-sitter hands it over whole as one plain_value, whereas
        -- `.fn#foo` splits into a class_name plus an id. That is a tokenizer artifact,
        -- not a deliberate restriction -- so split it here and the existing predicate
        -- logic (which already pairs pseudo_arg with pseudo_arg_name) handles
        -- :is-scope(function#foo) and :is-scope(function_definition#foo) exactly as it
        -- already handles :is-scope(.fn#foo).
        --
        -- Scoped to is-scope/in-scope, the two forms whose grammar documents #name.
        -- Malformed shapes (more than one `#`, or an empty side) are still rejected in
        -- scope_arg_validation rather than silently half-matching.
        pseudo_classes AS (
            SELECT pseudo_name,
                   CASE WHEN pseudo_name IN ('is-scope', 'in-scope')
                             AND pseudo_arg_plain LIKE '%#%'
                        THEN split_part(pseudo_arg_plain, '#', 1)
                        ELSE pseudo_arg END AS pseudo_arg,
                   pseudo_arg_class,
                   CASE WHEN pseudo_name IN ('is-scope', 'in-scope')
                             AND pseudo_arg_plain LIKE '%#%'
                        THEN split_part(pseudo_arg_plain, '#', 2)
                        ELSE pseudo_arg_name END AS pseudo_arg_name,
                   pseudo_arg_plain,
                   has_arg_block,
                   negated,
                   nth_arg,
                   -- #337: :nth-child(An+B) as (nth_a, nth_b). NULL = not An+B, which
                   -- nth_child_validation raises on. Whitespace is dropped first.
                   -- #359: the same for :nth-of-type(An+B) and :Nth(An+B).
                   CASE WHEN nth_norm IN ('odd', 'even') THEN 2
                        WHEN regexp_full_match(nth_norm, '[+-]?[0-9]+') THEN 0
                        WHEN regexp_full_match(nth_norm, '[+-]?[0-9]*n([+-][0-9]+)?')
                        THEN CASE regexp_extract(nth_norm, '^([+-]?[0-9]*)n', 1)
                                 WHEN '' THEN 1 WHEN '+' THEN 1 WHEN '-' THEN -1
                                 ELSE CAST(regexp_extract(nth_norm, '^([+-]?[0-9]*)n', 1) AS INTEGER)
                             END
                   END AS nth_a,
                   CASE WHEN nth_norm = 'odd' THEN 1
                        WHEN nth_norm = 'even' THEN 0
                        WHEN regexp_full_match(nth_norm, '[+-]?[0-9]+') THEN CAST(nth_norm AS INTEGER)
                        WHEN regexp_full_match(nth_norm, '[+-]?[0-9]*n([+-][0-9]+)?')
                        THEN COALESCE(TRY_CAST(NULLIF(regexp_extract(nth_norm, 'n([+-][0-9]+)$', 1), '') AS INTEGER), 0)
                   END AS nth_b,
                   -- Key for pc_hits below. Ordered over every column so it is the
                   -- same wherever this CTE is planned; identical rows may swap ids,
                   -- which is harmless because identical rows have identical hits.
                   row_number() OVER (ORDER BY pseudo_name, pseudo_arg, pseudo_arg_class,
                                               pseudo_arg_name, pseudo_arg_plain,
                                               has_arg_block, negated, nth_arg) AS pc_id
            FROM (SELECT *, lower(regexp_replace(nth_arg, '\s', '', 'g')) AS nth_norm
                  FROM pseudo_classes_raw)
        ),

        -- Detect whether func_apply extension is loaded (provides function_exists)
        has_func_apply AS (
            SELECT EXISTS (
                SELECT 1 FROM duckdb_functions()
                WHERE function_name = 'function_exists'
            ) AS available
        ),

        -- Validate that every pseudo-class name we saw is one we know about.
        -- Unknown names raise an error rather than silently matching/mismatching.
        known_pseudo_class_names(name) AS (
            VALUES ('first-child'), ('last-child'), ('nth-child'), ('empty'), ('root'),
                   -- #359: CSS of-type positions. :Nth is added below.
                   ('nth-of-type'), ('first-of-type'), ('last-of-type'),
                   ('named'), ('syntax'),
                   ('definition'), ('reference'), ('declaration'),
                   ('async'), ('static'), ('abstract'), ('const'),
                   ('public'), ('private'), ('protected'),
                   ('decorated'), ('typed'), ('void'), ('variadic'),
                   ('calls'), ('called-by'), ('is-called'), ('is-referenced'), ('exported'),
                   ('match'), ('contains'),
                   ('is-scope'), ('in-scope'), ('precedes'), ('follows')
            UNION ALL SELECT unnest(ast_selector_doc_order_names())
        ),
        -- #184: `:scope` is RETIRED as a pseudo-class. It was ambiguous between three
        -- genuinely different operations, and the author of a selector could not tell
        -- which one they were getting -- which is how this issue was filed. Each now
        -- has its own unambiguous spelling, so `:scope` errors rather than guessing:
        --   ::scope        MAP each match to its enclosing scope   (pseudo-element)
        --   :is-scope(X)   FILTER to nodes that ARE a scope        (was :scope(X))
        --   :in-scope(X)   FILTER by the scope a node is IN
        -- Dedicated message because the generic unknown-pseudo-class text advises
        -- defining a custom predicate, which is not the fix here.
        retired_scope_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM pseudo_classes pc WHERE pc.pseudo_name = 'scope')
                THEN (
                    'ast_select: :scope is not a pseudo-class -- it was ambiguous between '
                    'three different operations. Use ::scope (pseudo-element) to MAP each '
                    'match to its enclosing scope; :is-scope or :is-scope(X) to FILTER to '
                    'nodes that ARE a scope (:is-scope(function), :is-scope(.fn#foo)); or '
                    ':in-scope(X) to FILTER by the scope a node is IN '
                    '(.fn:in-scope(.class#Animal)).'
                )
            END AS msg
        ),

        pseudo_class_validation AS (
            SELECT CASE
                WHEN EXISTS (
                    SELECT 1 FROM pseudo_classes pc
                    WHERE pc.pseudo_name NOT IN (SELECT name FROM known_pseudo_class_names)
                      AND NOT EXISTS (
                          SELECT 1 FROM duckdb_functions()
                          WHERE function_name = format('ast_selector_predicate_{}', pc.pseudo_name)
                      )
                ) THEN (
                    CASE WHEN NOT (SELECT available FROM has_func_apply)
                    THEN format(
                        'ast_select: unknown pseudo-class ":{}". '
                        'For dynamic custom predicates: '
                        'INSTALL func_apply FROM community; then PRAGMA sitting_duck_enable_dynamic_predicates; '
                        'Then define: CREATE MACRO ast_selector_predicate_{}(node, arg) AS (...). '
                        'Or override ast_dispatch_predicate directly (see docs).',
                        (SELECT pc.pseudo_name FROM pseudo_classes pc
                         WHERE pc.pseudo_name NOT IN (SELECT name FROM known_pseudo_class_names) LIMIT 1),
                        (SELECT pc.pseudo_name FROM pseudo_classes pc
                         WHERE pc.pseudo_name NOT IN (SELECT name FROM known_pseudo_class_names) LIMIT 1)
                    )
                    ELSE format(
                        'ast_select: unknown pseudo-class ":{}". '
                        'No macro named ast_selector_predicate_{} is registered.',
                        (SELECT pc.pseudo_name FROM pseudo_classes pc
                         WHERE pc.pseudo_name NOT IN (SELECT name FROM known_pseudo_class_names)
                           AND NOT EXISTS (
                               SELECT 1 FROM duckdb_functions()
                               WHERE function_name = format('ast_selector_predicate_{}', pc.pseudo_name)
                           )
                         LIMIT 1),
                        (SELECT pc.pseudo_name FROM pseudo_classes pc
                         WHERE pc.pseudo_name NOT IN (SELECT name FROM known_pseudo_class_names)
                           AND NOT EXISTS (
                               SELECT 1 FROM duckdb_functions()
                               WHERE function_name = format('ast_selector_predicate_{}', pc.pseudo_name)
                           )
                         LIMIT 1)
                    )
                    END
                )
                WHEN (SELECT COUNT(*) FROM pseudo_classes
                      WHERE pseudo_name IN ('match', 'contains')) > 1
                THEN (
                    'ast_select: only one :match or :contains pattern per selector. '
                    'To combine multiple patterns, chain ast_select calls via CTE.'
                )
            END AS msg
        ),

        -- Zero-arity pseudo-classes: an argument is an ERROR, not something to ignore (#184).
        -- Before this, `.fn:typed(None)` and `.fn:decorated(by="property")` parsed, ran, and
        -- returned the BARE result -- a deliberately nonsense argument behaved exactly like a
        -- plausible one, so the mistake was unobservable at runtime and the caller got a
        -- superset that looked like a reasonable answer. pseudo_class_validation above catches
        -- an unknown NAME; this catches a known name handed an argument it cannot read.
        --
        -- The list is every branch of the predicate CASE that never reads pseudo_arg* or
        -- ast_pattern. :match and :contains are deliberately NOT here: they take an argument,
        -- they just read it through ast_pattern rather than pseudo_arg, so testing for
        -- pseudo_arg alone would wrongly reject them.
        zero_arity_pseudo_class_names(name) AS (
            VALUES ('first-child'), ('last-child'), ('empty'), ('root'),
                   ('first-of-type'), ('last-of-type'),
                   ('named'), ('syntax'),
                   ('definition'), ('reference'), ('declaration'),
                   ('async'), ('static'), ('abstract'), ('const'),
                   ('public'), ('private'), ('protected'),
                   ('decorated'), ('typed'), ('void'), ('variadic'),
                   ('is-called'), ('is-referenced'), ('exported')
        ),
        zero_arity_offender AS (
            SELECT pc.pseudo_name AS name
            FROM pseudo_classes pc
            WHERE pc.pseudo_name IN (SELECT name FROM zero_arity_pseudo_class_names)
              AND (pc.pseudo_arg IS NOT NULL OR pc.pseudo_arg_class IS NOT NULL
                   OR pc.pseudo_arg_name IS NOT NULL OR pc.pseudo_arg_plain IS NOT NULL)
            LIMIT 1
        ),
        zero_arity_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM zero_arity_offender) THEN (format(
                    'ast_select: :{} takes no argument. {}',
                    (SELECT name FROM zero_arity_offender),
                    CASE (SELECT name FROM zero_arity_offender)
                        WHEN 'typed' THEN 'It tests only WHETHER a type annotation is present. '
                                          'To filter on the type itself use the attribute form, '
                                          'e.g. [signature="None"] or [signature*="int"].'
                        WHEN 'decorated' THEN 'It tests only WHETHER a decorator is present. '
                                              'To filter on which decorator, use the attribute '
                                              'form, e.g. [annotation*="property"].'
                        ELSE 'It is a boolean predicate -- write it with no parentheses.'
                    END
                ))
            END AS msg
        ),

        -- :calls / :called-by require a bare NAME argument (#191).
        --
        -- pseudo_arg is filled from the first CSS tag or string only, so a `#name`
        -- lands in pseudo_arg_name and a `.class` in pseudo_arg_class. The `#name`
        -- split in pseudo_classes above runs for is-scope/in-scope ONLY, so for
        -- these two a selector-shaped argument leaves pseudo_arg NULL -- and the
        -- dispatch arms read NULL as "no filter". Measured before this guard, on
        -- test/data/python/sample_app.py where `.fn` is 20:
        --
        --   .fn:calls(execute)          4   correct
        --   .fn:calls(.fn#execute)     17   argument ignored
        --   .fn:calls(#execute)        17   argument ignored
        --   .fn:calls()                17   no argument at all
        --   .call:called-by(.fn#main)  44   argument ignored
        --
        -- 17 is "functions that call anything". The result was plausible and
        -- non-empty, so the caller could not tell the filter had been dropped --
        -- the #184 failure class, where a wrong argument TYPE is accepted and
        -- discarded rather than refused.
        --
        -- One condition covers every lying shape, because pseudo_arg is set for
        -- exactly the documented form and nothing else.
        name_arg_pseudo_class_names(name) AS (
            VALUES ('calls'), ('called-by')
        ),
        name_arg_offender AS (
            SELECT pc.pseudo_name AS name
            FROM pseudo_classes pc
            WHERE pc.pseudo_name IN (SELECT name FROM name_arg_pseudo_class_names)
              -- An argument block was WRITTEN but yielded no name. The bare,
              -- parenthesis-free form is a different and legitimate predicate --
              -- `.call:called-by` is "this node has some enclosing function" --
              -- and is pinned by ast_select_pseudo_classes.test and by
              -- issue_146_calls_scope_edge_cases.test. Keying on pseudo_arg
              -- alone refused it too.
              AND pc.has_arg_block
              AND pc.pseudo_arg IS NULL
            LIMIT 1
        ),
        name_arg_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM name_arg_offender) THEN (format(
                    'ast_select: :{}() takes a function NAME, for example :{}(execute). '
                    'The argument given is not a name. It would be ignored, and the '
                    'filter would then match every node with any call. Selector '
                    'arguments (#name, .class, .class#name) are not supported here. '
                    'To match regardless of name, write the pseudo-class bare, with '
                    'no parentheses.',
                    (SELECT name FROM name_arg_offender),
                    (SELECT name FROM name_arg_offender)
                ))
            END AS msg
        ),

        -- :scope / :in-scope argument guards (#145). Both take the same grammar
        -- (keyword function|class|module | .class alias | bare tree-sitter type |
        -- optional #name on the .class form). Three shapes are rejected loudly
        -- rather than returning a silently-wrong result (the #127–#160 failure
        -- class): a .class that isn't function/class/module (Tier 2), a #name on
        -- the keyword/type form (the CSS grammar lumps `function#foo` into one
        -- token it can't split — only `.fn#foo` works), and a bare :in-scope with
        -- no argument (meaningless — use :is-scope for scope boundaries).
        scope_arg_validation AS (
            SELECT CASE
                -- (a) MALFORMED #name on the keyword/type form. The valid shape
                --     (`function#foo`, `function_definition#foo`) is now split in
                --     pseudo_classes above, so only genuinely broken shapes reach here:
                --     more than one `#`, or an empty side (`function#`, `#foo` inside
                --     a plain_value). Those would otherwise half-match silently.
                WHEN EXISTS (
                    SELECT 1 FROM pseudo_classes pc
                    WHERE pc.pseudo_name IN ('is-scope', 'in-scope')
                      AND pc.pseudo_arg_plain LIKE '%#%'
                      AND (length(pc.pseudo_arg_plain) - length(replace(pc.pseudo_arg_plain, '#', '')) > 1
                           OR split_part(pc.pseudo_arg_plain, '#', 1) = ''
                           OR split_part(pc.pseudo_arg_plain, '#', 2) = '')
                ) THEN (format(
                    'ast_select: :{}({}) — malformed #name filter. Write one name after a '
                    'single #, e.g. :{}(function#foo), :{}(.fn#foo) or '
                    ':{}(function_definition#foo).',
                    (SELECT pc.pseudo_name FROM pseudo_classes pc
                     WHERE pc.pseudo_name IN ('is-scope','in-scope') AND pc.pseudo_arg_plain LIKE '%#%' LIMIT 1),
                    (SELECT pc.pseudo_arg_plain FROM pseudo_classes pc
                     WHERE pc.pseudo_name IN ('is-scope','in-scope') AND pc.pseudo_arg_plain LIKE '%#%' LIMIT 1),
                    (SELECT pc.pseudo_name FROM pseudo_classes pc
                     WHERE pc.pseudo_name IN ('is-scope','in-scope') AND pc.pseudo_arg_plain LIKE '%#%' LIMIT 1),
                    (SELECT pc.pseudo_name FROM pseudo_classes pc
                     WHERE pc.pseudo_name IN ('is-scope','in-scope') AND pc.pseudo_arg_plain LIKE '%#%' LIMIT 1),
                    (SELECT pc.pseudo_name FROM pseudo_classes pc
                     WHERE pc.pseudo_name IN ('is-scope','in-scope') AND pc.pseudo_arg_plain LIKE '%#%' LIMIT 1)
                ))
                -- (b) bare :in-scope with no argument is meaningless (use :is-scope).
                WHEN EXISTS (
                    SELECT 1 FROM pseudo_classes pc
                    WHERE pc.pseudo_name = 'in-scope'
                      AND pc.pseudo_arg IS NULL AND pc.pseudo_arg_class IS NULL
                      AND pc.pseudo_arg_plain IS NULL
                ) THEN (
                    'ast_select: :in-scope requires an argument — a scope kind '
                    '(:in-scope(function)), a named scope (:in-scope(.fn#foo)), or a '
                    'node type (:in-scope(function_definition)). Use bare :is-scope to '
                    'select scope boundaries themselves.'
                )
                -- (c) a .class arg that isn't function/class/module is Tier 2 (#145).
                WHEN EXISTS (
                    SELECT 1 FROM pseudo_classes pc
                    WHERE pc.pseudo_name IN ('is-scope', 'in-scope')
                      AND pc.pseudo_arg_class IS NOT NULL
                      AND NOT (
                          is_semantic_type(semantic_type_code('DEFINITION_FUNCTION'), UPPER(pc.pseudo_arg_class))
                          OR is_semantic_type(semantic_type_code('DEFINITION_CLASS'), UPPER(pc.pseudo_arg_class))
                          OR is_semantic_type(semantic_type_code('DEFINITION_MODULE'), UPPER(pc.pseudo_arg_class))
                      )
                ) THEN (format(
                    'ast_select: :{}(.{}) is not supported. The semantic-class form of '
                    ':scope / :in-scope currently accepts only function, class, or module '
                    '(e.g. :scope(.fn), :in-scope(.class#Foo), :scope(.mod)). Arbitrary '
                    'semantic scopes and full selectors are deferred to issue #145.',
                    (SELECT pc.pseudo_name FROM pseudo_classes pc
                     WHERE pc.pseudo_name IN ('is-scope','in-scope') AND pc.pseudo_arg_class IS NOT NULL
                       AND NOT (
                           is_semantic_type(semantic_type_code('DEFINITION_FUNCTION'), UPPER(pc.pseudo_arg_class))
                           OR is_semantic_type(semantic_type_code('DEFINITION_CLASS'), UPPER(pc.pseudo_arg_class))
                           OR is_semantic_type(semantic_type_code('DEFINITION_MODULE'), UPPER(pc.pseudo_arg_class))
                       )
                     LIMIT 1),
                    (SELECT pc.pseudo_arg_class FROM pseudo_classes pc
                     WHERE pc.pseudo_name IN ('is-scope','in-scope') AND pc.pseudo_arg_class IS NOT NULL
                       AND NOT (
                           is_semantic_type(semantic_type_code('DEFINITION_FUNCTION'), UPPER(pc.pseudo_arg_class))
                           OR is_semantic_type(semantic_type_code('DEFINITION_CLASS'), UPPER(pc.pseudo_arg_class))
                           OR is_semantic_type(semantic_type_code('DEFINITION_MODULE'), UPPER(pc.pseudo_arg_class))
                       )
                     LIMIT 1)
                ))
            END AS msg
        ),

        -- [peek...] guard: a peek filter against a table whose peek column was
        -- never materialized (peek := 'none' / 'none+schema' — every row NULL)
        -- would silently match nothing under NULL-definite semantics. An
        -- entirely-NULL peek column can only mean "peek was not extracted"
        -- (materialized peek is never NULL), so this is almost certainly a
        -- mis-parsed table rather than intent — raise a targeted error with a
        -- re-parse hint instead of returning zero rows. Only peek gets this
        -- guard: all-NULL signature/annotation/modifiers/qualified columns are
        -- legitimate (plain untyped/undecorated code) and must keep returning
        -- zero rows without complaint.
        peek_filter_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM attr_conditions WHERE attr_name = 'peek')
                     AND EXISTS (SELECT 1 FROM ast)
                     AND NOT EXISTS (SELECT 1 FROM ast WHERE peek IS NOT NULL)
                THEN (
                    'ast_select: the selector filters on [peek...] but the source has no peek text '
                    '(the peek column is entirely NULL — parsed with peek := ''none''?). '
                    'Re-parse with read_ast(..., peek := ''full'') to use peek filters.'
                )
            END AS msg
        ),

        -- Attribute filter validation (issue #89): reject documented-looking but
        -- unsupported attribute filters at query time instead of silently
        -- matching nothing (unknown attribute names fell through to `ELSE false`
        -- in the dispatch CASE) or silently ignoring the operator (the type/
        -- language/semantic/params arms only implement exact match; modifier
        -- implements = and *= as list containment). "Can't answer" must be an
        -- error, never an empty result.
        known_attribute_names(name) AS (
            VALUES ('name'), ('type'), ('language'), ('semantic'),
                   ('modifier'), ('annotation'), ('qualified'), ('signature'),
                   ('params'), ('peek'), ('receiver'), ('file'), ('line')
        ),
        attr_filter_validation AS (
            SELECT CASE
                WHEN EXISTS (
                    SELECT 1 FROM attr_conditions ac
                    WHERE ac.attr_name IS NOT NULL
                      AND ac.attr_name NOT IN (SELECT name FROM known_attribute_names)
                ) THEN (format(
                    'ast_select: unknown attribute "[{}...]". Supported attributes: '
                    'name, type, language, semantic, modifier, annotation, qualified, '
                    'signature, params, peek, receiver, file, line.',
                    (SELECT ac.attr_name FROM attr_conditions ac
                     WHERE ac.attr_name IS NOT NULL
                       AND ac.attr_name NOT IN (SELECT name FROM known_attribute_names)
                     LIMIT 1)
                ))
                WHEN EXISTS (
                    SELECT 1 FROM attr_conditions ac
                    WHERE ac.attr_op != '=' AND ac.attr_name IN ('language', 'semantic', 'params', 'line')
                ) THEN (format(
                    'ast_select: attribute "{}" only supports exact match (=), not "{}". '
                    'For prefix/suffix/substring matching on node types use the type '
                    'attribute operators — [type^=call], [type$=_statement], [type*=expr] '
                    '(a bare type selector like `call` is now an EXACT match), or filter '
                    'the result rows in SQL.',
                    (SELECT ac.attr_name FROM attr_conditions ac
                     WHERE ac.attr_op != '=' AND ac.attr_name IN ('language', 'semantic', 'params', 'line')
                     LIMIT 1),
                    (SELECT ac.attr_op FROM attr_conditions ac
                     WHERE ac.attr_op != '=' AND ac.attr_name IN ('language', 'semantic', 'params', 'line')
                     LIMIT 1)
                ))
                WHEN EXISTS (
                    SELECT 1 FROM attr_conditions ac
                    WHERE ac.attr_op IN ('^=', '$=') AND ac.attr_name = 'modifier'
                ) THEN (
                    'ast_select: attribute "modifier" supports = and *= (both meaning '
                    '"has this modifier" — modifiers is a list), not ^= or $=.'
                )
            END AS msg
        ),

        -- Unknown semantic class raises instead of matching nothing (#188).
        --
        -- `.frobnicate` and `.annotation` both returned 0 rows in silence, so a mistyped
        -- or invented class was indistinguishable from a correct selector over code that
        -- happens to contain none of that kind. The pseudo-class path already gets this
        -- right; this is the same treatment for the class path.
        --
        -- A class_name whose parent is a class_selector is a SEMANTIC class. A class_name
        -- whose parent is a pseudo_class_selector is a pseudo-class NAME (`:has`, `:typed`)
        -- and is validated by pseudo_class_validation instead -- validating those here
        -- would reject every `:has`.
        --
        -- Deliberately NOT anti-joined against sel_arg_blocks: a typo inside
        -- `:has(.frobnicate)` or `:is-scope(.frobnicate)` is just as silent as one at top
        -- level, so argument-block classes are validated too.
        --
        -- Known = in the alias table, or a full semantic type name (`.DEFINITION_FUNCTION`
        -- is a valid selector). Both are checked against the one source of truth, so there
        -- is no second copy of the vocabulary to drift.
        all_semantic_classes AS (
            SELECT DISTINCT cn.name AS cls
            FROM sel_class_names cn
            INNER JOIN sel_class_selectors cs ON cs.node_id = cn.parent_id
        ),
        unknown_semantic_class AS (
            SELECT c.cls
            FROM all_semantic_classes c
            WHERE NOT EXISTS (SELECT 1 FROM ast_semantic_aliases() a WHERE a.alias = UPPER(c.cls))
              AND semantic_type_code(UPPER(c.cls)) IS NULL
            ORDER BY c.cls
            LIMIT 1
        ),
        semantic_class_near_misses AS (
            -- `near_selector`, not `selector`: an unqualified `selector` here binds to the
            -- macro parameter of that name and echoes the rejected input instead.
            SELECT string_agg(near_selector, ', ') AS hint FROM (
                SELECT DISTINCT a.selector AS near_selector
                FROM ast_semantic_aliases() a, unknown_semantic_class u
                WHERE a.alias LIKE UPPER(substr(u.cls, 1, 3)) || '%'
                ORDER BY near_selector
                LIMIT 6
            )
        ),
        semantic_class_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM unknown_semantic_class) THEN (format(
                    'ast_select: unknown semantic class ".{}". {}',
                    (SELECT cls FROM unknown_semantic_class),
                    CASE
                        -- an attribute of the same name is the likeliest intent: `.annotation`
                        -- is not a class, but [annotation*="x"] is a real filter.
                        WHEN (SELECT lower(cls) FROM unknown_semantic_class)
                             IN (SELECT name FROM known_attribute_names)
                            THEN format('There is an ATTRIBUTE filter of that name -- did you mean '
                                        '[{}*="..."]? A semantic class selects by node kind; an '
                                        'attribute filters by value.',
                                        (SELECT lower(cls) FROM unknown_semantic_class))
                        WHEN (SELECT hint FROM semantic_class_near_misses) IS NOT NULL
                            THEN format('Did you mean: {}? Full list: '
                                        'SELECT selector, resolves_to FROM ast_semantic_aliases().',
                                        (SELECT hint FROM semantic_class_near_misses))
                        ELSE 'Full list: SELECT selector, resolves_to FROM ast_semantic_aliases().'
                    END
                ))
            END AS msg
        ),

        -- #name-on-call binding guard (issues #88/#89): a selector that binds a
        -- name to CALL-semantic nodes (`.call#foo`, `.call[name=foo]`,
        -- `:has(.call#foo)`, `:not(:has(.call#foo))`) requires call nodes to
        -- carry their callee's name. Extraction self-names calls for the
        -- registered grammars (FIND_CALL_TARGET), but some call-semantic nodes
        -- have no single callee (bash command_substitution) and future grammars
        -- may not be covered. If the source HAS call nodes but NONE of them are
        -- named, the selector cannot bind — raise instead of returning 0 rows
        -- (or, for the :not(:has()) form, matching everything).
        -- When only SOME calls are unnamed this stays silent: mixed sources are
        -- legitimate and per-row errors would drown real results (#89: no false
        -- alarms where all-NULL is not the whole story).
        call_name_binding_validation AS (
            SELECT CASE
                WHEN (
                    (UPPER(COALESCE((SELECT class_filter FROM simple_class), ''))
                         IN ('CALL', 'INVOKE', 'COMPUTATION_CALL')
                     AND ((SELECT name_filter FROM simple_id) IS NOT NULL
                          OR EXISTS (SELECT 1 FROM attr_conditions WHERE attr_name = 'name')))
                    OR EXISTS (SELECT 1 FROM has_conditions h
                               WHERE h.has_name IS NOT NULL
                                 AND UPPER(h.has_class) IN ('CALL', 'INVOKE', 'COMPUTATION_CALL'))
                    OR EXISTS (SELECT 1 FROM not_has_conditions nh
                               WHERE nh.not_has_name IS NOT NULL
                                 AND UPPER(nh.not_has_class) IN ('CALL', 'INVOKE', 'COMPUTATION_CALL'))
                )
                -- Decide over the node set a class selector can actually MATCH
                -- (#243). Unguarded, these two EXISTS clauses counted syntax-only
                -- keyword tokens, and 5 of the 9 syntax-only CALL node types carry a
                -- name strategy (c `offsetof`, java `new`, ruby `defined?`, sql
                -- `cast`/`keyword_cast`). So a file whose only NAMED call node was
                -- such a keyword satisfied "some call has a name", this error stayed
                -- silent, and `.call#foo` returned a silent empty -- the exact thing
                -- #89 forbids and this message exists to prevent. Two lines of C with
                -- `offsetof` and no ordinary call reproduced it.
                AND EXISTS (SELECT 1 FROM ast
                            WHERE is_semantic_type(semantic_type, 'CALL')
                              AND NOT is_syntax_only(flags)
                              AND NOT is_constituent(flags))
                AND NOT EXISTS (SELECT 1 FROM ast
                                WHERE is_semantic_type(semantic_type, 'CALL')
                                  AND NOT is_syntax_only(flags)
                                  AND NOT is_constituent(flags)
                                  AND name IS NOT NULL AND name != '')
                THEN (
                    'ast_select: the selector binds a name to call nodes (e.g. .call#foo) '
                    'but no call node in this source carries a callee name. Either the '
                    'grammar''s call nodes are not covered by callee-name extraction, or '
                    'the table was parsed without name extraction. Query the callee '
                    'structurally instead: join the call node''s children via parent_id '
                    '(see read_ast docs), and please report the language so extraction '
                    'can be extended.'
                )
            END AS msg
        ),

        -- Detect pseudo-element (::callers, ::callees, etc.).
        -- Finds the LAST tag_name child of any pseudo_element_selector.
        -- Refactored to use typed CTEs + window function — avoids the correlated
        -- EXISTS that would trip the planner bug on column-valued selectors.
        sel_pe_tag_names_ranked AS (
            SELECT t.name,
                   row_number() OVER (ORDER BY t.sibling_index DESC) AS rn
            FROM sel_tag_names t
            JOIN sel_pseudo_elements pe ON pe.node_id = t.parent_id
        ),
        pseudo_element AS (
            SELECT (SELECT name FROM sel_pe_tag_names_ranked WHERE rn = 1) AS element_name
        ),

        -- Unknown pseudo-elements error (issue #89): the final routing UNION
        -- only has arms for the known names, so an unrecognized ::element fell
        -- through every arm and silently returned 0 rows.
        known_pseudo_element_names(name) AS (
            VALUES ('parent'), ('parent-definition'), ('scope'),
                   ('next-sibling'), ('prev-sibling'), ('previous-sibling'),
                   ('callers'), ('callees'), ('call-sites')
        ),
        pseudo_element_validation AS (
            SELECT CASE
                WHEN (SELECT element_name FROM pseudo_element) IS NOT NULL
                     AND (SELECT element_name FROM pseudo_element) NOT IN
                         (SELECT name FROM known_pseudo_element_names)
                THEN (format(
                    'ast_select: unknown pseudo-element "::{}". Supported: ::parent, '
                    '::parent-definition, ::scope, ::next-sibling, ::prev-sibling, '
                    '::callers, ::callees, ::call-sites.',
                    (SELECT element_name FROM pseudo_element)
                ))
            END AS msg
        ),

        -- :has() argument validation (issue #89): has_conditions extracts only
        -- a type, an #id, and a .class from the :has(...) argument. Attribute
        -- filters, pseudo-classes, and combinators inside the argument were
        -- silently DROPPED — the :has matched more than the user asked for
        -- (silently wrong results, the same failure family as silent empties).
        -- Reject them until the engine can honor them.
        sel_has_arg_blocks AS (
            SELECT pa.args_id, pa.args_descendants
            FROM sel_pcs_to_args pa
            JOIN sel_class_names cn ON cn.parent_id = pa.pcs_id AND cn.name = 'has'
        ),
        -- :not() argument validation (#330): an item inside a top-level :not()
        -- is honoured if it is a plain type / .class / #id compound
        -- (not_simple_conditions) or a pseudo-class, including :has()
        -- (pseudo_classes_raw, not_has_conditions). Anything else -- an attribute
        -- filter, a combinator -- used to be dropped silently, so the :not()
        -- excluded nothing. Reject it.
        -- #337: an :nth-child() argument that is not An+B (or the "of S" form)
        -- used to match nothing, silently. Reject it. #359: the same for
        -- :nth-of-type() and :Nth(). The message names the pseudo-class written.
        nth_child_offender AS (
            SELECT pseudo_name, COALESCE(nth_arg, '...') AS arg
            FROM pseudo_classes
            WHERE (pseudo_name IN ('nth-child', 'nth-of-type')
                   OR list_contains(ast_selector_doc_order_names(), pseudo_name)) AND nth_a IS NULL
            ORDER BY pseudo_name, arg
            LIMIT 1
        ),
        nth_child_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM nth_child_offender)
                THEN (format(
                    'ast_select: :{}({}) is not supported. Write an integer, odd, '
                    'even, or An+B such as 2n+1 (issue #337). The "of S" form is not '
                    'supported.',
                    (SELECT pseudo_name FROM nth_child_offender),
                    (SELECT arg FROM nth_child_offender)))
                -- #359: :Nth(N) counts matches from 1, so an integer N <= 0 can
                -- never match. Say so, rather than return 0 rows.
                WHEN EXISTS (SELECT 1 FROM pseudo_classes
                             WHERE list_contains(ast_selector_doc_order_names(), pseudo_name) AND nth_a = 0 AND nth_b <= 0)
                THEN (format(
                    'ast_select: :{}) counts from 1. Write a position of 1 or more.',
                    (SELECT min(pseudo_name || '(' || nth_arg) FROM pseudo_classes
                     WHERE list_contains(ast_selector_doc_order_names(), pseudo_name) AND nth_a = 0 AND nth_b <= 0)))
            END AS msg
        ),
        not_args_validation AS (
            SELECT CASE
                WHEN EXISTS (
                    SELECT 1 FROM sel_arg_item_filters f
                    JOIN sel_class_names cn ON cn.parent_id = f.pcs_id AND cn.name = 'not'
                    JOIN sel_pcs_outside_any_args outside ON outside.pcs_id = f.pcs_id
                    WHERE NOT f.simple AND f.item_type <> 'pseudo_class_selector'
                ) THEN (format(
                    'ast_select: "{}" inside :not(...) is not supported (only a type, '
                    '#name, .class, a pseudo-class or :has() are honored there; issue '
                    '#330). Filter it in SQL over the result, or chain ast_select calls.',
                    (SELECT f.item_text FROM sel_arg_item_filters f
                     JOIN sel_class_names cn ON cn.parent_id = f.pcs_id AND cn.name = 'not'
                     JOIN sel_pcs_outside_any_args outside ON outside.pcs_id = f.pcs_id
                     WHERE NOT f.simple AND f.item_type <> 'pseudo_class_selector'
                     ORDER BY f.item_id LIMIT 1)))
            END AS msg
        ),
        has_args_validation AS (
            SELECT CASE
                WHEN EXISTS (
                    SELECT 1 FROM sel_attribute_selectors s
                    JOIN sel_has_arg_blocks hb
                      ON s.node_id > hb.args_id
                     AND s.node_id <= hb.args_id + hb.args_descendants
                ) THEN (
                    'ast_select: attribute filters inside :has(...) are not supported '
                    '(only a type, #name, and .class are honored there). Filter the '
                    'attribute in SQL over the result, or chain ast_select calls.'
                )
                WHEN EXISTS (
                    SELECT 1 FROM sel_pseudo_classes pcs
                    JOIN sel_has_arg_blocks hb
                      ON pcs.node_id > hb.args_id
                     AND pcs.node_id <= hb.args_id + hb.args_descendants
                ) THEN (
                    'ast_select: pseudo-classes inside :has(...) are not supported '
                    '(only a type, #name, and .class are honored there). Chain '
                    'ast_select calls to compose conditions.'
                )
                WHEN EXISTS (
                    SELECT 1 FROM sel c
                    JOIN sel_has_arg_blocks hb
                      ON c.node_id > hb.args_id
                     AND c.node_id <= hb.args_id + hb.args_descendants
                    WHERE c.type IN ('child_selector', 'descendant_selector',
                                     'sibling_selector', 'adjacent_sibling_selector')
                ) THEN (
                    'ast_select: combinators inside :has(...) are not supported '
                    '(only a type, #name, and .class are honored there). Chain '
                    'ast_select calls to compose structural conditions.'
                )
            END AS msg
        ),

        -- :match("code") / :contains("code") — structural code pattern.
        -- The quoted argument is parsed as real code and checked against the target:
        --   :match("code")    — the current node IS the pattern root (exact)
        --   :contains("code") — some descendant IS the pattern root (any depth)
        -- Both share the same parsed pattern. Only the first :match/:contains
        -- occurrence in a selector is extracted (one pattern per selector).
        -- Exact structural match: db.execute() matches only zero-arg calls,
        -- db.execute("SELECT 1") matches only that exact call.
        -- Use ___ (triple underscore) as wildcard for any name.
        --
        -- Language assumption: the pattern is parsed once, in the language of
        -- the first non-NULL row in the ast table. For single-language sources
        -- (the common case) this is exactly what you want. For mixed-language
        -- sources the pattern only matches against nodes from the chosen
        -- language's grammar — patterns won't cross-match across languages.
        -- Per-language pattern parsing is a future enhancement; for now, run
        -- separate ast_select calls per language if you need :match across a
        -- mixed corpus.
        ast_pattern AS (
            SELECT
                row_number() OVER (ORDER BY node.node_id) - 1 as idx,
                node.type as pat_type,
                node.name as pat_name
            FROM (
                SELECT unnest(parse_ast_list(
                    regexp_extract(selector, ':(?:match|contains)\("([^"]+)"\)', 1),
                    COALESCE((SELECT language FROM ast
                              WHERE language IS NOT NULL LIMIT 1), 'python')
                )) as node
            )
            WHERE node.type NOT IN ('module', 'expression_statement', 'program', 'source_file')
        ),
        ast_pattern_len AS (
            SELECT COUNT(*) as len FROM ast_pattern
        ),

        -- =====================================================================
        -- Pseudo-class hit sets: pc_hits(pc_id, file_path, node_id)
        -- =====================================================================
        -- Every node that satisfies each pseudo-class row, computed with
        -- UNCORRELATED joins over `ast`. matched_raw probes this once per
        -- (node, pseudo-class) with a single LEFT JOIN instead of evaluating a
        -- correlated subquery in each CASE arm.
        --
        -- Why: on DuckDB 2.0 the planner cost of the correlated arms grew
        -- superlinearly with their number -- ~12 of ~16 s per ast_select call,
        -- whatever the selector (tracker/bugs/040, measured 2026-11-09). With them
        -- decorrelated here the whole macro plans in ~2.5 s. Each branch below must keep the exact semantics of
        -- the arm it replaced; the arm's old comment in matched_raw states them.
        --
        -- Each branch starts from `pseudo_classes pc WHERE pc.pseudo_name = ...`,
        -- so a selector without that pseudo-class contributes no rows.

        -- :in-scope rows, with the argument resolved to the kind of scope it names.
        in_scope_pcs AS (
            SELECT pc_id, pseudo_arg, pseudo_arg_name,
                   CASE
                       WHEN pseudo_arg = 'function'
                            OR (pseudo_arg_class IS NOT NULL
                                AND is_semantic_type(semantic_type_code('DEFINITION_FUNCTION'), UPPER(pseudo_arg_class)))
                           THEN 'function'
                       WHEN pseudo_arg = 'class'
                            OR (pseudo_arg_class IS NOT NULL
                                AND is_semantic_type(semantic_type_code('DEFINITION_CLASS'), UPPER(pseudo_arg_class)))
                           THEN 'class'
                       WHEN pseudo_arg = 'module'
                            OR (pseudo_arg_class IS NOT NULL
                                AND is_semantic_type(semantic_type_code('DEFINITION_MODULE'), UPPER(pseudo_arg_class)))
                           THEN 'module'
                       ELSE 'type'
                   END AS kind
            FROM pseudo_classes
            WHERE pseudo_name = 'in-scope'
        ),
        -- #166 fallback: the scope.class struct is only populated under IS_SCOPE
        -- nodes, and a semantic class need not be a scope provider. SQL's
        -- create_table is DEFINITION_CLASS with is_scope = false, so the struct
        -- path returned 0 rows silently while the bare-type form,
        -- :in-scope(create_table), answered 4. The grammar rejects
        -- :in-scope(create_table#customers), so .class#name is the only way to ask
        -- by name. Reachable only where scope.class IS NULL, so no language with
        -- real scope providers changes behaviour.
        --
        -- For those nodes, find the NEAREST enclosing class definition, matching
        -- the struct path: a node inside a class nested in another class is in
        -- scope of the INNER one only. In DFS order the containing class with the
        -- largest node_id is the nearest one. arg_max_null, not arg_max: plain
        -- arg_max skips a NULL name, so an anonymous nearest class would fall
        -- through to the next named one and :in-scope(.class#Outer) would match.
        in_scope_class_anc AS (
            SELECT p.pc_id, n.file_path, n.node_id,
                   arg_max_null(anc.name, anc.node_id) AS nearest_name
            FROM in_scope_pcs p
            JOIN ast n ON p.kind = 'class' AND n.scope.class IS NULL
            JOIN ast anc ON anc.file_path = n.file_path
                        AND n.node_id > anc.node_id
                        AND n.node_id <= anc.node_id + anc.descendant_count
                        AND is_class_definition(anc.semantic_type)
            GROUP BY p.pc_id, n.file_path, n.node_id
        ),
        -- :match / :contains: nodes where the parsed pattern starts, i.e. the
        -- pattern's node types (and names, unless ___) agree at every offset.
        -- Empty when the selector has no pattern, because pat_type is then NULL.
        pattern_candidates AS (
            SELECT t.file_path, t.node_id, t.descendant_count
            FROM ast t
            WHERE t.type = (SELECT pat_type FROM ast_pattern WHERE idx = 0)
        ),
        pattern_mismatches AS (
            SELECT DISTINCT c.file_path, c.node_id
            FROM pattern_candidates c
            JOIN ast_pattern mp ON true
            JOIN ast t2 ON t2.file_path = c.file_path AND t2.node_id = c.node_id + mp.idx
            WHERE t2.type != mp.pat_type
               OR (mp.pat_name IS NOT NULL AND mp.pat_name != ''
                   AND mp.pat_name != '___' AND t2.name != mp.pat_name)
        ),
        pattern_roots AS (
            SELECT c.file_path, c.node_id, c.descendant_count
            FROM pattern_candidates c
            LEFT JOIN pattern_mismatches m ON m.file_path = c.file_path AND m.node_id = c.node_id
            WHERE m.node_id IS NULL
        ),
        pc_hits AS (
            -- :last-child -- no later sibling under the same parent. A node with
            -- no parent has no siblings, so it is always a last child.
            SELECT pc.pc_id, n.file_path, n.node_id
            FROM pseudo_classes pc
            JOIN (
                SELECT file_path, node_id, parent_id, sibling_index,
                       max(sibling_index) OVER (PARTITION BY file_path, parent_id) AS last_index
                FROM ast
            ) n ON n.parent_id IS NULL OR n.sibling_index = n.last_index
            WHERE pc.pseudo_name = 'last-child'

            UNION ALL
            -- #359: :nth-of-type(An+B), :first-of-type, :last-of-type.
            -- (:Nth is not here: it counts in document order, in `matched`.)
            -- The position counts only siblings (same parent) of the same type,
            -- from 1, in sibling order: CSS semantics. A root node has no
            -- parent; the roots of one file count as one sibling group.
            -- The EXISTS is uncorrelated, so a selector without these
            -- pseudo-classes filters every row out before the window runs.
            SELECT pc.pc_id, n.file_path, n.node_id
            FROM pseudo_classes pc
            JOIN (
                SELECT file_path, node_id,
                       row_number() OVER (PARTITION BY file_path, parent_id, type
                                          ORDER BY sibling_index) AS type_pos,
                       count(*) OVER (PARTITION BY file_path, parent_id, type) AS type_count
                FROM ast
                WHERE EXISTS (SELECT 1 FROM pseudo_classes
                              WHERE pseudo_name IN ('nth-of-type',
                                                    'first-of-type', 'last-of-type'))
            ) n ON CASE pc.pseudo_name
                       WHEN 'first-of-type' THEN n.type_pos = 1
                       WHEN 'last-of-type' THEN n.type_pos = n.type_count
                       -- p = A*n + B for some n >= 0, as for :nth-child (#337).
                       ELSE CASE WHEN pc.nth_a = 0 THEN n.type_pos = pc.nth_b
                                 ELSE (n.type_pos - pc.nth_b) % pc.nth_a = 0
                                      AND (n.type_pos - pc.nth_b) * pc.nth_a >= 0 END
                   END
            WHERE pc.pseudo_name IN ('nth-of-type', 'first-of-type', 'last-of-type')

            UNION ALL
            -- :calls(name) -- the function whose body DIRECTLY holds the call.
            SELECT pc.pc_id, callee.file_path, callee.scope.function AS node_id
            FROM pseudo_classes pc
            JOIN ast callee ON callee.semantic_type = 'COMPUTATION_CALL'
                           AND (pc.pseudo_arg IS NULL OR callee.name = pc.pseudo_arg)
            WHERE pc.pseudo_name = 'calls'
              AND callee.scope.function IS NOT NULL

            UNION ALL
            -- :called-by(name) -- the node's IMMEDIATE enclosing function matches.
            SELECT pc.pc_id, n.file_path, n.node_id
            FROM pseudo_classes pc
            JOIN ast caller_fn ON pc.pseudo_arg IS NULL OR caller_fn.name = pc.pseudo_arg
            JOIN ast n ON n.file_path = caller_fn.file_path
                      AND n.scope.function = caller_fn.node_id
            WHERE pc.pseudo_name = 'called-by'

            UNION ALL
            -- :is-called -- a named definition that some other call node names.
            SELECT DISTINCT pc.pc_id, def.file_path, def.node_id
            FROM pseudo_classes pc
            JOIN ast def ON is_name_definition(def.flags) AND def.name IS NOT NULL AND def.name != ''
            JOIN ast ref ON ref.file_path = def.file_path
                        AND ref.semantic_type = 'COMPUTATION_CALL'
                        AND ref.name = def.name
                        AND ref.node_id != def.node_id
            WHERE pc.pseudo_name = 'is-called'

            UNION ALL
            -- :is-referenced -- a named definition referenced from OUTSIDE its own
            -- subtree.
            -- #147: a reference from INSIDE this definition's own subtree does not
            -- count. The definition's own name is a separate node, a DIRECT CHILD of
            -- the definition, and it carries NAME_REFERENCE -- so without this every
            -- named definition referenced itself and :not(:is-referenced), the
            -- documented dead-code query, was always empty.
            -- This also excludes a recursive self-call, by Teague's ruling of
            -- 2026-11-05: dead-code detection is the documented purpose, and a
            -- function called only by itself is dead. ast_dead_code() answers a
            -- different question and still counts self-calls.
            -- A range, not a parent_id test, because it does not depend on WHICH
            -- node carries the definition flag -- container and declarator both
            -- carry NAME_DEFINITION while #276 is open.
            SELECT DISTINCT pc.pc_id, def.file_path, def.node_id
            FROM pseudo_classes pc
            JOIN ast def ON is_name_definition(def.flags) AND def.name IS NOT NULL AND def.name != ''
            JOIN ast ref ON ref.file_path = def.file_path
                        AND is_name_reference(ref.flags)
                        AND ref.name = def.name
                        AND ref.node_id != def.node_id
                        AND NOT (ref.node_id > def.node_id
                                 AND ref.node_id <= def.node_id + def.descendant_count)
            WHERE pc.pseudo_name = 'is-referenced'

            UNION ALL
            -- :match("code") -- the node IS a pattern root and holds the whole pattern.
            SELECT pc.pc_id, r.file_path, r.node_id
            FROM pseudo_classes pc
            JOIN pattern_roots r ON (SELECT len FROM ast_pattern_len) - 1 <= r.descendant_count
            WHERE pc.pseudo_name = 'match'

            UNION ALL
            -- :contains("code") -- the node or a descendant is a pattern root, and the
            -- whole pattern fits inside the node.
            SELECT DISTINCT pc.pc_id, a.file_path, a.node_id
            FROM pseudo_classes pc
            JOIN pattern_roots r ON true
            JOIN ast a ON a.file_path = r.file_path
                      AND r.node_id >= a.node_id
                      AND r.node_id <= a.node_id + a.descendant_count
                      AND r.node_id + (SELECT len FROM ast_pattern_len) - 1
                          <= a.node_id + a.descendant_count
            WHERE pc.pseudo_name = 'contains'

            UNION ALL
            -- :in-scope(function / module / class-on-the-struct-path) -- the
            -- precomputed scope struct, with an optional #name on that scope.
            SELECT p.pc_id, n.file_path, n.node_id
            FROM in_scope_pcs p
            JOIN ast n ON (p.kind = 'function' AND n.scope.function IS NOT NULL)
                       OR (p.kind = 'module' AND n.scope.module IS NOT NULL)
                       OR (p.kind = 'class' AND n.scope.class IS NOT NULL)
            LEFT JOIN ast s ON s.file_path = n.file_path
                           AND s.node_id = CASE p.kind WHEN 'function' THEN n.scope.function
                                                       WHEN 'module'   THEN n.scope.module
                                                       ELSE n.scope.class END
            WHERE p.pseudo_arg_name IS NULL OR s.name = p.pseudo_arg_name

            UNION ALL
            -- :in-scope(class) off the struct path: nearest enclosing class (#166).
            SELECT c.pc_id, c.file_path, c.node_id
            FROM in_scope_class_anc c
            JOIN in_scope_pcs p ON p.pc_id = c.pc_id
            WHERE p.pseudo_arg_name IS NULL OR c.nearest_name = p.pseudo_arg_name

            UNION ALL
            -- :in-scope(<tree-sitter type>) -- some enclosing ancestor has that exact
            -- type. (The old arm's nested NOT EXISTS picked the nearest such
            -- ancestor; it cannot change whether one exists.)
            SELECT DISTINCT p.pc_id, n.file_path, n.node_id
            FROM in_scope_pcs p
            JOIN ast anc ON p.kind = 'type' AND anc.type = p.pseudo_arg
            JOIN ast n ON n.file_path = anc.file_path
                      AND n.node_id > anc.node_id
                      AND n.node_id <= anc.node_id + anc.descendant_count

            UNION ALL
            -- :precedes(type) -- a LATER sibling has that type.
            SELECT DISTINCT pc.pc_id, a.file_path, a.node_id
            FROM pseudo_classes pc
            JOIN ast sib ON sib.type = pc.pseudo_arg
            JOIN ast a ON a.file_path = sib.file_path
                      AND a.parent_id = sib.parent_id
                      AND sib.sibling_index > a.sibling_index
            WHERE pc.pseudo_name = 'precedes'

            UNION ALL
            -- :follows(type) -- an EARLIER sibling has that type.
            SELECT DISTINCT pc.pc_id, a.file_path, a.node_id
            FROM pseudo_classes pc
            JOIN ast sib ON sib.type = pc.pseudo_arg
            JOIN ast a ON a.file_path = sib.file_path
                      AND a.parent_id = sib.parent_id
                      AND sib.sibling_index < a.sibling_index
            WHERE pc.pseudo_name = 'follows'
        ),

        -- =====================================================================
        -- Apply selector: single scan with CASE dispatch (no UNION ALL)
        -- =====================================================================

        -- Parse-completeness guard (#128): a malformed selector must raise, not
        -- silently over-/under-match. A bare selector always parses under ONE
        -- top-level ERROR wrapper (an ANCESTOR of the selector) — that is expected
        -- and must not be flagged. Malformed input instead leaves EITHER an
        -- ERROR/MISSING node past that wrapper OR stray tokens outside the recognized
        -- selector (an unclosed `[`, a dangling `:pseudo(`, trailing junk).
        --
        -- Coverage is measured against sel_root_RAW — the OUTERMOST recognized node
        -- (min-depth), NOT the re-rooted sel_root. sel_root is deliberately narrowed
        -- to the inner combinator for dispatch, so for "A B#name" / "A ~ B:has(X)" /
        -- "A B[attr]" the trailing modifier wraps the combinator and lives OUTSIDE
        -- sel_root — using sel_root here false-flagged those legitimate selectors.
        -- sel_root_raw covers the whole selector, so only genuine leftover tokens are
        -- outside it. References `sel` once (as n) per the planner-bug workaround.
        sel_uncovered AS (
            SELECT n.node_id, n.peek
            FROM sel n, sel_root_raw r
            WHERE (
                -- an ERROR/MISSING that is not the outer wrapper (wrapper node_id < r.node_id)
                (n.type IN ('ERROR', 'MISSING') AND n.node_id > r.node_id)
                -- or a stray node: not within sel_root_raw's subtree AND not an ancestor of it
                OR (NOT (n.node_id >= r.node_id
                         AND n.node_id <= r.node_id + r.descendant_count)
                    AND NOT (n.node_id < r.node_id
                             AND n.node_id + n.descendant_count >= r.node_id + r.descendant_count))
              )
              -- #337: tree-sitter-css splits a negative B (`3n-1`) into a plain_value
              -- and an ERROR inside :nth-child()'s arguments. nth_child_validation
              -- checks the whole argument text, so the ERROR is not stray here.
              -- #359: the same for :nth-of-type() and :Nth().
              AND (n.type <> 'ERROR' OR COALESCE(n.parent_id, -1) NOT IN (
                  SELECT ab.node_id FROM sel_arg_blocks ab
                  JOIN sel_class_names cn ON cn.parent_id = ab.parent_id
                                         AND (cn.name IN ('nth-child', 'nth-of-type')
                                              OR list_contains(ast_selector_doc_order_names(), cn.name))))
              -- Pseudo-elements (::callers, ::parent-definition, ...) are legitimate
              -- post-match transforms; keep them out of the stray check even if a
              -- future parse shape puts them beside sel_root_raw.
              AND NOT EXISTS (
                  SELECT 1 FROM sel_pseudo_elements pe
                  WHERE n.node_id >= pe.node_id
                    AND n.node_id <= pe.node_id + pe.descendant_count
              )
        ),
        -- Selector lists (#330). "A, B" parses as ONE `selectors` node whose
        -- children are the items, separated by `,` tokens; a single selector has
        -- no `selectors` node at all, so none of this applies to it. The typed
        -- views and the simple_* filters above gather every item into one
        -- compound filter, which is why a list used to ask for nodes matching ALL
        -- items and silently returned 0 rows.
        --
        -- A list is answered by its own matched_base arm (sel_type = 'selectors'),
        -- one filter row per item, a node matching if ANY item matches. Only
        -- plain type / .class / #id compounds are supported as items; any other
        -- item raises rather than returning a partial answer. A comma inside
        -- pseudo-class arguments (":not(A, B)") has `arguments` as its parent, not
        -- `selectors`, so it is not a list here. `sel_nodes_flat` references `sel`
        -- once (planner-bug workaround, see the typed views at the top).
        list_items AS (
            SELECT c.node_id AS item_id, c.name AS item_text, c.descendant_count
            FROM sel_nodes_flat c
            JOIN sel_nodes_flat s ON c.parent_id = s.node_id AND s.type = 'selectors'
            WHERE c.type <> ','
        ),
        -- Per item, the same three filters a single selector uses: its type
        -- (tag_name), its #id and its first .class, in node order; plus whether
        -- the item holds anything else.
        list_filters AS (
            SELECT i.item_id, i.item_text,
                   arg_min(n.name, n.node_id) FILTER (WHERE n.type = 'tag_name') AS type_filter,
                   arg_min(n.name, n.node_id) FILTER (WHERE n.type = 'id_name') AS name_filter,
                   arg_min(n.name, n.node_id) FILTER (WHERE n.type = 'class_name') AS class_filter,
                   bool_or(n.type NOT IN ('tag_name', 'identifier', 'class_selector', 'class_name',
                                          'id_selector', 'id_name', '.', '#')) AS unsupported
            FROM list_items i
            JOIN sel_nodes_flat n
              ON n.node_id >= i.item_id
             AND n.node_id <= i.item_id + i.descendant_count
            GROUP BY i.item_id, i.item_text
        ),
        selector_list_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM list_filters WHERE unsupported)
                THEN (format(
                    'ast_select: a selector list ("A, B") may only hold type, .class and '
                    '#id items, and "{}" is not one (issue #330). Run that item in its '
                    'own ast_select call and combine the results with UNION.',
                    (SELECT item_text FROM list_filters WHERE unsupported ORDER BY item_id LIMIT 1)))
            END AS msg
        ),
        parse_completeness_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM sel_uncovered)
                THEN (format(
                    'ast_select: malformed selector — the parse does not cover the '
                    'whole selector text (unclosed bracket, stray token, or unknown '
                    'construct) near "{}". Check brackets, quotes, and pseudo-class '
                    'syntax.',
                    (SELECT peek FROM sel_uncovered ORDER BY node_id LIMIT 1)))
            END AS msg
        ),

        -- The ONE raising site for every "can't answer" guard (#258).
        --
        -- Each *_validation CTE above computes a message, or NULL, and raises
        -- nothing itself. They used to call error() themselves and were folded
        -- into one AND. SQL gives no operand order for AND, so for a selector
        -- that two guards match, either message was a legal result: the
        -- planner chose, and malformed_selectors.test once failed on mingw for
        -- that reason. COALESCE picks by POSITION, so the order below is the
        -- contract, whatever order the operands are evaluated in.
        --
        -- Precedence, most fundamental first:
        --   1. parse completeness: the parse does not cover the text, so no
        --      later guard is reading what the user wrote.
        --   2. vocabulary: a name the engine does not know.
        --   3. structure: a combinator chain, a list item, :not() / :has()
        --      contents the engine cannot honour.
        --   4. argument shape: an argument the pseudo-class cannot read.
        --   5. the source data: the guard depends on the table, not the selector.
        -- Inside a group, the more specific message comes first (:scope has its
        -- own text, so it beats "unknown pseudo-class").
        -- Pinned by test/sql/bugs/258_guard_precedence.test.
        selector_guard AS (
            SELECT CASE WHEN m IS NOT NULL THEN error(m) ELSE true END AS ok
            FROM (SELECT COALESCE(
                -- 1. parse completeness
                (SELECT msg FROM parse_completeness_validation),
                -- 2. vocabulary
                (SELECT msg FROM retired_scope_validation),
                (SELECT msg FROM pseudo_class_validation),
                (SELECT msg FROM pseudo_element_validation),
                (SELECT msg FROM attr_filter_validation),
                (SELECT msg FROM semantic_class_validation),
                -- 3. structure
                (SELECT msg FROM combinator_validation),
                (SELECT msg FROM selector_list_validation),
                (SELECT msg FROM not_args_validation),
                (SELECT msg FROM has_args_validation),
                -- 4. argument shape
                (SELECT msg FROM zero_arity_validation),
                (SELECT msg FROM name_arg_validation),
                (SELECT msg FROM scope_arg_validation),
                (SELECT msg FROM nth_child_validation),
                -- 5. the source data
                (SELECT msg FROM peek_filter_validation),
                (SELECT msg FROM call_name_binding_validation)) AS m)
        ),

        -- Precompute selector properties as scalars.
        -- validations_ok carries ALL "can't answer" guards (#89), through
        -- selector_guard, into the one-row
        -- CTE that every matched_base branch cross-joins. This is deliberate:
        -- the guards must fire even when the branch's row filters match ZERO
        -- rows (the guarded situations — e.g. `.call#foo` over unnamed call
        -- nodes — produce exactly that empty base). A join build side is
        -- materialized regardless of probe cardinality, so error() here cannot
        -- be skipped; a filter in matched_raw's WHERE would never be evaluated
        -- over an already-empty base.
        sel_props AS (
            SELECT
                (SELECT type FROM root_type) as sel_type,
                (SELECT type_filter FROM simple_type) as type_filter,
                (SELECT type_filter || '_%' FROM simple_type) as type_filter_like,
                (SELECT name_filter FROM simple_id) as name_filter,
                (SELECT class_filter FROM simple_class) as class_filter,
                (SELECT left_type FROM combinator_parts) as left_type,
                (SELECT left_type || '_%' FROM combinator_parts) as left_type_like,
                (SELECT right_type FROM combinator_parts) as right_type,
                (SELECT right_type || '_%' FROM combinator_parts) as right_type_like,
                (SELECT left_class FROM combinator_parts) as left_class,
                (SELECT left_id FROM combinator_parts) as left_id,
                (SELECT right_class FROM combinator_parts) as right_class,
                (SELECT right_id FROM combinator_parts) as right_id,
                (SELECT ok FROM selector_guard) as validations_ok,
                -- #359: with :nth-in-doc, the combinator arms keep the rows
                -- that fail the combinator, flagged, so the count sees them.
                EXISTS (SELECT 1 FROM pseudo_classes
                        WHERE list_contains(ast_selector_nth_in_doc_names(), pseudo_name)) as has_nth_in_doc
        ),

    -- Dispatch by sel_type using UNION ALL instead of a single CASE.
    -- DuckDB's optimizer decorrelates EXISTS subqueries into always-on hash
    -- joins, so combinator branches embedded inside CASE would execute even
    -- for non-combinator selectors — a 20s+ penalty on large codebases.
    -- UNION ALL with `sp.sel_type = 'X'` equality lets the optimizer prune
    -- unused branches to zero-row inputs, skipping the decorrelated joins.
    --
    -- All three simple filters (type_filter / name_filter / class_filter)
    -- apply consistently to every compound selector root so that e.g.
    -- `.func#name`, `type[attr=val]` match on ALL components, not just the
    -- one that happens to parent the others.
    -- __comb_ok: the row passes the combinator. Always true outside the
    -- combinator arms; false only for rows kept for :nth-in-doc (#359).
    matched_base AS (
        -- Simple/compound selectors (non-combinator roots).
        -- Bare type matching: `if` matches `if` and `if_statement`, `if_clause`, etc.
        SELECT a.*, true AS __comb_ok
        FROM ast a, sel_props sp
        WHERE sp.validations_ok
          AND sp.sel_type IN ('tag_name', 'id_selector', 'class_selector',
                              'attribute_selector', 'pseudo_class_selector')
          AND (sp.type_filter IS NULL OR a.type = sp.type_filter)
          AND (sp.name_filter IS NULL OR a.name = sp.name_filter)
          AND (sp.class_filter IS NULL
               OR (is_semantic_type(a.semantic_type, UPPER(sp.class_filter))
                   AND NOT is_syntax_only(a.flags)
                   -- Skip constituents (a string's content, an import's specifier,
                   -- a function's declarator): the enclosing construct is matched
                   -- instead, so a class selects each construct once (#139).
                   AND NOT is_constituent(a.flags)))
          -- Parent dedup (#131): `a + b` is one operation, but both the binary
          -- expression and its `+` token carry the class. An operator token is
          -- dropped when its parent matches the same selector, so the expression
          -- stands for the operation. A token is a leaf whose type is its own text
          -- (or JavaScript's `optional_chain`, a named node that holds `?.`;
          -- TypeScript gives it a child, so it is not a leaf there).
          -- Python `a < b < c` is ONE comparison_operator with two `<` tokens: when
          -- the parent holds more than one matching token, the tokens stay and the
          -- parent is dropped, so each comparison is counted once.
          AND NOT (sp.class_filter IS NOT NULL
                   AND ((((a.descendant_count = 0 AND a.type = a.peek) OR a.type = 'optional_chain')
                        AND EXISTS (
                            SELECT 1 FROM ast par
                            WHERE par.file_path = a.file_path
                              AND par.node_id = a.parent_id
                              AND (sp.type_filter IS NULL OR par.type = sp.type_filter) AND (sp.name_filter IS NULL OR par.name = sp.name_filter) AND is_semantic_type(par.semantic_type, UPPER(sp.class_filter)) AND NOT is_syntax_only(par.flags) AND NOT is_constituent(par.flags)
                              AND NOT EXISTS (
                                  SELECT 1 FROM ast t
                                  WHERE t.file_path = a.file_path
                                    AND t.parent_id = a.parent_id
                                    AND t.node_id <> a.node_id
                                    AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                    AND (sp.type_filter IS NULL OR t.type = sp.type_filter) AND (sp.name_filter IS NULL OR t.name = sp.name_filter) AND is_semantic_type(t.semantic_type, UPPER(sp.class_filter)) AND NOT is_syntax_only(t.flags) AND NOT is_constituent(t.flags))))
                        OR (a.descendant_count > 0
                            AND (SELECT count(*) FROM ast t
                                 WHERE t.file_path = a.file_path
                                   AND t.parent_id = a.node_id
                                   AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                   AND (sp.type_filter IS NULL OR t.type = sp.type_filter) AND (sp.name_filter IS NULL OR t.name = sp.name_filter) AND is_semantic_type(t.semantic_type, UPPER(sp.class_filter)) AND NOT is_syntax_only(t.flags) AND NOT is_constituent(t.flags)) > 1)))

        UNION ALL

        -- Selector list: "A, B" (#330). A node matches if ANY item's filters
        -- match it, with the same per-filter rules as the simple arm above. The
        -- IN semi-join returns each node once however many items it matches, and
        -- planned ~0.25 s cheaper per call than a correlated EXISTS (measured).
        SELECT a.*, true AS __comb_ok
        FROM ast a, sel_props sp
        WHERE sp.validations_ok
          AND sp.sel_type = 'selectors'
          AND (a.file_path, a.node_id) IN (
              SELECT a2.file_path, a2.node_id FROM ast a2, list_filters f
              WHERE (f.type_filter IS NULL OR a2.type = f.type_filter)
                AND (f.name_filter IS NULL OR a2.name = f.name_filter)
                AND (f.class_filter IS NULL
                     OR (is_semantic_type(a2.semantic_type, UPPER(f.class_filter))
                         AND NOT is_syntax_only(a2.flags)
                         AND NOT is_constituent(a2.flags))))
          -- Parent dedup (#131), per item: the same rule as the simple arm, applied
          -- to the item that the token (or the parent) matched.
          AND NOT (EXISTS (
                       SELECT 1 FROM list_filters f
                       WHERE f.class_filter IS NOT NULL
                         AND (f.type_filter IS NULL OR a.type = f.type_filter) AND (f.name_filter IS NULL OR a.name = f.name_filter) AND is_semantic_type(a.semantic_type, UPPER(f.class_filter)) AND NOT is_syntax_only(a.flags) AND NOT is_constituent(a.flags)
                         AND ((((a.descendant_count = 0 AND a.type = a.peek) OR a.type = 'optional_chain')
                              AND EXISTS (
                                  SELECT 1 FROM ast par
                                  WHERE par.file_path = a.file_path
                                    AND par.node_id = a.parent_id
                                    AND (f.type_filter IS NULL OR par.type = f.type_filter) AND (f.name_filter IS NULL OR par.name = f.name_filter) AND is_semantic_type(par.semantic_type, UPPER(f.class_filter)) AND NOT is_syntax_only(par.flags) AND NOT is_constituent(par.flags)
                                    AND NOT EXISTS (
                                        SELECT 1 FROM ast t
                                        WHERE t.file_path = a.file_path
                                          AND t.parent_id = a.parent_id
                                          AND t.node_id <> a.node_id
                                          AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                          AND (f.type_filter IS NULL OR t.type = f.type_filter) AND (f.name_filter IS NULL OR t.name = f.name_filter) AND is_semantic_type(t.semantic_type, UPPER(f.class_filter)) AND NOT is_syntax_only(t.flags) AND NOT is_constituent(t.flags))))
                              OR (a.descendant_count > 0
                                  AND (SELECT count(*) FROM ast t
                                       WHERE t.file_path = a.file_path
                                         AND t.parent_id = a.node_id
                                         AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                         AND (f.type_filter IS NULL OR t.type = f.type_filter) AND (f.name_filter IS NULL OR t.name = f.name_filter) AND is_semantic_type(t.semantic_type, UPPER(f.class_filter)) AND NOT is_syntax_only(t.flags) AND NOT is_constituent(t.flags)) > 1))))

        UNION ALL

        -- Descendant combinator: A B
        SELECT * FROM (
            SELECT a.*, EXISTS (
                SELECT 1 FROM ast anc
                WHERE anc.file_path = a.file_path
                  AND a.node_id > anc.node_id
                  AND a.node_id <= anc.node_id + anc.descendant_count
                  AND (sp.left_type IS NULL OR anc.type = sp.left_type)
                  AND (sp.left_class IS NULL
                       OR (is_semantic_type(anc.semantic_type, UPPER(sp.left_class))
                           AND NOT is_syntax_only(anc.flags)))
                  AND (sp.left_id IS NULL OR anc.name = sp.left_id)
            ) AS __comb_ok
            FROM ast a, sel_props sp
            WHERE sp.validations_ok
              AND sp.sel_type = 'descendant_selector'
              AND (sp.right_type IS NULL OR a.type = sp.right_type)
              AND (sp.right_class IS NULL
                   OR (is_semantic_type(a.semantic_type, UPPER(sp.right_class))
                       AND NOT is_syntax_only(a.flags)))
              AND (sp.right_id IS NULL OR a.name = sp.right_id)
              -- Parent dedup (#131), as in the simple arm, on the right-hand compound.
              -- The parent need not satisfy the combinator: the token is the same
              -- operation as the parent, which is in the result if it does.
              AND NOT (sp.right_class IS NOT NULL
                       AND ((((a.descendant_count = 0 AND a.type = a.peek) OR a.type = 'optional_chain')
                            AND EXISTS (
                                SELECT 1 FROM ast par
                                WHERE par.file_path = a.file_path
                                  AND par.node_id = a.parent_id
                                  AND (sp.right_type IS NULL OR par.type = sp.right_type) AND (sp.right_id IS NULL OR par.name = sp.right_id) AND is_semantic_type(par.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(par.flags)
                                  AND NOT EXISTS (
                                      SELECT 1 FROM ast t
                                      WHERE t.file_path = a.file_path
                                        AND t.parent_id = a.parent_id
                                        AND t.node_id <> a.node_id
                                        AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                        AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags))))
                            OR (a.descendant_count > 0
                                AND (SELECT count(*) FROM ast t
                                     WHERE t.file_path = a.file_path
                                       AND t.parent_id = a.node_id
                                       AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                       AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags)) > 1)))
        ) WHERE __comb_ok OR (SELECT has_nth_in_doc FROM sel_props)

        UNION ALL

        -- Child combinator: A > B
        SELECT * FROM (
            SELECT a.*, EXISTS (
                SELECT 1 FROM ast par
                -- node_id is only unique within a file. Without the file_path
                -- guard, over a multi-file source a node's parent_id matched
                -- another file's node of the same id -- a method under a block
                -- in one file "was a direct child" of a class in another.
                WHERE par.file_path = a.file_path
                  AND par.node_id = a.parent_id
                  AND (sp.left_type IS NULL OR par.type = sp.left_type)
                  AND (sp.left_class IS NULL
                       OR (is_semantic_type(par.semantic_type, UPPER(sp.left_class))
                           AND NOT is_syntax_only(par.flags)))
                  AND (sp.left_id IS NULL OR par.name = sp.left_id)
            ) AS __comb_ok
            FROM ast a, sel_props sp
            WHERE sp.validations_ok
              AND sp.sel_type = 'child_selector'
              AND (sp.right_type IS NULL OR a.type = sp.right_type)
              AND (sp.right_class IS NULL
                   OR (is_semantic_type(a.semantic_type, UPPER(sp.right_class))
                       AND NOT is_syntax_only(a.flags)))
              AND (sp.right_id IS NULL OR a.name = sp.right_id)
              -- Parent dedup (#131), as in the simple arm, on the right-hand compound.
              -- The parent need not satisfy the combinator: the token is the same
              -- operation as the parent, which is in the result if it does.
              AND NOT (sp.right_class IS NOT NULL
                       AND ((((a.descendant_count = 0 AND a.type = a.peek) OR a.type = 'optional_chain')
                            AND EXISTS (
                                SELECT 1 FROM ast par
                                WHERE par.file_path = a.file_path
                                  AND par.node_id = a.parent_id
                                  AND (sp.right_type IS NULL OR par.type = sp.right_type) AND (sp.right_id IS NULL OR par.name = sp.right_id) AND is_semantic_type(par.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(par.flags)
                                  AND NOT EXISTS (
                                      SELECT 1 FROM ast t
                                      WHERE t.file_path = a.file_path
                                        AND t.parent_id = a.parent_id
                                        AND t.node_id <> a.node_id
                                        AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                        AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags))))
                            OR (a.descendant_count > 0
                                AND (SELECT count(*) FROM ast t
                                     WHERE t.file_path = a.file_path
                                       AND t.parent_id = a.node_id
                                       AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                       AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags)) > 1)))
        ) WHERE __comb_ok OR (SELECT has_nth_in_doc FROM sel_props)

        UNION ALL

        -- General sibling: A ~ B
        SELECT * FROM (
            SELECT a.*, EXISTS (
                SELECT 1 FROM ast sib
                WHERE sib.file_path = a.file_path
                  AND sib.parent_id = a.parent_id
                  AND sib.sibling_index < a.sibling_index
                  AND (sp.left_type IS NULL OR sib.type = sp.left_type)
                  AND (sp.left_class IS NULL
                       OR (is_semantic_type(sib.semantic_type, UPPER(sp.left_class))
                           AND NOT is_syntax_only(sib.flags)))
                  AND (sp.left_id IS NULL OR sib.name = sp.left_id)
            ) AS __comb_ok
            FROM ast a, sel_props sp
            WHERE sp.validations_ok
              AND sp.sel_type = 'sibling_selector'
              AND (sp.right_type IS NULL OR a.type = sp.right_type)
              AND (sp.right_class IS NULL
                   OR (is_semantic_type(a.semantic_type, UPPER(sp.right_class))
                       AND NOT is_syntax_only(a.flags)))
              AND (sp.right_id IS NULL OR a.name = sp.right_id)
              -- Parent dedup (#131), as in the simple arm, on the right-hand compound.
              -- The parent need not satisfy the combinator: the token is the same
              -- operation as the parent, which is in the result if it does.
              AND NOT (sp.right_class IS NOT NULL
                       AND ((((a.descendant_count = 0 AND a.type = a.peek) OR a.type = 'optional_chain')
                            AND EXISTS (
                                SELECT 1 FROM ast par
                                WHERE par.file_path = a.file_path
                                  AND par.node_id = a.parent_id
                                  AND (sp.right_type IS NULL OR par.type = sp.right_type) AND (sp.right_id IS NULL OR par.name = sp.right_id) AND is_semantic_type(par.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(par.flags)
                                  AND NOT EXISTS (
                                      SELECT 1 FROM ast t
                                      WHERE t.file_path = a.file_path
                                        AND t.parent_id = a.parent_id
                                        AND t.node_id <> a.node_id
                                        AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                        AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags))))
                            OR (a.descendant_count > 0
                                AND (SELECT count(*) FROM ast t
                                     WHERE t.file_path = a.file_path
                                       AND t.parent_id = a.node_id
                                       AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                       AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags)) > 1)))
        ) WHERE __comb_ok OR (SELECT has_nth_in_doc FROM sel_props)

        UNION ALL

        -- Adjacent sibling: A + B — B's nearest MEANINGFUL preceding sibling matches A.
        -- "Meaningful" skips syntax-only tokens (commas, semicolons, brackets) and
        -- constituents, so `identifier + identifier` over `a, b, c` matches instead of
        -- seeing the comma as the adjacent node (#141). Raw sibling_index-1 was the bug.
        SELECT * FROM (
            SELECT a.*, EXISTS (
                SELECT 1 FROM ast adj
                WHERE adj.file_path = a.file_path
                  AND adj.parent_id = a.parent_id
                  AND adj.sibling_index < a.sibling_index
                  AND NOT is_syntax_only(adj.flags)
                  AND NOT is_constituent(adj.flags)
                  -- the nearest meaningful sibling before `a`
                  AND adj.sibling_index = (
                      SELECT max(s2.sibling_index) FROM ast s2
                      WHERE s2.file_path = a.file_path
                        AND s2.parent_id = a.parent_id
                        AND s2.sibling_index < a.sibling_index
                        AND NOT is_syntax_only(s2.flags)
                        AND NOT is_constituent(s2.flags))
                  AND (sp.left_type IS NULL OR adj.type = sp.left_type)
                  AND (sp.left_class IS NULL
                       OR (is_semantic_type(adj.semantic_type, UPPER(sp.left_class))
                           AND NOT is_syntax_only(adj.flags)))
                  AND (sp.left_id IS NULL OR adj.name = sp.left_id)
            ) AS __comb_ok
            FROM ast a, sel_props sp
            WHERE sp.validations_ok
              AND sp.sel_type = 'adjacent_sibling_selector'
              AND (sp.right_type IS NULL OR a.type = sp.right_type)
              AND (sp.right_class IS NULL
                   OR (is_semantic_type(a.semantic_type, UPPER(sp.right_class))
                       AND NOT is_syntax_only(a.flags)))
              AND (sp.right_id IS NULL OR a.name = sp.right_id)
              -- Parent dedup (#131), as in the simple arm, on the right-hand compound.
              -- The parent need not satisfy the combinator: the token is the same
              -- operation as the parent, which is in the result if it does.
              AND NOT (sp.right_class IS NOT NULL
                       AND ((((a.descendant_count = 0 AND a.type = a.peek) OR a.type = 'optional_chain')
                            AND EXISTS (
                                SELECT 1 FROM ast par
                                WHERE par.file_path = a.file_path
                                  AND par.node_id = a.parent_id
                                  AND (sp.right_type IS NULL OR par.type = sp.right_type) AND (sp.right_id IS NULL OR par.name = sp.right_id) AND is_semantic_type(par.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(par.flags)
                                  AND NOT EXISTS (
                                      SELECT 1 FROM ast t
                                      WHERE t.file_path = a.file_path
                                        AND t.parent_id = a.parent_id
                                        AND t.node_id <> a.node_id
                                        AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                        AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags))))
                            OR (a.descendant_count > 0
                                AND (SELECT count(*) FROM ast t
                                     WHERE t.file_path = a.file_path
                                       AND t.parent_id = a.node_id
                                       AND ((t.descendant_count = 0 AND t.type = t.peek) OR t.type = 'optional_chain')
                                       AND (sp.right_type IS NULL OR t.type = sp.right_type) AND (sp.right_id IS NULL OR t.name = sp.right_id) AND is_semantic_type(t.semantic_type, UPPER(sp.right_class)) AND NOT is_syntax_only(t.flags)) > 1)))
        ) WHERE __comb_ok OR (SELECT has_nth_in_doc FROM sel_props)
    ),

    -- Apply :has / :not / attribute / pseudo-class filters to the base matches.
    matched_raw AS (
    SELECT a.*
    FROM matched_base a
    -- :has() filters (for simple/compound selectors)
    -- Each :has() (has_id) must hold; within one, ANY of its items may match.
    WHERE NOT EXISTS (
        SELECT 1 FROM (SELECT DISTINCT has_id FROM has_conditions) hh
        WHERE NOT EXISTS (
            SELECT 1 FROM has_conditions h, ast d
            WHERE h.has_id = hh.has_id
              AND d.file_path = a.file_path
              AND d.node_id > a.node_id
              AND d.node_id <= a.node_id + a.descendant_count
              AND (h.has_type IS NULL OR d.type = h.has_type)
              AND (h.has_name IS NULL OR d.name = h.has_name)
              -- A .class has-target means a CONSTRUCT, so skip syntax-only tokens
              -- (the `def` keyword shares DEFINITION_FUNCTION) and constituents
              -- (string content, import specifiers) — same as the standalone
              -- .class arm. Explicit :has(type)/:has(#name) are NOT filtered, so
              -- :has(def) or :has(string_content) still work. (#133)
              AND (h.has_class IS NULL
                   OR (is_semantic_type(d.semantic_type, UPPER(h.has_class))
                       AND NOT is_syntax_only(d.flags)
                       AND NOT is_constituent(d.flags)))
        )
    )
    -- :not(A, B) with plain type / .class / #id items (#330). An anti-join on the
    -- node key, not a correlated NOT EXISTS: the EXISTS form planned ~0.38 s
    -- slower per call, for every selector (measured).
    AND (a.file_path, a.node_id) NOT IN (
        SELECT x.file_path, x.node_id
        FROM ast x, not_simple_conditions ns
        WHERE (ns.type_filter IS NULL OR x.type = ns.type_filter)
          AND (ns.name_filter IS NULL OR x.name = ns.name_filter)
          AND (ns.class_filter IS NULL
               OR (is_semantic_type(x.semantic_type, UPPER(ns.class_filter))
                   AND NOT is_syntax_only(x.flags)
                   AND NOT is_constituent(x.flags)))
    )
    -- :not(:has()) filters
    AND NOT EXISTS (
        SELECT 1 FROM not_has_conditions nh
        WHERE EXISTS (
            SELECT 1 FROM ast d
            WHERE d.file_path = a.file_path
              AND d.node_id > a.node_id
              AND d.node_id <= a.node_id + a.descendant_count
              AND (nh.not_has_type IS NULL OR d.type = nh.not_has_type)
              AND (nh.not_has_name IS NULL OR d.name = nh.not_has_name)
              -- Same construct-only rule as :has (#133): a .class not-has-target
              -- ignores syntax-only tokens and constituents, so
              -- .fn:not(:has(.fn)) is "no NESTED function", not "no def token".
              AND (nh.not_has_class IS NULL
                   OR (is_semantic_type(d.semantic_type, UPPER(nh.not_has_class))
                       AND NOT is_syntax_only(d.flags)
                       AND NOT is_constituent(d.flags)))
        )
    )
    -- [attr op value] filters — supports native extraction columns and CSS operators
    -- The CASE is wrapped in COALESCE(..., false): when the attribute column is
    -- NULL (e.g. peek on a table parsed with peek := 'none', or a NULL
    -- signature_type) the comparison yields NULL, and without the COALESCE the
    -- NOT EXISTS would treat that as "condition satisfied" — making the filter
    -- match EVERYTHING (issue #81). NULL attribute values must match NOTHING.
    AND NOT EXISTS (
        SELECT 1 FROM attr_conditions ac
        WHERE NOT COALESCE(CASE
            -- Core columns
            WHEN ac.attr_name = 'name' THEN
                CASE ac.attr_op WHEN '*=' THEN a.name LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '^=' THEN a.name LIKE ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '$=' THEN a.name LIKE '%' || ac.attr_value_esc ESCAPE '\'
                                ELSE a.name = ac.attr_value END
            WHEN ac.attr_name = 'type' THEN
                CASE ac.attr_op WHEN '*=' THEN a.type LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '^=' THEN a.type LIKE ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '$=' THEN a.type LIKE '%' || ac.attr_value_esc ESCAPE '\'
                                ELSE a.type = ac.attr_value END
            WHEN ac.attr_name = 'language' THEN a.language = ac.attr_value
            -- [semantic=X] matches the SAME node set as the class `.X` (#243).
            -- docs/reference/semantic-classes.md says any semantic type name is a
            -- valid class, so `.OPERATOR_LOGICAL` and `[semantic=OPERATOR_LOGICAL]`
            -- are two documented spellings of one query; they must not disagree.
            -- Without these two predicates they did: on `local ok = a and b or not c`
            -- the class returned 0 and the attribute returned 3, the difference being
            -- lua's syntax-only `and`/`or`/`not` keyword tokens. Same guard the class
            -- filter uses above and the one #133 added to :has/:not.
            WHEN ac.attr_name = 'semantic' THEN
                is_semantic_type(a.semantic_type, UPPER(ac.attr_value))
                AND NOT is_syntax_only(a.flags)
                AND NOT is_constituent(a.flags)

            -- Native extraction: modifiers array
            WHEN ac.attr_name = 'modifier' THEN
                CASE ac.attr_op WHEN '*=' THEN list_contains(a.modifiers, ac.attr_value)
                                ELSE list_contains(a.modifiers, ac.attr_value) END

            -- Native extraction: annotations string
            WHEN ac.attr_name = 'annotation' THEN
                CASE ac.attr_op WHEN '*=' THEN a.annotations LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '^=' THEN a.annotations LIKE ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '$=' THEN a.annotations LIKE '%' || ac.attr_value_esc ESCAPE '\'
                                ELSE a.annotations = ac.attr_value END

            -- Native extraction: qualified_name. The column is a LIST<STRUCT>,
            -- so we render it to the legacy bracket string via
            -- ast_qualified_name_as_string() before applying text comparisons.
            -- Equality (=) also runs against the string form so selectors like
            -- [qualified=F[main]] stay human-writable.
            WHEN ac.attr_name = 'qualified' THEN
                CASE ac.attr_op
                    WHEN '*=' THEN ast_qualified_name_as_string(a.qualified_name) LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                    WHEN '^=' THEN ast_qualified_name_as_string(a.qualified_name) LIKE ac.attr_value_esc || '%' ESCAPE '\'
                    WHEN '$=' THEN ast_qualified_name_as_string(a.qualified_name) LIKE '%' || ac.attr_value_esc ESCAPE '\'
                    ELSE ast_qualified_name_as_string(a.qualified_name) = ac.attr_value
                END

            -- Native extraction: signature_type
            WHEN ac.attr_name = 'signature' THEN
                CASE ac.attr_op WHEN '*=' THEN a.signature_type LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '^=' THEN a.signature_type LIKE ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '$=' THEN a.signature_type LIKE '%' || ac.attr_value_esc ESCAPE '\'
                                ELSE a.signature_type = ac.attr_value END

            -- Native extraction: call receiver (the object a method is invoked on; #86).
            -- e.g. `con.execute(q)` -> receiver 'con'; `self.db.execute()` -> 'db'.
            -- NULL on bare calls / non-calls / ambiguous chained receivers, so (being
            -- NULL-definite via the enclosing COALESCE) those never match.
            WHEN ac.attr_name = 'receiver' THEN
                CASE ac.attr_op WHEN '*=' THEN a.receiver LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '^=' THEN a.receiver LIKE ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '$=' THEN a.receiver LIKE '%' || ac.attr_value_esc ESCAPE '\'
                                ELSE a.receiver = ac.attr_value END

            -- Native extraction: parameter count
            WHEN ac.attr_name = 'params' THEN
                len(a.parameters) = CAST(ac.attr_value AS INTEGER)

            -- Location: the file the node was read from (file_path as read_ast stored
            -- it -- relative or absolute as given, so $= is the portable form) and its
            -- start line. With #name they address a single node exactly, e.g. to turn
            -- a node back into a selector (ast_selector_for).
            WHEN ac.attr_name = 'file' THEN
                CASE ac.attr_op WHEN '*=' THEN a.file_path LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '^=' THEN a.file_path LIKE ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '$=' THEN a.file_path LIKE '%' || ac.attr_value_esc ESCAPE '\'
                                ELSE a.file_path = ac.attr_value END
            WHEN ac.attr_name = 'line' THEN
                a.start_line = CAST(ac.attr_value AS INTEGER)

            -- Peek (source text) content search
            WHEN ac.attr_name = 'peek' THEN
                CASE ac.attr_op WHEN '*=' THEN a.peek LIKE '%' || ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '^=' THEN a.peek LIKE ac.attr_value_esc || '%' ESCAPE '\'
                                WHEN '$=' THEN a.peek LIKE '%' || ac.attr_value_esc ESCAPE '\'
                                ELSE a.peek = ac.attr_value END

            ELSE false
        END, false)
    )
    -- NOTE: the "can't answer" validations (pseudo_class / peek / attribute /
    -- call-name binding) are evaluated in sel_props.validations_ok, which every
    -- matched_base branch checks. They must NOT live here: this WHERE clause is
    -- only evaluated for rows that survived matched_base, and the guarded
    -- failure modes produce an EMPTY base — a guard here would never fire.
    -- Additional pseudo-class filters
    -- Each pseudo-class in the selector must be satisfied.
    -- For non-negated pcs: satisfied iff CASE is true.
    -- For negated pcs (inside :not()): satisfied iff CASE is false.
    -- A pc is unsatisfied when (negated = CASE), so NOT EXISTS of that identifies nodes
    -- where every pc is satisfied.
    -- The CASE is wrapped in COALESCE(..., false): several arms yield NULL when
    -- their column is NULL (e.g. list_contains(NULL, 'async') for :async over a
    -- table without modifiers), and NULL = pc.negated filters the row out of the
    -- EXISTS — which would make the pseudo-class match EVERYTHING (issue #81,
    -- same defect as the attribute-filter site above). NULL pseudo-class
    -- evaluations must count as "not satisfied": :async over NULL modifiers
    -- matches nothing, :not(:async) matches the node.
    AND NOT EXISTS (
        SELECT 1 FROM pseudo_classes pc
        -- The arms marked pc_hits read whether this node is in that
        -- pseudo-class's precomputed hit set (pc_hits, above).
        LEFT JOIN pc_hits h
          ON h.pc_id = pc.pc_id AND h.file_path = a.file_path AND h.node_id = a.node_id
        -- #359: :Nth counts the rows that pass every other filter, so it is
        -- applied after this one, in `matched`, and skipped here.
        WHERE NOT list_contains(ast_selector_doc_order_names(), pc.pseudo_name)
          AND pc.negated = COALESCE(CASE pc.pseudo_name

            -- Standard CSS positional pseudo-classes
            WHEN 'first-child' THEN a.sibling_index = 0
            WHEN 'last-child' THEN h.pc_id IS NOT NULL  -- pc_hits
            -- #337: p = A*n + B for some n >= 0, where p = sibling_index + 1.
            -- (p - B) * A >= 0 is "n >= 0" without integer division.
            WHEN 'nth-child' THEN CASE WHEN pc.nth_a = 0 THEN a.sibling_index + 1 = pc.nth_b
                                       ELSE (a.sibling_index + 1 - pc.nth_b) % pc.nth_a = 0
                                            AND (a.sibling_index + 1 - pc.nth_b) * pc.nth_a >= 0 END
            -- #359: positions among siblings of the same type.
            WHEN 'nth-of-type' THEN h.pc_id IS NOT NULL    -- pc_hits
            WHEN 'first-of-type' THEN h.pc_id IS NOT NULL  -- pc_hits
            WHEN 'last-of-type' THEN h.pc_id IS NOT NULL   -- pc_hits
            WHEN 'empty' THEN a.children_count = 0
            WHEN 'root' THEN a.depth = 0

            -- :named — has a non-empty name
            WHEN 'named' THEN a.name IS NOT NULL AND a.name != ''

            -- :syntax — is a syntax-only token (keyword, punctuation)
            WHEN 'syntax' THEN is_syntax_only(a.flags)

            -- :definition / :reference / :declaration — NAME_ROLE flags
            WHEN 'definition' THEN is_name_definition(a.flags)
            WHEN 'reference' THEN is_name_reference(a.flags)
            WHEN 'declaration' THEN is_name_declaration(a.flags)

            -- Native extraction pseudo-classes (from modifiers/annotations)
            WHEN 'async' THEN list_contains(a.modifiers, 'async')
            WHEN 'static' THEN list_contains(a.modifiers, 'static')
            WHEN 'abstract' THEN list_contains(a.modifiers, 'abstract')
            WHEN 'const' THEN list_contains(a.modifiers, 'const') OR list_contains(a.modifiers, 'final')
            WHEN 'public' THEN list_contains(a.modifiers, 'public')
            WHEN 'private' THEN list_contains(a.modifiers, 'private')
            WHEN 'protected' THEN list_contains(a.modifiers, 'protected')
            WHEN 'decorated' THEN a.annotations IS NOT NULL AND a.annotations != ''
            WHEN 'typed' THEN a.signature_type IS NOT NULL AND a.signature_type != ''
            WHEN 'void' THEN a.signature_type IS NULL OR a.signature_type = '' OR a.signature_type = 'void' OR a.signature_type = 'None'
            WHEN 'variadic' THEN a.parameters::VARCHAR LIKE '%*%' OR a.parameters::VARCHAR LIKE '%...%'

            -- :calls(name) — this node is a function whose body DIRECTLY calls name.
            -- Direct/immediate (#146/#152): a call inside a nested lambda or function
            -- belongs to THAT inner scope, not to a. Bounded equi-join on the callee's
            -- precomputed scope.function — replaces the subtree range self-join that
            -- decorrelated into a huge intermediate on large tables (#164).
            --
            -- SEMANTICS: **direct, name-matched (NOT resolved)** — see 043.
            -- The containment edge (which function a call sits in) IS precise: it is
            -- scope.function, computed at parse time. What is NOT precise is `name`.
            -- `:calls(foo)` means "directly contains a call expression whose callee
            -- text is literally 'foo'" — it does NOT mean "calls the definition foo".
            -- No import is followed, no scope chain walked, no receiver considered, so
            -- a local `foo()`, an imported `foo()`, a shadowed `foo` and an unrelated
            -- `foo` from another module all match identically, and `obj.foo()` matches
            -- or not purely according to how the language adapter fills `name`.
            -- Precise resolution is the cross-module resolver (043 Part C); until it
            -- exists, read this as an over-approximation by name.
            WHEN 'calls' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :called-by(name) — this node's IMMEDIATE enclosing function is named name.
            -- Direct/immediate (#152, Teague's ruling 2026-09-16): a call inside a lambda
            -- inside F is called-by the LAMBDA, not F. Bounded equi-join on the node's
            -- precomputed scope.function — replaces the doubly-nested range subquery that
            -- blew up to a ~17.8M-row intermediate / OOM on a 78k-node table (#164).
            --
            -- SEMANTICS: **direct, name-matched (NOT resolved)** — see 043.
            -- The edge is precise (scope.function, parse-time), the ARGUMENT is not:
            -- `:called-by(foo)` means "the immediately enclosing function's `name`
            -- field is the string 'foo'", so every function spelled `foo` anywhere in
            -- the corpus satisfies it. Note the asymmetry with the direct ruling: an
            -- anonymous enclosing scope (a bare lambda) has no name, so a call inside
            -- one can never be :called-by(anything) even though it IS inside a function
            -- — use the bare zero-arg `:called-by` to mean "inside some function scope".
            WHEN 'called-by' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :is-called — this function definition is called somewhere in the file
            WHEN 'is-called' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :is-referenced — this definition is referenced somewhere
            WHEN 'is-referenced' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :exported — publicly visible outside file/module (IS_EXPORTED flag)
            WHEN 'exported' THEN is_exported(a.flags)

            -- :match("code") — the CURRENT node is the root of the parsed pattern.
            -- Strict: target type must equal pattern root type. Use ___ wildcard
            -- for any name. Unlike :contains, this never iterates descendants —
            -- it's a direct check on node `a`.
            WHEN 'match' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :contains("code") — some descendant of the current node is the
            -- root of the parsed pattern. Equivalent to :has(:match(...)).
            -- Iterates descendants in the DFS node array and runs the same
            -- contiguity check as :match at each candidate root.
            WHEN 'contains' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :is-scope — the node IS a scope boundary (was :scope, retired in #184).
            -- the reference element itself, never its descendants. Containment
            -- ("things inside a scope") is :in-scope, below. Same arg grammar:
            --   :is-scope                     any scope boundary
            --   :is-scope(function|class|module) a scope of that semantic kind
            --   :is-scope(.fn|.cls|.mod ...)  same, via any semantic-class alias
            --   :is-scope(<tree-sitter type>) a scope of that exact node type
            --   :is-scope(.fn#foo)            the scope boundary named foo
            -- NOTE (#184): the argument describes THIS node, so a semantic class
            -- combined with a different-kind argument is a contradiction and correctly
            -- yields 0 -- `.fn:is-scope(.class#Animal)` asks for a node that is both a
            -- function and the class Animal. For "functions INSIDE class Animal" use
            -- `.fn:in-scope(.class#Animal)`; to MAP a match to its scope use `::scope`.
            -- Measured anchors on the python fixture:
            --   .fn:is-scope                 94   (every function is a scope boundary)
            --   .fn:is-scope(.fn)            94   (argument honoured, same set)
            --   .class:is-scope(.class#Animal) 2  (the Animal classes themselves)
            --   .fn:is-scope(.class#Animal)   0   (contradiction, correctly empty)
            --   .fn:in-scope(.class#Animal)   5   (containment -- what you usually want)
            --   .call::scope                 90   (MAP: the scopes the calls are in)
            -- Alias -> kind resolution reuses is_semantic_type (so .func/.method,
            -- .struct/.trait, .namespace/.package all resolve). A .class that isn't
            -- function/class/module, and #name on the keyword form, are rejected in
            -- scope_arg_validation (Tier 2 / #145).
            WHEN 'is-scope' THEN
                is_scope(a.flags)
                AND (
                    (pc.pseudo_arg IS NULL AND pc.pseudo_arg_class IS NULL)
                    OR (( pc.pseudo_arg = 'function'
                          OR (pc.pseudo_arg_class IS NOT NULL
                              AND is_semantic_type(semantic_type_code('DEFINITION_FUNCTION'), UPPER(pc.pseudo_arg_class))))
                        AND is_semantic_type(a.semantic_type, 'FN'))
                    OR (( pc.pseudo_arg = 'class'
                          OR (pc.pseudo_arg_class IS NOT NULL
                              AND is_semantic_type(semantic_type_code('DEFINITION_CLASS'), UPPER(pc.pseudo_arg_class))))
                        AND is_semantic_type(a.semantic_type, 'CLASS'))
                    OR (( pc.pseudo_arg = 'module'
                          OR (pc.pseudo_arg_class IS NOT NULL
                              AND is_semantic_type(semantic_type_code('DEFINITION_MODULE'), UPPER(pc.pseudo_arg_class))))
                        AND is_semantic_type(a.semantic_type, 'MODULE'))
                    -- bare tree-sitter type: a scope of exactly this node type
                    OR (pc.pseudo_arg IS NOT NULL
                        AND pc.pseudo_arg NOT IN ('function', 'class', 'module')
                        AND a.type = pc.pseudo_arg)
                )
                AND (pc.pseudo_arg_name IS NULL OR a.name = pc.pseudo_arg_name)

            -- :in-scope — the node is CONTAINED WITHIN a scope (complement of
            -- :is-scope). function/class/module (and aliases) use the precomputed
            -- scope.* struct with an optional #name; a bare tree-sitter type walks
            -- to the nearest enclosing ancestor of that type.
            --   :in-scope(function)   inside any function scope
            --   :in-scope(.fn#foo)    inside the function named foo   (workhorse)
            --   :in-scope(<type>)     inside the nearest ancestor of that type
            WHEN 'in-scope' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :precedes(type) — this node comes before a sibling of the given type
            WHEN 'precedes' THEN h.pc_id IS NOT NULL  -- pc_hits

            -- :follows(type) — this node comes after a sibling of the given type
            WHEN 'follows' THEN h.pc_id IS NOT NULL  -- pc_hits

            ELSE ast_dispatch_predicate(
                format('ast_selector_predicate_{}', pc.pseudo_name),
                a,
                pc.pseudo_arg
            )
        END, false)
    )),

    -- =====================================================================
    -- Pseudo-element dispatch: navigate FROM matched nodes to related nodes
    -- =====================================================================

    -- The matched nodes (before pseudo-element transformation).
    -- #359: the document-order counts. A position p is kept when
    -- p = A*n + B (n >= 0), counted from 1 in node_id order (pre-order), per
    -- file; inside :not() those positions are removed. dense_rank, so a node
    -- that two matched_base arms both give counts once. Three steps:
    --   1. :nth-in-doc counts the rows that pass the compound's filters. Here
    --      the combinator has not been applied yet (see __comb_ok).
    --   2. The combinator check.
    --   3. :nth-seen / :Nth count the rows that are left.
    matched_in_doc AS (
        SELECT * EXCLUDE (__nth_pos)
        FROM (SELECT *, dense_rank() OVER (PARTITION BY file_path ORDER BY node_id) AS __nth_pos
              FROM matched_raw) r
        WHERE NOT EXISTS (
            SELECT 1 FROM pseudo_classes pc
            WHERE list_contains(ast_selector_nth_in_doc_names(), pc.pseudo_name)
              AND pc.negated = CASE WHEN pc.nth_a = 0 THEN r.__nth_pos = pc.nth_b
                                    ELSE (r.__nth_pos - pc.nth_b) % pc.nth_a = 0
                                         AND (r.__nth_pos - pc.nth_b) * pc.nth_a >= 0 END)
    ),
    matched AS (
        SELECT * EXCLUDE (__nth_pos)
        FROM (SELECT * EXCLUDE (__comb_ok),
                     dense_rank() OVER (PARTITION BY file_path ORDER BY node_id) AS __nth_pos
              FROM matched_in_doc WHERE __comb_ok) r
        WHERE NOT EXISTS (
            SELECT 1 FROM pseudo_classes pc
            WHERE list_contains(ast_selector_nth_seen_names(), pc.pseudo_name)
              AND pc.negated = CASE WHEN pc.nth_a = 0 THEN r.__nth_pos = pc.nth_b
                                    ELSE (r.__nth_pos - pc.nth_b) % pc.nth_a = 0
                                         AND (r.__nth_pos - pc.nth_b) * pc.nth_a >= 0 END)
    ),

    -- ::parent — the parent node
    pe_parent AS (
        SELECT p.* FROM matched m JOIN ast p
          ON p.node_id = m.parent_id AND p.file_path = m.file_path
    ),
    -- ::scope — the enclosing scope node
    pe_scope AS (
        SELECT s.* FROM matched m JOIN ast s
          ON s.node_id = m.scope.current AND s.file_path = m.file_path
    ),
    -- ::next-sibling — the next sibling
    pe_next AS (
        SELECT n.* FROM matched m JOIN ast n
          ON n.parent_id = m.parent_id AND n.file_path = m.file_path
          AND n.sibling_index = m.sibling_index + 1
    ),
    -- ::prev-sibling — the previous sibling
    pe_prev AS (
        SELECT p.* FROM matched m JOIN ast p
          ON p.parent_id = m.parent_id AND p.file_path = m.file_path
          AND p.sibling_index = m.sibling_index - 1
    ),
    -- ::callers — functions that call this function.
    -- Every call node carries scope.function (the node_id of its nearest
    -- enclosing function), precomputed at parse time. So "find the function
    -- that contains each call site" collapses from a range join + correlated
    -- NOT EXISTS into a plain hash join. Same semantics (immediate caller),
    -- ~1000x faster on large codebases.
    --
    -- SEMANTICS: **direct, name-matched (NOT resolved)** — see 043.
    -- This is the one call-graph selector whose EDGE is a name match, not just its
    -- argument: it is SEEDED off `matched` (small) and then finds call sites by
    -- `call_node.name = m.name`, scoped to the same file_path. So it answers "which
    -- functions contain a call expression spelled the same as this definition",
    -- which is an over-approximation of "which functions call this definition":
    -- two same-named definitions in one file collide, imports are not followed, and
    -- a method call `x.speak()` is attributed to every `speak` definition in that
    -- file. The join is bounded (seed-driven, equi-join on name then on
    -- scope.function) — the imprecision is semantic, not a scaling problem.
    -- Precise attribution needs the resolver (043 Part C).
    --
    -- Also note this is an INNER join to the calling function, so module-level call
    -- sites (no enclosing function) are DROPPED — use ::call-sites for those.
    pe_callers AS (
        SELECT DISTINCT caller_fn.* FROM matched m
        JOIN ast call_node ON call_node.file_path = m.file_path
          AND call_node.semantic_type = 'COMPUTATION_CALL'
          AND call_node.name = m.name
          AND call_node.node_id != m.node_id
        JOIN ast caller_fn
          ON caller_fn.node_id = call_node.scope.function
         AND caller_fn.file_path = call_node.file_path
    ),
    -- ::call-sites — the CALL EXPRESSIONS that invoke this function, regardless of
    -- where they sit. This is ::callers without the join to the calling function, and
    -- it exists because that join silently drops module-level calls: `main` is called
    -- from `if __name__ == '__main__': main()` in both fixtures, which has no enclosing
    -- function, so `.fn#main::callers` is 0 while main is demonstrably called twice.
    -- That answer is correct for "which FUNCTIONS call main" and useless for "where is
    -- main called", so the two questions now have two spellings rather than one.
    pe_call_sites AS (
        SELECT DISTINCT call_node.* FROM matched m
        JOIN ast call_node ON call_node.file_path = m.file_path
          AND call_node.semantic_type = 'COMPUTATION_CALL'
          AND call_node.name = m.name
          AND call_node.node_id != m.node_id
    ),
    -- ::callees — calls DIRECTLY inside this function (immediate scope). Made
    -- direct to match :calls and ::callers, which all resolve through
    -- scope.function now (Teague's 2026-09-16 ruling, #152/#164): a call inside a
    -- nested lambda or function belongs to THAT inner scope, not to m — its
    -- scope.function points to the inner function. Previously this was a subtree
    -- range scan (transitive, including nested calls), which left ::callees
    -- inconsistent with :calls. Equi-join on the callee's precomputed
    -- scope.function — also bounded, no per-node subtree scan.
    --
    -- SEMANTICS: **direct, name-matched (NOT resolved)** — see 043.
    -- Unlike ::callers, the EDGE here involves no name at all: it is a pure
    -- equi-join `callee.scope.function = m.node_id`, so "which calls sit directly
    -- in this function" is exact. What is unresolved is WHAT each returned call
    -- node refers to — the rows are call expressions carrying a `name` string that
    -- has not been bound to any definition. So ::callees is precise as
    -- "call sites directly inside this function" and name-matched only in the sense
    -- that consumers comparing those names to definitions get an approximation.
    pe_callees AS (
        SELECT DISTINCT callee.* FROM matched m
        JOIN ast callee ON callee.file_path = m.file_path
          AND callee.scope.function = m.node_id
          AND callee.semantic_type = 'COMPUTATION_CALL'
          AND callee.name IS NOT NULL AND callee.name != ''
    ),
    -- ::parent-definition — nearest ancestor that is a named definition
    pe_parent_def AS (
        SELECT DISTINCT def.* FROM matched m
        JOIN ast def ON def.file_path = m.file_path
          AND m.node_id > def.node_id
          AND m.node_id <= def.node_id + def.descendant_count
          AND is_name_definition(def.flags)
          AND def.name IS NOT NULL AND def.name != ''
          -- Nearest = deepest
          AND NOT EXISTS (
              SELECT 1 FROM ast closer
              WHERE closer.file_path = m.file_path
                AND m.node_id > closer.node_id
                AND m.node_id <= closer.node_id + closer.descendant_count
                AND is_name_definition(closer.flags)
                AND closer.name IS NOT NULL AND closer.name != ''
                AND closer.depth > def.depth
          )
    )

    -- Route to correct output based on pseudo-element (or return matched as-is).
    -- The outer projection restores the source's own type and name (see `ast`).
    SELECT * EXCLUDE (__src_type, __src_name)
             REPLACE (__src_type AS type, __src_name AS name)
    FROM (
    SELECT * FROM matched
    WHERE (SELECT element_name FROM pseudo_element) IS NULL
    UNION ALL
    SELECT * FROM pe_parent
    WHERE (SELECT element_name FROM pseudo_element) = 'parent'
    UNION ALL
    SELECT * FROM pe_parent_def
    WHERE (SELECT element_name FROM pseudo_element) = 'parent-definition'
    UNION ALL
    SELECT * FROM pe_scope
    WHERE (SELECT element_name FROM pseudo_element) = 'scope'
    UNION ALL
    SELECT * FROM pe_next
    WHERE (SELECT element_name FROM pseudo_element) = 'next-sibling'
    UNION ALL
    SELECT * FROM pe_prev
    WHERE (SELECT element_name FROM pseudo_element) IN ('prev-sibling', 'previous-sibling')
    UNION ALL
    SELECT * FROM pe_callers
    WHERE (SELECT element_name FROM pseudo_element) = 'callers'
    UNION ALL
    SELECT * FROM pe_callees
    WHERE (SELECT element_name FROM pseudo_element) = 'callees'
    UNION ALL
    SELECT * FROM pe_call_sites
    WHERE (SELECT element_name FROM pseudo_element) = 'call-sites'
    )
    ORDER BY file_path, node_id;


-- =============================================================================
-- ast_select: convenience wrapper that parses source files and then runs
-- the selector engine. For one-off queries this is the simplest API.
-- For repeated queries, use ast_select_from with a pre-parsed table.
-- =============================================================================
-- TODO(v2.0.0): slated for replacement by the C++ selector compiler.
-- tracker/features/043 records the reason: on the DuckDB 2.0 line the cost is
-- entirely in PLANNING this macro body (~52KB), not in executing it -- measured
-- ~24x per call and ~124x for EXPLAIN alone, and PREPARE does not amortise it
-- (tracker/bugs/040, upstream duckdb/duckdb#26036). A C++ implementation makes
-- the macro body, and therefore the regression, moot.
CREATE OR REPLACE MACRO ast_select(
    source,
    selector,
    language := NULL,
    peek := NULL
) AS TABLE
    -- Parse into a temp name, then delegate to ast_select_from.
    -- We use read_ast directly and wrap with ast_select_from via a CTE trick:
    -- DuckDB table macros can accept subqueries as table arguments.
    --
    -- peek is skipped by default (it is the expensive part of extraction) but is
    -- materialized when the selector uses a [peek...] attribute filter —
    -- attribute filters are NULL-definite, so with an unmaterialized peek those
    -- selectors would match nothing (issue #81). The probe matches the actual
    -- attribute-filter syntax ('[peek' — covers [peek=, [peek*=, [peek^=,
    -- [peek$=), not a bare 'peek' substring, so selectors like '#peek_handler'
    -- or ':has(#on_peek_update)' no longer trigger full-corpus peek extraction.
    -- Materialization uses peek := 'full' (not 'smart'): smart peek truncates to
    -- the first line capped at ~77 chars + '...', which silently blinds
    -- [peek*=/$=...] to anything past that window. The honest cost: full peek
    -- copies each node's complete source text, so every ancestor of a match
    -- carries a copy of the matched region (roughly O(file_size x tree_depth)
    -- extracted text per file) — paid only when the selector filters on peek.
    -- NOTE for ast_select_rules (currently WIP, duckdb/duckdb#21890): a
    -- column-valued selector cannot fold this CASE at bind time; if the lateral
    -- dispatch is revived, it should pre-parse with peek := 'full' and use
    -- ast_select_from directly instead of this wrapper.
    --
    -- peek := OVERRIDES everything above. It takes read_ast's own peek levels
    -- ('full', 'smart', 'none', 'none+schema', ...) and is forwarded verbatim,
    -- so an explicit level wins over the auto-materialization: a caller who
    -- passes peek := 'none+schema' and also filters on [peek...] gets the
    -- peek_filter_validation error with its re-parse hint, rather than having
    -- the argument silently overridden. Explicit beats implicit. The default,
    -- NULL, means "decide exactly as before", so no existing caller moves.
    --
    -- Why opt-in and not simply on, which is what #261 asked for: measured over
    -- src/*.cpp (27 files, 464 KB of source, 93,675 nodes), peek text totals
    -- 1.23 MB at 'smart' and 4.20 MB at 'full' -- 9x the source size -- while
    -- extraction TIME is not measurable above run-to-run noise (0.78-0.84 s at
    -- every level, interleaved so the noise has a control). The cost is memory,
    -- not time, it scales with the tree rather than the file, and it is the
    -- caller's to spend. Pinned by test/sql/bugs/261_ast_select_peek.test.
    WITH __ast_src AS (
        SELECT * FROM read_ast(source, language,
            peek := coalesce(peek,
                             CASE WHEN selector LIKE '%[peek%'
                                  THEN 'full' ELSE 'none+schema' END))
    )
    SELECT * FROM ast_select_from('__ast_src', selector);
