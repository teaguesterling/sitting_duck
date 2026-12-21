-- =============================================================================
-- Scope Resolution Macros
-- =============================================================================
--
-- Macros for scope-aware querying: exports, imports, and name resolution.
-- These use the scope STRUCT column from read_ast().
--
-- scope.current:  nearest enclosing scope's node_id (on every node)
-- scope.function: nearest enclosing function (on every node)
-- scope.class:    nearest enclosing class (on every node)
-- scope.module:   nearest enclosing module/namespace (on every node)
-- scope.stack:    LIST<STRUCT<id, kind SEMANTIC_TYPE>> of enclosing scopes,
--                 outermost first (on scope nodes only).
-- =============================================================================

-- =============================================================================
-- ast_exports: Module-level definitions visible outside the file
-- =============================================================================
--
-- Returns definitions at module scope (depth <= 2) that are not private.
-- For Python: excludes _ prefixed names.
-- For other languages: includes all top-level definitions (use :exported
-- pseudo-class or [modifier=public] for language-specific filtering).
--
-- Usage:
--   SELECT * FROM ast_exports('src/**/*.py');
--   SELECT name, type FROM ast_exports('src/*.go') WHERE name = upper(left(name, 1)) || right(name, -1);

CREATE OR REPLACE MACRO ast_exports(
    source,
    language := NULL
) AS TABLE
    SELECT *
    FROM read_ast(source, language)
    WHERE is_name_definition(flags)
      AND is_exported(flags)
      AND COALESCE(scope.current, 0) = 0
    ORDER BY file_path, start_line;


-- =============================================================================
-- ast_imports: Import statements with source module and imported names
-- =============================================================================
--
-- Extracts (file_path, source_module, imported_name) from import statements.
-- Uses semantic type EXTERNAL_IMPORT to work across languages.
--
-- Usage:
--   SELECT * FROM ast_imports('src/**/*.py');
--   SELECT source_module, imported_name FROM ast_imports('src/*.js');

CREATE OR REPLACE MACRO ast_imports(
    source,
    language := NULL
) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- Find top-level import nodes via semantic type.
        -- Filters:
        --   name != '' excludes structural wrappers (JS import_clause, Go import_declaration)
        --   parent NOT EXTERNAL_IMPORT excludes sub-import nodes (Python aliased_import,
        --     JS import_specifier) that also carry the semantic type from their parent
        import_nodes AS (
            SELECT a.node_id, a.name as source_module, a.type as import_type,
                   a.descendant_count, a.file_path, a.start_line
            FROM ast a
            LEFT JOIN ast p ON p.node_id = a.parent_id AND p.file_path = a.file_path
            WHERE a.semantic_type = 'EXTERNAL_IMPORT'
              AND NOT is_syntax_only(a.flags)
              AND a.descendant_count > 0
              AND a.name IS NOT NULL AND a.name != ''
              AND (p.semantic_type IS NULL OR p.semantic_type != 'EXTERNAL_IMPORT')
        ),
        -- Locate the 'import' keyword within each import node (split point)
        import_keywords AS (
            SELECT i.node_id as import_id, i.file_path,
                   MIN(a.node_id) as keyword_id
            FROM import_nodes i
            JOIN ast a ON a.parent_id = i.node_id
              AND a.file_path = i.file_path
              AND a.type IN ('import', 'use')
            GROUP BY i.node_id, i.file_path
        ),
        -- Case 1: from-imports (Python import_from_statement)
        -- Imported names are direct children after the 'import' keyword
        from_import_names AS (
            SELECT i.file_path, i.source_module, a.name as imported_name,
                   i.import_type, i.start_line
            FROM import_nodes i
            JOIN import_keywords k ON k.import_id = i.node_id
              AND k.file_path = i.file_path
            JOIN ast a ON a.parent_id = i.node_id
              AND a.file_path = i.file_path
              AND a.node_id > k.keyword_id
              AND a.type IN ('dotted_name', 'identifier')
              AND a.name IS NOT NULL AND a.name != ''
            WHERE i.import_type IN ('import_from_statement')
        ),
        -- Case 2: statement-imports with named specifiers (JS import { X } from 'Y',
        --         Python import X as Y, Go aliased import_spec)
        specifier_names AS (
            SELECT i.file_path, i.source_module, a.name as imported_name,
                   i.import_type, i.start_line
            FROM import_nodes i
            JOIN ast a ON a.node_id > i.node_id
              AND a.node_id <= i.node_id + i.descendant_count
              AND a.file_path = i.file_path
              AND a.type IN ('import_specifier', 'import_default_specifier',
                            'namespace_import', 'aliased_import',
                            'import_spec')
              AND a.name IS NOT NULL AND a.name != ''
            WHERE i.import_type NOT IN ('import_from_statement')
        ),
        -- Case 3: JS default imports (import React from 'react')
        -- The default name is an identifier direct child of import_clause
        js_default_names AS (
            SELECT i.file_path, i.source_module, a.name as imported_name,
                   i.import_type, i.start_line
            FROM import_nodes i
            JOIN ast clause ON clause.parent_id = i.node_id
              AND clause.file_path = i.file_path
              AND clause.type = 'import_clause'
            JOIN ast a ON a.parent_id = clause.node_id
              AND a.file_path = i.file_path
              AND a.type = 'identifier'
              AND a.name IS NOT NULL AND a.name != ''
            WHERE i.import_type NOT IN ('import_from_statement')
              AND NOT EXISTS (
                  SELECT 1 FROM specifier_names s
                  WHERE s.file_path = i.file_path AND s.start_line = i.start_line
              )
        ),
        -- Case 3b: Rust simple use (use std::collections::HashMap)
        -- The imported name is the last identifier child of the
        -- top-level scoped_identifier
        rust_use_names AS (
            SELECT i.file_path, i.source_module, a.name as imported_name,
                   i.import_type, i.start_line
            FROM import_nodes i
            JOIN ast sc ON sc.parent_id = i.node_id
              AND sc.file_path = i.file_path
              AND sc.type = 'scoped_identifier'
            JOIN ast a ON a.parent_id = sc.node_id
              AND a.file_path = i.file_path
              AND a.type = 'identifier'
              AND a.name IS NOT NULL AND a.name != ''
              AND a.node_id = (
                  SELECT MAX(a2.node_id) FROM ast a2
                  WHERE a2.parent_id = sc.node_id
                    AND a2.file_path = i.file_path
                    AND a2.type = 'identifier'
              )
            WHERE i.import_type NOT IN ('import_from_statement')
        ),
        -- Case 3c: Rust use_list imports (use std::io::{Read, Write})
        -- Identifiers inside use_list are the imported names
        use_list_names AS (
            SELECT i.file_path, i.source_module, a.name as imported_name,
                   i.import_type, i.start_line
            FROM import_nodes i
            JOIN ast ul ON ul.node_id > i.node_id
              AND ul.node_id <= i.node_id + i.descendant_count
              AND ul.file_path = i.file_path
              AND ul.type = 'use_list'
            JOIN ast a ON a.parent_id = ul.node_id
              AND a.file_path = i.file_path
              AND a.type = 'identifier'
              AND a.name IS NOT NULL AND a.name != ''
            WHERE i.import_type NOT IN ('import_from_statement')
        ),
        -- Case 4: Bare imports (Python import os, Go import "fmt", Rust use std::io)
        -- No separate imported name — the module itself is the import
        bare_import_names AS (
            SELECT i.file_path, i.source_module,
                   i.source_module as imported_name,
                   i.import_type, i.start_line
            FROM import_nodes i
            WHERE i.source_module IS NOT NULL AND i.source_module != ''
              AND NOT EXISTS (
                  SELECT 1 FROM from_import_names f
                  WHERE f.file_path = i.file_path AND f.start_line = i.start_line
              )
              AND NOT EXISTS (
                  SELECT 1 FROM specifier_names s
                  WHERE s.file_path = i.file_path AND s.start_line = i.start_line
              )
              AND NOT EXISTS (
                  SELECT 1 FROM js_default_names j
                  WHERE j.file_path = i.file_path AND j.start_line = i.start_line
              )
              AND NOT EXISTS (
                  SELECT 1 FROM rust_use_names r
                  WHERE r.file_path = i.file_path AND r.start_line = i.start_line
              )
              AND NOT EXISTS (
                  SELECT 1 FROM use_list_names u
                  WHERE u.file_path = i.file_path AND u.start_line = i.start_line
              )
        ),
        all_imports AS (
            SELECT * FROM from_import_names
            UNION ALL SELECT * FROM specifier_names
            UNION ALL SELECT * FROM js_default_names
            UNION ALL SELECT * FROM rust_use_names
            UNION ALL SELECT * FROM use_list_names
            UNION ALL SELECT * FROM bare_import_names
        )
    SELECT file_path, source_module, imported_name, import_type, start_line
    FROM all_imports
    ORDER BY file_path, start_line, imported_name;


-- =============================================================================
-- ast_import_aliases: one row per imported name, with the alias it is bound to
-- =============================================================================
--
-- Returns (file_path, line, language, module, imported_name, alias, form).
-- ast_imports drops or loses several alias forms (Rust `use a::b as c`, Python
-- `from m import p as q`, TS `import { b as c }`, Go `import ev "m"`); this macro
-- keeps them. alias is NULL when the import has none.
--
--   module         the path the name comes from (Rust `crate::events`, Go import
--                  path, TS/JS source string, Python module). NULL for a bare
--                  Rust `use foo`, and for a C++ alias of a type or namespace.
--   imported_name  the name taken from the module. NULL when the whole module is
--                  the import (Go `import "m"`, Python `import x`). `*` for a TS
--                  namespace import, `default` for a TS default import. For a C++
--                  `using A = T` or `namespace fs = ...` it is the target text.
--   alias          the local name; `.` for a Go dot import, `_` for a blank import.
--   form           use, use_as | import, import_alias | namespace, named, default |
--                  import, import_as, from, from_as | using, using_alias,
--                  namespace_alias
--
-- Rust nested use groups give the full module path (`use a::{b::{c as e, f}, g}` gives
-- (a::b, c, e), (a::b, f), (a, g)). `self` in a group names the group's own path:
-- `use a::{self, k}` gives (NULL, a) and (a, k); `use a::b::{self as m}` gives (a, b, m).
--
-- Not covered: Rust glob imports, `from m import *`, C++ `using namespace`,
-- `#include`, TS/JS re-exports (`export {x as y} from`, `export * from`), side-effect
-- `import './x'` and `require()`. `import type` rows look like value imports.
--
-- Usage:
--   SELECT * FROM ast_import_aliases('src/**/*.rs');
--   SELECT module, imported_name, alias FROM ast_import_aliases('src/*.ts') WHERE alias IS NOT NULL;

CREATE OR REPLACE MACRO ast_import_aliases(source, gate := true) AS TABLE
    WITH RECURSIVE
        ast AS (
            SELECT a.node_id, a.parent_id, a.type, a.name, a.peek, a.start_line, a.file_path,
                   a.language, a.descendant_count
            FROM read_ast(source) a
            JOIN (SELECT 1 AS k WHERE gate) g ON true
        ),
        -- Rust: `use a::b as c;`  (use_as_clause under use_declaration)
        rust_as AS (
            SELECT u.file_path, u.start_line AS line, u.language,
                   nullif(regexp_extract(path.name, '^(.*)::[^:]+$', 1), '') AS module,
                   regexp_extract(path.name, '([^:]+)$', 1) AS imported_name,
                   al.name AS alias,
                   'use_as' AS form
            FROM ast u
            JOIN ast p ON p.node_id = u.parent_id AND p.file_path = u.file_path
            JOIN ast path ON path.parent_id = u.node_id AND path.file_path = u.file_path
              AND path.node_id = (SELECT MIN(c.node_id) FROM ast c
                                  WHERE c.parent_id = u.node_id AND c.file_path = u.file_path)
            JOIN ast al ON al.parent_id = u.node_id AND al.file_path = u.file_path
              AND al.node_id = (SELECT MAX(c.node_id) FROM ast c
                                WHERE c.parent_id = u.node_id AND c.file_path = u.file_path)
            WHERE u.type = 'use_as_clause' AND u.language = 'rust' AND p.type <> 'use_list'
        ),
        -- Rust: `use a::b;`
        rust_plain AS (
            SELECT d.file_path, d.start_line AS line, d.language,
                   nullif(regexp_extract(path.name, '^(.*)::[^:]+$', 1), '') AS module,
                   regexp_extract(path.name, '([^:]+)$', 1) AS imported_name,
                   NULL AS alias, 'use' AS form
            FROM ast d
            JOIN ast path ON path.parent_id = d.node_id AND path.file_path = d.file_path
              AND path.type IN ('scoped_identifier', 'identifier')
            WHERE d.type = 'use_declaration' AND d.language = 'rust'
        ),
        -- Rust groups: `use a::{b::{c as e, f}, g};`. group_prefix holds the full path of
        -- each scoped_use_list, joined down through the enclosing groups.
        rust_groups AS (
            SELECT s.file_path, s.node_id,
                   (SELECT c.name FROM ast c
                    WHERE c.parent_id = s.node_id AND c.file_path = s.file_path
                      AND c.type IN ('scoped_identifier', 'identifier', 'crate', 'super', 'self')
                    ORDER BY c.node_id LIMIT 1) AS path,
                   g.node_id AS outer_id
            FROM ast s
            JOIN ast l ON l.node_id = s.parent_id AND l.file_path = s.file_path
            LEFT JOIN ast g ON g.node_id = l.parent_id AND g.file_path = s.file_path
              AND g.type = 'scoped_use_list'
            WHERE s.type = 'scoped_use_list' AND s.language = 'rust'
        ),
        group_prefix(file_path, node_id, prefix) AS (
            SELECT file_path, node_id, path FROM rust_groups WHERE outer_id IS NULL
            UNION ALL
            SELECT r.file_path, r.node_id, gp.prefix || '::' || r.path
            FROM rust_groups r
            JOIN group_prefix gp ON gp.file_path = r.file_path AND gp.node_id = r.outer_id
        ),
        -- Entries of a group: `c as e`, `f`, `x::y`, `self`. `self` is the group's own path,
        -- so `use a::b::{self as m}` gives the row of `use a::b as m`.
        rust_group_items AS (
            SELECT n.file_path, n.start_line AS line, n.language, gp.prefix,
                   CASE WHEN n.type = 'use_as_clause'
                        THEN (SELECT c.name FROM ast c
                              WHERE c.parent_id = n.node_id AND c.file_path = n.file_path
                              ORDER BY c.node_id LIMIT 1)
                        ELSE n.name END AS path,
                   CASE WHEN n.type = 'use_as_clause'
                        THEN (SELECT c.name FROM ast c
                              WHERE c.parent_id = n.node_id AND c.file_path = n.file_path
                              ORDER BY c.node_id DESC LIMIT 1) END AS alias
            FROM ast n
            JOIN ast l ON l.node_id = n.parent_id AND l.file_path = n.file_path
              AND l.type = 'use_list'
            LEFT JOIN group_prefix gp ON gp.node_id = l.parent_id AND gp.file_path = n.file_path
            WHERE n.language = 'rust'
              AND n.type IN ('use_as_clause', 'identifier', 'scoped_identifier', 'self', 'crate', 'super')
        ),
        rust_group_rows AS (
            SELECT file_path, line, language,
                   nullif(regexp_extract(whole, '^(.*)::[^:]+$', 1), '') AS module,
                   regexp_extract(whole, '([^:]+)$', 1) AS imported_name,
                   alias,
                   CASE WHEN alias IS NULL THEN 'use' ELSE 'use_as' END AS form
            FROM (SELECT *, CASE WHEN path = 'self' THEN prefix
                                 WHEN prefix IS NULL THEN path
                                 ELSE prefix || '::' || path END AS whole
                  FROM rust_group_items)
            WHERE whole IS NOT NULL
        ),
        -- Go: one row per import_spec; the alias is a package_identifier, dot or
        -- blank_identifier child, which `name` leaves empty.
        go_specs AS (
            SELECT s.file_path, s.start_line AS line, s.language,
                   s.name AS module, NULL AS imported_name,
                   al.peek AS alias,
                   CASE WHEN al.peek IS NULL THEN 'import' ELSE 'import_alias' END AS form
            FROM ast s
            LEFT JOIN ast al ON al.parent_id = s.node_id AND al.file_path = s.file_path
              AND al.type IN ('package_identifier', 'dot', 'blank_identifier')
            WHERE s.type = 'import_spec' AND s.language = 'go'
        ),
        -- TS / JS: statement that owns each import_clause
        js_stmt AS (
            SELECT st.file_path, st.node_id AS st_id, st.name AS module, st.language,
                   st.descendant_count
            FROM ast st
            WHERE st.type = 'import_statement' AND st.language IN ('typescript', 'javascript', 'tsx', 'jsx')
        ),
        js_rows AS (
            -- import * as ns from 'm'
            SELECT n.file_path, n.start_line AS line, st.language, st.module,
                   '*' AS imported_name, n.name AS alias, 'namespace' AS form
            FROM ast n
            JOIN js_stmt st ON st.file_path = n.file_path AND n.node_id > st.st_id
              AND n.node_id <= st.st_id + st.descendant_count
            WHERE n.type = 'namespace_import'
            UNION ALL
            -- import { b as c, d } from 'm'
            SELECT sp.file_path, sp.start_line, st.language, st.module,
                   (SELECT i.name FROM ast i WHERE i.parent_id = sp.node_id
                      AND i.file_path = sp.file_path ORDER BY i.node_id LIMIT 1),
                   (SELECT i.name FROM ast i WHERE i.parent_id = sp.node_id
                      AND i.file_path = sp.file_path AND i.node_id > (
                          SELECT MIN(f.node_id) FROM ast f
                          WHERE f.parent_id = sp.node_id AND f.file_path = sp.file_path)
                    ORDER BY i.node_id DESC LIMIT 1),
                   'named'
            FROM ast sp
            JOIN js_stmt st ON st.file_path = sp.file_path AND sp.node_id > st.st_id
              AND sp.node_id <= st.st_id + st.descendant_count
            WHERE sp.type = 'import_specifier'
            UNION ALL
            -- import d from 'm'
            SELECT d.file_path, d.start_line, st.language, st.module,
                   'default', d.name, 'default'
            FROM ast cl
            JOIN ast d ON d.parent_id = cl.node_id AND d.file_path = cl.file_path
              AND d.type = 'identifier'
            JOIN js_stmt st ON st.file_path = cl.file_path AND cl.parent_id = st.st_id
            WHERE cl.type = 'import_clause'
        ),
        -- Python
        py_rows AS (
            -- import x as y / from m import p as q
            SELECT a.file_path, a.start_line AS line, a.language,
                   CASE WHEN p.type = 'import_statement' THEN orig.name ELSE p.name END AS module,
                   CASE WHEN p.type = 'import_statement' THEN NULL ELSE orig.name END AS imported_name,
                   al.name AS alias,
                   CASE WHEN p.type = 'import_statement' THEN 'import_as' ELSE 'from_as' END AS form
            FROM ast a
            JOIN ast p ON p.node_id = a.parent_id AND p.file_path = a.file_path
            JOIN ast orig ON orig.parent_id = a.node_id AND orig.file_path = a.file_path
              AND orig.type = 'dotted_name'
            JOIN ast al ON al.parent_id = a.node_id AND al.file_path = a.file_path
              AND al.type = 'identifier'
            WHERE a.type = 'aliased_import' AND a.language = 'python'
            UNION ALL
            -- import x  (no alias)
            SELECT n.file_path, n.start_line, n.language, n.name, NULL, NULL, 'import'
            FROM ast n
            JOIN ast p ON p.node_id = n.parent_id AND p.file_path = n.file_path
            WHERE n.type = 'dotted_name' AND p.type = 'import_statement' AND n.language = 'python'
            UNION ALL
            -- from m import r  (no alias): dotted_name children after the `import` keyword
            SELECT n.file_path, n.start_line, n.language, p.name, n.name, NULL, 'from'
            FROM ast n
            JOIN ast p ON p.node_id = n.parent_id AND p.file_path = n.file_path
            WHERE n.type = 'dotted_name' AND p.type = 'import_from_statement' AND n.language = 'python'
              AND n.node_id > (SELECT MIN(k.node_id) FROM ast k
                               WHERE k.parent_id = p.node_id AND k.file_path = p.file_path
                                 AND k.type = 'import')
        ),
        -- C++
        cpp_rows AS (
            SELECT u.file_path, u.start_line AS line, u.language,
                   nullif(regexp_extract(u.name, '^(.*)::[^:]+$', 1), '') AS module,
                   regexp_extract(u.name, '([^:]+)$', 1) AS imported_name,
                   NULL AS alias, 'using' AS form
            FROM ast u
            WHERE u.type = 'using_declaration' AND u.language = 'cpp'
              AND u.name != '' AND u.peek NOT LIKE 'using namespace%'
            UNION ALL
            SELECT u.file_path, u.start_line, u.language, NULL,
                   regexp_extract(u.peek, '=\s*(.*?)\s*;?\s*$', 1), u.name, 'using_alias'
            FROM ast u
            WHERE u.type = 'alias_declaration' AND u.language = 'cpp'
            UNION ALL
            SELECT u.file_path, u.start_line, u.language, NULL,
                   regexp_extract(u.peek, '=\s*(.*?)\s*;?\s*$', 1),
                   (SELECT i.name FROM ast i WHERE i.parent_id = u.node_id
                      AND i.file_path = u.file_path AND i.type = 'namespace_identifier'
                    ORDER BY i.node_id LIMIT 1),
                   'namespace_alias'
            FROM ast u
            WHERE u.type = 'namespace_alias_definition' AND u.language = 'cpp'
        ),
        all_rows AS (
            SELECT * FROM rust_as
            UNION ALL SELECT * FROM rust_plain
            UNION ALL SELECT * FROM rust_group_rows
            UNION ALL SELECT * FROM go_specs
            UNION ALL SELECT * FROM js_rows
            UNION ALL SELECT * FROM py_rows
            UNION ALL SELECT * FROM cpp_rows
        )
    SELECT file_path, line, language, module, imported_name, alias, form
    FROM all_rows
    ORDER BY file_path, line, imported_name, alias;


-- =============================================================================
-- ast_resolve: Resolve references to their definitions via scope chain
-- =============================================================================
--
-- For each reference node, walks the scope chain to find the nearest
-- enclosing definition with the same name. Returns (ref_node_id, def_node_id)
-- pairs.
--
-- Usage:
--   SELECT * FROM ast_resolve('src/main.py');
--   SELECT r.ref_name, r.def_line, r.scope_hops FROM ast_resolve('src/*.py') r;

CREATE OR REPLACE MACRO ast_resolve(
    source,
    language := NULL
) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- All references with their scope chain (typed stack: LIST<STRUCT<id, kind>>)
        refs AS (
            SELECT
                a.node_id as ref_node_id,
                a.name as ref_name,
                a.type as ref_type,
                a.start_line as ref_line,
                a.file_path,
                a.scope.current AS scope_current,
                -- Get the enclosing-scope node's stack chain.
                s.scope.stack AS scope_stack
            FROM ast a
            JOIN ast s ON s.node_id = a.scope.current AND s.file_path = a.file_path
            WHERE is_name_reference(a.flags)
              AND a.name IS NOT NULL AND a.name != ''
              AND s.scope.stack IS NOT NULL
        ),
        -- Unnest scope chain with position (for distance ranking).
        -- scope.stack entries are STRUCT<id, kind>, so project .id for the join key.
        search_scopes AS (
            SELECT
                r.ref_node_id, r.ref_name, r.ref_type, r.ref_line, r.file_path,
                unnest(r.scope_stack).id as search_scope_id,
                generate_series(1, len(r.scope_stack)) as scope_distance
            FROM refs r
        ),
        -- Find definitions in each scope
        candidates AS (
            SELECT
                ss.ref_node_id,
                ss.ref_name,
                ss.ref_type,
                ss.ref_line,
                ss.file_path,
                ss.scope_distance,
                d.node_id as def_node_id,
                d.type as def_type,
                d.start_line as def_line,
                d.qualified_name as def_qualified_name
            FROM search_scopes ss
            JOIN ast d ON d.scope.current = ss.search_scope_id
              AND d.file_path = ss.file_path
              AND d.name = ss.ref_name
              AND is_name_definition(d.flags)
        ),
        -- Pick the closest definition (highest scope_distance = innermost scope)
        resolved AS (
            SELECT DISTINCT ON (ref_node_id)
                ref_node_id, ref_name, ref_type, ref_line, file_path,
                def_node_id, def_type, def_line, def_qualified_name,
                scope_distance as scope_hops
            FROM candidates
            ORDER BY ref_node_id, scope_distance DESC
        )
    SELECT * FROM resolved
    ORDER BY file_path, ref_line;


-- =============================================================================
-- ast_callees: What does each function call?
-- =============================================================================
--
-- For each function definition, finds all call expressions within its scope.
-- Returns (caller_name, caller_line, callee_name, callee_line) pairs.
--
-- See also: ast_get_calls/ast_call_graph in tree_navigation.sql for richer
-- call extraction with call-type classification (function/method/constructor/macro).
--
-- SEMANTICS: **direct, name-matched (NOT resolved)** — see 043.
-- `caller` is the NEAREST enclosing NAMED function: it starts from scope.function,
-- the parse-time node_id of the call's immediately enclosing function, and walks
-- out past anonymous functions (closures, bare lambdas, arrow functions, func
-- literals). A call inside a nested named def, or a lambda with an inferred name,
-- is still attributed to that inner function, not the outer one (#152).
-- `callee` is just the call expression's `name` string. Nothing resolves it to a
-- definition: imports are not followed, scope chains are not walked, receivers are
-- ignored. Treat (caller, callee) as "function X contains a call spelled Y", an
-- over-approximation of "X calls Y". Precise edges need the resolver (043 Part C).
--
-- NOT the same as the `::callees` selector pseudo-element, which keys on
-- `scope.function = m.node_id` and so does not see a call inside an anonymous
-- function under the enclosing named one. This macro does. It INNER-joins, so a
-- call with NO enclosing named function (module level, or inside an anonymous
-- function at module level) is dropped; `ast_callers` keeps those as '<module>'.
-- sitting_duck INFERS a name for an assigned lambda (`bound = lambda: ...` yields
-- name 'bound'), so that lambda stays its own caller. Pinned in
-- test/sql/scope_resolution/callgraph_macros.test and callers_named_enclosing.test.
-- `language` is the call's language, so a multi-language glob can be grouped.
--
-- Usage:
--   SELECT * FROM ast_callees('src/**/*.py');
--   SELECT caller, callee FROM ast_callees('src/*.py') WHERE caller = 'main';

CREATE OR REPLACE MACRO ast_callees(
    source,
    language := NULL
) AS TABLE
    -- Every node carries scope.function, the node_id of its nearest enclosing
    -- function, precomputed at parse time. `named_fn` walks that link past
    -- anonymous functions (closures, lambdas, arrow functions) to the nearest
    -- NAMED one, one row per function node, so the call join stays a hash join.
    WITH RECURSIVE ast AS (
        SELECT * FROM read_ast(source, language)
    ),
    fn AS (
        SELECT f.file_path, f.node_id, f.name, f.scope.function AS outer_id
        FROM ast f
        WHERE (f.file_path, f.node_id) IN (
            SELECT DISTINCT file_path, scope.function FROM ast
            WHERE scope.function IS NOT NULL)
    ),
    named_fn(file_path, node_id, named_id) AS (
        SELECT file_path, node_id, node_id FROM fn WHERE name IS NOT NULL AND name != ''
        UNION ALL
        SELECT u.file_path, u.node_id, n.named_id
        FROM fn u
        JOIN named_fn n ON n.file_path = u.file_path AND n.node_id = u.outer_id
        WHERE u.name IS NULL OR u.name = ''
    )
    SELECT f.name         AS caller,
           f.qualified_name AS caller_qualified,
           f.start_line   AS caller_line,
           c.file_path,
           c.name         AS callee,
           c.start_line   AS callee_line,
           c.peek         AS call_peek,
           c.language     AS language
    FROM ast c
    JOIN named_fn nf
      ON nf.node_id = c.scope.function
     AND nf.file_path = c.file_path
    JOIN ast f
      ON f.node_id = nf.named_id
     AND f.file_path = c.file_path
    WHERE c.semantic_type = 'COMPUTATION_CALL'
      AND c.name IS NOT NULL AND c.name != ''
    ORDER BY c.file_path, f.start_line, c.start_line;


-- =============================================================================
-- ast_callers: Who calls a given function?
-- =============================================================================
--
-- Finds all call sites for each function, with the enclosing function as caller.
-- Uses scope.function (precomputed at parse time) as a direct hash lookup —
-- no range join, no ROW_NUMBER window, no nearest-ancestor dance.
--
-- Module-level calls (no enclosing named function) get caller = '<module>',
-- caller_line = 0. `caller` is the nearest enclosing NAMED function: a call
-- inside a closure, lambda or arrow function belongs to the named function that
-- contains it. A call inside an anonymous function at module level has no named
-- function above it, so it is '<module>' too. `language` is the call's language.
--
-- SEMANTICS: **direct, name-matched (NOT resolved)** — see 043.
-- Despite the name, this does NOT take a function and find its callers. It emits
-- ONE ROW PER CALL SITE in the corpus, labelled with its immediately enclosing
-- function; "who calls F" is `WHERE callee = 'F'`, and that filter is a string
-- match on the call expression's `name` — no import following, no scope-chain
-- resolution, no receiver handling. So filtering `callee = 'speak'` returns every
-- call spelled `speak`, including `animal.speak()` and same-named methods on
-- unrelated classes. An over-approximation by name; 043 Part C is the fix.
--
-- Differs from the `::callers` pseudo-element in two ways, both pinned in
-- test/sql/scope_resolution/callgraph_macros.test: (1) LEFT JOIN, so module-level calls survive
-- as caller = '<module>' where ::callers drops them (that gap is why ::call-sites
-- exists); (2) the grain is the CALL SITE, so a function calling F twice yields two
-- rows, where ::callers returns DISTINCT caller-function nodes.
--
-- Usage:
--   SELECT * FROM ast_callers('src/**/*.py');
--   SELECT caller, callee FROM ast_callers('src/*.py') WHERE callee = 'execute';

CREATE OR REPLACE MACRO ast_callers(
    source,
    language := NULL
) AS TABLE
    WITH RECURSIVE ast AS (
        SELECT * FROM read_ast(source, language)
    ),
    fn AS (
        SELECT f.file_path, f.node_id, f.name, f.scope.function AS outer_id
        FROM ast f
        WHERE (f.file_path, f.node_id) IN (
            SELECT DISTINCT file_path, scope.function FROM ast
            WHERE scope.function IS NOT NULL)
    ),
    named_fn(file_path, node_id, named_id) AS (
        SELECT file_path, node_id, node_id FROM fn WHERE name IS NOT NULL AND name != ''
        UNION ALL
        SELECT u.file_path, u.node_id, n.named_id
        FROM fn u
        JOIN named_fn n ON n.file_path = u.file_path AND n.node_id = u.outer_id
        WHERE u.name IS NULL OR u.name = ''
    )
    SELECT
        COALESCE(f.name, '<module>')       AS caller,
        COALESCE(f.start_line, 0::UINTEGER) AS caller_line,
        c.name       AS callee,
        c.start_line AS call_line,
        c.file_path,
        c.language   AS language
    FROM ast c
    LEFT JOIN named_fn nf
      ON nf.node_id = c.scope.function
     AND nf.file_path = c.file_path
    LEFT JOIN ast f
      ON f.node_id = nf.named_id
     AND f.file_path = c.file_path
    WHERE c.semantic_type = 'COMPUTATION_CALL'
      AND c.name IS NOT NULL AND c.name != ''
    ORDER BY c.file_path, c.start_line;


-- =============================================================================
-- ast_callers_of: Who calls `name`, through its bare name, an alias, or a module?
-- =============================================================================
--
-- One row per call site of the function `name`. A call matches when:
--   bare        the callee is `name` with no qualifier;
--   alias       the callee is a local alias of `name` taken from ast_import_aliases in
--               the same file (Rust `use m::name as g`, TS `{ name as g }`, Python
--               `from m import name as g`);
--   qualifier   the callee is `name` with a qualifier (`m::name`, `ev.name`, `ns.name`):
--               the qualifier is a module the file imports (by alias or by its last path
--               segment), or the qualifier path itself ends with `module`;
--   dot_import  the callee is the bare `name` in a Go file that dot-imports (`. "m"`).
--
-- `module` is optional. With it, a row stays only when the import (or the qualifier
-- path) points at that module: `audit::name` goes, `events::name` stays for
-- module := 'events'. A module path matches when it equals `module` or ends in
-- `::module`, `/module` or `.module`. Without it, every call spelled `name` is
-- returned, homonyms included: matched_by says how each one matched.
--
-- Columns: file_path, call_line, language, caller, callee, callee_qualifier, matched_by.
-- `caller` is the nearest enclosing NAMED function ('<module>' for none), as in
-- ast_callers. callee_qualifier is the receiver column (Go, TS) or the text before the
-- name in the call (Rust `events` of `events::name(..)`); NULL for a bare call.
--
-- This is name and import matching, NOT file resolution: the module is matched on the
-- import's text, never opened. There is no `language` parameter: it would shadow the
-- `language` column of the result.
--
-- Usage:
--   SELECT file_path, call_line, caller FROM ast_callers_of('src/**/*.rs', 'emit_event');
--   SELECT * FROM ast_callers_of('app/*.go', 'EmitEvent', module := 'events');

CREATE OR REPLACE MACRO ast_callers_of(
    source,
    name,
    module := NULL,
    gate := true
) AS TABLE
    WITH RECURSIVE ast AS (
        -- `gate` false makes the join empty, which ends the scan at once: a caller that
        -- already knows nothing can match (ast_find_references) pays no parse
        SELECT a.* FROM read_ast(source) a
        JOIN (SELECT 1 AS k WHERE gate) g ON true
    ),
    fn AS (
        SELECT f.file_path, f.node_id, f.name, f.scope.function AS outer_id
        FROM ast f
        WHERE (f.file_path, f.node_id) IN (
            SELECT DISTINCT file_path, scope.function FROM ast
            WHERE scope.function IS NOT NULL)
    ),
    named_fn(file_path, node_id, named_id) AS (
        SELECT fn.file_path, fn.node_id, fn.node_id FROM fn WHERE fn.name IS NOT NULL AND fn.name != ''
        UNION ALL
        SELECT u.file_path, u.node_id, n.named_id
        FROM fn u
        JOIN named_fn n ON n.file_path = u.file_path AND n.node_id = u.outer_id
        WHERE u.name IS NULL OR u.name = ''
    ),
    imp AS (
        SELECT i.file_path AS ifile, i.module AS imod, i.imported_name AS iname,
               i.alias AS ialias, i.form AS iform
        FROM ast_import_aliases(source, gate := gate) i
    ),
    -- imports of `name` itself: local = the spelling the file calls it by
    sym AS (
        SELECT ifile, coalesce(ialias, iname) AS local, ialias IS NOT NULL AS aliased,
               (module IS NULL OR imod = module OR ends_with(imod, '::' || module)
                OR ends_with(imod, '/' || module) OR ends_with(imod, '.' || module)) AS hit
        FROM imp WHERE iname = name AND iform <> 'namespace'
    ),
    -- calls with the text before the name split off as the qualifier
    calls AS (
        SELECT c.file_path AS cfile, c.start_line AS call_line, c.language AS clang,
               COALESCE(f.name, '<module>') AS caller, c.name AS callee,
               COALESCE(
                   nullif(c.receiver, ''),
                   CASE WHEN ends_with(trim(split_part(c.peek, '(', 1)), '::' || c.name)
                        THEN left(trim(split_part(c.peek, '(', 1)),
                                  length(trim(split_part(c.peek, '(', 1))) - length(c.name) - 2)
                        WHEN ends_with(trim(split_part(c.peek, '(', 1)), '.' || c.name)
                        THEN left(trim(split_part(c.peek, '(', 1)),
                                  length(trim(split_part(c.peek, '(', 1))) - length(c.name) - 1)
                   END,
                   -- receiver is itself a call (`C().emit()`, `a.b().emit()`): the text
                   -- before the first `.name(` or `::name(` whose prefix has balanced parens.
                   -- c.np is the call text with each newline and the blanks around it removed;
                   -- c.mk is c.np with string and char literals blanked out (same length),
                   -- so a paren inside a literal does not count in the balance.
                   nullif(CASE WHEN c.name = name THEN left(c.np, list_filter(range(2, length(c.np) + 1), lambda i:
                       (substr(c.mk, i, length(c.name) + 2) = '.' || c.name || '('
                        OR substr(c.mk, i, length(c.name) + 3) = '::' || c.name || '(')
                       AND length(left(c.mk, i - 1)) - length(replace(left(c.mk, i - 1), '(', ''))
                         = length(left(c.mk, i - 1)) - length(replace(left(c.mk, i - 1), ')', '')))[1] - 1) END,
                       '')) AS qual
        FROM (
            SELECT a.file_path, a.start_line, a.language, a.name, a.receiver, a.peek, a.scope,
                   a.semantic_type, p.np,
                   list_reduce(list_prepend(p.np, regexp_extract_all(p.np,
                       CASE WHEN a.language = 'rust'
                            THEN '"(?:[^"\\]|\\.)*"|''(?:[^''\\]|\\.)'''
                            ELSE '"(?:[^"\\]|\\.)*"|''(?:[^''\\]|\\.)*''|`[^`]*`' END)),
                       lambda m, lit: replace(m, lit, repeat('_', length(lit)))) AS mk
            FROM ast a,
                 -- two passes: a word shared by two seams (a\n b\n c) is consumed by the first match
                 LATERAL (SELECT regexp_replace(
                              regexp_replace(
                                  regexp_replace(a.peek, '([\pL\pN_])\s*[\r\n]\s*([\pL\pN_])', '\1 \2', 'g'),
                                  '([\pL\pN_])\s*[\r\n]\s*([\pL\pN_])', '\1 \2', 'g'),
                              '\s*[\r\n]\s*', '', 'g') AS np) p
            WHERE a.semantic_type = 'COMPUTATION_CALL'
              AND a.name IS NOT NULL AND a.name != ''
              -- only a call spelled `name`, or a call in a file that imports `name`
              -- under an alias, can match: skip the text work for every other call
              AND (a.name = name
                   OR a.file_path IN (SELECT ifile FROM sym WHERE hit AND aliased))
        ) c
        LEFT JOIN named_fn nf
          ON nf.node_id = c.scope.function AND nf.file_path = c.file_path
        LEFT JOIN ast f
          ON f.node_id = nf.named_id AND f.file_path = c.file_path
        WHERE c.semantic_type = 'COMPUTATION_CALL'
          AND c.name IS NOT NULL AND c.name != ''
    ),
    -- Go dot imports: `. "m"` puts every name of m in scope
    dot AS (
        SELECT ifile,
               (module IS NULL OR imod = module OR ends_with(imod, '::' || module)
                OR ends_with(imod, '/' || module) OR ends_with(imod, '.' || module)) AS hit
        FROM imp WHERE iform = 'import_alias' AND ialias = '.'
    ),
    -- imports that bind a module: local = what a qualifier can be, path = what it points at
    modb AS (
        SELECT ifile, local, path,
               (module IS NULL OR path = module OR ends_with(path, '::' || module)
                OR ends_with(path, '/' || module) OR ends_with(path, '.' || module)) AS hit
        FROM (
            SELECT ifile,
                   CASE WHEN iform IN ('use', 'use_as') THEN coalesce(ialias, iname)
                        WHEN iform = 'import_alias' THEN nullif(nullif(ialias, '.'), '_')
                        WHEN iform = 'import' AND iname IS NULL
                             THEN regexp_extract(imod, '([^/]+)$', 1)
                        WHEN iform = 'import' THEN imod
                        WHEN iform = 'from' THEN iname
                        ELSE ialias END AS local,
                   CASE WHEN iform IN ('use', 'use_as', 'from', 'from_as')
                        THEN CASE WHEN imod IS NULL THEN iname
                                  WHEN iform IN ('from', 'from_as') THEN imod || '.' || iname
                                  ELSE imod || '::' || iname END
                        WHEN iform = 'namespace_alias' THEN iname
                        ELSE imod END AS path
            FROM imp
            WHERE iform IN ('use', 'use_as', 'import_alias', 'import', 'import_as',
                            'from', 'from_as', 'namespace', 'namespace_alias')
        ) WHERE local IS NOT NULL
    )
    SELECT file_path, call_line, language, caller, callee, callee_qualifier, matched_by
    FROM (
        SELECT c.cfile AS file_path, c.call_line, c.clang AS language, c.caller, c.callee,
               c.qual AS callee_qualifier,
               CASE
                   WHEN c.callee = name AND c.qual IS NULL THEN
                       CASE WHEN c.cfile IN (SELECT ifile FROM dot WHERE hit) THEN 'dot_import'
                            WHEN module IS NULL
                              OR (c.cfile, c.callee) IN (SELECT ifile, local FROM sym
                                                         WHERE hit AND NOT aliased) THEN 'bare'
                       END
                   WHEN c.callee <> name AND c.qual IS NULL
                        AND (c.cfile, c.callee) IN (SELECT ifile, local FROM sym
                                                    WHERE hit AND aliased) THEN 'alias'
                   WHEN c.callee = name AND c.qual IS NOT NULL THEN
                       CASE WHEN module IS NULL
                              OR (c.cfile, c.qual) IN (SELECT ifile, local FROM modb WHERE hit)
                              OR c.qual = module OR ends_with(c.qual, '::' || module)
                              OR ends_with(c.qual, '.' || module) OR ends_with(c.qual, '/' || module)
                            THEN 'qualifier'
                       END
               END AS matched_by,
               c.cfile AS sort_file
        FROM calls c
    )
    WHERE matched_by IS NOT NULL
    ORDER BY file_path, call_line;


-- =============================================================================
-- ast_find_references: Find all uses of a symbol via scope-chain resolution
-- =============================================================================
--
-- Given a target name, finds every reference and call site that resolves to
-- a definition of that name through the scope chain. Handles shadowed names
-- correctly: if two scopes define the same name, only references that resolve
-- to the specific definition are returned. A call to a name that its own file does
-- not define also matches a definition of that name in another file of the source:
-- through an import, an alias or a module qualifier (as ast_callers_of matches it),
-- or, with no import, every definition of the name in the other files.
-- The import, alias and qualifier match parses the source two more times, so it runs
-- only with follow_imports := true (default false).
--
-- Usage:
--   SELECT * FROM ast_find_references('src/**/*.py', 'process');
--   SELECT * FROM ast_find_references('src/**/*.py', 'process', follow_imports := true);
--   SELECT * FROM ast_find_references('src/main.py', 'x') WHERE ref_kind = 'call';
--   SELECT * FROM ast_find_references('src/*.py', 'Service', language := 'python');

CREATE OR REPLACE MACRO ast_find_references(
    source,
    target_name,
    language := NULL,
    follow_imports := false
) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- Target definitions: all definitions matching the name
        target_defs AS (
            SELECT
                a.node_id AS def_node_id,
                a.name,
                a.type AS def_type,
                a.file_path,
                a.start_line AS def_line,
                a.peek AS def_peek,
                a.scope.current AS def_scope
            FROM ast a
            WHERE is_name_definition(a.flags)
              AND a.name = target_name
        ),
        -- All identifier references to the target name with scope chain.
        -- Excludes name-binding identifiers inside definition/declaration
        -- nodes (e.g., the 'process' identifier inside 'def process():').
        refs AS (
            SELECT
                a.node_id AS ref_node_id,
                a.name AS ref_name,
                a.type AS ref_type,
                a.start_line AS ref_line,
                a.file_path,
                a.parent_id,
                a.scope.current AS scope_current,
                s.scope.stack AS scope_stack
            FROM ast a
            JOIN ast s ON s.node_id = a.scope.current AND s.file_path = a.file_path
            LEFT JOIN ast p ON p.node_id = a.parent_id AND p.file_path = a.file_path
            WHERE is_name_reference(a.flags)
              AND a.name = target_name
              AND s.scope.stack IS NOT NULL
              AND NOT COALESCE(binds_name(p.flags), false)
        ),
        -- Unnest scope chain for each reference
        search_scopes AS (
            SELECT
                r.ref_node_id, r.ref_name, r.ref_type, r.ref_line,
                r.file_path, r.parent_id,
                unnest(r.scope_stack).id AS search_scope_id,
                generate_series(1, len(r.scope_stack)) AS scope_distance
            FROM refs r
        ),
        -- Find which target definition each reference resolves to
        candidates AS (
            SELECT
                ss.ref_node_id,
                ss.ref_line,
                ss.ref_type,
                ss.file_path,
                ss.parent_id,
                ss.scope_distance,
                td.def_node_id,
                td.def_line
            FROM search_scopes ss
            JOIN ast d ON d.scope.current = ss.search_scope_id
              AND d.file_path = ss.file_path
              AND d.name = ss.ref_name
              AND is_name_definition(d.flags)
            JOIN target_defs td ON td.def_node_id = d.node_id
              AND td.file_path = d.file_path
        ),
        -- Pick closest definition per reference (innermost scope)
        in_file_refs AS (
            SELECT DISTINCT ON (ref_node_id)
                ref_node_id, ref_line, ref_type, file_path, parent_id,
                def_node_id, def_line
            FROM candidates
            ORDER BY ref_node_id, scope_distance DESC
        ),
        -- Calls through an import (`from a import f`, `a.f()`, `a::f()`, an alias) are
        -- matched by ast_callers_of itself, once per module that defines the target:
        -- the module key is the definition file's name (its folder for Go, and for the
        -- files other languages use as a module: Rust mod/lib/main.rs, TS/JS index.*,
        -- Python __init__.py), which is what an import points at.
        def_mods AS (
            SELECT DISTINCT td.file_path AS def_file,
                CASE WHEN td.file_path LIKE '%.go'
                       OR (regexp_extract(td.file_path, '([^/]+)$', 1)
                           IN ('mod.rs', 'lib.rs', 'main.rs', '__init__.py', 'index.ts', 'index.tsx',
                               'index.js', 'index.jsx', 'index.mjs', 'index.cjs', 'index.mts', 'index.cts'))
                     THEN regexp_extract(td.file_path, '([^/]+)/[^/]+$', 1)
                     ELSE regexp_extract(td.file_path, '([^/.]+)(\.[^/]*)?$', 1) END AS mod_key
            FROM target_defs td
            -- a constant false here lets the planner drop the whole import pass
            WHERE follow_imports
        ),
        -- Is any node named like the target in a file other than a definition file? If not,
        -- no call from another file can exist and the import pass below is skipped.
        cross_file_possible AS (
            SELECT EXISTS (
                SELECT 1 FROM ast n
                JOIN target_defs td ON td.file_path <> n.file_path
                WHERE n.name = target_name OR ends_with(n.name, '::' || target_name)) AS ok
        ),
        qualified_calls AS (
            SELECT DISTINCT m.def_file, c.file_path AS call_file, c.call_line, c.callee, c.callee_qualifier
            FROM (SELECT DISTINCT mod_key FROM def_mods WHERE mod_key <> '') k,
                 LATERAL (SELECT * FROM ast_callers_of(source, target_name, module := k.mod_key,
                                                gate := follow_imports AND (SELECT ok FROM cross_file_possible))
                          WHERE matched_by IN ('bare', 'alias', 'qualifier', 'dot_import')) c
            JOIN def_mods m ON m.mod_key = k.mod_key AND m.def_file <> c.file_path
        ),
        qualified_refs AS (
            SELECT r.node_id AS ref_node_id, r.start_line AS ref_line, r.type AS ref_type,
                   r.file_path, r.node_id AS parent_id, td.def_node_id, td.def_line
            FROM qualified_calls q
            JOIN ast r ON r.file_path = q.call_file AND r.start_line = q.call_line
                      AND r.semantic_type = 'COMPUTATION_CALL' AND r.name = q.callee
                      -- two calls of one name on one line (`a.f(1) + obj.f(2)`): the callee
                      -- expression (the call's first child) must end in the qualifier
                      -- ast_callers_of matched, or be the bare name
            JOIN ast fc ON fc.file_path = r.file_path AND fc.parent_id = r.node_id
                       AND fc.node_id = r.node_id + 1
                       AND (CASE WHEN q.callee_qualifier IS NULL THEN fc.peek = q.callee
                            ELSE replace(regexp_replace(fc.peek, '\s*[\r\n]\s*', '', 'g'), '::', '.')
                                     IN (replace(q.callee_qualifier, '::', '.') || '.' || q.callee)
                                 OR ends_with(replace(regexp_replace(fc.peek, '\s*[\r\n]\s*', '', 'g'), '::', '.'),
                                              '.' || replace(q.callee_qualifier, '::', '.') || '.' || q.callee)
                            END)
            JOIN target_defs td ON td.file_path = q.def_file
        ),
        -- A call whose name no scope of its own file defines, and that no import
        -- resolved above, refers to a definition in another file of the source (a
        -- shared module): match it to every definition of the name in the other files.
        cross_file_refs AS (
            SELECT r.ref_node_id, r.ref_line, r.ref_type, r.file_path, r.parent_id,
                   td.def_node_id, td.def_line
            FROM refs r
            JOIN ast p ON p.node_id = r.parent_id AND p.file_path = r.file_path
            JOIN target_defs td ON td.file_path <> r.file_path
            WHERE is_function_call(p.semantic_type)
              AND (r.file_path, r.parent_id) NOT IN (SELECT file_path, parent_id FROM qualified_refs)
              AND NOT EXISTS (
                  SELECT 1 FROM search_scopes ss
                  JOIN ast d ON d.scope.current = ss.search_scope_id
                    AND d.file_path = ss.file_path
                    AND d.name = ss.ref_name
                    AND is_name_definition(d.flags)
                  WHERE ss.ref_node_id = r.ref_node_id AND ss.file_path = r.file_path)
            -- without follow_imports, one row per call: the first definition by file
            QUALIFY follow_imports OR row_number() OVER (
                PARTITION BY r.file_path, r.ref_node_id
                ORDER BY td.file_path, td.def_node_id) = 1
        ),
        resolved_refs AS (
            SELECT * FROM in_file_refs
            UNION ALL
            SELECT * FROM cross_file_refs
            UNION ALL
            SELECT * FROM qualified_refs
        ),
        -- Classify: if the ref's parent is a call node, this is a call site.
        -- For calls, promote to the call node (type, line, peek).
        -- For references, use the parent's peek for surrounding context.
        classified_refs AS (
            SELECT
                rr.file_path,
                target_name AS name,
                CASE
                    WHEN is_function_call(p.semantic_type) THEN 'call'
                    ELSE 'reference'
                END AS ref_kind,
                COALESCE(
                    CASE WHEN is_function_call(p.semantic_type) THEN p.type END,
                    rr.ref_type
                ) AS node_type,
                COALESCE(
                    CASE WHEN is_function_call(p.semantic_type) THEN p.start_line END,
                    rr.ref_line
                ) AS start_line,
                COALESCE(p.peek, ref_node.peek) AS peek,
                COALESCE(f.name, '<module>') AS scope_name,
                rr.def_node_id,
                rr.ref_node_id
            FROM resolved_refs rr
            LEFT JOIN ast p ON p.node_id = rr.parent_id AND p.file_path = rr.file_path
            LEFT JOIN ast ref_node ON ref_node.node_id = rr.ref_node_id AND ref_node.file_path = rr.file_path
            LEFT JOIN ast f ON f.node_id = ref_node.scope.function AND f.file_path = rr.file_path
        ),
        -- Definition sites
        def_sites AS (
            SELECT
                td.file_path,
                target_name AS name,
                'definition' AS ref_kind,
                td.def_type AS node_type,
                td.def_line AS start_line,
                td.def_peek AS peek,
                COALESCE(f.name, '<module>') AS scope_name,
                td.def_node_id
            FROM target_defs td
            LEFT JOIN ast d ON d.node_id = td.def_node_id AND d.file_path = td.file_path
            LEFT JOIN ast f ON f.node_id = d.scope.function AND f.file_path = td.file_path
        ),
        combined AS (
            SELECT file_path, name, ref_kind, node_type, start_line,
                   peek, scope_name, def_node_id
            FROM def_sites
            UNION
            SELECT file_path, name, ref_kind, node_type, start_line,
                   peek, scope_name, def_node_id
            FROM classified_refs
        )
    SELECT
        file_path,
        name,
        ref_kind,
        node_type,
        start_line,
        peek,
        scope_name,
        def_node_id
    FROM combined
    ORDER BY file_path, start_line, ref_kind;
