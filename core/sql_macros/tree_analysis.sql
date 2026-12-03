-- Tree Analysis Macros
-- Entity resolution, per-function metrics, security and dead-code heuristics,
-- and call-site extraction. These build on the predicates in
-- semantic_predicates.sql (the macros it calls from other files are defined there;
-- it calls none defined in tree_navigation.sql) and are opinionated analyses
-- rather than core navigation.

-- #99: durable citation resolution. Given a FILE and an entity NAME, return the entity's
-- CURRENT line range language-agnostically -- callers need not pin tree-sitter node-type
-- strings (`function_definition` etc. vary by grammar). What counts as an entity, and
-- its kind, is exactly what ast_definitions_from returns: this delegates to it, so
-- a hook-bound name resolves, and a name a container and its declarator share
-- resolves once (#288, #276).
--
-- Also returns `qualified_name` (name + enclosing scope, e.g. `C[User] F[__init__]`) as a
-- STABLE IDENTITY: when a name occurs more than once, it disambiguates which entity a
-- citation meant, and it re-resolves across edits. A citation stores (path, name[,
-- qualified_name]) and re-resolves here; comparing the returned lines to a recorded range
-- makes drift visible instead of silent. (The content anchor — a git blob / read_lines
-- hash — composes at the filesystem layer; sitting_duck supplies the *semantic* selector.)
--
-- Optional `kind` filters to 'function'|'class'|'variable'|'module'|'type'|'other'.
-- Usage: SELECT * FROM ast_resolve_entity('src/xml_utils.cpp', 'SecureNoExternalEntityLoader');
--        SELECT * FROM ast_resolve_entity('src/app.py', 'run', kind := 'function');
-- ----------------------------------------------------------------------------
-- ast_resolve_entity: Find a named entity by name and optional kind, within one file
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_resolve_entity(path, entity_name, kind := NULL, language := NULL) AS TABLE
    WITH __ast_resolve_entity_src AS (
        SELECT * FROM read_ast(path, language)
    ),
    defs AS (
        SELECT
            d.name,
            d.definition_type AS entity_kind,
            d.start_line,
            d.end_line,
            ast_qualified_name_as_string(a.qualified_name) AS qualified_name,
            d.language,
            d.file_path
        FROM ast_definitions_from('__ast_resolve_entity_src') d
        JOIN __ast_resolve_entity_src a ON a.file_path = d.file_path AND a.node_id = d.node_id
        WHERE d.name = entity_name
    )
    SELECT name, entity_kind, start_line, end_line, qualified_name, language, file_path
    FROM defs
    WHERE kind IS NULL OR entity_kind = kind
    ORDER BY file_path, start_line;

-- =============================================================================
-- Analysis Macros
-- =============================================================================

-- node_id restarts at 0 in each file, so a node id names a node only together
-- with its file_path. Every join below that pairs two nodes also matches
-- file_path, and every CTE that carries a node id to a later join carries
-- file_path with it (#380). ast_dead_code's name lookup is the one deliberate
-- cross-file match: a name used in another file is a reference.

-- Compute metrics for all functions in the AST
-- Returns one row per function with complexity metrics.
-- Uses function scope (excludes nested function internals) for accurate counts.
-- Usage: SELECT * FROM ast_function_metrics('src/**/*.py') WHERE cyclomatic > 10
-- ----------------------------------------------------------------------------
-- ast_function_metrics: Per-function size and complexity: lines, return_count, conditionals, loops, cyclomatic
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_function_metrics(source, language := NULL) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- All function definitions
        functions AS (
            SELECT
                a.node_id AS func_id,
                a.name,
                a.file_path,
                a.language,
                a.start_line,
                a.end_line,
                a.depth AS func_depth,
                a.descendant_count
            FROM ast a
            WHERE is_function_definition(a.semantic_type)
              -- #360: a constituent (a C++ definition's declarator) is part of
              -- its function, not a function of its own.
              AND NOT is_constituent(a.flags)
              AND a.name IS NOT NULL AND a.name != ''
        ),
        -- For each function, identify nested functions within it
        nested_funcs AS (
            SELECT
                nf.node_id AS nested_id,
                nf.descendant_count AS nested_count,
                f.func_id AS parent_func_id,
                f.file_path AS parent_file_path
            FROM functions f
            JOIN ast nf
              ON nf.file_path = f.file_path
             AND nf.node_id > f.func_id
             AND nf.node_id <= f.func_id + f.descendant_count
             AND is_function_definition(nf.semantic_type)
             -- #360: a constituent is not nested; its subtree (a C++
             -- declarator's parameters) belongs to the function's scope.
             AND NOT is_constituent(nf.flags)
        ),
        -- Compute metrics for each function
        -- Counts only nodes in function scope (excludes nested function internals)
        function_metrics AS (
            SELECT
                f.func_id,
                f.file_path,
                f.name,
                f.language,
                f.start_line,
                f.end_line,
                f.func_depth,
                -- Count return statements (not the 'return' keyword, just the statement)
                COUNT(CASE
                    WHEN n.type = 'return_statement'
                    THEN 1
                END) AS return_count,
                -- Count conditionals: statements/clauses only, not keywords
                -- (if_statement, elif_clause, switch_statement, match_arm, etc.)
                COUNT(CASE
                    WHEN is_conditional(n.semantic_type)
                     AND (n.type LIKE '%_statement' OR n.type LIKE '%_clause'
                          OR n.type LIKE '%_expression' OR n.type LIKE '%_arm'
                          OR n.type LIKE '%_case' OR n.type LIKE '%_branch')
                    THEN 1
                END) AS conditionals,
                -- Count loops: statements only, not keywords
                -- (for_statement, while_statement, etc.)
                COUNT(CASE
                    WHEN is_loop(n.semantic_type)
                     AND (n.type LIKE '%_statement' OR n.type LIKE '%_expression'
                          OR n.type LIKE '%_loop')
                    THEN 1
                END) AS loops,
                -- Max depth of any node in scope
                MAX(n.depth) AS max_node_depth
            FROM functions f
            LEFT JOIN ast n
              ON n.file_path = f.file_path
             AND n.node_id > f.func_id
             AND n.node_id <= f.func_id + f.descendant_count
            WHERE
                -- Exclude nodes inside nested functions
                NOT EXISTS (
                    SELECT 1 FROM nested_funcs nf
                    WHERE nf.parent_func_id = f.func_id
                      AND nf.parent_file_path = f.file_path
                      AND n.node_id > nf.nested_id
                      AND n.node_id <= nf.nested_id + nf.nested_count
                )
            GROUP BY f.func_id, f.file_path, f.name, f.language,
                     f.start_line, f.end_line, f.func_depth
        )
    SELECT
        fm.file_path,
        fm.name,
        fm.language,
        fm.start_line,
        fm.end_line,
        fm.end_line - fm.start_line + 1 AS lines,
        fm.return_count,
        fm.conditionals,
        fm.loops,
        fm.conditionals + fm.loops + 1 AS cyclomatic,
        COALESCE(fm.max_node_depth::INTEGER - fm.func_depth::INTEGER, 0) AS max_depth
    FROM function_metrics fm
    ORDER BY fm.file_path, fm.start_line;

-- Find functions that contain a specific node type
-- Returns functions with at least one matching node in their scope.
-- Uses function scope (excludes nested function internals).
-- Usage: SELECT * FROM ast_functions_containing('src/**/*.py', 'try_statement')
-- Usage: SELECT * FROM ast_functions_containing('src/**/*.py', 'call') WHERE match_name = 'eval'
-- ----------------------------------------------------------------------------
-- ast_functions_containing: Functions that contain at least one node of a given type
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_functions_containing(source, target_type, language := NULL) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- All function definitions
        functions AS (
            SELECT
                a.node_id AS func_id,
                a.name AS func_name,
                a.file_path,
                a.language,
                a.start_line,
                a.end_line,
                a.descendant_count
            FROM ast a
            WHERE is_function_definition(a.semantic_type)
              -- #360: a constituent (a C++ definition's declarator) is part of
              -- its function, not a function of its own.
              AND NOT is_constituent(a.flags)
              AND a.name IS NOT NULL AND a.name != ''
        ),
        -- For each function, identify nested functions within it
        nested_funcs AS (
            SELECT
                nf.node_id AS nested_id,
                nf.descendant_count AS nested_count,
                f.func_id AS parent_func_id,
                f.file_path AS parent_file_path
            FROM functions f
            JOIN ast nf
              ON nf.file_path = f.file_path
             AND nf.node_id > f.func_id
             AND nf.node_id <= f.func_id + f.descendant_count
             AND is_function_definition(nf.semantic_type)
             -- #360: a constituent is not nested; its subtree (a C++
             -- declarator's parameters) belongs to the function's scope.
             AND NOT is_constituent(nf.flags)
        ),
        -- Find matching nodes in each function's scope
        matches AS (
            SELECT
                f.func_id,
                f.func_name,
                f.file_path,
                f.language,
                f.start_line,
                f.end_line,
                n.node_id AS match_node_id,
                n.name AS match_name,
                n.type AS match_type,
                n.start_line AS match_line,
                n.peek AS match_peek
            FROM functions f
            JOIN ast n
              ON n.file_path = f.file_path
             AND n.node_id > f.func_id
             AND n.node_id <= f.func_id + f.descendant_count
             AND n.type = target_type
            WHERE
                -- Exclude nodes inside nested functions
                NOT EXISTS (
                    SELECT 1 FROM nested_funcs nf
                    WHERE nf.parent_func_id = f.func_id
                      AND nf.parent_file_path = f.file_path
                      AND n.node_id > nf.nested_id
                      AND n.node_id <= nf.nested_id + nf.nested_count
                )
        )
    SELECT
        m.file_path,
        m.func_name,
        m.language,
        m.start_line AS func_start_line,
        m.end_line AS func_end_line,
        m.match_name,
        m.match_line,
        m.match_peek
    FROM matches m
    ORDER BY m.file_path, func_start_line, m.match_line;

-- Analyze nesting depth per function
-- Returns depth statistics for identifying deeply nested code.
-- Uses function scope (excludes nested function internals).
-- Usage: SELECT * FROM ast_nesting_analysis('src/**/*.py') WHERE max_depth > 5
-- ----------------------------------------------------------------------------
-- ast_nesting_analysis: Per-function nesting depth: max_depth, avg_depth, deep_nodes, total_nodes
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_nesting_analysis(source, language := NULL) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- All function definitions
        functions AS (
            SELECT
                a.node_id AS func_id,
                a.name,
                a.file_path,
                a.language,
                a.start_line,
                a.end_line,
                a.depth AS func_depth,
                a.descendant_count
            FROM ast a
            WHERE is_function_definition(a.semantic_type)
              -- #360: a constituent (a C++ definition's declarator) is part of
              -- its function, not a function of its own.
              AND NOT is_constituent(a.flags)
              AND a.name IS NOT NULL AND a.name != ''
        ),
        -- For each function, identify nested functions within it
        nested_funcs AS (
            SELECT
                nf.node_id AS nested_id,
                nf.descendant_count AS nested_count,
                f.func_id AS parent_func_id,
                f.file_path AS parent_file_path
            FROM functions f
            JOIN ast nf
              ON nf.file_path = f.file_path
             AND nf.node_id > f.func_id
             AND nf.node_id <= f.func_id + f.descendant_count
             AND is_function_definition(nf.semantic_type)
             -- #360: a constituent is not nested; its subtree (a C++
             -- declarator's parameters) belongs to the function's scope.
             AND NOT is_constituent(nf.flags)
        ),
        -- Compute depth statistics for each function
        depth_stats AS (
            SELECT
                f.func_id,
                f.file_path,
                f.name,
                f.language,
                f.start_line,
                f.end_line,
                f.func_depth,
                -- Max relative depth (cast to INTEGER to avoid UINT32 overflow)
                MAX(n.depth::INTEGER - f.func_depth::INTEGER) AS max_depth,
                -- Average relative depth
                ROUND(AVG(n.depth::INTEGER - f.func_depth::INTEGER), 2) AS avg_depth,
                -- Count of deeply nested nodes (relative depth > 5)
                COUNT(CASE WHEN n.depth::INTEGER - f.func_depth::INTEGER > 5 THEN 1 END) AS deep_nodes,
                -- Total nodes in scope
                COUNT(*) AS total_nodes
            FROM functions f
            LEFT JOIN ast n
              ON n.file_path = f.file_path
             AND n.node_id > f.func_id
             AND n.node_id <= f.func_id + f.descendant_count
            WHERE
                -- Exclude nodes inside nested functions
                NOT EXISTS (
                    SELECT 1 FROM nested_funcs nf
                    WHERE nf.parent_func_id = f.func_id
                      AND nf.parent_file_path = f.file_path
                      AND n.node_id > nf.nested_id
                      AND n.node_id <= nf.nested_id + nf.nested_count
                )
            GROUP BY f.func_id, f.file_path, f.name, f.language,
                     f.start_line, f.end_line, f.func_depth
        )
    SELECT
        ds.file_path,
        ds.name,
        ds.language,
        ds.start_line,
        ds.end_line,
        ds.max_depth,
        ds.avg_depth,
        ds.deep_nodes,
        ds.total_nodes
    FROM depth_stats ds
    ORDER BY ds.max_depth DESC, ds.file_path, ds.start_line;

-- Automated security concern detection
-- Scans for common security anti-patterns across languages.
-- Usage: SELECT * FROM ast_security_audit('src/**/*.py') WHERE risk_level = 'high'
-- ----------------------------------------------------------------------------
-- ast_security_audit: Risk-pattern findings per function: risk_category, risk_level, finding, matched_pattern
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_security_audit(source, language := NULL) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- Define security patterns to detect
        security_patterns AS (
            SELECT * FROM (VALUES
                -- Code Injection (High Risk)
                ('eval', 'Code Injection', 'high', 'Dynamic code evaluation'),
                ('exec', 'Code Injection', 'high', 'Dynamic code execution'),
                ('compile', 'Code Injection', 'high', 'Dynamic code compilation'),
                ('Function', 'Code Injection', 'high', 'Dynamic function creation'),
                ('setInterval', 'Code Injection', 'medium', 'Potential code injection via string'),
                ('setTimeout', 'Code Injection', 'medium', 'Potential code injection via string'),
                -- Command Injection (High Risk)
                ('system', 'Command Injection', 'high', 'Shell command execution'),
                ('popen', 'Command Injection', 'high', 'Shell command execution'),
                ('spawn', 'Command Injection', 'high', 'Process spawning'),
                ('execSync', 'Command Injection', 'high', 'Synchronous command execution'),
                ('execFile', 'Command Injection', 'high', 'File execution'),
                ('ShellExecute', 'Command Injection', 'high', 'Windows shell execution'),
                -- Deserialization (High Risk)
                ('pickle.load', 'Deserialization', 'high', 'Unsafe pickle deserialization'),
                ('pickle.loads', 'Deserialization', 'high', 'Unsafe pickle deserialization'),
                ('yaml.load', 'Deserialization', 'high', 'Unsafe YAML loading'),
                ('unserialize', 'Deserialization', 'high', 'PHP unsafe deserialization'),
                ('Marshal.load', 'Deserialization', 'high', 'Ruby unsafe deserialization'),
                ('readObject', 'Deserialization', 'medium', 'Java deserialization'),
                -- SQL Injection indicators (Medium Risk)
                ('execute', 'SQL Injection', 'medium', 'SQL execution - verify parameterized'),
                ('executemany', 'SQL Injection', 'medium', 'SQL execution - verify parameterized'),
                ('raw', 'SQL Injection', 'medium', 'Raw SQL query'),
                ('rawQuery', 'SQL Injection', 'medium', 'Raw SQL query'),
                -- File Operations (Medium Risk)
                ('readFile', 'Path Traversal', 'medium', 'File read - verify path sanitization'),
                ('writeFile', 'Path Traversal', 'medium', 'File write - verify path sanitization'),
                ('unlink', 'Path Traversal', 'medium', 'File deletion - verify path sanitization'),
                ('rmdir', 'Path Traversal', 'medium', 'Directory deletion - verify path'),
                -- Crypto Concerns (Medium Risk)
                ('md5', 'Weak Crypto', 'medium', 'MD5 is cryptographically weak'),
                ('sha1', 'Weak Crypto', 'medium', 'SHA1 is cryptographically weak'),
                ('DES', 'Weak Crypto', 'medium', 'DES encryption is weak'),
                ('RC4', 'Weak Crypto', 'medium', 'RC4 encryption is weak'),
                -- Debug/Development (Low Risk)
                ('console.log', 'Debug Code', 'low', 'Debug logging in code'),
                ('print', 'Debug Code', 'low', 'Print statement - may leak info'),
                ('debugger', 'Debug Code', 'low', 'Debugger statement'),
                ('assert', 'Debug Code', 'low', 'Assert statement')
            ) AS t(pattern_name, risk_category, risk_level, description)
        ),
        -- Find all function calls in the AST
        calls AS (
            SELECT
                a.node_id,
                a.file_path,
                a.language,
                a.name,
                a.start_line,
                a.peek
            FROM ast a
            WHERE is_function_call(a.semantic_type)
              AND a.name IS NOT NULL AND a.name != ''
        ),
        -- Find the containing function for each call
        containing_funcs AS (
            SELECT
                c.node_id AS call_node_id,
                c.file_path AS call_file_path,
                f.name AS function_name
            FROM calls c
            LEFT JOIN ast f
              ON f.file_path = c.file_path
             AND f.node_id < c.node_id
             AND c.node_id <= f.node_id + f.descendant_count
             AND is_function_definition(f.semantic_type)
             AND f.name IS NOT NULL AND f.name != ''
            QUALIFY ROW_NUMBER() OVER (PARTITION BY c.file_path, c.node_id ORDER BY f.node_id DESC) = 1
        ),
        -- Match calls against security patterns
        -- Checks call name and peek (context) for qualified names like pickle.load
        findings AS (
            SELECT
                c.file_path,
                c.language,
                c.start_line,
                COALESCE(cf.function_name, '<module>') AS function_name,
                p.risk_category,
                p.risk_level,
                p.description AS finding,
                c.name AS matched_pattern,
                c.peek AS context
            FROM calls c
            JOIN security_patterns p
              ON c.name = p.pattern_name
              OR c.name LIKE '%.' || p.pattern_name
              OR c.name LIKE p.pattern_name || '.%'
              OR c.peek LIKE '%' || p.pattern_name || '%'
            LEFT JOIN containing_funcs cf
              ON cf.call_node_id = c.node_id
             AND cf.call_file_path = c.file_path
        )
    SELECT
        fi.file_path,
        fi.language,
        fi.start_line,
        fi.function_name,
        fi.risk_category,
        fi.risk_level,
        fi.finding,
        fi.matched_pattern,
        fi.context
    FROM findings fi
    ORDER BY
        CASE fi.risk_level WHEN 'high' THEN 1 WHEN 'medium' THEN 2 ELSE 3 END,
        fi.file_path, fi.start_line;

-- Find potentially dead (unused) code
-- Identifies functions and classes that are never referenced in the codebase.
-- Note: This is heuristic - cannot detect dynamic usage or cross-file references
-- when analyzing a single file. Best used on entire codebase.
-- Usage: SELECT * FROM ast_dead_code('src/**/*.py')
-- ----------------------------------------------------------------------------
-- ast_dead_code: Definitions with no reference elsewhere in the source, with the reason
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_dead_code(source, language := NULL) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- All function definitions
        function_defs AS (
            SELECT
                a.node_id,
                a.name,
                a.file_path,
                a.language,
                a.start_line,
                a.end_line,
                a.type,
                'function' AS definition_type
            FROM ast a
            WHERE is_function_definition(a.semantic_type)
              -- #360: a constituent (a C++ definition's declarator) is part of
              -- its function, not a function of its own.
              AND NOT is_constituent(a.flags)
              AND a.name IS NOT NULL AND a.name != ''
              -- Exclude special methods (constructors, dunder methods, etc.)
              AND a.name NOT LIKE '\_\_%' ESCAPE '\'
              AND a.name NOT IN ('main', 'setup', 'teardown', 'init', 'constructor')
        ),
        -- All class definitions
        class_defs AS (
            SELECT
                a.node_id,
                a.name,
                a.file_path,
                a.language,
                a.start_line,
                a.end_line,
                a.type,
                'class' AS definition_type
            FROM ast a
            WHERE is_class_definition(a.semantic_type)
              AND a.name IS NOT NULL AND a.name != ''
        ),
        -- All definitions combined
        all_defs AS (
            SELECT * FROM function_defs
            UNION ALL
            SELECT * FROM class_defs
        ),
        -- All function calls (references to functions)
        function_calls AS (
            SELECT DISTINCT a.name
            FROM ast a
            WHERE is_function_call(a.semantic_type)
              AND a.name IS NOT NULL AND a.name != ''
        ),
        -- All identifier references (for classes and other references)
        -- Exclude identifiers that are the name of a definition (parent is definition type)
        identifier_refs AS (
            SELECT DISTINCT a.name
            FROM ast a
            LEFT JOIN ast parent
              ON parent.node_id = a.parent_id
             AND parent.file_path = a.file_path
            WHERE is_identifier(a.semantic_type)
              AND a.name IS NOT NULL AND a.name != ''
              -- Exclude identifiers that are names within definitions
              AND (parent.semantic_type IS NULL
                   OR (NOT is_function_definition(parent.semantic_type)
                       AND NOT is_class_definition(parent.semantic_type)))
        ),
        -- All references combined
        all_refs AS (
            SELECT name FROM function_calls
            UNION
            SELECT name FROM identifier_refs
        ),
        -- Find definitions that are never referenced
        dead_code AS (
            SELECT
                d.file_path,
                d.name,
                d.language,
                d.start_line,
                d.end_line,
                d.type,
                d.definition_type,
                'Never referenced in codebase' AS reason
            FROM all_defs d
            WHERE NOT EXISTS (
                SELECT 1 FROM all_refs r
                WHERE r.name = d.name
            )
        )
    SELECT
        dc.file_path,
        dc.name,
        dc.language,
        dc.start_line,
        dc.end_line,
        dc.type,
        dc.definition_type,
        dc.reason
    FROM dead_code dc
    ORDER BY dc.file_path, dc.start_line;

-- =============================================================================
-- Call Extraction
-- =============================================================================

-- Extract all function/method calls from source code
-- Returns one row per call site with the containing function (caller) identified.
-- Uses scope-aware attribution: nested function calls belong to the inner function.
-- Usage: SELECT * FROM ast_get_calls('src/**/*.py')
-- Usage: SELECT * FROM ast_get_calls('src/main.py') WHERE call_type = 'method'
-- See also: ast_callees/ast_callers in scope_resolution.sql for simpler
-- caller/callee pairs without call-type classification.
-- ----------------------------------------------------------------------------
-- ast_get_calls: Call sites in the source, with the enclosing function
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_get_calls(source, language := NULL) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        calls AS (
            SELECT
                a.node_id,
                a.name,
                a.type,
                a.peek,
                a.file_path,
                a.language,
                a.start_line,
                a.scope.function AS scope_function
            FROM ast a
            WHERE is_function_call(a.semantic_type)
              AND a.name IS NOT NULL AND a.name != ''
        ),
        call_targets AS (
            SELECT
                c.node_id AS call_id,
                c.file_path AS call_file_path,
                child.type AS target_type
            FROM calls c
            JOIN ast child
              ON child.file_path = c.file_path
             AND child.parent_id = c.node_id
             AND child.sibling_index = 0
        ),
        calls_with_caller AS (
            SELECT
                c.node_id,
                c.name AS called_name,
                c.type AS call_node_type,
                c.peek,
                c.file_path,
                c.language,
                c.start_line,
                ct.target_type,
                f.node_id AS caller_node_id,
                f.name AS caller_name
            FROM calls c
            LEFT JOIN call_targets ct
              ON ct.call_id = c.node_id
             AND ct.call_file_path = c.file_path
            LEFT JOIN ast f
              ON f.node_id = c.scope_function
             AND f.file_path = c.file_path
        )
    SELECT
        cwc.file_path,
        COALESCE(cwc.caller_name, '<module>') AS caller_name,
        cwc.called_name,
        cwc.peek AS call_expression,
        CASE
            WHEN cwc.call_node_type IN ('new_expression', 'object_creation_expression',
                                         'constructor_invocation', 'init_expression',
                                         'composite_literal', 'struct_expression')
                THEN 'constructor'
            WHEN cwc.call_node_type IN ('macro_invocation')
                THEN 'macro'
            WHEN cwc.target_type IN ('attribute', 'member_expression',
                                      'field_expression', 'selector_expression',
                                      'navigation_expression', 'field_access')
                THEN 'method'
            ELSE 'function'
        END AS call_type,
        cwc.language,
        cwc.start_line,
        cwc.node_id,
        cwc.caller_node_id
    FROM calls_with_caller cwc
    ORDER BY cwc.file_path, cwc.start_line;

-- Build a call graph from source code
-- Returns aggregated caller→callee pairs with call counts.
-- Usage: SELECT * FROM ast_call_graph('src/**/*.py') ORDER BY call_count DESC
-- Usage: SELECT * FROM ast_call_graph('src/**/*.py') WHERE caller = 'main'
-- ----------------------------------------------------------------------------
-- ast_call_graph: Caller to callee edges derived from the call sites
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_call_graph(source, language := NULL) AS TABLE
    WITH
        raw_calls AS (
            SELECT * FROM ast_get_calls(source, language)
        )
    SELECT
        rc.file_path,
        rc.caller_name AS caller,
        rc.called_name AS callee,
        rc.call_type,
        COUNT(*) AS call_count
    FROM raw_calls rc
    GROUP BY rc.file_path, rc.caller_name, rc.called_name, rc.call_type
    ORDER BY rc.file_path, rc.caller_name, rc.called_name;
