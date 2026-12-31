// Auto-generated file - DO NOT EDIT
// Generated from SQL macro files in core/sql_macros/
// Run: python scripts/embed_sql_macros.py
// Note: Large files are split into chunks to handle MSVC's 16KB string literal limit

#pragma once

#include <string>
#include <vector>
#include <utility>

namespace duckdb {

// SQL macro definitions embedded at compile time
static const std::vector<std::pair<std::string, std::string>> EMBEDDED_SQL_MACROS = {
    {"semantic_predicates.sql", R"SQLMACRO(
-- Semantic Type Predicate Macros
-- Convenience functions for filtering by specific semantic types
-- These wrap is_semantic_type() for cleaner queries

-- =============================================================================
-- Definition Predicates
-- =============================================================================

-- Check if semantic_type is a function definition
CREATE OR REPLACE MACRO is_function_definition(st) AS
    is_semantic_type(st, 'DEFINITION_FUNCTION');

-- Check if semantic_type is a class definition
CREATE OR REPLACE MACRO is_class_definition(st) AS
    is_semantic_type(st, 'DEFINITION_CLASS');

-- Check if semantic_type is a variable definition
CREATE OR REPLACE MACRO is_variable_definition(st) AS
    is_semantic_type(st, 'DEFINITION_VARIABLE');

-- Check if semantic_type is a module/namespace definition
CREATE OR REPLACE MACRO is_module_definition(st) AS
    is_semantic_type(st, 'DEFINITION_MODULE');

-- Check if semantic_type is a type definition (typedef, type alias): 0xFA, which
-- is DEFINITION_CLASS (0xF8) refined by Class::ALIAS. It tests the whole byte
-- because is_semantic_type() masks the refinement bits, and there is no
-- 'DEFINITION_TYPE' name. An alias is also a class: is_class_definition(st)
-- stays true for it, so test this predicate before the class one.
CREATE OR REPLACE MACRO is_type_definition(st) AS
    st = 250;

-- =============================================================================
-- Computation Predicates
-- =============================================================================

-- Check if semantic_type is a function/method call
CREATE OR REPLACE MACRO is_function_call(st) AS
    is_semantic_type(st, 'COMPUTATION_CALL');

-- Check if semantic_type is a member/property access
CREATE OR REPLACE MACRO is_member_access(st) AS
    is_semantic_type(st, 'COMPUTATION_ACCESS');

-- =============================================================================
-- Literal Predicates
-- =============================================================================

-- Check if semantic_type is a string literal
CREATE OR REPLACE MACRO is_string_literal(st) AS
    is_semantic_type(st, 'LITERAL_STRING');

-- Check if semantic_type is a number literal
CREATE OR REPLACE MACRO is_number_literal(st) AS
    is_semantic_type(st, 'LITERAL_NUMBER');

-- Check if semantic_type is a boolean literal
CREATE OR REPLACE MACRO is_boolean_literal(st) AS
    is_semantic_type(st, 'LITERAL_BOOLEAN');

-- Check if semantic_type is any literal type
CREATE OR REPLACE MACRO is_literal(st) AS
    is_semantic_type(st, 'LITERAL');

-- =============================================================================
-- Flow Control Predicates
-- =============================================================================

-- Check if semantic_type is a conditional (if/switch/match)
CREATE OR REPLACE MACRO is_conditional(st) AS
    is_semantic_type(st, 'FLOW_CONDITIONAL');

-- Check if semantic_type is a loop (for/while/do)
CREATE OR REPLACE MACRO is_loop(st) AS
    is_semantic_type(st, 'FLOW_LOOP');

-- Check if semantic_type is a jump (return/break/continue/throw)
CREATE OR REPLACE MACRO is_jump(st) AS
    is_semantic_type(st, 'FLOW_JUMP');

-- =============================================================================
-- Organization Predicates
-- =============================================================================

-- Check if semantic_type is a block/scope
CREATE OR REPLACE MACRO is_block(st) AS
    is_semantic_type(st, 'ORGANIZATION_BLOCK');

-- Check if semantic_type is a list/array/container
CREATE OR REPLACE MACRO is_list(st) AS
    is_semantic_type(st, 'ORGANIZATION_LIST');

-- =============================================================================
-- Operator Predicates
-- =============================================================================

-- Check if semantic_type is an assignment
CREATE OR REPLACE MACRO is_assignment(st) AS
    is_semantic_type(st, 'OPERATOR_ASSIGNMENT');

-- Check if semantic_type is a comparison
CREATE OR REPLACE MACRO is_comparison(st) AS
    is_semantic_type(st, 'OPERATOR_COMPARISON');

-- Check if semantic_type is an arithmetic operation
CREATE OR REPLACE MACRO is_arithmetic(st) AS
    is_semantic_type(st, 'OPERATOR_ARITHMETIC');

-- Check if semantic_type is a logical operation (and/or/not)
CREATE OR REPLACE MACRO is_logical(st) AS
    is_semantic_type(st, 'OPERATOR_LOGICAL');

-- =============================================================================
-- External/Import Predicates
-- =============================================================================

-- Check if semantic_type is an import statement
CREATE OR REPLACE MACRO is_import(st) AS
    is_semantic_type(st, 'EXTERNAL_IMPORT');

-- Check if semantic_type is an export statement
CREATE OR REPLACE MACRO is_export(st) AS
    is_semantic_type(st, 'EXTERNAL_EXPORT');

-- Check if semantic_type is a foreign function interface
CREATE OR REPLACE MACRO is_foreign(st) AS
    is_semantic_type(st, 'EXTERNAL_FOREIGN');

-- =============================================================================
-- Metadata Predicates
-- =============================================================================

-- Check if semantic_type is a comment
CREATE OR REPLACE MACRO is_comment(st) AS
    is_semantic_type(st, 'METADATA_COMMENT');

-- Check if semantic_type is an annotation/decorator
CREATE OR REPLACE MACRO is_annotation(st) AS
    is_semantic_type(st, 'METADATA_ANNOTATION');

-- Check if semantic_type is a preprocessor directive
CREATE OR REPLACE MACRO is_directive(st) AS
    is_semantic_type(st, 'METADATA_DIRECTIVE');

-- =============================================================================
-- Type Predicates
-- =============================================================================

-- Check if semantic_type is a primitive type
CREATE OR REPLACE MACRO is_type_primitive(st) AS
    is_semantic_type(st, 'TYPE_PRIMITIVE');

-- Check if semantic_type is a composite type (struct, union, tuple)
CREATE OR REPLACE MACRO is_type_composite(st) AS
    is_semantic_type(st, 'TYPE_COMPOSITE');

-- Check if semantic_type is a reference/pointer type
CREATE OR REPLACE MACRO is_type_reference(st) AS
    is_semantic_type(st, 'TYPE_REFERENCE');

-- Check if semantic_type is a generic/template type
CREATE OR REPLACE MACRO is_type_generic(st) AS
    is_semantic_type(st, 'TYPE_GENERIC');

-- =============================================================================
-- qualified_name Helpers
-- =============================================================================
--
-- qualified_name is a LIST(STRUCT(semantic_type, name, index)) column: one
-- segment per scope level, outermost → innermost. These macros render or
-- query the list without making users write list_transform/list_filter
-- boilerplate for the common cases.

-- Render a qualified_name as the legacy bracket form "C[Foo] F[bar] V[x][2]".
-- Useful for display, logging, and test assertions. The index "[N]" suffix
-- is omitted for N=1 so the common case stays clean, matching the pre-v1.7
-- bracket format string.
--
-- Example:
--   SELECT name, ast_qualified_name_as_string(qualified_name)
--   FROM read_ast('src/main.py')
--   WHERE is_definition(semantic_type);
CREATE OR REPLACE MACRO ast_qualified_name_as_string(qn) AS (
    CASE
        WHEN qn IS NULL OR len(qn) = 0 THEN NULL
        ELSE list_aggregate(
            list_transform(qn, lambda s:
                CASE
                    WHEN is_function_definition(s.semantic_type) THEN 'F'
                    WHEN is_class_definition(s.semantic_type) THEN 'C'
                    WHEN is_variable_definition(s.semantic_type) THEN 'V'
                    WHEN is_module_definition(s.semantic_type) THEN 'M'
                    WHEN is_semantic_type(s.semantic_type, 'IMPORT') THEN 'I'
                    WHEN is_semantic_type(s.semantic_type, 'EXPORT') THEN 'E'
                    ELSE '?'
                END
                || '[' || s.name || ']'
                || CASE WHEN s.index > 1 THEN '[' || s.index::VARCHAR || ']' ELSE '' END
            ),
            'string_agg', ' '
        )
    END
);

)SQLMACRO"},
    {"file_utilities.sql", R"SQLMACRO(
-- File Utility Macros
-- Scalar functions for extracting source code from files
--
-- For full-featured line reading (globs, line specs, context windows, lateral joins),
-- use the duckdb_read_lines extension: https://github.com/teaguesterling/duckdb_read_lines

-- =============================================================================
-- Source Extraction - Scalar Macros (return single value)
-- =============================================================================

-- Extract source code for an AST node given file_path, start_line, end_line
-- Returns lines as a single newline-joined string
-- ----------------------------------------------------------------------------
-- ast_get_source: Raw source text for a line range of a file
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_get_source(file_path, start_line, end_line) AS (
    WITH file_content AS (
        SELECT string_split(content, E'\n') as lines
        FROM read_text(file_path)
    ),
    line_nums AS (
        SELECT lines, generate_series(1, len(lines)) as line_numbers
        FROM file_content
    ),
    all_lines AS (
        SELECT
            UNNEST(line_numbers) AS line_number,
            lines[UNNEST(line_numbers)] AS line
        FROM line_nums
    )
    SELECT string_agg(line, E'\n' ORDER BY line_number)
    FROM all_lines
    WHERE line_number >= start_line AND line_number <= end_line
);

-- Get source with line numbers prefixed (useful for display)
-- ----------------------------------------------------------------------------
-- ast_get_source_numbered: Source text for a line range, each line prefixed with its number
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_get_source_numbered(file_path, start_line, end_line) AS (
    WITH file_content AS (
        SELECT string_split(content, E'\n') as lines
        FROM read_text(file_path)
    ),
    line_nums AS (
        SELECT lines, generate_series(1, len(lines)) as line_numbers
        FROM file_content
    ),
    all_lines AS (
        SELECT
            UNNEST(line_numbers) AS line_number,
            lines[UNNEST(line_numbers)] AS line
        FROM line_nums
    )
    SELECT string_agg(
        printf('%4d: %s', line_number, line),
        E'\n' ORDER BY line_number
    )
    FROM all_lines
    WHERE line_number >= start_line AND line_number <= end_line
);

-- =============================================================================
-- Source Lookup - Table Macro (find definition by name, return numbered source)
-- =============================================================================

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
--
-- WHY THIS ONE TAKES A SECOND ARGUMENT, unlike the other `_from` variants of
-- the M2 stage 3 split. The result carries the SOURCE TEXT of each match, and a
-- node table holds no source text -- only line numbers. So the paths come along
-- as `files`, which is read with read_text() exactly as the path-taking twin
-- reads them, in the same way ast_unparse_exact_from(ast_table, files, ...)
-- takes both. There is no `language` parameter, because a parsed table carries
-- its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_source_of_from('my_ast', 'src/**/*.py', 'process_payment');
--   SELECT * FROM ast_source_of_from('my_ast', 'src/**/*.py', 'MyClass', kind := 'class');
--
-- `files` AND `ast_table` MUST NAME THE SAME FILES. Pass read_text the same
-- pattern you passed read_ast. The file_contents join below matches
-- read_text(files).filename against the table's file_path after NORMALISING
-- both sides (leading './' stripped, '\' folded to '/'), the rule of
-- ast_unparse_exact_from (ast_unparse.sql:593). The raw file_path the node table
-- carried is what is returned. Normalising makes './x.py' and 'x.py' agree,
-- where an exact-string join used to drop the match.
--
-- The macro RAISES when any matched file has no content row through `files`
-- (the __sof_guard CTE): an absent or mismatched `files` is a failure to locate
-- the source, not an empty search. It names the count, one example path and the
-- remedy, as ast_unparse_exact_from does (ast_unparse.sql:736-741). A table with
-- no matches at all still returns 0 rows. A NULL or empty file_path in the node
-- table raises with its own message (the empty one names tracker/bugs/061,
-- which WAS the duckdb adapter's empty file_path and is now fixed), never the
-- generic remedy. A duckdb parse has a real path and unusable LINES instead,
-- which the last branch catches and names tracker/bugs/043.
-- The guard is a join in the final SELECT, so a consumer that statically asks
-- for no rows (LIMIT 0, WHERE false) prunes it and sees 0 rows; ast_unparse_exact
-- behaves the same way for LIMIT 0. A `files` that covers only SOME of the
-- matched files raises too, so narrowing `files` to a subset is an error.
-- Record: tracker/bugs/058, which carries the measurement and the decision
-- (Teague: "Raise plus the normalising join"). It honours
-- tracker/features/044-v2-m1-contract.md:16 ("no silent-empty (#89)"). The
-- path-taking twin delegates here and passes one pattern twice, so both halves
-- are a no-op for it: MEASURED 0 unmatched rows across four path spellings.
-- #89 itself is CLOSED (tracker/features/046-cpp-selector-engine.md:4).
--
-- Spellings, MEASURED before the fix: a GLOB is normalised by both read_ast and
-- read_text ('./test/data/python/q*.py' and 'test/data/python/q*.py' both yield
-- 'test/data/python/...'); an EXACT path is returned verbatim, so
-- './test/data/python/qualified_names.py' keeps its './'.
--
-- ast_unparse.sql:564-569 reports a third spelling, Windows native backslashes
-- from the globber; that is NOT measured here. Its neighbouring :562-563 says
-- the globber './'-prefixes relative paths, which DISAGREES with the glob
-- measurement above and was not reproduced on this build -- the 0 that column 3
-- of the test's five-count row pinned before 058 was fixed decided it, because
-- a './'-prefixing globber would have put './' on both sides and made that cell 3.
-- ----------------------------------------------------------------------------
-- ast_source_of_from: Source text for matched nodes in a parsed AST table, read from files
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_source_of_from(
    ast_table,
    files,
    target_name,
    kind := NULL
) AS TABLE
    WITH
        matches AS (
            SELECT
                file_path,
                name,
                CASE
                    WHEN is_function_definition(semantic_type) THEN 'function'
                    -- alias before class: an alias is also a class (#467)
                    WHEN is_type_definition(semantic_type) THEN 'type'
                    WHEN is_class_definition(semantic_type) THEN 'class'
                    WHEN is_variable_definition(semantic_type) THEN 'variable'
                    WHEN is_module_definition(semantic_type) THEN 'module'
                    ELSE 'other'
                END AS definition_kind,
                type,
                language,
                start_line,
                end_line
            FROM query_table(ast_table)
            WHERE is_definition(semantic_type)
              AND is_construct(flags)
              -- #360: a constituent is part of a larger definition (a C++
              -- definition's declarator); its source is that definition's.
              AND NOT is_constituent(flags)
              AND name = target_name
              AND (kind IS NULL
                   OR (kind = 'function' AND is_function_definition(semantic_type))
                   OR (kind = 'class' AND is_class_definition(semantic_type))
                   OR (kind = 'variable' AND is_variable_definition(semantic_type))
                   OR (kind = 'module' AND is_module_definition(semantic_type))
                   OR (kind = 'type' AND is_type_definition(semantic_type))
              )
        ),
        -- Read file contents for all matched files. The join key is normalised
        -- on BOTH sides (leading './' stripped, '\' folded to '/'), the rule
        -- of ast_unparse_exact_from (ast_unparse.sql:593); the raw m.file_path
        -- is what is kept and returned.
        file_contents AS (
            SELECT DISTINCT ON (m.file_path)
                m.file_path,
                string_split(fc.content, E'\n') AS lines
            FROM matches m
            JOIN read_text(files) fc
              ON replace(regexp_replace(fc.filename, '^\./', ''), '\', '/')
               = replace(regexp_replace(m.file_path, '^\./', ''), '\', '/')
        ),
        -- A matched file with no content row is a failure to locate the source,
        -- not an empty search (tracker/bugs/058). Raise when ANY matched file is
        -- unjoined, as ast_unparse_exact_from does (ast_unparse.sql:736-741).
        -- No match at all is a real, quiet 0.
        --
        -- Branch order is the precedent's (ast_unparse.sql:704-709): NULL
        -- file_path, then empty, then the generic unjoined path. The NULL branch
        -- has to come first and has to count ROWS: count(DISTINCT file_path)
        -- ignores NULL, and error() given a NULL message returns NULL instead of
        -- raising, so a guard that built its message from a NULL file_path would
        -- fail open into 0 rows. The empty branch keeps its own message because
        -- the generic remedy would tell the caller to do what they already did.
        -- It used to name the duckdb adapter as the cause; tracker/bugs/061 is
        -- now fixed, so the branch is reachable only for a hand-built table. The
        -- '<inline>' branch (parse_ast output) follows ast_unparse.sql:729-735.
        __sof_guard AS (
            SELECT
                CASE
                    WHEN count(*) FILTER (WHERE m.file_path IS NULL) > 0
                        THEN error('ast_source_of_from: ' ||
                                   (count(*) FILTER (WHERE m.file_path IS NULL))::VARCHAR ||
                                   ' matched row(s) have a NULL file_path, so their source ' ||
                                   'cannot be located.')
                    WHEN count(*) FILTER (WHERE m.file_path = '') > 0
                        THEN error('ast_source_of_from: ' ||
                                   (count(*) FILTER (WHERE m.file_path = ''))::VARCHAR ||
                                   ' matched row(s) have an empty file_path, so their source ' ||
                                   'cannot be located. The duckdb adapter used to write one ' ||
                                   '(tracker/bugs/061, fixed: it now reports the real path). ' ||
                                   'A table built another way must carry a file_path, or you ' ||
                                   'must read the source yourself.')
                    WHEN count(*) FILTER (WHERE m.file_path = '<inline>') > 0
                        THEN error('ast_source_of_from: the node table is in-memory ' ||
                                   'parse_ast() output (file_path = ''<inline>''), which has ' ||
                                   'no file to re-read. Parse from a file with ' ||
                                   'read_ast(path), or work from the source string you ' ||
                                   'already have.')
                    WHEN count(DISTINCT m.file_path)
                             FILTER (WHERE fc.file_path IS NULL) > 0
                        THEN error('ast_source_of_from: ' ||
                                   (count(DISTINCT m.file_path)
                                        FILTER (WHERE fc.file_path IS NULL))::VARCHAR ||
                                   ' of ' || count(DISTINCT m.file_path)::VARCHAR ||
                                   ' matched file(s) have no content row in read_text(files) (e.g. ''' ||
                                   (min(m.file_path) FILTER (WHERE fc.file_path IS NULL)) ||
                                   '''); pass the same path or glob used for read_ast.')
                    -- A USABLE PATH IS NOT A USABLE LOCATION. The duckdb
                    -- adapter reports start_line = end_line = 1 for EVERY node
                    -- (tracker/bugs/043), so a numbered slice of those lines is
                    -- the top of the file and not the definition. Until 061 was
                    -- fixed this branch was unreachable: the adapter wrote an
                    -- empty file_path and the branch above caught it first, so
                    -- 043 was shielded by 061 rather than handled. With a real
                    -- path the join now succeeds and the wrong lines would be
                    -- returned as if correct, which is worse than the silent 0
                    -- that tracker/features/044-v2-m1-contract.md:16 forbids.
                    -- Keyed on the language because the node row carries no
                    -- "this adapter has no line information" column, and
                    -- start_line = end_line = 1 is legitimate for a real
                    -- one-line definition. DELETE THIS BRANCH WHEN 043 LANDS.
                    -- Placed last so the caller-fixable causes are named first.
                    WHEN count(*) FILTER (WHERE m.language = 'duckdb') > 0
                        THEN error('ast_source_of_from: ' ||
                                   (count(*) FILTER (WHERE m.language = 'duckdb'))::VARCHAR ||
                                   ' matched row(s) were parsed by the duckdb adapter, ' ||
                                   'which reports start_line = end_line = 1 for every ' ||

)SQLMACRO"
        R"SQLMACRO(
                                   'node (tracker/bugs/043). The file can be read, but ' ||
                                   'the definition cannot be located inside it, so any ' ||
                                   'source returned would be the wrong lines. Parse with ' ||
                                   'a tree-sitter language.')
                    ELSE true
                END AS ok
            FROM matches m
            LEFT JOIN file_contents fc ON fc.file_path = m.file_path
        ),
        -- Build numbered source for each match
        source_output AS (
            SELECT
                m.file_path,
                m.name,
                m.definition_kind,
                m.start_line,
                m.end_line,
                (SELECT string_agg(
                    printf('%4d: %s', line_num, fc.lines[line_num]),
                    E'\n' ORDER BY line_num
                )
                FROM generate_series(m.start_line, m.end_line) AS t(line_num)
                ) AS source
            FROM matches m
            JOIN file_contents fc ON fc.file_path = m.file_path
            JOIN __sof_guard g ON g.ok
        )
    SELECT
        file_path,
        name,
        definition_kind,
        start_line,
        end_line,
        source
    FROM source_output
    ORDER BY file_path, start_line;

-- Look up a definition by name and return its numbered source code
-- Usage:
--   SELECT * FROM ast_source_of('src/**/*.py', 'process_payment');
--   SELECT * FROM ast_source_of('src/**/*.py', 'MyClass', kind := 'class');
--   SELECT * FROM ast_source_of('src/**/*.py', 'handler', language := 'python', kind := 'function');
-- ----------------------------------------------------------------------------
-- ast_source_of: Source text for matched nodes, keyed by file pattern
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_source_of(
    file_patterns,
    target_name,
    language := NULL,
    kind := NULL
) AS TABLE
    -- Parse, then delegate to ast_source_of_from, which holds the match filter,
    -- the read_text join, the projection and the ORDER BY. `file_patterns` is
    -- passed TWICE on purpose: once as the table the nodes come from, once as
    -- the `files` the source lines are read from. That is the coupling this
    -- path-taking form guarantees and the two-argument form makes optional --
    -- which is also why this form cannot reach the mismatch the `_from` banner
    -- warns about.
    WITH __ast_source_of_src AS (
        SELECT * FROM read_ast(file_patterns, language)
    )
    SELECT * FROM ast_source_of_from('__ast_source_of_src', file_patterns,
                                     target_name, kind := kind);

-- =============================================================================
-- Source Extraction - Single Line
-- =============================================================================

-- Get a single line from a file
-- ----------------------------------------------------------------------------
-- ast_get_source_line: A single line of source text from a file
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_get_source_line(file_path, line_num) AS (
    WITH file_content AS (
        SELECT string_split(content, E'\n') as lines
        FROM read_text(file_path)
    )
    SELECT lines[line_num]
    FROM file_content
);
)SQLMACRO"},
    {"tree_navigation.sql", R"SQLMACRO(
-- Tree Navigation Macros
-- Functions for navigating AST parent-child relationships
-- These leverage the DFS pre-order node_id assignment for O(1) subtree queries

-- =============================================================================
-- Direct Relationship Helpers
-- =============================================================================

-- Get immediate children of a node
-- Usage: SELECT * FROM ast_children(my_ast_table, parent_node_id)
-- Note: First argument is a table name (string), second is the parent node_id
-- ----------------------------------------------------------------------------
-- ast_children: Direct children of a node in a parsed AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_children(ast_table, parent_node_id) AS TABLE
    SELECT * FROM query_table(ast_table) WHERE parent_id = parent_node_id;

-- Get arguments of a function call node
-- Returns the actual argument nodes (excludes punctuation like parentheses and commas)
-- Usage: SELECT * FROM ast_call_arguments(my_ast_table, call_node_id)
-- ----------------------------------------------------------------------------
-- ast_call_arguments: Argument nodes of a call, from its argument_list child
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_call_arguments(ast_table, call_node_id) AS TABLE
    WITH
        -- Find the argument_list child of the call node
        arg_list AS (
            SELECT node_id as arg_list_id
            FROM query_table(ast_table)
            WHERE parent_id = call_node_id
              AND type IN ('argument_list', 'arguments', 'actual_parameters')
            LIMIT 1
        ),
        -- Get children of argument_list, excluding punctuation
        args AS (
            SELECT
                ROW_NUMBER() OVER (ORDER BY a.node_id) - 1 AS arg_position,
                a.node_id AS arg_node_id,
                a.name AS arg_name,
                a.type AS arg_type,
                a.peek AS arg_peek,
                a.semantic_type,
                a.start_line,
                a.end_line
            FROM query_table(ast_table) a, arg_list al
            WHERE a.parent_id = al.arg_list_id
              AND a.type NOT IN ('(', ')', ',', 'comment')
        )
    SELECT * FROM args;

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own --
-- which leaves the table as this form's ONLY parameter.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_definitions_from('my_ast')
--
-- Reads name, flags, semantic_type, node_id, parent_id and file_path. A NULL
-- in flags, semantic_type or parent_id returns no rows rather than raising.
-- parent_id is load-bearing since #288/#276: it excludes roots and drives the
-- collapse, so a table without it cannot be answered and is not guessed at.
-- That is the NULL-definite convention issue #81
-- set for the selector attribute filters (see the NULL semantics note in
-- css_selectors.sql), and these macros follow it instead of validating columns.
--
-- What counts, and the reason to call this instead of writing the query
-- yourself (#288, #276; the measured plan is in
-- tracker/roadmap/v1.18.3-name-binding.md):
--
--   BINDING   a named, non-root node whose name role is DEFINITION or
--             DECLARATION -- including a bare name the per-language hook binds
--             (a parameter, a loop target, a catch variable, a destructuring
--             leaf), whose semantic type stays NAME_IDENTIFIER. Or a node with
--             NO name role whose semantic type is a definition kind and which is
--             a construct: the SQL adapter sets no role, so this keeps
--             CREATE TABLE / VIEW / FUNCTION. is_construct() keeps the keyword
--             tokens (def, class, CREATE) out, since a keyword shares the
--             semantic type of the construct it introduces.
--   COLLAPSE  a binding whose DIRECT parent is a binding with the same name is
--             dropped, so `const f = () => {}` is one row, not three. Direct only:
--             a constructor is named after its class with a class body between
--             them, and it is a separate definition.
--   KIND      the strongest kind in the collapsed chain (function > class >
--             type > module > variable), so `const f = () => {}` is a function.
--             A bare hook-bound name is a variable.
--
-- Roots are excluded (parent_id IS NULL): a root names the file, not something
-- the file defines. The same rule serves ast_definitions below and
-- ast_resolve_entity in tree_analysis.sql, which both delegate here.
-- ----------------------------------------------------------------------------
-- ast_definitions_from: Every definition (function, class, variable, module) in a parsed AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_definitions_from(ast_table) AS TABLE
    WITH RECURSIVE
        ast AS (
            SELECT * FROM query_table(ast_table)
        ),
        bindings AS (
            SELECT
                a.*,
                CASE
                    WHEN is_function_definition(a.semantic_type) THEN 'function'
                    -- alias before class: an alias is also a class (#467)
                    WHEN is_type_definition(a.semantic_type) THEN 'type'
                    WHEN is_class_definition(a.semantic_type) THEN 'class'
                    WHEN is_variable_definition(a.semantic_type) THEN 'variable'
                    WHEN is_module_definition(a.semantic_type) THEN 'module'
                    WHEN is_definition(a.semantic_type) THEN 'other'
                    ELSE 'variable'
                END AS own_kind
            FROM ast a
            WHERE a.name IS NOT NULL AND a.name != ''
              AND a.parent_id IS NOT NULL
              -- NULL-definite (#81): the kind is read from semantic_type, so a
              -- NULL there must empty the answer, not default every row to
              -- 'variable'. Without this the role test (TRUE OR NULL) passes.
              AND a.semantic_type IS NOT NULL
              -- #360: a constituent definition is part of a larger one, such
              -- as the function_declarator of a C++ function_definition. The
              -- definition is the row. Narrowed to definition KINDS on
              -- purpose: python's aliased_import is a constituent with a
              -- NAME_DEFINITION role, and it is the binding of its alias.
              AND NOT (is_constituent(a.flags) AND is_definition(a.semantic_type))
              AND (is_name_definition(a.flags)
                   OR is_name_declaration(a.flags)
                   OR (NOT is_name_reference(a.flags)
                       AND is_definition(a.semantic_type)
                       AND is_construct(a.flags)))
        ),
        survivors AS (
            SELECT c.* FROM bindings c
            WHERE NOT EXISTS (
                SELECT 1 FROM bindings p
                WHERE p.file_path = c.file_path AND p.node_id = c.parent_id AND p.name = c.name)
        ),
        chain(file_path, survivor_id, node_id, name, own_kind) AS (
            SELECT file_path, node_id, node_id, name, own_kind FROM survivors
            UNION ALL
            SELECT b.file_path, ch.survivor_id, b.node_id, b.name, b.own_kind
            FROM chain ch
            JOIN bindings b ON b.file_path = ch.file_path AND b.parent_id = ch.node_id AND b.name = ch.name
        ),
        strongest AS (
            SELECT file_path, survivor_id,
                   arg_max(own_kind, CASE own_kind WHEN 'function' THEN 6 WHEN 'type' THEN 5 WHEN 'class' THEN 4
                                     WHEN 'module' THEN 2 WHEN 'variable' THEN 1 ELSE 0 END) AS kind
            FROM chain GROUP BY file_path, survivor_id
        )
    SELECT
        s.name,
        k.kind AS definition_type,
        s.language,
        s.file_path,
        s.start_line,
        s.end_line,
        s.node_id,
        s.type,
        s.semantic_type
    FROM survivors s
    JOIN strongest k ON k.file_path = s.file_path AND k.survivor_id = s.node_id
    -- node_id breaks ties in source order. A function and its bare parameters
    -- share a start line now that parameters are listed, and without it their
    -- order would be whatever the join produced.
    ORDER BY s.file_path, s.start_line, s.node_id;

-- Get all definitions (functions, classes, variables, etc.) with unified categories
-- Usage: SELECT * FROM ast_definitions('src/**/*.py')
-- Usage: SELECT * FROM ast_definitions('src/main.py', language := 'python')
--
-- The rule for what counts as a definition is on ast_definitions_from above.
-- ----------------------------------------------------------------------------
-- ast_definitions: Every definition (function, class, variable, module) in the source
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_definitions(source, language := NULL) AS TABLE
    -- Parse, then delegate to ast_definitions_from, which holds the projection,
    -- the binding rule and the ORDER BY.
    WITH __ast_definitions_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_definitions_from('__ast_definitions_src');

-- Get all descendants of a node (entire subtree)
-- Uses descendant_count for O(1) range-based lookup (nodes are in DFS pre-order)
-- Usage: SELECT * FROM ast_descendants(my_ast_table, ancestor_node_id)
-- ----------------------------------------------------------------------------
-- ast_descendants: Every node beneath an ancestor, via its descendant_count range
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_descendants(ast_table, ancestor_node_id) AS TABLE
    WITH ancestor AS (
        SELECT node_id, descendant_count
        FROM query_table(ast_table)
        WHERE node_id = ancestor_node_id
    )
    SELECT a.*
    FROM query_table(ast_table) a, ancestor anc
    WHERE a.node_id > anc.node_id
      AND a.node_id <= anc.node_id + anc.descendant_count;

-- Get ancestors of a node (path from node to root)
-- Uses recursive CTE following parent_id upward
-- Usage: SELECT * FROM ast_ancestors(my_ast_table, child_node_id)
-- ----------------------------------------------------------------------------
-- ast_ancestors: The ancestor chain from a node up to the root
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_ancestors(ast_table, child_node_id) AS TABLE
    WITH RECURSIVE ancestors AS (
        SELECT * FROM query_table(ast_table) WHERE node_id = child_node_id
        UNION ALL
        SELECT a.*
        FROM query_table(ast_table) a
        JOIN ancestors anc ON a.node_id = anc.parent_id
        WHERE anc.parent_id IS NOT NULL
    )
    SELECT * FROM ancestors;

-- Get sibling nodes (same parent, excluding self)
-- Usage: SELECT * FROM ast_siblings(my_ast_table, target_node_id)
-- ----------------------------------------------------------------------------
-- ast_siblings: Nodes sharing a parent with the target node
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_siblings(ast_table, target_node_id) AS TABLE
    WITH target AS (
        SELECT parent_id FROM query_table(ast_table) WHERE node_id = target_node_id
    )
    SELECT a.*
    FROM query_table(ast_table) a, target t
    WHERE a.parent_id = t.parent_id
      AND a.node_id != target_node_id;

-- =============================================================================
-- Line-Based Navigation
-- =============================================================================

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_containing_line_from('my_ast', 42)
--
-- Reads start_line and end_line. A table whose line columns are NULL returns no
-- rows rather than raising -- the same NULL-definite convention as
-- ast_definitions_from above.
-- ----------------------------------------------------------------------------
-- ast_containing_line_from: Nodes of a parsed AST table whose source span covers a given line number
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_containing_line_from(ast_table, line_num) AS TABLE
    WITH ast AS (
        SELECT * FROM query_table(ast_table)
    )
    SELECT a.*
    FROM ast a
    WHERE a.start_line <= line_num AND a.end_line >= line_num
    ORDER BY (a.end_line - a.start_line), a.start_line;

-- Find all nodes that contain a specific line
-- Returns nodes ordered by specificity (smallest span first)
-- Usage: SELECT * FROM ast_containing_line('src/main.py', 42)
-- ----------------------------------------------------------------------------
-- ast_containing_line: Nodes whose source span covers a given line number
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_containing_line(source, line_num, language := NULL) AS TABLE
    -- Parse, then delegate to ast_containing_line_from, which holds the
    -- predicate and the specificity ORDER BY.
    WITH __ast_containing_line_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_containing_line_from('__ast_containing_line_src', line_num);


)SQLMACRO"
        R"SQLMACRO(
-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_in_range_from('my_ast', 10, 20)
--
-- Reads start_line and end_line. A table whose line columns are NULL returns no
-- rows rather than raising -- the same NULL-definite convention as
-- ast_definitions_from above.
-- ----------------------------------------------------------------------------
-- ast_in_range_from: Nodes of a parsed AST table whose source span falls inside a line range
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_in_range_from(ast_table, range_start, range_end) AS TABLE
    WITH ast AS (
        SELECT * FROM query_table(ast_table)
    )
    SELECT a.*
    FROM ast a
    WHERE a.start_line >= range_start AND a.end_line <= range_end;

-- Get all nodes within a line range
-- Usage: SELECT * FROM ast_in_range('src/main.py', 10, 20)
-- ----------------------------------------------------------------------------
-- ast_in_range: Nodes whose source span falls inside a line range
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_in_range(source, range_start, range_end, language := NULL) AS TABLE
    -- Parse, then delegate to ast_in_range_from, which holds the predicate.
    WITH __ast_in_range_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_in_range_from('__ast_in_range_src', range_start, range_end);

-- =============================================================================
-- Scope-Aware Helpers
-- =============================================================================

-- Get all nodes inside a function, EXCLUDING nested function bodies
-- This is essential for accurate complexity analysis - avoids double-counting
-- nested function internals as part of the outer function's complexity.
-- Usage: SELECT * FROM ast_function_scope(my_ast_table, function_node_id)
-- ----------------------------------------------------------------------------
-- ast_function_scope: Every node inside one function definition
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_function_scope(ast_table, func_node_id) AS TABLE
    WITH
        -- Get the function node itself
        func AS (
            SELECT node_id, descendant_count
            FROM query_table(ast_table)
            WHERE node_id = func_node_id
        ),
        -- Get all descendants of this function
        descendants AS (
            SELECT a.*
            FROM query_table(ast_table) a, func f
            WHERE a.node_id > f.node_id
              AND a.node_id <= f.node_id + f.descendant_count
        ),
        -- Find nested function definitions (excluding the function itself)
        nested_funcs AS (
            SELECT node_id, descendant_count
            FROM descendants
            WHERE is_function_definition(semantic_type)
              -- #360: a constituent is not nested; its subtree (a C++
              -- declarator's parameters) is in the function's scope.
              AND NOT is_constituent(flags)
        )
    -- Return descendants that are NOT inside any nested function
    SELECT d.*
    FROM descendants d
    WHERE NOT EXISTS (
        SELECT 1 FROM nested_funcs nf
        WHERE d.node_id > nf.node_id
          AND d.node_id <= nf.node_id + nf.descendant_count
    );

-- Get direct members of a class (methods, fields, nested classes)
-- Returns the member definition nodes themselves, not their internal contents.
-- Useful for class structure analysis without descending into method bodies.
-- Usage: SELECT name, type FROM ast_class_members(my_ast_table, class_node_id)
-- ----------------------------------------------------------------------------
-- ast_class_members: Members declared directly inside one class
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_class_members(ast_table, class_node_id) AS TABLE
    WITH
        -- Get the class node
        class AS (
            SELECT node_id, descendant_count
            FROM query_table(ast_table)
            WHERE node_id = class_node_id
        ),
        -- Get all descendants of the class
        descendants AS (
            SELECT a.*
            FROM query_table(ast_table) a, class c
            WHERE a.node_id > c.node_id
              AND a.node_id <= c.node_id + c.descendant_count
        ),
        -- Find all named definition nodes within the class
        -- Excludes syntactic tokens like 'class'/'def' keywords via flag check
        all_defs AS (
            SELECT node_id, descendant_count, name, type, semantic_type,
                   start_line, end_line, depth, parent_id, peek, file_path, language
            FROM descendants
            WHERE is_definition(semantic_type)
              AND is_construct(flags)
              AND name IS NOT NULL AND name != ''
        )
    -- Return definitions that are NOT nested inside other definitions
    -- (i.e., direct members of the class, not locals inside methods)
    SELECT d.*
    FROM all_defs d
    WHERE NOT EXISTS (
        SELECT 1 FROM all_defs other
        WHERE other.node_id != d.node_id
          AND d.node_id > other.node_id
          AND d.node_id <= other.node_id + other.descendant_count
    );

-- Resolve nearest definition ancestor for each definition node
-- Walks up parent_id, skipping organizational/structural nodes (e.g., blocks),
-- until it finds an ancestor that is itself a definition.
-- Returns (node_id, def_name, kind, parent_def_name, parent_def_kind, parent_def_node_id)
-- Usage: SELECT * FROM ast_definition_parent('my_ast_table')
-- ----------------------------------------------------------------------------
-- ast_definition_parent: The nearest enclosing definition for every node in an AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_definition_parent(ast_table) AS TABLE
    WITH RECURSIVE def_parent AS (
        -- Start: each definition node with its immediate parent
        SELECT
            d.node_id,
            d.name AS def_name,
            d.semantic_type AS def_type,
            d.parent_id AS current_parent_id,
            0 AS hops
        FROM query_table(ast_table) d
        WHERE is_definition(d.semantic_type)
          AND is_construct(d.flags)
          AND d.name IS NOT NULL AND d.name != ''
          AND d.depth >= 1

        UNION ALL

        -- Walk up: if current parent isn't a definition, go to its parent
        SELECT
            dp.node_id,
            dp.def_name,
            dp.def_type,
            p.parent_id AS current_parent_id,
            dp.hops + 1
        FROM def_parent dp
        JOIN query_table(ast_table) p ON dp.current_parent_id = p.node_id
        WHERE NOT is_definition(p.semantic_type) AND dp.hops < 10
    )
    SELECT
        dp.node_id,
        dp.def_name,
        semantic_type_to_string(dp.def_type) AS kind,
        p.name AS parent_def_name,
        semantic_type_to_string(p.semantic_type) AS parent_def_kind,
        p.node_id AS parent_def_node_id
    FROM def_parent dp
    JOIN query_table(ast_table) p ON dp.current_parent_id = p.node_id
    WHERE is_definition(p.semantic_type);
)SQLMACRO"},
    {"tree_analysis.sql", R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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
)SQLMACRO"},
    {"pattern_matching.sql", R"SQLMACRO(
-- =============================================================================
-- Pattern Matching Macros for AST Querying
-- =============================================================================
--
-- Pattern-by-example matching system that allows users to write code patterns
-- with placeholders to find matching AST structures.
--
-- WILDCARD SYNTAX (two forms):
--
--   Simple wildcards (exact position matching):
--     __X__      Named wildcard - captures matched node as 'X'
--     __         Anonymous wildcard - matches any node but doesn't capture
--
--   Extended wildcards (with rules):
--     %__X<*>__%     Named variadic: matches 0 or more siblings
--     %__X<+>__%     Named variadic: matches 1 or more siblings
--     %__<*>__%      Anonymous variadic: matches 0 or more siblings (no capture)
--     %__<+>__%      Anonymous variadic: matches 1 or more siblings (no capture)
--     %__X<type=T>__%  Type constraint: only match nodes of type T
--
-- PARAMETERS:
--   match_syntax := false  - Include punctuation/delimiters in matching
--   match_by := 'type'     - Match on 'type' (tree-sitter) or 'semantic_type' (cross-language)
--   depth_fuzz := 0        - Allow +/- N levels of depth flexibility for cross-language matching
--
-- EXAMPLES:
--   -- Find all func() calls in Python files, capture the argument
--   SELECT * FROM ast_match('src/**/*.py', 'my_func(__X__)');
--
--   -- Find 3-arg calls with literal 2 in middle, capture func and last arg
--   SELECT * FROM ast_match('src/**/*.py', '__F__(__, 2, __X__)');
--
--   -- Explicit language (also used for pattern parsing)
--   SELECT * FROM ast_match('src/**/*.py', '__F__(__X__)', language := 'python', match_by := 'semantic_type');
--
--   -- Variadic: Find functions with ANY body that ends with return
--   SELECT * FROM ast_match('src/**/*.py', 'def __F__(__):
--       %__BODY<*>__%
--       return __Y__');
--
--   -- Access captures (LIST-valued, use [1] for single wildcards)
--   SELECT ast_capture(captures, 'X').name FROM ast_match(...);
--   SELECT captures['X'][1].name FROM ast_match(...);  -- equivalent
--
--   -- Variadic captures return multi-element lists
--   SELECT captures['BODY'] FROM ast_match(...);  -- list of matched nodes
--
-- NOTE: Simple wildcards use UPPERCASE (__NAME__), Python dunders use lowercase (__init__)
--       so they don't conflict. Extended wildcards use %__NAME<rules>__% syntax.
--
-- =============================================================================

-- =============================================================================
-- Helper Macros
-- =============================================================================

-- Check if name is a wildcard pattern:
--   __X__  - named wildcard (captures as 'X')
--   __     - anonymous wildcard (matches but doesn't capture)
CREATE OR REPLACE MACRO is_pattern_wildcard(name) AS
    name IS NOT NULL AND (
        name = '__' OR  -- anonymous wildcard
        regexp_matches(name, '^__[A-Z][A-Z0-9_]*__$')  -- named wildcard
    );

-- Extract capture name from wildcard (NULL for anonymous __)
CREATE OR REPLACE MACRO wildcard_capture_name(name) AS
    CASE
        WHEN name = '__' THEN NULL  -- anonymous, no capture
        WHEN regexp_matches(name, '^__[A-Z][A-Z0-9_]*__$')
            THEN substring(name, 3, length(name) - 4)
        ELSE NULL
    END;

-- Mask off language-specific bits (0-1) for cross-language semantic type comparison
-- Semantic type layout: [ ss kk tt ll ] where ll = language-specific bits
-- Clearing the low 2 bits == flooring to a multiple of 4: (x // 4) * 4 equals
-- x & 0xFC for the whole UTINYINT domain (0-255).
-- Deliberately arithmetic, NOT bitwise: on DuckDB v1.5+ `&` lives in the
-- core_functions extension, which is not loaded while sitting_duck registers
-- its embedded macros in a from-source dev shell — a `&` here makes the
-- extension fail to LOAD (issue #82).
CREATE OR REPLACE MACRO semantic_type_base(sem_type) AS
    ((sem_type::INTEGER // 4) * 4)::UTINYINT;

-- =============================================================================
-- Extended Wildcard Preprocessor
-- =============================================================================
--
-- TWO SYNTAXES SUPPORTED:
--
-- Legacy syntax: %__NAME<rules>__%
--   %__BODY<*>__%     - Named variadic
--   %__<*>__%         - Anonymous variadic
--
-- HTML syntax: %__<NAME modifiers attrs>__%  (Phase 1)
--   %__<BODY*>__%                    - Named variadic
--   %__<*>__%                        - Anonymous variadic
--   %__<X* type=identifier>__%       - With constraints
--   %__<BODY* max-descendants=10>__% - With numeric constraints
--
-- Modifiers: * (0+ siblings), + (1+ siblings), ~ (negate), ? (optional), ** (recursive)
-- Attributes: type=, not-type=, name=, semantic=, min-descendants=, max-descendants=, etc.

-- =============================================================================
-- HTML Wildcard Parser (regex-based for macro compatibility)
-- =============================================================================
-- NOTE: A parse_ast_objects() scalar function would enable using tree-sitter HTML
-- here instead of regex. See tracker/features/031-extended-wildcard-rules.md

-- Parse a single HTML wildcard tag: <NAME modifiers attrs>
-- Returns struct with all parsed fields
CREATE OR REPLACE MACRO parse_html_wildcard(html_str) AS {
    name: COALESCE(
        NULLIF(regexp_extract(html_str, '<([A-Z_][A-Z0-9_]*)', 1), ''),
        '_'
    ),
    variadic_star: regexp_matches(html_str, '\*') AND NOT regexp_matches(html_str, '\*\*'),
    variadic_plus: regexp_matches(html_str, '\+'),
    negate: regexp_matches(html_str, '~'),
    optional: regexp_matches(html_str, '\?'),
    recursive: regexp_matches(html_str, '\*\*'),
    type_constraint: NULLIF(regexp_extract(html_str, '[ ]type=([A-Za-z_][A-Za-z0-9_]*)', 1), ''),
    not_type_constraint: NULLIF(regexp_extract(html_str, 'not-type=([A-Za-z_][A-Za-z0-9_]*)', 1), ''),
    name_constraint: NULLIF(regexp_extract(html_str, '[ ]name=([A-Za-z_][A-Za-z0-9_]*)', 1), ''),
    name_pattern: NULLIF(regexp_extract(html_str, 'name-pattern=([^ >]+)', 1), ''),
    semantic_constraint: NULLIF(regexp_extract(html_str, 'semantic=([A-Z_]+)', 1), ''),
    min_descendants: TRY_CAST(NULLIF(regexp_extract(html_str, 'min-descendants=([0-9]+)', 1), '') AS INTEGER),
    max_descendants: TRY_CAST(NULLIF(regexp_extract(html_str, 'max-descendants=([0-9]+)', 1), '') AS INTEGER),
    min_children: TRY_CAST(NULLIF(regexp_extract(html_str, 'min-children=([0-9]+)', 1), '') AS INTEGER),
    max_children: TRY_CAST(NULLIF(regexp_extract(html_str, 'max-children=([0-9]+)', 1), '') AS INTEGER)
};

-- =============================================================================
-- Legacy Syntax Support
-- =============================================================================

-- NOTE (issue #82): the former helper macros extract_wildcard_rules() and
-- get_variadic_names() were removed here. They were unused (no callers in any
-- SQL macro, C++ code, test, or doc — the parse_pattern pipeline does its
-- variadic/recursive detection inline via pattern_has_variadic(),
-- pattern_has_recursive() and position() checks below), and their `list()`
-- aggregate is core_functions-only on DuckDB v1.5+, which made scalar-macro
-- registration — and therefore LOAD of the whole extension — fail in a
-- from-source dev shell where core_functions is not yet loaded.

-- =============================================================================
-- Pattern Cleaning (handles both syntaxes)
-- =============================================================================

-- Clean pattern: convert extended wildcards to simple __NAME__ or __
-- Handles both legacy %__NAME<rules>__% and HTML %__<NAME* attrs>__% syntax
-- Order matters: more specific patterns first, then catch-alls
CREATE OR REPLACE MACRO clean_pattern(pattern_str) AS
    regexp_replace(
        regexp_replace(
            regexp_replace(
                regexp_replace(pattern_str,
                    -- Step 1: Legacy named %__NAME<rules>__% -> __NAME__
                    '%__([A-Z][A-Z0-9_]*)<[^>]+>__%', '__\1__', 'g'),
                -- Step 2: HTML named %__<NAME...>__% -> __NAME__ (must come before anonymous!)
                '%__<([A-Z_][A-Z0-9_]*)[^>]*>__%', '__\1__', 'g'),
            -- Step 3: Legacy anonymous %__<rules>__% -> __
            '%__<[^>]+>__%', '__', 'g'),
        -- Step 4: Catch any remaining (shouldn't be any, but safety)
        '%__<[*+~?][^>]*>__%', '__', 'g');

-- Check if pattern contains any variadic wildcards (either syntax)
-- Legacy: %__X<*>__%, %__X<+>__%, %__X<?>__%, %__X<~>__%
-- HTML: %__<X*>__%, %__<X+>__%, %__<X?>__%, %__<X~>__%
-- NOTE: This intentionally matches <**> too — callers must check recursive separately
CREATE OR REPLACE MACRO pattern_has_variadic(pattern_str) AS
    -- Legacy syntax: <*>, <+>, <?>, <~> inside %__...__%
    regexp_matches(pattern_str, '%__[A-Z]*<[^>]*[*+?~][^>]*>__%')
    -- HTML syntax: *, +, ?, ~ as modifier inside %__<...>__%
    OR regexp_matches(pattern_str, '%__<[^>]*[*+?~][^>]*>__%');

-- Check if pattern contains any recursive wildcards (<**> syntax)
-- Legacy: %__X<**>__% or HTML: %__<X**>__%
CREATE OR REPLACE MACRO pattern_has_recursive(pattern_str) AS
    -- Legacy syntax: <**> inside %__...__%
    regexp_matches(pattern_str, '%__[A-Z]*<\*\*>__%')
    -- HTML syntax: ** as modifier inside %__<...>__%
    OR regexp_matches(pattern_str, '%__<[A-Z_]*\*\*[^*>]*>__%');

-- =============================================================================
-- Pattern Parsing (Table Macro - for inspection)
-- =============================================================================

-- Note: ast_pattern parses a CLEANED pattern (no %__X<rules>__% syntax)
-- Use clean_pattern() before calling ast_pattern if you have extended wildcards
-- ----------------------------------------------------------------------------
-- ast_pattern: Parse a pattern string into its node sequence
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_pattern(pattern_str, language) AS TABLE
    WITH
        pattern_raw AS (
            SELECT * FROM parse_ast(pattern_str, language)
        ),
        root_depth AS (
            SELECT MIN(depth) as min_depth
            FROM pattern_raw
            WHERE type NOT IN ('module', 'expression_statement', 'program', 'source_file',
                              'compilation_unit', 'document', 'source', 'script')
        )
    SELECT
        node_id as pattern_node_id,
        depth - (SELECT min_depth FROM root_depth) as rel_depth,
        sibling_index,
        type as pattern_type,
        name as pattern_name,
        semantic_type as pattern_semantic_type,
        descendant_count,
        is_pattern_wildcard(name) as is_wildcard,
        wildcard_capture_name(name) as capture_name,
        -- Bug #009 fixed: IS_SYNTAX_ONLY is now auto-set for PARSER_DELIMITER/PUNCTUATION
        is_syntax_only(flags) as is_syntax,
        -- Is this node a parsing artifact wrapper around a wildcard?
        -- When wildcards are parsed as code, they produce expression_statement wrappers.
        -- These wrappers should be ignored when determining which siblings to exclude
        -- from variadic capture. Only expression_statement-type wrappers qualify.
        NOT is_pattern_wildcard(name)
        AND type IN ('expression_statement', 'expression')
        AND EXISTS (
            SELECT 1 FROM pattern_raw p2
            WHERE p2.parent_id = pattern_raw.node_id
              AND is_pattern_wildcard(p2.name)
        ) as wraps_wildcard,
        -- Is this node's parent a wildcard? If so, we relax sibling matching
        -- for this node because wildcard parents may have variable child structure
        -- (e.g., async keyword, different parameter counts, optional modifiers)
        EXISTS (
            SELECT 1 FROM pattern_raw p3
            WHERE p3.node_id = pattern_raw.parent_id
              AND is_pattern_wildcard(p3.name)
        ) as parent_is_wildcard,
        -- Note: is_recursive is always false here because the cleaned pattern
        -- has no <**> syntax. Actual detection happens in ast_match's pattern CTE
        -- using the original pattern_str. This field exists for struct completeness.
        false as is_recursive
    FROM pattern_raw
    WHERE depth >= (SELECT min_depth FROM root_depth);

-- =============================================================================
-- Pattern List (Scalar Macro - for use in table macros)
-- Returns all pattern nodes; filtering happens in ast_match based on match_syntax
-- =============================================================================

-- Note: Takes a CLEANED pattern string. Use clean_pattern() first for extended wildcards.
-- ----------------------------------------------------------------------------
-- ast_pattern_list: Parse a pattern string into a list of pattern tokens
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_pattern_list(pattern_str, language) AS (
    SELECT list({
        rel_depth: rel_depth,
        sibling_index: sibling_index,
        pattern_type: pattern_type,
        pattern_name: pattern_name,
        pattern_semantic_type: pattern_semantic_type,
        pattern_descendant_count: descendant_count,
        is_wildcard: is_wildcard,
        capture_name: capture_name,
        is_syntax: is_syntax,
        wraps_wildcard: wraps_wildcard,
        parent_is_wildcard: parent_is_wildcard,
        is_recursive: is_recursive
    })
    FROM ast_pattern(pattern_str, language)
);

-- =============================================================================
-- Main Matching Macro
-- =============================================================================

-- Find AST nodes matching a pattern
-- Usage:

)SQLMACRO"
        R"SQLMACRO(
--   SELECT * FROM ast_match('src/**/*.py', 'my_func(__X__)');
--   SELECT * FROM ast_match('src/main.py', 'my_func(__X__)', match_syntax := true);
--   SELECT * FROM ast_match('src/**/*.py', '__F__(__X__)', match_by := 'semantic_type');
--
-- Parameters:
--   source       - File path or glob pattern to parse
--   pattern_str  - Code pattern with __WILDCARDS__ (e.g., 'my_func(__X__)')
--   language     - Language for parsing source and pattern (default: 'python')
--   match_syntax - If true, punctuation must match exactly (default: false)
--   match_by     - 'type' for tree-sitter types, 'semantic_type' for cross-language (default: 'type')
--
-- ----------------------------------------------------------------------------
-- ast_match: Find nodes matching a structural pattern, with wildcard captures
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_match(
    source,
    pattern_str,
    language := 'python',
    match_syntax := false,
    match_by := 'type',
    depth_fuzz := 0  -- Allow +/- this many levels of depth flexibility
) AS TABLE
    WITH
        ast AS (
            SELECT * FROM read_ast(source, language)
        ),
        -- Unnest the pattern list into rows
        -- Use cleaned pattern (extended wildcards converted to simple)
        -- Detect variadics by checking if pattern contains %__*<*> or %__*<+>
        pattern AS (
            SELECT
                unnest.rel_depth,
                unnest.sibling_index,
                unnest.pattern_type,
                unnest.pattern_name,
                unnest.pattern_semantic_type,
                unnest.pattern_descendant_count,
                unnest.is_wildcard,
                unnest.capture_name,
                unnest.is_syntax,
                unnest.wraps_wildcard,
                unnest.parent_is_wildcard,
                -- Pattern-level variadic detection: *, +, ?, ~ in any extended wildcard syntax
                pattern_has_variadic(pattern_str) as pattern_has_variadic,
                -- Pattern-level recursive detection: ** in any extended wildcard syntax
                pattern_has_recursive(pattern_str) as pattern_has_recursive,
                -- Per-wildcard recursive detection: <**> or HTML <NAME**>
                -- Named: match capture_name against pattern string
                -- Anonymous: use pattern-level flag + check this wildcard is body-level
                -- (wrapped by expression_statement, not a parameter/name wildcard)
                (CASE
                    WHEN unnest.capture_name IS NOT NULL THEN
                        position('%__' || unnest.capture_name || '<**>__%' IN pattern_str) > 0
                        OR regexp_matches(pattern_str, '%__<' || unnest.capture_name || '\*\*[^>]*>__%')
                    WHEN unnest.is_wildcard AND unnest.capture_name IS NULL
                         AND pattern_has_recursive(pattern_str) THEN
                        -- Anonymous recursive: only if at a body-level position
                        -- (i.e., wrapped by an expression_statement)
                        unnest.wraps_wildcard = false  -- the wildcard itself is not a wrapper
                        AND unnest.rel_depth > 0
                        AND EXISTS (
                            SELECT 1 FROM (SELECT unnest(ast_pattern_list(
                                clean_pattern(pattern_str), language)) as pw)
                            WHERE pw.wraps_wildcard = true
                              AND pw.rel_depth = unnest.rel_depth::INTEGER - 1
                        )
                    ELSE false
                END) as is_recursive,
                -- Per-wildcard variadic detection: this specific wildcard has variadic syntax
                -- Uses position() for exact substring matching (LIKE _ is a wildcard, causing false matches)
                -- Includes <*>, <+>, <?>, <~> — excludes <**> (recursive pipeline)
                unnest.capture_name IS NOT NULL AND (
                    -- Legacy syntax: %__NAME<modifier>__%
                    position('%__' || unnest.capture_name || '<*>__%' IN pattern_str) > 0
                    OR position('%__' || unnest.capture_name || '<+>__%' IN pattern_str) > 0
                    OR position('%__' || unnest.capture_name || '<?>__%' IN pattern_str) > 0
                    OR position('%__' || unnest.capture_name || '<~>__%' IN pattern_str) > 0
                    -- HTML syntax: %__<NAME modifier>__%
                    OR regexp_matches(pattern_str, '%__<' || unnest.capture_name || '[*+?~][^>]*>__%')
                ) AND NOT (
                    -- Exclude recursive wildcards
                    position('%__' || unnest.capture_name || '<**>__%' IN pattern_str) > 0
                    OR regexp_matches(pattern_str, '%__<' || unnest.capture_name || '\*\*[^>]*>__%')
                ) as is_variadic,
                -- Variadic minimum count: 0 for *, <?>, <~>; 1 for +
                CASE
                    WHEN unnest.capture_name IS NOT NULL AND (
                        position('%__' || unnest.capture_name || '<+>__%' IN pattern_str) > 0
                        OR regexp_matches(pattern_str, '%__<' || unnest.capture_name || '\+[^>]*>__%')
                    ) THEN 1
                    WHEN unnest.capture_name IS NOT NULL AND (
                        position('%__' || unnest.capture_name || '<*>__%' IN pattern_str) > 0
                        OR position('%__' || unnest.capture_name || '<?>__%' IN pattern_str) > 0
                        OR position('%__' || unnest.capture_name || '<~>__%' IN pattern_str) > 0
                        OR regexp_matches(pattern_str, '%__<' || unnest.capture_name || '[*?~][^>]*>__%')
                    ) THEN 0
                    ELSE NULL
                END as variadic_min,
                -- Variadic maximum count: 1 for <?>; 0 for <~>; NULL (unlimited) for <*>, <+>
                CASE
                    WHEN unnest.capture_name IS NOT NULL AND (
                        position('%__' || unnest.capture_name || '<?>__%' IN pattern_str) > 0
                        OR regexp_matches(pattern_str, '%__<' || unnest.capture_name || '\?[^>]*>__%')
                    ) THEN 1
                    WHEN unnest.capture_name IS NOT NULL AND (
                        position('%__' || unnest.capture_name || '<~>__%' IN pattern_str) > 0
                        OR regexp_matches(pattern_str, '%__<' || unnest.capture_name || '~[^>]*>__%')
                    ) THEN 0
                    ELSE NULL
                END as variadic_max
            FROM (SELECT unnest(ast_pattern_list(
                clean_pattern(pattern_str),
                language)) as unnest)
            -- Filter out syntax nodes unless match_syntax is true
            WHERE match_syntax OR NOT unnest.is_syntax
        ),

        -- Get pattern root info for candidate filtering
        pattern_root AS (
            SELECT pattern_type, pattern_name, pattern_semantic_type, pattern_descendant_count, is_wildcard
            FROM pattern
            WHERE rel_depth = 0
            LIMIT 1
        ),

        -- Precompute recursive wildcard depth threshold.
        -- When <**> is present, pattern nodes at or below this depth use flexible
        -- depth/sibling matching. The threshold is the rel_depth of the wrapper
        -- (expression_statement) that contains the recursive wildcard.
        recursive_threshold AS (
            SELECT COALESCE(
                MIN(p3.rel_depth),
                999  -- No recursive wildcard: threshold never triggers
            ) as depth
            FROM pattern p3
            WHERE p3.wraps_wildcard
              AND EXISTS (
                  SELECT 1 FROM pattern p4
                  WHERE p4.is_recursive AND p4.rel_depth = p3.rel_depth + 1
              )
        ),

        -- Find candidate roots in target (nodes matching pattern root)
        candidates AS (
            SELECT
                t.node_id as candidate_root,
                t.depth as candidate_depth,
                t.descendant_count as candidate_descendants,
                t.file_path,
                t.start_line,
                t.end_line,
                t.peek
            FROM ast t, pattern_root pr
            WHERE
                -- Match on type or semantic_type based on match_by parameter
                -- For semantic_type mode: use exact type for operator TOKENS (*, +, etc.)
                -- but semantic type for operator EXPRESSIONS (binary_operator, binary_expression)
                CASE
                    WHEN match_by = 'semantic_type'
                         AND is_kind(pr.pattern_semantic_type, 'OPERATOR')
                         AND pr.pattern_descendant_count = 0  -- Token, not expression
                         THEN t.type = pr.pattern_type  -- Exact match for operator tokens
                    WHEN match_by = 'semantic_type'
                         THEN semantic_type_base(t.semantic_type) = semantic_type_base(pr.pattern_semantic_type)
                    ELSE t.type = pr.pattern_type
                END
                -- Name matching (for non-wildcards)
                AND (pr.pattern_name IS NULL OR pr.pattern_name = ''
                     OR pr.is_wildcard
                     OR t.name = pr.pattern_name)
                -- If pattern has descendants, candidate must have descendants too
                -- (prevents matching tokens when we want expressions)
                AND (pr.pattern_descendant_count = 0 OR t.descendant_count > 0)
        ),

        -- For each candidate, verify all non-wildcard pattern nodes have matches
        -- When variadics are present, sibling matching is relaxed (exists anywhere, not exact position)
        matched_candidates AS (
            SELECT c.*
            FROM candidates c
            WHERE NOT EXISTS (
                -- Find any non-wildcard, non-variadic pattern node without a corresponding match
                SELECT 1
                FROM pattern p
                WHERE p.is_wildcard = false
                  AND NOT p.is_variadic  -- Skip variadic wildcards in verification
                  AND NOT p.is_recursive  -- Skip recursive wildcards in verification
                  AND NOT p.wraps_wildcard  -- Skip wrapper nodes (e.g., expression_statement around __X__)
                  AND NOT EXISTS (
                      SELECT 1
                      FROM ast t
                      WHERE t.file_path = c.file_path  -- Must be same file (node_ids are per-file)
                        AND t.node_id >= c.candidate_root
                        AND t.node_id <= c.candidate_root + c.candidate_descendants
                        -- Depth matching with optional fuzz (cast to INTEGER to avoid UINT32 overflow)
                        -- When recursive wildcards present: nodes at/below the wrapper depth
                        -- of the recursive wildcard use >= matching (any depth deeper than expected)
                        AND CASE
                            WHEN p.pattern_has_recursive
                                 AND p.rel_depth >= (SELECT depth FROM recursive_threshold)
                            THEN (t.depth::INTEGER - c.candidate_depth::INTEGER) >= p.rel_depth::INTEGER
                            ELSE ABS((t.depth::INTEGER - c.candidate_depth::INTEGER) - p.rel_depth::INTEGER) <= depth_fuzz
                        END
                        -- Sibling matching: exact when no variadics, relaxed when variadics present
                        -- or when this node's parent is a wildcard (allows optional modifiers like async)
                        AND (p.rel_depth = 0
                             OR p.pattern_has_variadic  -- Skip sibling check if variadic present
                             OR p.parent_is_wildcard  -- Skip sibling check if parent is a wildcard
                             OR (p.pattern_has_recursive
                                 AND p.rel_depth >= (SELECT depth FROM recursive_threshold))
                             OR t.sibling_index = p.sibling_index)
                        -- Match on type or semantic_type based on match_by parameter
                        -- For semantic_type mode: use exact type for operator TOKENS (*, +, etc.)
                        -- but semantic type for operator EXPRESSIONS (binary_operator, etc.)
                        AND CASE
                            WHEN match_by = 'semantic_type'
                                 AND is_kind(p.pattern_semantic_type, 'OPERATOR')
                                 AND p.pattern_descendant_count = 0  -- Token, not expression
                                 THEN t.type = p.pattern_type  -- Exact match for operator tokens
                            WHEN match_by = 'semantic_type'
                                 THEN semantic_type_base(t.semantic_type) = semantic_type_base(p.pattern_semantic_type)
                            ELSE t.type = p.pattern_type
                        END
                        AND (p.pattern_name IS NULL OR p.pattern_name = '' OR t.name = p.pattern_name)
                  )
            )
        ),

        -- =====================================================================
        -- Single (non-variadic) capture pipeline
        -- =====================================================================

        -- Extract captured nodes for each non-variadic wildcard
        captures_single_raw AS (
            SELECT
                mc.candidate_root,
                mc.file_path as candidate_file,
                mc.candidate_depth,
                mc.candidate_descendants,
                p.capture_name,
                p.rel_depth as pattern_rel_depth,
                p.sibling_index as pattern_sibling_index,
                t.sibling_index as target_sibling_index,
                t.node_id as captured_node_id,
                t.type as captured_type,
                t.name as captured_name,

)SQLMACRO"
        R"SQLMACRO(
                t.peek as captured_peek,
                t.start_line as captured_start_line,
                t.end_line as captured_end_line
            FROM matched_candidates mc
            CROSS JOIN pattern p
            JOIN ast t ON
                t.file_path = mc.file_path
                AND t.node_id >= mc.candidate_root
                AND t.node_id <= mc.candidate_root + mc.candidate_descendants
                -- Depth matching: flexible when at/below recursive wildcard wrapper depth
                AND CASE
                    WHEN p.pattern_has_recursive
                         AND p.rel_depth >= (SELECT depth FROM recursive_threshold)
                    THEN (t.depth::INTEGER - mc.candidate_depth::INTEGER) >= p.rel_depth::INTEGER
                    ELSE ABS((t.depth::INTEGER - mc.candidate_depth::INTEGER) - p.rel_depth::INTEGER) <= depth_fuzz
                END
                AND (p.rel_depth = 0
                     OR p.pattern_has_variadic
                     OR p.parent_is_wildcard
                     OR (p.pattern_has_recursive
                         AND p.rel_depth >= (SELECT depth FROM recursive_threshold))
                     OR t.sibling_index = p.sibling_index)
            WHERE p.is_wildcard = true
              AND p.capture_name IS NOT NULL
              AND NOT p.is_variadic
              AND NOT p.is_recursive
              AND NOT p.parent_is_wildcard  -- Skip name-propagation children
        ),

        -- Deduplicate single captures - prefer nodes at expected sibling position
        captures_single_dedup AS (
            SELECT DISTINCT ON (candidate_file, candidate_root, capture_name)
                candidate_file,
                candidate_root,
                capture_name,
                captured_node_id,
                captured_type,
                captured_name,
                captured_peek,
                captured_start_line,
                captured_end_line
            FROM captures_single_raw
            ORDER BY candidate_file, candidate_root, capture_name,
                     ABS(target_sibling_index::INTEGER - pattern_sibling_index::INTEGER),
                     captured_node_id DESC
        ),

        -- Wrap single captures as 1-element lists
        captures_single_listed AS (
            SELECT
                candidate_file,
                candidate_root,
                capture_name,
                [{
                    capture: capture_name,
                    node_id: captured_node_id,
                    type: captured_type,
                    name: captured_name,
                    peek: captured_peek,
                    start_line: captured_start_line,
                    end_line: captured_end_line
                }] as capture_list
            FROM captures_single_dedup
        ),

        -- =====================================================================
        -- Variadic capture pipeline
        -- =====================================================================

        -- Find the parent scope for variadic captures by matching a structural
        -- anchor node to a target, then using that target's parent_id to scope capture.
        -- Variadic wildcards are parsed as identifiers INSIDE expression_statement
        -- wrappers, so the actual sibling level is at rel_depth - 1 (the wrapper's
        -- depth, not the wildcard identifier's depth).
        -- NOTE: If no anchor sibling exists at the wrapper level (variadic is the only
        -- non-syntax child), this produces zero rows — * variadics get empty lists,
        -- + variadics are filtered out. This is a known limitation.
        variadic_scope AS (
            SELECT DISTINCT
                mc.candidate_root,
                mc.file_path as candidate_file,
                p.capture_name,
                p.variadic_min,
                p.variadic_max,
                p.rel_depth as variadic_depth,
                t.parent_id as scope_parent_id
            FROM matched_candidates mc
            CROSS JOIN pattern p
            -- Find a non-wildcard, non-wrapper anchor at the wrapper's depth
            JOIN pattern p2 ON
                p2.rel_depth = p.rel_depth - 1
                AND NOT p2.is_wildcard
                AND NOT p2.wraps_wildcard
            JOIN ast t ON
                t.file_path = mc.file_path
                AND t.node_id >= mc.candidate_root
                AND t.node_id <= mc.candidate_root + mc.candidate_descendants
                AND ABS((t.depth::INTEGER - mc.candidate_depth::INTEGER) - p2.rel_depth::INTEGER) <= depth_fuzz
                AND (CASE
                    WHEN match_by = 'semantic_type'
                         THEN semantic_type_base(t.semantic_type) = semantic_type_base(p2.pattern_semantic_type)
                    ELSE t.type = p2.pattern_type
                END)
                AND (p2.pattern_name IS NULL OR p2.pattern_name = '' OR t.name = p2.pattern_name)
            WHERE p.is_variadic = true
              AND p.capture_name IS NOT NULL
        ),

        -- Collect target nodes that are siblings within the scoped parent
        captures_variadic_raw AS (
            SELECT
                vs.candidate_root,
                vs.candidate_file,
                vs.capture_name,
                vs.variadic_min,
                t.sibling_index as target_sibling_index,
                t.node_id as captured_node_id,
                t.type as captured_type,
                t.name as captured_name,
                t.peek as captured_peek,
                t.start_line as captured_start_line,
                t.end_line as captured_end_line
            FROM variadic_scope vs
            JOIN ast t ON
                t.file_path = vs.candidate_file
                AND t.parent_id = vs.scope_parent_id
            WHERE
              -- Exclude syntax/punctuation nodes (when match_syntax = false)
              (match_syntax OR NOT is_syntax_only(t.flags))
              -- Exclude nodes matched by non-variadic, non-wildcard pattern nodes
              AND NOT EXISTS (
                  SELECT 1 FROM pattern p2
                  WHERE p2.is_wildcard = false
                    AND NOT p2.is_variadic
                    AND NOT p2.wraps_wildcard
                    AND p2.rel_depth = vs.variadic_depth - 1
                    AND (CASE
                        WHEN match_by = 'semantic_type'
                             THEN semantic_type_base(t.semantic_type) = semantic_type_base(p2.pattern_semantic_type)
                        ELSE t.type = p2.pattern_type
                    END)
                    AND (p2.pattern_name IS NULL OR p2.pattern_name = '' OR t.name = p2.pattern_name)
              )
              -- Exclude nodes already claimed by single wildcard captures
              AND NOT EXISTS (
                  SELECT 1 FROM captures_single_dedup sd
                  WHERE sd.candidate_file = vs.candidate_file
                    AND sd.candidate_root = vs.candidate_root
                    AND sd.captured_node_id = t.node_id
              )
        ),

        -- Aggregate variadic nodes into ordered lists
        captures_variadic_listed AS (
            SELECT
                candidate_file,
                candidate_root,
                capture_name,
                list({
                    capture: capture_name,
                    node_id: captured_node_id,
                    type: captured_type,
                    name: captured_name,
                    peek: captured_peek,
                    start_line: captured_start_line,
                    end_line: captured_end_line
                } ORDER BY target_sibling_index) as capture_list
            FROM captures_variadic_raw
            GROUP BY candidate_file, candidate_root, capture_name
        ),

        -- Handle * variadics that match zero nodes (produce empty list)
        captures_variadic_empty AS (
            SELECT
                mc.file_path as candidate_file,
                mc.candidate_root,
                p.capture_name,
                []::STRUCT(capture VARCHAR, node_id BIGINT, "type" VARCHAR, name VARCHAR, peek VARCHAR, start_line BIGINT, end_line BIGINT)[] as capture_list
            FROM matched_candidates mc
            CROSS JOIN (
                SELECT DISTINCT capture_name, variadic_min
                FROM pattern
                WHERE is_variadic = true AND capture_name IS NOT NULL
            ) p
            WHERE p.variadic_min = 0  -- Only * (0+) variadics can be empty
              AND NOT EXISTS (
                  SELECT 1 FROM captures_variadic_listed vl
                  WHERE vl.candidate_file = mc.file_path
                    AND vl.candidate_root = mc.candidate_root
                    AND vl.capture_name = p.capture_name
              )
        ),

        -- =====================================================================
        -- Recursive (<**>) capture pipeline
        -- =====================================================================
        -- Recursive wildcards capture ALL descendants at any depth within the
        -- scope region. Uses descendant_count range-check (not recursive CTE)
        -- since nodes are in DFS pre-order.

        -- Find scope for recursive captures (same approach as variadic_scope)
        recursive_scope AS (
            SELECT DISTINCT
                mc.candidate_root,
                mc.file_path as candidate_file,
                p.capture_name,
                p.rel_depth as recursive_depth,
                t.parent_id as scope_parent_id,
                t_parent.node_id as scope_node_id,
                t_parent.descendant_count as scope_descendant_count
            FROM matched_candidates mc
            CROSS JOIN pattern p
            -- Find a non-wildcard, non-wrapper anchor at the wrapper's depth
            JOIN pattern p2 ON
                p2.rel_depth = p.rel_depth - 1
                AND NOT p2.is_wildcard
                AND NOT p2.wraps_wildcard
            JOIN ast t ON
                t.file_path = mc.file_path
                AND t.node_id >= mc.candidate_root
                AND t.node_id <= mc.candidate_root + mc.candidate_descendants
                AND ABS((t.depth::INTEGER - mc.candidate_depth::INTEGER) - p2.rel_depth::INTEGER) <= depth_fuzz
                AND (CASE
                    WHEN match_by = 'semantic_type'
                         THEN semantic_type_base(t.semantic_type) = semantic_type_base(p2.pattern_semantic_type)
                    ELSE t.type = p2.pattern_type
                END)
                AND (p2.pattern_name IS NULL OR p2.pattern_name = '' OR t.name = p2.pattern_name)
            -- Get the scope parent node for descendant range
            JOIN ast t_parent ON
                t_parent.file_path = mc.file_path
                AND t_parent.node_id = t.parent_id
            WHERE p.is_recursive = true
              AND p.capture_name IS NOT NULL
        ),

        -- Collect ALL descendants within the scope (any depth)
        captures_recursive_raw AS (
            SELECT
                rs.candidate_root,
                rs.candidate_file,
                rs.capture_name,
                t.node_id as captured_node_id,
                t.type as captured_type,
                t.name as captured_name,
                t.peek as captured_peek,
                t.start_line as captured_start_line,
                t.end_line as captured_end_line
            FROM recursive_scope rs
            JOIN ast t ON
                t.file_path = rs.candidate_file
                AND t.node_id > rs.scope_node_id
                AND t.node_id <= rs.scope_node_id + rs.scope_descendant_count
            WHERE
              -- Exclude syntax/punctuation nodes (when match_syntax = false)
              (match_syntax OR NOT is_syntax_only(t.flags))
              -- Exclude nodes already claimed by single wildcard captures
              AND NOT EXISTS (
                  SELECT 1 FROM captures_single_dedup sd
                  WHERE sd.candidate_file = rs.candidate_file
                    AND sd.candidate_root = rs.candidate_root
                    AND sd.captured_node_id = t.node_id
              )
        ),

        -- Aggregate recursive captures into ordered lists (DFS order = node_id order)
        captures_recursive_listed AS (
            SELECT
                candidate_file,
                candidate_root,
                capture_name,
                list({
                    capture: capture_name,
                    node_id: captured_node_id,
                    type: captured_type,
                    name: captured_name,
                    peek: captured_peek,
                    start_line: captured_start_line,
                    end_line: captured_end_line
                } ORDER BY captured_node_id) as capture_list
            FROM captures_recursive_raw
            GROUP BY candidate_file, candidate_root, capture_name
        ),

        -- Handle recursive wildcards that match zero descendants (empty list)
        captures_recursive_empty AS (
            SELECT
                mc.file_path as candidate_file,
                mc.candidate_root,
                p.capture_name,
                []::STRUCT(capture VARCHAR, node_id BIGINT, "type" VARCHAR, name VARCHAR, peek VARCHAR, start_line BIGINT, end_line BIGINT)[] as capture_list
            FROM matched_candidates mc
            CROSS JOIN (
                SELECT DISTINCT capture_name
                FROM pattern
                WHERE is_recursive = true AND capture_name IS NOT NULL
            ) p
            WHERE NOT EXISTS (
                SELECT 1 FROM captures_recursive_listed rl
                WHERE rl.candidate_file = mc.file_path
                  AND rl.candidate_root = mc.candidate_root
                  AND rl.capture_name = p.capture_name
            )
        ),

        -- =====================================================================

)SQLMACRO"
        R"SQLMACRO(
        -- Combine and aggregate all captures
        -- =====================================================================

        captures_all AS (
            SELECT candidate_file, candidate_root, capture_name, capture_list
            FROM captures_single_listed
            UNION ALL
            SELECT candidate_file, candidate_root, capture_name, capture_list
            FROM captures_variadic_listed
            UNION ALL
            SELECT candidate_file, candidate_root, capture_name, capture_list
            FROM captures_variadic_empty
            UNION ALL
            SELECT candidate_file, candidate_root, capture_name, capture_list
            FROM captures_recursive_listed
            UNION ALL
            SELECT candidate_file, candidate_root, capture_name, capture_list
            FROM captures_recursive_empty
        ),

        -- Aggregate captures into MAP(VARCHAR, LIST(STRUCT{...}))
        captures_agg AS (
            SELECT
                candidate_file,
                candidate_root,
                map_from_entries(list((
                    capture_name,
                    capture_list
                ))) as captures
            FROM captures_all
            GROUP BY candidate_file, candidate_root
        ),

        -- Reject matches where named + variadics have 0 captures.
        -- NOTE: Anonymous + variadics (%__<+>__%) are not enforced here because
        -- is_variadic requires capture_name IS NOT NULL. This is a known limitation;
        -- anonymous + variadics currently behave like * (0+).
        variadic_plus_valid AS (
            SELECT mc.file_path, mc.candidate_root
            FROM matched_candidates mc
            WHERE NOT EXISTS (
                -- Find any named + variadic that has no captures for this match
                SELECT 1
                FROM (
                    SELECT DISTINCT capture_name
                    FROM pattern
                    WHERE is_variadic = true AND capture_name IS NOT NULL AND variadic_min = 1
                ) plus_vars
                WHERE NOT EXISTS (
                    SELECT 1 FROM captures_variadic_listed vl
                    WHERE vl.candidate_file = mc.file_path
                      AND vl.candidate_root = mc.candidate_root
                      AND vl.capture_name = plus_vars.capture_name
                )
            )
        ),

        -- Reject matches where variadic captures exceed variadic_max.
        -- <?> has max=1 (optional), <~> has max=0 (negation/absence).
        variadic_max_valid AS (
            SELECT mc.file_path, mc.candidate_root
            FROM matched_candidates mc
            WHERE NOT EXISTS (
                -- Find any variadic with a max constraint that is exceeded
                SELECT 1
                FROM (
                    SELECT DISTINCT capture_name, variadic_max
                    FROM pattern
                    WHERE is_variadic = true AND capture_name IS NOT NULL AND variadic_max IS NOT NULL
                ) max_vars
                JOIN captures_variadic_listed vl
                  ON vl.candidate_file = mc.file_path
                 AND vl.candidate_root = mc.candidate_root
                 AND vl.capture_name = max_vars.capture_name
                WHERE length(vl.capture_list) > max_vars.variadic_max
            )
        ),

        -- =====================================================================
        -- Same-name constraint validation
        -- =====================================================================
        -- When __X__ appears multiple times in the pattern, all positions must
        -- capture nodes with the same peek (source text) value.
        -- This CTE finds (candidate, capture_name) pairs that FAIL the check.
        -- Uses MIN/MAX on peek across all raw captures (simpler than per-position dedup).
        -- Per-position best matches for same-name capture checking.
        -- Reads from captures_single_raw (pre-dedup) intentionally: we need per-position
        -- matches, whereas captures_single_dedup collapses to one capture per name.
        -- ROW_NUMBER picks the best match per (candidate, capture_name, position) using
        -- the same ranking logic as captures_single_dedup (sibling proximity, then node_id).
        same_name_ranked AS (
            SELECT
                candidate_file, candidate_root, capture_name,
                pattern_rel_depth, pattern_sibling_index,
                captured_peek,
                ROW_NUMBER() OVER (
                    PARTITION BY candidate_file, candidate_root, capture_name,
                                 pattern_rel_depth, pattern_sibling_index
                    ORDER BY ABS(target_sibling_index::INTEGER - pattern_sibling_index::INTEGER),
                             captured_node_id DESC
                ) as rn
            FROM captures_single_raw
            -- Exclude root-level captures: tree-sitter propagates names to parent
            -- nodes (e.g., function_definition gets name __F__ from function name),
            -- creating unintended duplicate capture names at depth 0.
            WHERE pattern_rel_depth > 0
              -- Only check captures that actually appear >1 time in the pattern
              -- Exclude parent_is_wildcard nodes: tree-sitter propagates names from
              -- parent to child (e.g., method_definition name → property_identifier),
              -- creating duplicate capture names with different peeks.
              AND capture_name IN (
                  SELECT p.capture_name FROM pattern p
                  WHERE p.is_wildcard AND p.capture_name IS NOT NULL
                    AND NOT p.is_variadic AND p.rel_depth > 0
                    AND NOT p.parent_is_wildcard
                  GROUP BY p.capture_name HAVING count(*) > 1
              )
        ),

        -- Find (candidate, capture_name) pairs where different positions disagree
        same_name_inconsistent AS (
            SELECT candidate_file, candidate_root, capture_name
            FROM same_name_ranked
            WHERE rn = 1
            GROUP BY candidate_file, candidate_root, capture_name
            HAVING COUNT(DISTINCT captured_peek) > 1
        )

    SELECT
        ROW_NUMBER() OVER (ORDER BY mc.file_path, mc.candidate_root) as match_id,
        mc.candidate_root as root_node_id,
        mc.file_path,
        mc.start_line,
        mc.end_line,
        mc.peek,
        ca.captures
    FROM matched_candidates mc
    LEFT JOIN captures_agg ca ON mc.file_path = ca.candidate_file
                              AND mc.candidate_root = ca.candidate_root
    WHERE EXISTS (
        SELECT 1 FROM variadic_plus_valid vpv
        WHERE vpv.file_path = mc.file_path
          AND vpv.candidate_root = mc.candidate_root
    )
    -- Variadic max constraint: reject matches where captures exceed max (<?> max=1, <~> max=0)
    AND EXISTS (
        SELECT 1 FROM variadic_max_valid vmv
        WHERE vmv.file_path = mc.file_path
          AND vmv.candidate_root = mc.candidate_root
    )
    -- Same-name constraint: reject matches where any same-name capture has inconsistent peeks
    AND NOT EXISTS (
        SELECT 1 FROM same_name_inconsistent sni
        WHERE sni.candidate_file = mc.file_path
          AND sni.candidate_root = mc.candidate_root
    );

-- =============================================================================
-- Convenience Macro for Capture Access
-- =============================================================================
-- Since captures are now LIST-valued, use this to get the first (usually only)
-- element for single wildcard captures.
-- Usage: ast_capture(captures, 'X').name instead of captures['X'][1].name
-- ----------------------------------------------------------------------------
-- ast_capture: Pull one named capture out of a match captures map
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_capture(captures_map, capture_name) AS
    captures_map[capture_name][1];
)SQLMACRO"},
    {"relational_operators.sql", R"SQLMACRO(
-- =============================================================================
-- Relational Operators for AST Querying (Issue #57)
-- =============================================================================
--
-- Macros for structural relationship queries between AST nodes.
-- These use descendant_count range-checks for O(1) subtree membership.
--
-- Unlike the four semantic function categories (ast_get_*, ast_to_*,
-- ast_find_*, ast_extract_*), relational operators are predicates that
-- filter nodes by structural relationships. They form a fifth category:
-- ast_has/ast_inside/ast_precedes/ast_follows answer "is X related to Y?"
-- rather than extracting or transforming AST data.
--
-- Each operator comes in two shapes. The path-taking form takes a file path or
-- glob and calls read_ast() internally. The `_from` form takes the NAME of a
-- table that already holds a parsed AST and reads it with query_table(), so a
-- corpus is parsed once and queried many times -- and so these operators work
-- over an AST produced elsewhere. The path-taking form is a thin wrapper that
-- parses and then delegates, exactly as ast_select delegates to ast_select_from.
-- =============================================================================

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_has_from('my_ast', 'function_definition', 'return_statement')
-- ----------------------------------------------------------------------------
-- ast_has_from: Nodes of one type that contain a node of another type, in a parsed AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_has_from(
    ast_table,
    ancestor_type,
    descendant_type,
    descendant_name := NULL
) AS TABLE
    WITH ast AS (
        SELECT * FROM query_table(ast_table)
    )
    SELECT a.*
    FROM ast a
    WHERE a.type = ancestor_type
      AND EXISTS (
          SELECT 1
          FROM ast d
          WHERE d.file_path = a.file_path
            AND d.node_id > a.node_id
            AND d.node_id <= a.node_id + a.descendant_count
            AND d.type = descendant_type
            AND (descendant_name IS NULL OR d.name = descendant_name)
      );

-- Check if ancestor nodes contain a matching descendant at any depth.
-- Uses descendant_count range-check for O(1) subtree membership.
-- Usage: SELECT * FROM ast_has('src/**/*.py', 'function_definition', 'return_statement')
-- Usage: SELECT * FROM ast_has('src/main.py', 'function_definition', 'call', 'execute')
-- ----------------------------------------------------------------------------
-- ast_has: Nodes of one type that contain a node of another type
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_has(
    source,
    ancestor_type,
    descendant_type,
    descendant_name := NULL,
    language := NULL
) AS TABLE
    -- Parse, then delegate to ast_has_from, which holds the predicate.
    WITH __ast_has_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_has_from('__ast_has_src', ancestor_type, descendant_type,
                               descendant_name := descendant_name);

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_not_has_from('my_ast', 'function_definition', 'return_statement')
-- ----------------------------------------------------------------------------
-- ast_not_has_from: Nodes of one type that do NOT contain a node of another type, in a parsed AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_not_has_from(
    ast_table,
    ancestor_type,
    descendant_type,
    descendant_name := NULL
) AS TABLE
    WITH ast AS (
        SELECT * FROM query_table(ast_table)
    )
    SELECT a.*
    FROM ast a
    WHERE a.type = ancestor_type
      AND NOT EXISTS (
          SELECT 1
          FROM ast d
          WHERE d.file_path = a.file_path
            AND d.node_id > a.node_id
            AND d.node_id <= a.node_id + a.descendant_count
            AND d.type = descendant_type
            AND (descendant_name IS NULL OR d.name = descendant_name)
      );

-- Negation of ast_has: find ancestor nodes that do NOT contain a descendant type.
-- Usage: SELECT * FROM ast_not_has('src/**/*.py', 'function_definition', 'return_statement')
-- Usage: SELECT * FROM ast_not_has('src/main.py', 'function_definition', 'call', 'execute')
-- ----------------------------------------------------------------------------
-- ast_not_has: Nodes of one type that do NOT contain a node of another type
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_not_has(
    source,
    ancestor_type,
    descendant_type,
    descendant_name := NULL,
    language := NULL
) AS TABLE
    -- Parse, then delegate to ast_not_has_from, which holds the predicate.
    WITH __ast_not_has_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_not_has_from('__ast_not_has_src', ancestor_type, descendant_type,
                                   descendant_name := descendant_name);

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_inside_from('my_ast', 'call', 'function_definition', 'load_sql')
-- ----------------------------------------------------------------------------
-- ast_inside_from: Nodes of one type that sit inside a node of another type, in a parsed AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_inside_from(
    ast_table,
    descendant_type,
    ancestor_type,
    ancestor_name := NULL,
    descendant_name := NULL
) AS TABLE
    WITH ast AS (
        SELECT * FROM query_table(ast_table)
    )
    SELECT d.*
    FROM ast d
    WHERE d.type = descendant_type
      AND (descendant_name IS NULL OR d.name = descendant_name)
      AND EXISTS (
          SELECT 1
          FROM ast a
          WHERE a.file_path = d.file_path
            AND a.type = ancestor_type
            AND (ancestor_name IS NULL OR a.name = ancestor_name)
            AND d.node_id > a.node_id
            AND d.node_id <= a.node_id + a.descendant_count
      );

-- Find descendant nodes that are inside an ancestor of a given type.
-- Inverse of ast_has: returns the descendants, not the ancestors.
-- Uses descendant_count range-check for O(1) subtree membership.
-- Usage: SELECT * FROM ast_inside('src/**/*.py', 'call', 'function_definition', 'load_sql')
-- Usage: SELECT * FROM ast_inside('src/main.py', 'return_statement', 'function_definition')
-- ----------------------------------------------------------------------------
-- ast_inside: Nodes of one type that sit inside a node of another type
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_inside(
    source,
    descendant_type,
    ancestor_type,
    ancestor_name := NULL,
    descendant_name := NULL,
    language := NULL
) AS TABLE
    -- Parse, then delegate to ast_inside_from, which holds the predicate.
    WITH __ast_inside_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_inside_from('__ast_inside_src', descendant_type, ancestor_type,
                                  ancestor_name := ancestor_name,
                                  descendant_name := descendant_name);

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_precedes_from('my_ast', 'comment', 'function_definition')
-- ----------------------------------------------------------------------------
-- ast_precedes_from: Nodes of one type that appear before a node of another type, in a parsed AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_precedes_from(
    ast_table,
    node_type,
    before_type,
    before_name := NULL
) AS TABLE
    WITH ast AS (
        SELECT * FROM query_table(ast_table)
    )
    SELECT n.*
    FROM ast n
    WHERE n.type = node_type
      AND EXISTS (
          SELECT 1
          FROM ast b
          WHERE b.file_path = n.file_path
            AND b.parent_id = n.parent_id
            AND b.type = before_type
            AND (before_name IS NULL OR b.name = before_name)
            AND n.sibling_index < b.sibling_index
      );

-- Find sibling nodes that precede a node of a given type.
-- Returns nodes that come before (lower sibling_index) a sibling of target_type.
-- Usage: SELECT * FROM ast_precedes('src/**/*.py', 'comment', 'function_definition')
-- ----------------------------------------------------------------------------
-- ast_precedes: Nodes of one type that appear before a node of another type
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_precedes(
    source,
    node_type,
    before_type,
    before_name := NULL,
    language := NULL
) AS TABLE
    -- Parse, then delegate to ast_precedes_from, which holds the predicate.
    WITH __ast_precedes_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_precedes_from('__ast_precedes_src', node_type, before_type,
                                    before_name := before_name);

-- For an AST table you already parsed. `ast_table` is a table NAME (a string),
-- resolved with query_table(): parse once with read_ast, query many times.
-- There is no `language` parameter, because a parsed table carries its own.
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_follows_from('my_ast', 'expression_statement', 'function_definition')
-- ----------------------------------------------------------------------------
-- ast_follows_from: Nodes of one type that appear after a node of another type, in a parsed AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_follows_from(
    ast_table,
    node_type,
    after_type,
    after_name := NULL
) AS TABLE
    WITH ast AS (
        SELECT * FROM query_table(ast_table)
    )
    SELECT n.*
    FROM ast n
    WHERE n.type = node_type
      AND EXISTS (
          SELECT 1
          FROM ast a
          WHERE a.file_path = n.file_path
            AND a.parent_id = n.parent_id
            AND a.type = after_type
            AND (after_name IS NULL OR a.name = after_name)
            AND n.sibling_index > a.sibling_index
      );

-- Find sibling nodes that follow a node of a given type.
-- Returns nodes that come after (higher sibling_index) a sibling of target_type.
-- Usage: SELECT * FROM ast_follows('src/**/*.py', 'expression_statement', 'function_definition')
-- ----------------------------------------------------------------------------
-- ast_follows: Nodes of one type that appear after a node of another type
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_follows(
    source,
    node_type,
    after_type,
    after_name := NULL,
    language := NULL
) AS TABLE
    -- Parse, then delegate to ast_follows_from, which holds the predicate.
    WITH __ast_follows_src AS (
        SELECT * FROM read_ast(source, language)
    )
    SELECT * FROM ast_follows_from('__ast_follows_src', node_type, after_type,
                                   after_name := after_name);

)SQLMACRO"},
    {"parse_ast_list_table.sql", R"SQLMACRO(
-- =============================================================================
-- parse_ast_list_table: Table-macro wrapper for parse_ast_list
-- =============================================================================
--
-- parse_ast() is a table function that only accepts literal arguments — it
-- cannot be used with column-valued inputs (e.g., per-row dispatch in lateral
-- joins). parse_ast_list() (PR #66) is a scalar variant that DOES accept
-- column-valued inputs but returns a single LIST(STRUCT) value, not a table.
--
-- This table macro bridges the two: it presents the same row-shaped interface
-- as parse_ast() (so it can be used as a drop-in replacement in FROM clauses)
-- while internally using parse_ast_list() so it accepts column-valued args.
--
-- Used by ast_select to enable column-valued selector dispatch, which in turn
-- is required for ast_select_rules to call ast_select once per parsed CSS rule.

CREATE OR REPLACE MACRO parse_ast_list_table(code, language) AS TABLE
    SELECT
        n.node_id,
        n.type,
        n.name,
        n.qualified_name,
        n.start_line,
        n.end_line,
        n.parent_id,
        n.depth,
        n.sibling_index,
        n.children_count,
        n.descendant_count,
        n.scope,
        n.peek,
        n.semantic_type,
        n.flags,
        n.signature_type,
        n.parameters,
        n.modifiers,
        n.annotations,
        n.file_path,
        n.language
    FROM (SELECT unnest(parse_ast_list(code, language)) AS n);

)SQLMACRO"},
    {"css_selectors.sql", R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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
)SQLMACRO"},
    {"selector_model.sql", R"SQLMACRO(
-- GENERATED by scripts/gen_selector_model_macro.py from css_selectors.sql.
-- Do not edit: change the script or the macro, then run the script.
--
-- Debug macro for the C++ selector parser (tracker/features/046). It is not
-- part of the user documentation. One row per relation row: `row_text` is the
-- row cast to VARCHAR, so the C++ side can build the same text from a
-- STRUCT value. The CTEs below are copied from ast_select_from.
--
-- ast_selector_model: Debug only. Selector model relations of the SQL macro, one row per relation row.
CREATE OR REPLACE MACRO ast_selector_model(selector) AS TABLE
    WITH
        sel AS (
            SELECT * FROM parse_ast_list_table(selector, 'css')
        ),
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
        root_type AS (
            SELECT type FROM sel_root
        ),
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
        sel_pcs_to_args AS (
            SELECT pcs.node_id AS pcs_id,
                   a.node_id AS args_id,
                   a.descendant_count AS args_descendants
            FROM sel_pseudo_classes pcs
            JOIN sel_arg_blocks a ON a.parent_id = pcs.node_id
        ),
        sel_nodes_flat AS (
            SELECT node_id, parent_id, type, name, descendant_count FROM sel
        ),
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
        sel_pcs_first_class_name AS (
            SELECT pcs_id, name FROM (
                SELECT pa.pcs_id, cn.name,
                       row_number() OVER (PARTITION BY pa.pcs_id ORDER BY cs.node_id) AS rn
                FROM sel_pcs_to_args pa

)SQLMACRO"
        R"SQLMACRO(
                JOIN sel_class_selectors cs
                  ON cs.node_id > pa.args_id
                 AND cs.node_id <= pa.args_id + pa.args_descendants
                JOIN sel_class_names cn ON cn.parent_id = cs.node_id
            ) WHERE rn = 1
        ),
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
        sel_not_arg_blocks AS (
            SELECT a.node_id, a.descendant_count
            FROM sel_arg_blocks a
            JOIN sel_pseudo_classes np ON np.node_id = a.parent_id
            JOIN sel_class_names ncn ON ncn.parent_id = np.node_id AND ncn.name = 'not'
        ),
        sel_pcs_outside_not_args AS (
            SELECT pcs.node_id AS pcs_id
            FROM sel_pseudo_classes pcs
            LEFT JOIN sel_not_arg_blocks na
              ON pcs.node_id > na.node_id
             AND pcs.node_id <= na.node_id + na.descendant_count
            GROUP BY pcs.node_id
            HAVING max(na.node_id) IS NULL
        ),
        sel_pcs_outside_any_args AS (
            SELECT pcs.node_id AS pcs_id
            FROM sel_pseudo_classes pcs
            LEFT JOIN sel_arg_blocks a
              ON pcs.node_id > a.node_id
             AND pcs.node_id <= a.node_id + a.descendant_count
            GROUP BY pcs.node_id
            HAVING max(a.node_id) IS NULL
        ),
        sel_attr_outside_args AS (
            SELECT s.node_id AS attr_id
            FROM sel_attribute_selectors s
            LEFT JOIN sel_arg_blocks a
              ON s.node_id > a.node_id
             AND s.node_id <= a.node_id + a.descendant_count
            GROUP BY s.node_id
            HAVING max(a.node_id) IS NULL
        ),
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
        sel_attr_first_str AS (
            SELECT parent_id AS attr_id, trim(name, '"''') AS name FROM (
                SELECT sv.parent_id, sv.name,
                       row_number() OVER (PARTITION BY sv.parent_id ORDER BY sv.node_id) AS rn
                FROM sel_string_values sv
            ) WHERE rn = 1
        ),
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
        not_simple_conditions AS (
            SELECT f.type_filter, f.name_filter, f.class_filter
            FROM sel_arg_item_filters f
            JOIN sel_class_names cn ON cn.parent_id = f.pcs_id AND cn.name = 'not'
            JOIN sel_pcs_outside_any_args outside ON outside.pcs_id = f.pcs_id
            WHERE f.simple
        ),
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

)SQLMACRO"
        R"SQLMACRO(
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
        sel_pe_tag_names_ranked AS (
            SELECT t.name,
                   row_number() OVER (ORDER BY t.sibling_index DESC) AS rn
            FROM sel_tag_names t
            JOIN sel_pseudo_elements pe ON pe.node_id = t.parent_id
        ),
        pseudo_element AS (
            SELECT (SELECT name FROM sel_pe_tag_names_ranked WHERE rn = 1) AS element_name
        ),
        sel_has_arg_blocks AS (
            SELECT pa.args_id, pa.args_descendants
            FROM sel_pcs_to_args pa
            JOIN sel_class_names cn ON cn.parent_id = pa.pcs_id AND cn.name = 'has'
        ),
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
        list_items AS (
            SELECT c.node_id AS item_id, c.name AS item_text, c.descendant_count
            FROM sel_nodes_flat c
            JOIN sel_nodes_flat s ON c.parent_id = s.node_id AND s.type = 'selectors'
            WHERE c.type <> ','
        ),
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
        )

    SELECT 'sel' AS relation, CAST(t AS VARCHAR) AS row_text FROM (SELECT node_id, type, name, parent_id, depth, sibling_index, descendant_count, peek FROM sel) t
UNION ALL
    SELECT 'sel_tag_names' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_tag_names t
UNION ALL
    SELECT 'sel_class_names' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_class_names t
UNION ALL
    SELECT 'sel_id_names' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_id_names t
UNION ALL
    SELECT 'sel_class_selectors' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_class_selectors t
UNION ALL
    SELECT 'sel_pseudo_classes' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pseudo_classes t
UNION ALL
    SELECT 'sel_pseudo_elements' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pseudo_elements t
UNION ALL
    SELECT 'sel_arg_blocks' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_arg_blocks t
UNION ALL
    SELECT 'sel_attribute_selectors' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attribute_selectors t
UNION ALL
    SELECT 'sel_attribute_names' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attribute_names t
UNION ALL
    SELECT 'sel_integer_values' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_integer_values t
UNION ALL
    SELECT 'sel_string_values' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_string_values t
UNION ALL
    SELECT 'sel_plain_values' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_plain_values t
UNION ALL
    SELECT 'sel_step_candidates' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_step_candidates t
UNION ALL
    SELECT 'sel_attr_op_starswith' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_op_starswith t
UNION ALL
    SELECT 'sel_attr_op_caret' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_op_caret t
UNION ALL
    SELECT 'sel_attr_op_dollar' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_op_dollar t
UNION ALL
    SELECT 'sel_root_raw' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_root_raw t
UNION ALL
    SELECT 'sel_pseudo_element_unwrap' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pseudo_element_unwrap t
UNION ALL
    SELECT 'sel_pseudo_class_unwrap' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pseudo_class_unwrap t
UNION ALL
    SELECT 'sel_root_resolved' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_root_resolved t
UNION ALL
    SELECT 'sel_root' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_root t
UNION ALL
    SELECT 'root_type' AS relation, CAST(t AS VARCHAR) AS row_text FROM root_type t
UNION ALL
    SELECT 'combinator_steps' AS relation, CAST(t AS VARCHAR) AS row_text FROM combinator_steps t
UNION ALL
    SELECT 'combinator_left' AS relation, CAST(t AS VARCHAR) AS row_text FROM combinator_left t
UNION ALL
    SELECT 'combinator_right' AS relation, CAST(t AS VARCHAR) AS row_text FROM combinator_right t
UNION ALL
    SELECT 'combinator_tags' AS relation, CAST(t AS VARCHAR) AS row_text FROM combinator_tags t
UNION ALL
    SELECT 'combinator_classes' AS relation, CAST(t AS VARCHAR) AS row_text FROM combinator_classes t
UNION ALL
    SELECT 'combinator_ids' AS relation, CAST(t AS VARCHAR) AS row_text FROM combinator_ids t
UNION ALL
    SELECT 'combinator_parts' AS relation, CAST(t AS VARCHAR) AS row_text FROM combinator_parts t
UNION ALL
    SELECT 'simple_type_candidates' AS relation, CAST(t AS VARCHAR) AS row_text FROM simple_type_candidates t
UNION ALL
    SELECT 'simple_type' AS relation, CAST(t AS VARCHAR) AS row_text FROM simple_type t
UNION ALL
    SELECT 'simple_id_candidates' AS relation, CAST(t AS VARCHAR) AS row_text FROM simple_id_candidates t
UNION ALL
    SELECT 'simple_id' AS relation, CAST(t AS VARCHAR) AS row_text FROM simple_id t
UNION ALL
    SELECT 'simple_class_candidates' AS relation, CAST(t AS VARCHAR) AS row_text FROM simple_class_candidates t
UNION ALL
    SELECT 'simple_class' AS relation, CAST(t AS VARCHAR) AS row_text FROM simple_class t
UNION ALL
    SELECT 'sel_pcs_to_args' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_to_args t
UNION ALL
    SELECT 'sel_nodes_flat' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_nodes_flat t
UNION ALL
    SELECT 'sel_arg_item_filters' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_arg_item_filters t
UNION ALL
    SELECT 'sel_pcs_first_id_name' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_first_id_name t
UNION ALL
    SELECT 'sel_pcs_first_class_name' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_first_class_name t
UNION ALL
    SELECT 'sel_pcs_first_tag_or_int' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_first_tag_or_int t
UNION ALL
    SELECT 'sel_pcs_first_string' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_first_string t
UNION ALL
    SELECT 'sel_pcs_first_plain_value' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_first_plain_value t
UNION ALL
    SELECT 'sel_not_arg_blocks' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_not_arg_blocks t
UNION ALL
    SELECT 'sel_pcs_outside_not_args' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_outside_not_args t
UNION ALL
    SELECT 'sel_pcs_outside_any_args' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pcs_outside_any_args t
UNION ALL
    SELECT 'sel_attr_outside_args' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_outside_args t
UNION ALL
    SELECT 'sel_attr_first_name' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_first_name t
UNION ALL
    SELECT 'sel_attr_first_plain' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_first_plain t
UNION ALL
    SELECT 'sel_attr_first_int' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_first_int t
UNION ALL
    SELECT 'sel_attr_first_str' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_attr_first_str t
UNION ALL
    SELECT 'has_conditions' AS relation, CAST(t AS VARCHAR) AS row_text FROM has_conditions t
UNION ALL
    SELECT 'sel_not_to_has' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_not_to_has t
UNION ALL
    SELECT 'not_has_conditions' AS relation, CAST(t AS VARCHAR) AS row_text FROM not_has_conditions t
UNION ALL
    SELECT 'not_simple_conditions' AS relation, CAST(t AS VARCHAR) AS row_text FROM not_simple_conditions t
UNION ALL
    SELECT 'attr_conditions' AS relation, CAST(t AS VARCHAR) AS row_text FROM attr_conditions t
UNION ALL
    SELECT 'pseudo_classes_raw' AS relation, CAST(t AS VARCHAR) AS row_text FROM pseudo_classes_raw t
UNION ALL
    SELECT 'pseudo_classes' AS relation, CAST(t AS VARCHAR) AS row_text FROM pseudo_classes t
UNION ALL
    SELECT 'sel_pe_tag_names_ranked' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_pe_tag_names_ranked t
UNION ALL
    SELECT 'pseudo_element' AS relation, CAST(t AS VARCHAR) AS row_text FROM pseudo_element t
UNION ALL
    SELECT 'sel_has_arg_blocks' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_has_arg_blocks t
UNION ALL
    SELECT 'sel_uncovered' AS relation, CAST(t AS VARCHAR) AS row_text FROM sel_uncovered t
UNION ALL
    SELECT 'list_items' AS relation, CAST(t AS VARCHAR) AS row_text FROM list_items t
UNION ALL
    SELECT 'list_filters' AS relation, CAST(t AS VARCHAR) AS row_text FROM list_filters t;

-- The same rows from the C++ parser (core/selector_model.cpp). The scalar
-- function takes a column-valued selector, so the parity test can run one
-- lateral query over every selector.
--
-- ast_selector_model_cpp: Debug only. Selector model relations from the C++ parser, same shape as ast_selector_model.
CREATE OR REPLACE MACRO ast_selector_model_cpp(selector) AS TABLE
    SELECT r.relation AS relation, r.row_text AS row_text
    FROM (SELECT unnest(ast_selector_model_cpp_rows(selector)) AS r);
)SQLMACRO"},
    {"select_unguarded.sql", R"SQLMACRO(
-- GENERATED by scripts/gen_select_unguarded_macro.py from css_selectors.sql.
-- Do not edit: change the script or the macro, then run the script.
--
-- ast_select_from without checks 1-14, which the C++ table function ast_select_from
-- runs at bind time. Checks 15-16 stay (they read the source). Debug only: call
-- ast_select_from instead.
--
-- ast_select_from_unguarded: Internal. The selector engine without checks 1-14; use ast_select_from.
CREATE OR REPLACE MACRO ast_select_from_unguarded(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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
                -- Checks 1-14 read only the selector: ast_select_from runs them in C++
                -- at bind time (core/selector_validation.cpp).
                -- 15. the source data
                (SELECT msg FROM peek_filter_validation),
                -- 16. the source data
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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


)SQLMACRO"
        R"SQLMACRO(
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
)SQLMACRO"},
    {"css_selector_lint.sql", R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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
)SQLMACRO"},
    {"selector_for.sql", R"SQLMACRO(
-- =============================================================================
-- ast_selector_for: node -> selector ("Copy selector", as in browser devtools)
-- =============================================================================
--
-- Given one node of a pre-parsed AST table, return selectors that select it, ranked
-- the way a person picks one: exactly this node first, then fewest matches, then
-- shortest. Candidate strategies:
--
--   class_name    .fn#load                            the node's semantic class and name
--   type_name     function_definition#load            its tree-sitter type and name
--   receiver      .call#execute[receiver="db"]        calls: the object invoked on
--   in_function   .fn#load .call#execute              inside the nearest named function
--   in_class      .class#Config .fn#load              inside the nearest named class
--   location      call#execute[file$="app.py"][line=42]   exact fallback
--
-- Every candidate is a selector ast_select_from accepts, and `matches` is how many
-- nodes it selects in the same table. The counts are computed here, in SQL, with the
-- predicates css_selectors.sql applies to that selector shape -- a table function takes
-- literal arguments, so the candidates cannot be run through ast_select_from row by
-- row. css_selectors.sql is the SOURCE OF TRUTH: this file mirrors its matching, so
-- every selector-semantics change there (#139 constituents, #133/#141 combinators,
-- #151 exact bare types) must be reflected here. In particular: a bare type step is an
-- EXACT match (#151, was prefix); the standalone .class arm skips syntax-only tokens and
-- constituents, the combinator arms only syntax-only tokens.
-- test/sql/ast_selector_for.test runs the returned selectors through ast_select_from and
-- requires the same counts, so the two stay in step.
--
-- A name that is not a plain identifier cannot be written as #name, and a file name
-- containing a double quote cannot be written in [file$="..."]; candidates that would
-- need either are left out. Within one file, a name repeated on the same line by
-- nodes of the same type stays ambiguous: `matches` says so.
--
-- Usage:
--   CREATE TABLE my_ast AS SELECT * FROM read_ast('src/**/*.py');
--   SELECT * FROM ast_selector_for('my_ast', 'src/app.py', 42);
-- =============================================================================
-- TODO(v2.0.0): slated for replacement by the C++ selector compiler.
-- tracker/features/043 records the reason: on the DuckDB 2.0 line the cost is
-- entirely in PLANNING this macro body (~52KB), not in executing it -- measured
-- ~24x per call and ~124x for EXPLAIN alone, and PREPARE does not amortise it
-- (tracker/bugs/040, upstream duckdb/duckdb#26036). A C++ implementation makes
-- the macro body, and therefore the regression, moot.
CREATE OR REPLACE MACRO ast_selector_for(
    source,
    target_file,
    target_node_id
) AS TABLE
    WITH
        ast AS (
            SELECT * FROM query_table(source)
        ),
        tgt AS (
            SELECT * FROM ast
            WHERE file_path = target_file AND node_id = target_node_id
        ),
        -- Evaluated as the outer relation of the final join, so it fires even when
        -- there are no candidates to join against.
        target_validation AS (
            SELECT CASE
                WHEN NOT EXISTS (SELECT 1 FROM tgt) THEN error(format(
                    'ast_selector_for: node {} of file "{}" is not in the source table.',
                    target_node_id, target_file))
                ELSE true
            END AS ok
        ),
        -- The preferred .class alias for each semantic super-type
        -- (docs/reference/semantic-aliases.md). Nodes of other super-types get
        -- type-based candidates only.
        class_alias(sem, alias) AS (
            VALUES ('DEFINITION_FUNCTION', 'fn'), ('DEFINITION_CLASS', 'class'),
                   ('DEFINITION_VARIABLE', 'var'), ('DEFINITION_MODULE', 'mod'),
                   ('COMPUTATION_CALL', 'call'), ('COMPUTATION_ACCESS', 'member'),
                   ('EXTERNAL_IMPORT', 'import'), ('FLOW_CONDITIONAL', 'if'),
                   ('FLOW_LOOP', 'loop'), ('FLOW_JUMP', 'jump'),
                   ('ERROR_TRY', 'try'), ('ERROR_CATCH', 'catch'), ('ERROR_THROW', 'throw'),
                   ('LITERAL_STRING', 'str'), ('LITERAL_NUMBER', 'num')
        ),
        t AS (
            SELECT tg.*,
                   ca.alias,
                   regexp_full_match(COALESCE(tg.name, ''), '[A-Za-z_][A-Za-z0-9_]*') AS name_ok,
                   regexp_full_match(tg.type, '[A-Za-z_][A-Za-z0-9_]*') AS type_ok,
                   regexp_full_match(COALESCE(tg.receiver, ''), '[A-Za-z_][A-Za-z0-9_]*') AS receiver_ok,
                   regexp_extract(tg.file_path, '[^/\\]*$') AS base_name,
                   -- escaped the way css_selectors.sql escapes attr values for LIKE
                   replace(replace(replace(regexp_extract(tg.file_path, '[^/\\]*$'),
                           '\', '\\'), '%', '\%'), '_', '\_') AS base_esc,
                   fn.name AS fn_name,
                   regexp_full_match(COALESCE(fn.name, ''), '[A-Za-z_][A-Za-z0-9_]*') AS fn_ok,
                   cl.name AS class_name,
                   regexp_full_match(COALESCE(cl.name, ''), '[A-Za-z_][A-Za-z0-9_]*') AS class_ok
            FROM tgt tg
            LEFT JOIN class_alias ca ON ca.sem = tg.semantic_type::VARCHAR
            LEFT JOIN ast fn ON fn.file_path = tg.file_path AND fn.node_id = tg.scope.function
            LEFT JOIN ast cl ON cl.file_path = tg.file_path AND cl.node_id = tg.scope.class
        ),
        candidates AS (
            -- .class#name: the standalone .class arm
            SELECT 'class_name' AS strategy,
                   '.' || t.alias || '#' || t.name AS selector,
                   (SELECT count(*) FROM ast a
                    WHERE a.name = t.name
                      AND is_semantic_type(a.semantic_type, UPPER(t.alias))
                      AND NOT is_syntax_only(a.flags)
                      AND NOT is_constituent(a.flags)) AS matches
            FROM t
            WHERE t.alias IS NOT NULL AND t.name_ok
              AND NOT is_syntax_only(t.flags) AND NOT is_constituent(t.flags)

            UNION ALL

            -- type#name: the standalone type arm (bare type = exact match, #151)
            SELECT 'type_name',
                   t.type || '#' || t.name,
                   (SELECT count(*) FROM ast a
                    WHERE a.name = t.name
                      AND (a.type = t.type))
            FROM t
            WHERE t.type_ok AND t.name_ok

            UNION ALL

            -- .class#name[receiver="x"]: standalone .class arm + the receiver attribute
            SELECT 'receiver',
                   '.' || t.alias || '#' || t.name || '[receiver="' || t.receiver || '"]',
                   (SELECT count(*) FROM ast a
                    WHERE a.name = t.name
                      AND a.receiver = t.receiver
                      AND is_semantic_type(a.semantic_type, UPPER(t.alias))
                      AND NOT is_syntax_only(a.flags)
                      AND NOT is_constituent(a.flags))
            FROM t
            WHERE t.alias IS NOT NULL AND t.name_ok AND t.receiver_ok
              AND NOT is_syntax_only(t.flags) AND NOT is_constituent(t.flags)

            UNION ALL

            -- .fn#outer .class#name: the descendant combinator arm
            SELECT 'in_function',
                   '.fn#' || t.fn_name || ' .' || t.alias || '#' || t.name,
                   (SELECT count(*) FROM ast a
                    WHERE a.name = t.name
                      AND is_semantic_type(a.semantic_type, UPPER(t.alias))
                      AND NOT is_syntax_only(a.flags)
                      AND EXISTS (
                          SELECT 1 FROM ast anc
                          WHERE anc.file_path = a.file_path
                            AND a.node_id > anc.node_id
                            AND a.node_id <= anc.node_id + anc.descendant_count
                            AND is_semantic_type(anc.semantic_type, 'FN')
                            AND NOT is_syntax_only(anc.flags)
                            AND anc.name = t.fn_name))
            FROM t
            WHERE t.alias IS NOT NULL AND t.name_ok AND t.fn_ok AND NOT is_syntax_only(t.flags)

            UNION ALL

            -- .class#Outer .class#name: the descendant combinator arm
            SELECT 'in_class',
                   '.class#' || t.class_name || ' .' || t.alias || '#' || t.name,
                   (SELECT count(*) FROM ast a
                    WHERE a.name = t.name
                      AND is_semantic_type(a.semantic_type, UPPER(t.alias))
                      AND NOT is_syntax_only(a.flags)
                      AND EXISTS (
                          SELECT 1 FROM ast anc
                          WHERE anc.file_path = a.file_path
                            AND a.node_id > anc.node_id
                            AND a.node_id <= anc.node_id + anc.descendant_count
                            AND is_semantic_type(anc.semantic_type, 'CLASS')
                            AND NOT is_syntax_only(anc.flags)
                            AND anc.name = t.class_name))
            FROM t
            WHERE t.alias IS NOT NULL AND t.name_ok AND t.class_ok AND NOT is_syntax_only(t.flags)

            UNION ALL

            -- type#name[file$="x"][line=N]: the exact fallback (#name left out when the
            -- name cannot be written as one)
            SELECT 'location',
                   t.type || CASE WHEN t.name_ok THEN '#' || t.name ELSE '' END
                          || '[file$="' || t.base_name || '"][line=' || t.start_line || ']',
                   (SELECT count(*) FROM ast a
                    WHERE (a.type = t.type)
                      AND (NOT t.name_ok OR a.name = t.name)
                      AND a.file_path LIKE '%' || t.base_esc ESCAPE '\'
                      AND a.start_line = t.start_line)
            FROM t
            WHERE t.type_ok AND t.base_name != '' AND NOT contains(t.base_name, '"')
        )
    SELECT row_number() OVER (ORDER BY c.matches <> 1, c.matches, length(c.selector), c.selector) AS rank,
           c.selector,
           c.strategy,
           c.matches,
           c.matches = 1 AS is_unique
    FROM target_validation v
    LEFT JOIN candidates c ON true
    WHERE v.ok AND c.selector IS NOT NULL
    ORDER BY rank;

)SQLMACRO"},
    {"ast_select_rules.sql", R"SQLMACRO(
-- =============================================================================
-- ast_select_rules / ast_select_list: Multi-rule CSS selector dispatch
-- =============================================================================
--
-- Parses a multi-rule CSS query like:
--
--   .fn { show: signature; }
--   #main { show: body; }
--   .class#Config { show: outline; expand: .fn#__init__; }
--
-- and matches each rule's selector against the source AST independently,
-- returning per-rule metadata (rule_index, selector text, declarations map)
-- alongside the matched AST nodes.
--
-- Two forms are provided:
--
--   ast_select_rules(source, query, language := NULL)
--     Flat form: one row per (rule, match) pair.
--     Columns: rule_index, selector, declarations, <all read_ast columns>.
--
--   ast_select_list(source, query, language := NULL)
--     Nested form: one row per rule, with matches packed into a LIST<STRUCT>.
--     Columns: rule_index, selector, declarations, matches.
--
-- STATUS: NOT AVAILABLE. Both macros raise a clear error (2026-11-13). Measured
-- on main 893966a and registry v1.18.4: the dispatch failed at bind time with
-- "Table function read_ast does not support lateral join column parameters".
-- The history below explains the original WIP state.
--
-- The implementation dispatches ast_select() per rule via a lateral join with
-- the selector as a column reference. Column-valued selector dispatch through
-- ast_select currently crashes at bind time with:
--
--   INTERNAL Error: Failed to bind column reference "" [N.M]:
--   inequal types (BIGINT != VARCHAR)
--
-- This is a DuckDB v1.5.1 planner regression in the dependent-join
-- flattening / ColumnBindingResolver code path. See:
--   - duckdb/duckdb#21890 (related, open, in-progress)
--   - duckdb/duckdb#21604 (related, closed)
--   - duckdb/duckdb#21788 (related, closed)
--   - workspace/sandbox/duckdb_correlated_macro_bug.sql for a standalone repro
--
-- This macro is shipped in the intentional "as-designed" form so that once
-- upstream DuckDB lands the fix, sitting_duck picks up ast_select_rules
-- support with zero additional SQL work. Until then, any call to
-- ast_select_rules or ast_select_list will crash at bind time.
--
-- =============================================================================
-- DESIGN NOTES
-- =============================================================================
--
-- The full query is parsed ONCE using parse_ast() on the literal query string.
-- This works even though parse_ast is a table function with a literal-only
-- restriction — the `query` macro parameter becomes a literal when the macro
-- is called, and the substitution happens before bind.
--
-- Per-rule metadata extraction is straightforward:
--   - rule_sets: identify all `rule_set` nodes, assign source-order rule_index
--   - rule_selectors: extract the selector text from each rule's `selectors`
--     child via `.name` (populated by sitting_duck's CSS grammar)
--   - rule_declarations: MAP(property_name → raw value span), where the value
--     span is the text between `:` and `;`, trimmed. Empty declaration blocks
--     produce an empty MAP, not NULL.
--
-- The declaration values are stored as **raw spans**, not typed values. So for
-- `{ show: signature; }` the map is `{show: 'signature'}`, for `{ depth: 2; }`
-- it's `{depth: '2'}` (VARCHAR — cast as needed), and for a multi-value
-- declaration like `{ trace: callers, dependents; }` it's
-- `{trace: 'callers, dependents'}` (consumer splits). See the earlier design
-- discussion: VARCHAR + raw span is lossless, dependency-free, and upgradeable
-- to MAP<VARCHAR, JSON> later if richer typing is needed.
--
-- The final dispatch is a `LEFT JOIN LATERAL ast_select(source, rsel.selector,
-- language := language)`. LEFT JOIN is important: rules that match nothing
-- still emit one row per rule with NULLs in the read_ast columns, preserving
-- the invariant that N rules in produces N distinct rule_index values out.

-- ----------------------------------------------------------------------------
-- ast_select_rules: Run several CSS selector rules at once, one row per match
-- ----------------------------------------------------------------------------
-- TODO(v2.0.0): slated for replacement by the C++ selector compiler.
-- tracker/features/043 records the reason: on the DuckDB 2.0 line the cost is
-- entirely in PLANNING this macro body (~52KB), not in executing it -- measured
-- ~24x per call and ~124x for EXPLAIN alone, and PREPARE does not amortise it
-- (tracker/bugs/040, upstream duckdb/duckdb#26036). A C++ implementation makes
-- the macro body, and therefore the regression, moot.
CREATE OR REPLACE MACRO ast_select_rules(source, query, language := NULL) AS TABLE
    -- Not available (see STATUS above). The per-rule dispatch body this replaced
    -- is in git: `git show 893966a:src/sql_macros/ast_select_rules.sql`. Restore
    -- it when duckdb/duckdb#21890 lands, or replace it with the C++ selector
    -- engine (tracker/features/046). Until then a call raises a message that
    -- names the cause, instead of a binder error about read_ast's lateral
    -- parameters that named neither macro nor the reason.
    SELECT error('ast_select_rules is not available yet: it runs ast_select once per rule through a LATERAL join, and DuckDB cannot bind a column-valued selector there (duckdb/duckdb#21890). Call ast_select once per rule, or use one selector list such as ''A, B'' (issue #330).') AS unavailable;


-- =============================================================================
-- ast_select_list: nested form, one row per rule with matches packed as LIST
-- =============================================================================
--
-- Thin GROUP BY wrapper over ast_select_rules. The `list(m)` aggregation
-- collects matched rows as whole-row STRUCTs (verified: DuckDB produces
-- LIST<STRUCT<all read_ast columns>>). The FILTER clause drops the NULL
-- sentinel row produced by the LEFT JOIN LATERAL for zero-match rules, so
-- rules that matched nothing get an empty list instead of a list containing
-- a single null struct.

-- TODO(v2.0.0): slated for replacement by the C++ selector compiler.
-- tracker/features/043 records the reason: on the DuckDB 2.0 line the cost is
-- entirely in PLANNING this macro body (~52KB), not in executing it -- measured
-- ~24x per call and ~124x for EXPLAIN alone, and PREPARE does not amortise it
-- (tracker/bugs/040, upstream duckdb/duckdb#26036). A C++ implementation makes
-- the macro body, and therefore the regression, moot.
CREATE OR REPLACE MACRO ast_select_list(source, query, language := NULL) AS TABLE
    -- Not available: it wraps ast_select_rules (see that macro).
    SELECT error('ast_select_rules is not available yet: it runs ast_select once per rule through a LATERAL join, and DuckDB cannot bind a column-valued selector there (duckdb/duckdb#21890). Call ast_select once per rule, or use one selector list such as ''A, B'' (issue #330).') AS unavailable;

)SQLMACRO"},
    {"scope_resolution.sql", R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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
            SELECT DISTINCT ON (file_path, ref_node_id)
                ref_node_id, ref_name, ref_type, ref_line, file_path,
                def_node_id, def_type, def_line, def_qualified_name,
                scope_distance as scope_hops
            FROM candidates
            ORDER BY file_path, ref_node_id, scope_distance DESC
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

)SQLMACRO"
        R"SQLMACRO(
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
-- Columns: file_path, call_line, language, caller, callee, callee_qualifier, matched_by,
-- call_node_id (the read_ast node_id of the call).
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
               COALESCE(f.name, '<module>') AS caller, c.name AS callee, c.node_id AS cnode,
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
            SELECT a.node_id, a.file_path, a.start_line, a.language, a.name, a.receiver, a.peek, a.scope,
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

)SQLMACRO"
        R"SQLMACRO(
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
    SELECT file_path, call_line, language, caller, callee, callee_qualifier, matched_by,
           call_node_id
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
               c.cfile AS sort_file, c.cnode AS call_node_id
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
            SELECT DISTINCT ON (file_path, ref_node_id)
                ref_node_id, ref_line, ref_type, file_path, parent_id,
                def_node_id, def_line
            FROM candidates
            ORDER BY file_path, ref_node_id, scope_distance DESC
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
            SELECT DISTINCT m.def_file, c.file_path AS call_file, c.call_line, c.callee, c.call_node_id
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
            -- joined on the call node, not on its text: `a?.f(1)`, `a . f(1)` and a chain
            -- with a comment keep their row, and of `a.f(1) + obj.f(2)` only the matched
            -- call gets one. line and name guard against a parse under another `language`
            JOIN ast r ON r.file_path = q.call_file AND r.node_id = q.call_node_id
                      AND r.start_line = q.call_line AND r.name = q.callee
                      AND r.semantic_type = 'COMPUTATION_CALL'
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

)SQLMACRO"
        R"SQLMACRO(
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
)SQLMACRO"},
    {"duck_blocks.sql", R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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

)SQLMACRO"
        R"SQLMACRO(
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
)SQLMACRO"},
    {"ast_patch.sql", R"SQLMACRO(
-- =============================================================================
-- AST-anchored source patching: ast_node_edit / ast_patch / ast_replace
-- =============================================================================
--
-- Edits-as-data: plain rows describe source edits anchored at AST node
-- positions; ast_patch re-reads the files and applies the edits as a pure
-- transformation (no file writing). This is the "patch tools first" step of
-- the v2 architecture RFC (docs/planning/v2-architecture.md, "Patch / unparse
-- / rewrite") — codemods in SQL before any unparser exists.
--
-- POSITION SEMANTICS (ground truth, verified empirically in
-- test/sql/ast_patch.test and against src/ast_type.cpp):
--
--   * start_line / end_line are 1-indexed and inclusive.
--   * start_column / end_column are 1-indexed BYTE offsets within their line
--     (tree-sitter points are byte-based; multi-byte UTF-8 characters advance
--     the column by their byte width, not 1).
--   * start_column is the offset of the node's FIRST byte.
--   * end_column is EXCLUSIVE: it is one past the node's last byte on
--     end_line (src: ts_node_end_point(node).column + 1, and tree-sitter end
--     points are exclusive). A single-line node's text is the byte range
--     [start_column, end_column) of its line, i.e. for ASCII content
--     substr(line, start_column, end_column - start_column).
--   * Location columns require parsing with source := 'full' (otherwise
--     start_column / end_column do not exist). ast_patch errors on NULL
--     positions with a re-parse hint.
--
-- WHY FILES ARE RE-READ (and why parse_ast output cannot be patched):
-- NO extraction configuration retains per-node source text — `source :=`
-- controls location columns only, and peek is presentation, never a
-- correctness substrate (v2 RFC, "Engine principles"). Exact source therefore
-- comes from re-reading the file at patch time. Consequences:
--   * Edits anchored to in-memory parse_ast() results have no file to read
--     (parse_ast emits file_path = '<inline>'): ast_patch errors clearly.
--     Parse from a file with read_ast instead.
--   * Patch positions are only valid for the file content that was parsed.
--     If the file changed since parsing, positions may be out of range —
--     ast_patch errors on any position outside the current file content,
--     which doubles as a cheap staleness guard (it cannot catch every
--     staleness case: a same-shape edit elsewhere in the file is invisible).
--     Parse and patch in one motion; do not cache edits across file changes.
--
-- EDIT ROWS: any relation with these columns works (build them by hand or
-- with ast_node_edit):
--
--   file_path    VARCHAR   -- file the edit applies to
--   start_line   (integer) -- 1-indexed, inclusive
--   start_column (integer) -- 1-indexed byte offset, inclusive
--   end_line     (integer) -- 1-indexed, inclusive
--   end_column   (integer) -- 1-indexed byte offset, EXCLUSIVE
--   edit_kind    VARCHAR   -- 'replace' | 'delete' | 'insert_before' | 'insert_after'
--   new_text     VARCHAR   -- replacement/inserted text (ignored for 'delete')
--
-- Kinds: 'replace' substitutes new_text for the anchored byte range;
-- 'delete' removes it; 'insert_before' inserts new_text at the range's start
-- (zero-width — nothing is removed); 'insert_after' inserts just past the
-- range's end.
--
-- VALIDATION (issue #89: no silent wrong output — every failure errors, no
-- partial results):
--   * unknown edit_kind — error
--   * NULL file_path / positions — error (parse_ast or missing source:='full')
--   * NULL new_text for a non-delete kind — error
--   * file not covered by the files argument, or unreadable — error
--   * position out of range for current file content — error (staleness guard)
--   * overlapping edits in one file — error; edits must target disjoint byte
--     ranges. Two zero-width inserts at the same point (or an insert at the
--     exact start of another edit) are rejected as ambiguous ordering.
--     Adjacent edits (one ends exactly where the next starts) are fine.
--
-- APPLICATION ORDER: all edit offsets are resolved against the pristine
-- file content, and the output is reassembled in a single pass (unchanged
-- gap + replacement, in position order). This is order-independent — the
-- same invariant bottom-up (descending-position) application provides —
-- so the row order of the edits table does not matter.
--
-- ast_patch does NOT write files. To write a patched result back:
--
--   COPY (SELECT patched_source FROM ast_patch('edits', 'src/main.py'))
--   TO 'src/main.py' (FORMAT csv, QUOTE '', ESCAPE '', HEADER false);
--
-- (or route through your VCS/tooling of choice — the macro stays pure).
--
-- Usage:
--   -- Build edits from matched nodes:
--   CREATE TABLE edits AS
--   SELECT unnest(ast_node_edit(r, 'replace', 'renamed_fn'))
--   FROM read_ast('src/main.py', source := 'full') r
--   WHERE type = 'identifier' AND name = 'old_fn';
--
--   -- Apply (pure — returns patched text, writes nothing):
--   SELECT * FROM ast_patch('edits', 'src/main.py');
--
--   -- One-shot selector-driven replacement:
--   SELECT * FROM ast_replace('src/main.py', 'identifier[name=old_fn]', 'new_fn');
-- =============================================================================

-- =============================================================================
-- ast_node_edit: build a well-formed edit STRUCT from an AST row's location
-- columns. `node` is any STRUCT/row with file_path, start_line, start_column,
-- end_line, end_column — pass the table alias of a read_ast(...) scan
-- directly. Expand to columns with unnest(...):
--
--   SELECT unnest(ast_node_edit(r, 'replace', 'new_text'))
--   FROM read_ast('f.py', source := 'full') r WHERE <predicate>;
--
-- `node` must also carry `language` (#381). A node parsed by the duckdb
-- adapter raises: that adapter reports line 1, column 1 for every node
-- (tracker/bugs/043), so its edit would land at the top of the file, and
-- ast_patch cannot tell (an edit row has no language, and 1:1 is a legal
-- insertion point). DELETE THE GUARD WHEN 043 LANDS.
--
-- #388: no `language` key (in any case) raises an error naming it. The guard
-- reads it via a cast by name (missing field -> NULL; file_path is the shared
-- field the cast needs), not `node.language`, which fails at bind time.
-- =============================================================================
CREATE OR REPLACE MACRO ast_node_edit(node, edit_kind, new_text) AS (
    {
        file_path: CASE
            WHEN NOT list_contains(list_transform(struct_keys(node), lambda k: lower(k)), 'language')
                THEN error('ast_node_edit: the node has no language field. ' ||
                           'ast_node_edit reads it to refuse a node parsed by the ' ||
                           'duckdb adapter (tracker/bugs/043). Pass the whole read_ast ' ||
                           'row, or add a language field to the STRUCT.')
            WHEN CAST(node AS STRUCT(file_path VARCHAR, language VARCHAR)).language = 'duckdb'
                THEN error('ast_node_edit: the node was parsed by the duckdb adapter, ' ||
                           'which reports line 1, column 1 for every node ' ||
                           '(tracker/bugs/043), so the edit would land at the top of ' ||
                           'the file. Parse with a tree-sitter language.')
            ELSE node.file_path
        END,
        start_line: node.start_line,
        start_column: node.start_column,
        end_line: node.end_line,
        end_column: node.end_column,
        edit_kind: edit_kind,
        new_text: new_text
    }
);

-- =============================================================================
-- ast_patch: apply edit rows to their files, returning patched text.
--
--   edits — table/CTE name (string), resolved via query_table()
--           (ast_select_from pattern). Must expose the edit columns above.
--   files — glob / path / list of paths covering every edited file, passed
--           to read_text(). Required because read_text only accepts literal
--           arguments (no per-row lateral paths); pass the same glob used
--           for read_ast. An edit whose file_path is not covered errors.
--
-- Returns (file_path, patched_source), one row per edited file, ordered by
-- file_path. Zero edit rows produce zero output rows. Pure — writes nothing.
--
-- Byte-exactness: file content is sliced as BLOB byte ranges (columns are
-- byte offsets), so multi-byte characters before an edit cannot shift its
-- anchor. Slice boundaries fall on node boundaries, hence on character
-- boundaries; a boundary that splits a UTF-8 sequence (possible only with a
-- stale or hand-built edit) fails decode() loudly rather than corrupting
-- output.
-- =============================================================================
CREATE OR REPLACE MACRO ast_patch(edits, files) AS TABLE
    WITH
        -- File paths are matched textually against read_text(files) output.
        -- DuckDB's file glob returns './'-prefixed relative paths while exact
        -- paths pass through verbatim, so a leading './' is stripped on BOTH
        -- sides (edits and file contents) to make the two spellings of one
        -- file a single join key — otherwise one file's edits could silently
        -- split across two patched rows. Output file_path is the normalized
        -- spelling.
        edit_rows AS (
            SELECT regexp_replace(file_path, '^\./', '') AS file_path,
                   start_line, start_column, end_line, end_column,
                   edit_kind, new_text
            FROM query_table(edits)
        ),

        -- ---------------------------------------------------------------
        -- Validation (#89: error loudly, never emit partial/wrong output)
        -- ---------------------------------------------------------------
        kind_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM edit_rows
                             WHERE edit_kind IS NULL OR edit_kind NOT IN
                                   ('replace', 'delete', 'insert_before', 'insert_after'))
                THEN error('ast_patch: unknown edit_kind ''' ||
                           (SELECT COALESCE(edit_kind, 'NULL') FROM edit_rows
                            WHERE edit_kind IS NULL OR edit_kind NOT IN
                                  ('replace', 'delete', 'insert_before', 'insert_after')
                            LIMIT 1) ||
                           '''. Valid kinds: replace, delete, insert_before, insert_after.')
                ELSE true
            END AS ok
        ),
        anchor_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM edit_rows
                             WHERE file_path IS NULL OR file_path = '<inline>')
                THEN error('ast_patch: edit anchored to in-memory parse_ast() output ' ||
                           '(file_path is NULL or ''<inline>'') — this is unsupported: ' ||
                           'no extraction config retains per-node source text, so exact ' ||
                           'source must be re-read from a file (see the v2 architecture ' ||
                           'RFC). Parse from a file with read_ast(..., source := ' ||
                           '''full'') instead.')
                WHEN EXISTS (SELECT 1 FROM edit_rows
                             WHERE start_line IS NULL OR start_column IS NULL
                                OR end_line IS NULL OR end_column IS NULL)
                THEN error('ast_patch: edit has NULL position columns — location ' ||
                           'columns require parsing with source := ''full'' ' ||
                           '(start_column/end_column are absent otherwise). ' ||
                           'Re-parse with read_ast(..., source := ''full'') and ' ||
                           'rebuild the edits.')
                WHEN EXISTS (SELECT 1 FROM edit_rows
                             WHERE new_text IS NULL AND edit_kind != 'delete')
                THEN error('ast_patch: NULL new_text for a non-delete edit — pass the ' ||
                           'replacement text, or use edit_kind := ''delete'' to remove ' ||
                           'the range.')
                ELSE true
            END AS ok
        ),

        -- Re-read the files (the only correctness substrate for source text —
        -- never peek). read_text itself errors on an unmatchable files glob.
        file_contents AS (
            SELECT DISTINCT ON (file_path)
                   regexp_replace(rt.filename, '^\./', '') AS file_path,
                   rt.content
            FROM read_text(files) rt
            WHERE regexp_replace(rt.filename, '^\./', '')
                  IN (SELECT DISTINCT file_path FROM edit_rows
                      WHERE file_path IS NOT NULL)
        ),
        -- (NULL / '<inline>' paths are excluded here: validation subqueries
        -- have no guaranteed evaluation order, and those cases must get
        -- anchor_validation's dedicated parse_ast message, not this one.)
        coverage_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM edit_rows er
                             WHERE er.file_path IS NOT NULL
                               AND er.file_path != '<inline>'
                               AND er.file_path NOT IN (SELECT file_path FROM file_contents))
                THEN error('ast_patch: file ''' ||
                           (SELECT er.file_path FROM edit_rows er
                            WHERE er.file_path IS NOT NULL
                              AND er.file_path != '<inline>'
                              AND er.file_path NOT IN (SELECT file_path FROM file_contents)
                            LIMIT 1) ||
                           ''' has edits but was not readable via the files argument — ' ||

)SQLMACRO"
        R"SQLMACRO(
                           'pass the same glob/path used for read_ast, covering every ' ||
                           'edited file.')
                ELSE true
            END AS ok
        ),

        -- ---------------------------------------------------------------
        -- Line geometry: byte offset of each line start (0-based), byte
        -- length of each line. strlen() counts bytes (columns are bytes).
        -- ---------------------------------------------------------------
        file_lines AS (
            SELECT file_path, content, string_split(content, E'\n') AS lines
            FROM file_contents
        ),
        line_table AS (
            SELECT file_path, t.i AS line_number,
                   strlen(lines[t.i]) AS line_bytes
            FROM file_lines, generate_series(1, len(lines)) t(i)
        ),
        line_starts AS (
            SELECT file_path, line_number, line_bytes,
                   COALESCE(sum(line_bytes + 1) OVER (
                       PARTITION BY file_path ORDER BY line_number
                       ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING), 0) AS line_start
            FROM line_table
        ),

        positioned AS (
            SELECT e.*,
                   ls.line_start AS s_line_start, ls.line_bytes AS s_line_bytes,
                   le.line_start AS e_line_start, le.line_bytes AS e_line_bytes
            FROM edit_rows e
            LEFT JOIN line_starts ls
                   ON ls.file_path = e.file_path AND ls.line_number = e.start_line
            LEFT JOIN line_starts le
                   ON le.file_path = e.file_path AND le.line_number = e.end_line
        ),

        -- Out-of-range positions error: with re-read as the substrate, a
        -- position that doesn't fit the CURRENT file content most often means
        -- the file changed since parsing (cheap staleness guard — it cannot
        -- catch same-shape drift). Column upper bound is line_bytes + 1: the
        -- one-past-the-last-byte position is valid (exclusive end_column /
        -- zero-width insert at end of line).
        range_problems AS (
            SELECT CASE
                WHEN s_line_start IS NULL THEN
                    'start_line ' || start_line::VARCHAR || ' is beyond EOF of ' || file_path
                WHEN e_line_start IS NULL THEN
                    'end_line ' || end_line::VARCHAR || ' is beyond EOF of ' || file_path
                WHEN start_column < 1 OR start_column > s_line_bytes + 1 THEN
                    'start_column ' || start_column::VARCHAR || ' is outside line ' ||
                    start_line::VARCHAR || ' of ' || file_path || ' (line is ' ||
                    s_line_bytes::VARCHAR || ' bytes)'
                WHEN end_column < 1 OR end_column > e_line_bytes + 1 THEN
                    'end_column ' || end_column::VARCHAR || ' is outside line ' ||
                    end_line::VARCHAR || ' of ' || file_path || ' (line is ' ||
                    e_line_bytes::VARCHAR || ' bytes)'
                WHEN (e_line_start + end_column) < (s_line_start + start_column) THEN
                    'edit range in ' || file_path || ' ends (line ' || end_line::VARCHAR ||
                    ', col ' || end_column::VARCHAR || ') before it starts (line ' ||
                    start_line::VARCHAR || ', col ' || start_column::VARCHAR || ')'
            END AS problem
            FROM positioned
            -- Only files that were actually read: an uncovered file must get
            -- coverage_validation's message, not a misleading 'beyond EOF'.
            WHERE file_path IN (SELECT file_path FROM file_contents)
        ),
        range_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM range_problems WHERE problem IS NOT NULL)
                THEN error('ast_patch: position out of range for current file content — ' ||
                           (SELECT problem FROM range_problems WHERE problem IS NOT NULL
                            LIMIT 1) ||
                           '. The file likely changed since it was parsed; re-parse and ' ||
                           'rebuild the edits.')
                ELSE true
            END AS ok
        ),

        -- ---------------------------------------------------------------
        -- Normalize to half-open 0-based byte ranges [s_off, e_off) against
        -- the pristine content; inserts are zero-width.
        -- ---------------------------------------------------------------
        ranges AS (
            SELECT file_path,
                   CASE WHEN edit_kind = 'insert_after'
                        THEN e_line_start + end_column - 1
                        ELSE s_line_start + start_column - 1 END AS s_off,
                   CASE WHEN edit_kind = 'insert_before'
                        THEN s_line_start + start_column - 1
                        ELSE e_line_start + end_column - 1 END AS e_off,
                   CASE WHEN edit_kind = 'delete' THEN '' ELSE new_text END AS replacement
            FROM positioned
        ),

        -- Overlap detection: after sorting by (s_off, e_off) per file, an
        -- edit conflicts with its predecessor iff it starts inside the
        -- predecessor's range, or starts at exactly the same offset
        -- (ambiguous ordering — includes two inserts at one point).
        ordered AS (
            SELECT *,
                   lag(e_off) OVER w AS prev_e,
                   lag(s_off) OVER w AS prev_s
            FROM ranges
            WINDOW w AS (PARTITION BY file_path ORDER BY s_off, e_off)
        ),
        overlap_validation AS (
            SELECT CASE
                WHEN EXISTS (SELECT 1 FROM ordered
                             WHERE prev_e IS NOT NULL
                               AND (s_off < prev_e OR s_off = prev_s))
                THEN error('ast_patch: overlapping edits in ' ||
                           (SELECT file_path FROM ordered
                            WHERE prev_e IS NOT NULL
                              AND (s_off < prev_e OR s_off = prev_s)
                            LIMIT 1) ||
                           ' — edits must target disjoint source ranges (a selector ' ||
                           'matching both a node and one of its descendants is the ' ||
                           'usual cause). No partial output is produced.')
                ELSE true
            END AS ok
        ),

        -- ---------------------------------------------------------------
        -- Reassembly: single ordered pass over disjoint ranges — for each
        -- edit, emit the untouched gap since the previous edit's end, then
        -- its replacement; append the tail after the last edit. Offsets are
        -- all against pristine content, so application is order-independent
        -- (the same invariant bottom-up application provides).
        -- ---------------------------------------------------------------
        content_blobs AS (
            SELECT file_path, encode(content) AS cblob
            FROM file_contents
        ),
        pieces AS (
            SELECT file_path, s_off, e_off, replacement,
                   COALESCE(lag(e_off) OVER (
                       PARTITION BY file_path ORDER BY s_off, e_off), 0) AS prev_e
            FROM ranges
        ),
        assembled AS (
            SELECT p.file_path,
                   string_agg(
                       decode(cb.cblob[p.prev_e + 1 : p.s_off]) || p.replacement,
                       '' ORDER BY p.s_off, p.e_off) AS head,
                   max(p.e_off) AS last_e
            FROM pieces p
            JOIN content_blobs cb USING (file_path)
            GROUP BY p.file_path
        )
    SELECT a.file_path,
           a.head || decode(cb.cblob[a.last_e + 1 :]) AS patched_source
    FROM assembled a
    JOIN content_blobs cb USING (file_path)
    WHERE (SELECT ok FROM kind_validation)
      AND (SELECT ok FROM anchor_validation)
      AND (SELECT ok FROM coverage_validation)
      AND (SELECT ok FROM range_validation)
      AND (SELECT ok FROM overlap_validation)
    ORDER BY a.file_path;

-- =============================================================================
-- ast_replace: one-shot selector-driven replacement — match nodes with a CSS
-- selector (the ast_select engine), replace each match's exact byte range
-- with new_text, return the patched text per file.
--
--   source   — file path / glob (parsed internally with source := 'full';
--              also re-read by ast_patch — parse and patch happen in one
--              motion, which is exactly the staleness guidance above)
--   selector — CSS selector (see ast_select); e.g. 'identifier[name=old_fn]'
--   new_text — literal replacement text for every match. No capture
--              interpolation yet: captures would need per-capture exact
--              source, which requires source-text retention (v2 RFC substrate
--              gap) — literal-only until then.
--   language — optional language override (as read_ast)
--
-- Matcher choice: CSS selectors (ast_select_from), not ast_match patterns —
-- selector matches pass through the full read_ast row (including
-- start_column/end_column when parsed with source := 'full'), while
-- ast_match's captures carry line-only positions (no columns) and its
-- internal parse omits location columns entirely.
--
-- Matches that match nothing produce zero output rows (searched correctly,
-- not there). A selector matching both a node and its descendant produces
-- overlapping edits → ast_patch errors (refine the selector).
--
-- A match parsed by the duckdb adapter raises (#381): that adapter reports
-- line 1, column 1 for every node (tracker/bugs/043), so the edit would land
-- at the top of the file. ast_replace builds its edits itself (it does not
-- call ast_node_edit), so it carries its own guard. DELETE IT WHEN 043 LANDS.
-- =============================================================================
CREATE OR REPLACE MACRO ast_replace(source, selector, new_text, language := NULL) AS TABLE
    WITH __ast_replace_src AS (
        SELECT * FROM read_ast(source, language, source := 'full',
            -- [peek...] attribute filters need materialized peek (NULL-definite
            -- semantics — see ast_select); peek stays presentation-only here:
            -- it can steer WHICH nodes match, never what text is written.
            peek := CASE WHEN selector LIKE '%[peek%'
                         THEN 'full' ELSE 'none+schema' END)
    ),
    __ast_replace_edits AS (
        SELECT DISTINCT
               CASE
                   WHEN language = 'duckdb'
                       THEN error('ast_replace: the matched node was parsed by the ' ||
                                  'duckdb adapter, which reports line 1, column 1 for ' ||
                                  'every node (tracker/bugs/043), so the edit would ' ||
                                  'land at the top of the file. Parse with a ' ||
                                  'tree-sitter language.')
                   ELSE file_path
               END AS file_path,
               start_line, start_column, end_line, end_column,
               'replace' AS edit_kind,
               new_text AS new_text
        FROM ast_select_from('__ast_replace_src', selector)
    )
    SELECT * FROM ast_patch('__ast_replace_edits', source);
)SQLMACRO"},
    {"ast_unparse.sql", R"SQLMACRO(
-- ============================================================================
-- ast_unparse — reconstruct source text from a sitting_duck AST
-- ============================================================================
-- Rules-based unparser that reconstructs source from AST rows WITHOUT `peek`.
-- Guarantees pseudo-identity: parse(S) == parse(unparse(parse(S))).
--
-- Layout and spacing rules are loaded from ast_unparse_rules() by default,
-- which includes Tier-2 universal punctuation rules and Tier-3 language profiles.
-- Supports style presets (pep8/black, gofmt, prettier, llvm, google, rustfmt,
-- tabs, 2spaces, 4spaces) and custom user rule tables via ast_unparse_custom.
-- ============================================================================

-- ----------------------------------------------------------------------------
-- ast_unparse_from: Reconstruct source text from an AST table, using a formatting preset
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse_from(ast_table, preset := '') AS TABLE (
  WITH ast AS (
    SELECT * FROM query_table(ast_table)
    -- Rows from a table without byte positions get NULL ones; the lexical-unit rule then does not fire.
    UNION ALL BY NAME (SELECT NULL::BIGINT AS start_byte, NULL::BIGINT AS end_byte, NULL::SEMANTIC_TYPE AS semantic_type WHERE false)
  ),
  rules AS (
    SELECT language, rule, target, int_arg, str_arg FROM ast_unparse_rules('', preset)
  ),
  tight_rules AS (
    SELECT
      language,
      target,
      bool_or(rule = 'TIGHT_BEFORE') AND NOT bool_or(rule = 'SPACE_BEFORE') AS tight_before,
      bool_or(rule = 'TIGHT_AFTER') AND NOT bool_or(rule = 'SPACE_AFTER') AS tight_after
    FROM rules
    WHERE rule IN ('TIGHT_BEFORE', 'TIGHT_AFTER', 'SPACE_BEFORE', 'SPACE_AFTER')
    GROUP BY language, target
  ),
  indent_rules AS (
    SELECT
      language,
      str_arg AS indent_str
    FROM (
      SELECT language, str_arg, row_number() OVER () AS rnum
      FROM rules
      WHERE rule = 'INDENT_STRING'
    )
    QUALIFY row_number() OVER (PARTITION BY language ORDER BY rnum DESC) = 1
  ),
  blk AS (
    SELECT a.file_path, a.node_id, a.descendant_count, r.int_arg AS indent_level
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'INDENT_BLOCK'
  ),
  unit AS (
    -- LEXICAL_UNIT rules: the target node type is one lexical unit (a shell word part, a string form
    -- whose semantic type is not LITERAL_STRING).
    SELECT a.file_path, a.node_id, a.descendant_count, a.type AS unit_type
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'LEXICAL_UNIT'
  ),
  lit AS (
    -- A string, template or interpolated string is one lexical unit.
    SELECT file_path, node_id, descendant_count FROM ast WHERE is_string_literal(semantic_type)
  ),
  -- Outermost lit/unit nodes only (ranges nest, so a node is outermost when it starts after every earlier range ended).
  -- A leaf then finds its root with one ASOF join, not a correlated subquery per leaf.
  lit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM lit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  unit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e, unit_type FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM unit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  -- Carry the latest outermost lit/unit root forward in node order; a leaf is inside it while node_id <= its end.
  ast_w AS (
    SELECT *,
      last_value(lt_id IGNORE NULLS) OVER w AS clt_id, last_value(lt_e IGNORE NULLS) OVER w AS clt_e,
      last_value(ut_id IGNORE NULLS) OVER w AS cut_id, last_value(ut_e IGNORE NULLS) OVER w AS cut_e,
      last_value(ut_type IGNORE NULLS) OVER w AS cut_type
    FROM (
      SELECT a.*, lt.node_id AS lt_id, lt.e AS lt_e, ut.node_id AS ut_id, ut.e AS ut_e, ut.unit_type AS ut_type
      FROM ast a
      LEFT JOIN lit_top lt ON a.file_path = lt.file_path AND a.node_id = lt.node_id
      LEFT JOIN unit_top ut ON a.file_path = ut.file_path AND a.node_id = ut.node_id)
    WINDOW w AS (PARTITION BY file_path ORDER BY node_id ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW)
  ),
  leaves AS (
    SELECT
      l.file_path, l.language, l.node_id, l.start_line, l.end_line, l.end_byte,
      -- tree-sitter-bash gives some tokens a span that starts at the whitespace before them: trust the token text.
      GREATEST(l.start_byte, l.end_byte - strlen(COALESCE(NULLIF(l.name, ''), l.type))) AS start_byte,
      CASE WHEN l.node_id <= l.clt_e THEN l.clt_id END AS lit_root,
      CASE WHEN l.node_id <= l.cut_e THEN l.cut_id END AS unit_root,
      CASE WHEN l.node_id <= l.cut_e THEN l.cut_type END AS unit_type,
      l.type AS typ,
      is_syntax_only(l.flags::UTINYINT) AS is_syntax,
      COALESCE(NULLIF(l.name, ''), l.type) AS tok,
      COALESCE((SELECT sum(b.indent_level)::BIGINT FROM blk b
                WHERE b.file_path = l.file_path
                  AND b.node_id <= l.node_id
                  AND l.node_id <= b.node_id + b.descendant_count), 0::BIGINT) AS indent
    FROM ast_w l
    WHERE l.children_count = 0
  ),
  leaf_sp AS (
    SELECT l.*,
      COALESCE(tb_lang.tight_before, tb_star.tight_before, false) AS tight_before,
      COALESCE(tb_lang.tight_after, tb_star.tight_after, false) AS tight_after,
      COALESCE(ir_lang.indent_str, ir_star.indent_str, '    ') AS indent_str
    FROM leaves l
    LEFT JOIN tight_rules tb_lang ON tb_lang.language = l.language AND tb_lang.target = l.typ
    LEFT JOIN tight_rules tb_star ON tb_star.language = '*' AND tb_star.target = l.typ
    LEFT JOIN indent_rules ir_lang ON ir_lang.language = l.language
    LEFT JOIN indent_rules ir_star ON ir_star.language = '*'
  ),
  seq AS (
    SELECT *,
      row_number()      OVER (PARTITION BY file_path ORDER BY node_id) AS rn,
      LAG(tok)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptok,
      LAG(typ)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptyp,
      LAG(is_syntax)    OVER (PARTITION BY file_path ORDER BY node_id) AS prev_is_syntax,
      LAG(end_byte)     OVER (PARTITION BY file_path ORDER BY node_id) AS pend,
      LAG(lit_root)     OVER (PARTITION BY file_path ORDER BY node_id) AS plit,
      LAG(unit_root)    OVER (PARTITION BY file_path ORDER BY node_id) AS punit,
      LAG(end_line)     OVER (PARTITION BY file_path ORDER BY node_id) AS pel,
      LAG(indent)       OVER (PARTITION BY file_path ORDER BY node_id) AS prev_indent,
      LAG(tight_after)  OVER (PARTITION BY file_path ORDER BY node_id) AS prev_tight_after,
      MAX(COALESCE(start_line, 0)) OVER (PARTITION BY file_path) = 0 AS is_synthetic
    FROM leaf_sp
  )
  SELECT
    file_path,
    string_agg(
      CASE
        WHEN ptok IS NULL            THEN ''
        WHEN is_synthetic AND (ptok IN ('{', ';') OR tok IN ('}') OR (ptok = ':' AND indent > prev_indent))
          THEN chr(10) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        -- Inside one lexical unit, and against a LEXICAL_UNIT neighbour, keep the source gap as it was.
        WHEN start_byte IS NOT NULL AND pend IS NOT NULL
             AND ((lit_root IS NOT NULL AND lit_root = plit) OR (unit_root IS NOT NULL AND unit_root = punit))
          THEN CASE WHEN start_line > pel THEN repeat(chr(10), (start_line - pel)::BIGINT)
                    WHEN start_byte <= pend THEN ''
                    -- Bytes of the gap that no leaf carries (a format spec such as `.2f`) are copied from the
                    -- source when it is at hand. Without source text, keep the byte count as spaces, except
                    -- inside a string next to `{ } {{ }} : , !`, where the gap is spec text or an escape (`{{`): write nothing.
                    ELSE CASE WHEN ((lit_root IS NOT NULL AND lit_root = plit)
                                    OR (unit_root IS NOT NULL AND unit_root = punit AND unit_type LIKE '%string%'))
                                   AND (ptok IN ('{', '}', '{{', '}}', ':', ',', '!') OR tok IN ('{', '}', '{{', '}}', ':', ',', '!'))
                                   -- A real space between a field's `{` and an inner `{` (a dict or set literal), or between two `}`, stays.
                                   AND NOT ((ptok = '{' AND tok = '{') OR (ptok = '}' AND tok = '}')) THEN ''
                                ELSE repeat(' ', GREATEST(0, start_byte - pend)::BIGINT) END END
        WHEN start_byte IS NOT NULL AND start_byte = pend AND (unit_root IS NOT NULL OR punit IS NOT NULL) THEN ''
        WHEN start_line > pel        THEN repeat(chr(10), (start_line - pel)::BIGINT) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        WHEN prev_tight_after OR tight_before THEN ''
        WHEN ptok IN ('"', '''', '`') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok IN ('"', '''', '`') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptok IN ('"', '''', '`') AND tok IN ('"', '''', '`') AND NOT (start_byte > pend) THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok = '${' THEN ''
        WHEN ptok = '}' AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN tok IN ('(', '[') AND (ptyp IN ('identifier', 'type_identifier', 'field_identifier', 'primitive_type') OR ptok IN (')', ']')) THEN ''
        ELSE ' '
      END || tok,
      '' ORDER BY rn
    ) AS source
  FROM seq
  GROUP BY file_path
);

-- ----------------------------------------------------------------------------
-- ast_unparse: Reconstruct source text from a file path, using a formatting preset
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse(path, preset := '') AS TABLE (
  WITH ast AS (
    SELECT * FROM read_ast(path, source := 'full', peek := 'none')
  ),
  srcs AS (
    SELECT filename AS fp, content AS cblob FROM read_blob(path)
  ),
  rules AS (
    SELECT language, rule, target, int_arg, str_arg FROM ast_unparse_rules('', preset)
  ),
  tight_rules AS (
    SELECT
      language,
      target,
      bool_or(rule = 'TIGHT_BEFORE') AND NOT bool_or(rule = 'SPACE_BEFORE') AS tight_before,
      bool_or(rule = 'TIGHT_AFTER') AND NOT bool_or(rule = 'SPACE_AFTER') AS tight_after
    FROM rules
    WHERE rule IN ('TIGHT_BEFORE', 'TIGHT_AFTER', 'SPACE_BEFORE', 'SPACE_AFTER')
    GROUP BY language, target
  ),
  indent_rules AS (
    SELECT
      language,
      str_arg AS indent_str
    FROM (
      SELECT language, str_arg, row_number() OVER () AS rnum
      FROM rules
      WHERE rule = 'INDENT_STRING'
    )
    QUALIFY row_number() OVER (PARTITION BY language ORDER BY rnum DESC) = 1
  ),
  blk AS (
    SELECT a.file_path, a.node_id, a.descendant_count, r.int_arg AS indent_level
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'INDENT_BLOCK'
  ),
  unit AS (
    -- LEXICAL_UNIT rules: the target node type is one lexical unit (a shell word part, a string form
    -- whose semantic type is not LITERAL_STRING).
    SELECT a.file_path, a.node_id, a.descendant_count
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'LEXICAL_UNIT'
  ),
  lit AS (
    -- A string, template or interpolated string is one lexical unit.
    SELECT file_path, node_id, descendant_count FROM ast WHERE is_string_literal(semantic_type)
  ),
  -- Outermost lit/unit nodes only (ranges nest, so a node is outermost when it starts after every earlier range ended).
  -- A leaf then finds its root with one ASOF join, not a correlated subquery per leaf.
  lit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM lit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  unit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM unit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  -- Carry the latest outermost lit/unit root forward in node order; a leaf is inside it while node_id <= its end.
  ast_w AS (
    SELECT *,
      last_value(lt_id IGNORE NULLS) OVER w AS clt_id, last_value(lt_e IGNORE NULLS) OVER w AS clt_e,
      last_value(ut_id IGNORE NULLS) OVER w AS cut_id, last_value(ut_e IGNORE NULLS) OVER w AS cut_e
    FROM (
      SELECT a.*, lt.node_id AS lt_id, lt.e AS lt_e, ut.node_id AS ut_id, ut.e AS ut_e
      FROM ast a
      LEFT JOIN lit_top lt ON a.file_path = lt.file_path AND a.node_id = lt.node_id
      LEFT JOIN unit_top ut ON a.file_path = ut.file_path AND a.node_id = ut.node_id)
    WINDOW w AS (PARTITION BY file_path ORDER BY node_id ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW)
  ),
  leaves AS (
    SELECT

)SQLMACRO"
        R"SQLMACRO(
      l.file_path, l.language, l.node_id, l.start_line, l.end_line, l.end_byte,
      -- tree-sitter-bash gives some tokens a span that starts at the whitespace before them: trust the token text.
      GREATEST(l.start_byte, l.end_byte - strlen(COALESCE(NULLIF(l.name, ''), l.type))) AS start_byte,
      CASE WHEN l.node_id <= l.clt_e THEN l.clt_id END AS lit_root,
      CASE WHEN l.node_id <= l.cut_e THEN l.cut_id END AS unit_root,
      l.type AS typ,
      is_syntax_only(l.flags::UTINYINT) AS is_syntax,
      COALESCE(NULLIF(l.name, ''), l.type) AS tok,
      COALESCE((SELECT sum(b.indent_level)::BIGINT FROM blk b
                WHERE b.file_path = l.file_path
                  AND b.node_id <= l.node_id
                  AND l.node_id <= b.node_id + b.descendant_count), 0::BIGINT) AS indent
    FROM ast_w l
    WHERE l.children_count = 0
  ),
  leaf_sp AS (
    SELECT l.*,
      COALESCE(tb_lang.tight_before, tb_star.tight_before, false) AS tight_before,
      COALESCE(tb_lang.tight_after, tb_star.tight_after, false) AS tight_after,
      COALESCE(ir_lang.indent_str, ir_star.indent_str, '    ') AS indent_str
    FROM leaves l
    LEFT JOIN tight_rules tb_lang ON tb_lang.language = l.language AND tb_lang.target = l.typ
    LEFT JOIN tight_rules tb_star ON tb_star.language = '*' AND tb_star.target = l.typ
    LEFT JOIN indent_rules ir_lang ON ir_lang.language = l.language
    LEFT JOIN indent_rules ir_star ON ir_star.language = '*'
  ),
  seq AS (
    SELECT *,
      row_number()      OVER (PARTITION BY file_path ORDER BY node_id) AS rn,
      LAG(tok)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptok,
      LAG(typ)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptyp,
      LAG(is_syntax)    OVER (PARTITION BY file_path ORDER BY node_id) AS prev_is_syntax,
      LAG(end_byte)     OVER (PARTITION BY file_path ORDER BY node_id) AS pend,
      LAG(lit_root)     OVER (PARTITION BY file_path ORDER BY node_id) AS plit,
      LAG(unit_root)    OVER (PARTITION BY file_path ORDER BY node_id) AS punit,
      LAG(end_line)     OVER (PARTITION BY file_path ORDER BY node_id) AS pel,
      LAG(indent)       OVER (PARTITION BY file_path ORDER BY node_id) AS prev_indent,
      LAG(tight_after)  OVER (PARTITION BY file_path ORDER BY node_id) AS prev_tight_after,
      MAX(COALESCE(start_line, 0)) OVER (PARTITION BY file_path) = 0 AS is_synthetic
    FROM leaf_sp
  )
  SELECT
    seq.file_path,
    string_agg(
      CASE
        WHEN ptok IS NULL            THEN ''
        WHEN is_synthetic AND (ptok IN ('{', ';') OR tok IN ('}') OR (ptok = ':' AND indent > prev_indent))
          THEN chr(10) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        -- Inside one lexical unit, and against a LEXICAL_UNIT neighbour, keep the source gap as it was.
        WHEN start_byte IS NOT NULL AND pend IS NOT NULL
             AND ((lit_root IS NOT NULL AND lit_root = plit) OR (unit_root IS NOT NULL AND unit_root = punit))
          THEN CASE WHEN start_line > pel THEN repeat(chr(10), (start_line - pel)::BIGINT)
                    WHEN start_byte <= pend THEN ''
                    -- Bytes of the gap that no leaf carries (a format spec such as `.2f`) are copied from the
                    -- source when it is at hand. Without source text, keep the byte count as spaces, except
                    -- after `:` or `}` in a string, where the gap is spec text: write nothing, as before.
                    ELSE COALESCE(decode(s.cblob[pend + 1 : start_byte]),
                           CASE WHEN lit_root IS NOT NULL AND lit_root = plit AND ptok IN (':', '}') THEN ''
                                ELSE repeat(' ', GREATEST(0, start_byte - pend)::BIGINT) END) END
        WHEN start_byte IS NOT NULL AND start_byte = pend AND (unit_root IS NOT NULL OR punit IS NOT NULL) THEN ''
        WHEN start_line > pel        THEN repeat(chr(10), (start_line - pel)::BIGINT) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        WHEN prev_tight_after OR tight_before THEN ''
        WHEN ptok IN ('"', '''', '`') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok IN ('"', '''', '`') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptok IN ('"', '''', '`') AND tok IN ('"', '''', '`') AND NOT (start_byte > pend) THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok = '${' THEN ''
        WHEN ptok = '}' AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN tok IN ('(', '[') AND (ptyp IN ('identifier', 'type_identifier', 'field_identifier', 'primitive_type') OR ptok IN (')', ']')) THEN ''
        ELSE ' '
      END || tok,
      '' ORDER BY rn
    ) AS source
  FROM seq LEFT JOIN srcs s ON s.fp = seq.file_path
  GROUP BY seq.file_path
);

-- ----------------------------------------------------------------------------
-- ast_unparse_code: Reconstruct source text from a code string, using a formatting preset
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse_code(source_code, lang, preset := '') AS TABLE (
  WITH ast AS (
    SELECT * FROM parse_ast(source_code, lang, source := 'full', peek := 'none')
  ),
  srcs AS (
    SELECT encode(source_code) AS cblob
  ),
  rules AS (
    SELECT language, rule, target, int_arg, str_arg FROM ast_unparse_rules(lang, preset)
  ),
  tight_rules AS (
    SELECT
      language,
      target,
      bool_or(rule = 'TIGHT_BEFORE') AND NOT bool_or(rule = 'SPACE_BEFORE') AS tight_before,
      bool_or(rule = 'TIGHT_AFTER') AND NOT bool_or(rule = 'SPACE_AFTER') AS tight_after
    FROM rules
    WHERE rule IN ('TIGHT_BEFORE', 'TIGHT_AFTER', 'SPACE_BEFORE', 'SPACE_AFTER')
    GROUP BY language, target
  ),
  indent_rules AS (
    SELECT
      language,
      str_arg AS indent_str
    FROM (
      SELECT language, str_arg, row_number() OVER () AS rnum
      FROM rules
      WHERE rule = 'INDENT_STRING'
    )
    QUALIFY row_number() OVER (PARTITION BY language ORDER BY rnum DESC) = 1
  ),
  blk AS (
    SELECT a.file_path, a.node_id, a.descendant_count, r.int_arg AS indent_level
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'INDENT_BLOCK'
  ),
  unit AS (
    -- LEXICAL_UNIT rules: the target node type is one lexical unit (a shell word part, a string form
    -- whose semantic type is not LITERAL_STRING).
    SELECT a.file_path, a.node_id, a.descendant_count
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'LEXICAL_UNIT'
  ),
  lit AS (
    -- A string, template or interpolated string is one lexical unit.
    SELECT file_path, node_id, descendant_count FROM ast WHERE is_string_literal(semantic_type)
  ),
  -- Outermost lit/unit nodes only (ranges nest, so a node is outermost when it starts after every earlier range ended).
  -- A leaf then finds its root with one ASOF join, not a correlated subquery per leaf.
  lit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM lit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  unit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM unit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  -- Carry the latest outermost lit/unit root forward in node order; a leaf is inside it while node_id <= its end.
  ast_w AS (
    SELECT *,
      last_value(lt_id IGNORE NULLS) OVER w AS clt_id, last_value(lt_e IGNORE NULLS) OVER w AS clt_e,
      last_value(ut_id IGNORE NULLS) OVER w AS cut_id, last_value(ut_e IGNORE NULLS) OVER w AS cut_e
    FROM (
      SELECT a.*, lt.node_id AS lt_id, lt.e AS lt_e, ut.node_id AS ut_id, ut.e AS ut_e
      FROM ast a
      LEFT JOIN lit_top lt ON a.file_path = lt.file_path AND a.node_id = lt.node_id
      LEFT JOIN unit_top ut ON a.file_path = ut.file_path AND a.node_id = ut.node_id)
    WINDOW w AS (PARTITION BY file_path ORDER BY node_id ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW)
  ),
  leaves AS (
    SELECT
      l.file_path, l.language, l.node_id, l.start_line, l.end_line, l.end_byte,
      -- tree-sitter-bash gives some tokens a span that starts at the whitespace before them: trust the token text.
      GREATEST(l.start_byte, l.end_byte - strlen(COALESCE(NULLIF(l.name, ''), l.type))) AS start_byte,
      CASE WHEN l.node_id <= l.clt_e THEN l.clt_id END AS lit_root,
      CASE WHEN l.node_id <= l.cut_e THEN l.cut_id END AS unit_root,
      l.type AS typ,
      is_syntax_only(l.flags::UTINYINT) AS is_syntax,
      COALESCE(NULLIF(l.name, ''), l.type) AS tok,
      COALESCE((SELECT sum(b.indent_level)::BIGINT FROM blk b
                WHERE b.file_path = l.file_path
                  AND b.node_id <= l.node_id
                  AND l.node_id <= b.node_id + b.descendant_count), 0::BIGINT) AS indent
    FROM ast_w l
    WHERE l.children_count = 0
  ),
  leaf_sp AS (
    SELECT l.*,
      COALESCE(tb_lang.tight_before, tb_star.tight_before, false) AS tight_before,
      COALESCE(tb_lang.tight_after, tb_star.tight_after, false) AS tight_after,
      COALESCE(ir_lang.indent_str, ir_star.indent_str, '    ') AS indent_str
    FROM leaves l
    LEFT JOIN tight_rules tb_lang ON tb_lang.language = l.language AND tb_lang.target = l.typ
    LEFT JOIN tight_rules tb_star ON tb_star.language = '*' AND tb_star.target = l.typ
    LEFT JOIN indent_rules ir_lang ON ir_lang.language = l.language
    LEFT JOIN indent_rules ir_star ON ir_star.language = '*'
  ),
  seq AS (
    SELECT *,
      row_number()      OVER (PARTITION BY file_path ORDER BY node_id) AS rn,
      LAG(tok)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptok,
      LAG(typ)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptyp,
      LAG(is_syntax)    OVER (PARTITION BY file_path ORDER BY node_id) AS prev_is_syntax,
      LAG(end_byte)     OVER (PARTITION BY file_path ORDER BY node_id) AS pend,
      LAG(lit_root)     OVER (PARTITION BY file_path ORDER BY node_id) AS plit,
      LAG(unit_root)    OVER (PARTITION BY file_path ORDER BY node_id) AS punit,
      LAG(end_line)     OVER (PARTITION BY file_path ORDER BY node_id) AS pel,
      LAG(indent)       OVER (PARTITION BY file_path ORDER BY node_id) AS prev_indent,
      LAG(tight_after)  OVER (PARTITION BY file_path ORDER BY node_id) AS prev_tight_after,
      MAX(COALESCE(start_line, 0)) OVER (PARTITION BY file_path) = 0 AS is_synthetic
    FROM leaf_sp
  )
  SELECT
    seq.file_path,
    string_agg(
      CASE
        WHEN ptok IS NULL            THEN ''
        WHEN is_synthetic AND (ptok IN ('{', ';') OR tok IN ('}') OR (ptok = ':' AND indent > prev_indent))
          THEN chr(10) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        -- Inside one lexical unit, and against a LEXICAL_UNIT neighbour, keep the source gap as it was.
        WHEN start_byte IS NOT NULL AND pend IS NOT NULL
             AND ((lit_root IS NOT NULL AND lit_root = plit) OR (unit_root IS NOT NULL AND unit_root = punit))
          THEN CASE WHEN start_line > pel THEN repeat(chr(10), (start_line - pel)::BIGINT)
                    WHEN start_byte <= pend THEN ''
                    -- Bytes of the gap that no leaf carries (a format spec such as `.2f`) are copied from the
                    -- source when it is at hand. Without source text, keep the byte count as spaces, except
                    -- after `:` or `}` in a string, where the gap is spec text: write nothing, as before.
                    ELSE COALESCE(decode(s.cblob[pend + 1 : start_byte]),
                           CASE WHEN lit_root IS NOT NULL AND lit_root = plit AND ptok IN (':', '}') THEN ''
                                ELSE repeat(' ', GREATEST(0, start_byte - pend)::BIGINT) END) END
        WHEN start_byte IS NOT NULL AND start_byte = pend AND (unit_root IS NOT NULL OR punit IS NOT NULL) THEN ''
        WHEN start_line > pel        THEN repeat(chr(10), (start_line - pel)::BIGINT) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        WHEN prev_tight_after OR tight_before THEN ''
        WHEN ptok IN ('"', '''', '`') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok IN ('"', '''', '`') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptok IN ('"', '''', '`') AND tok IN ('"', '''', '`') AND NOT (start_byte > pend) THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok = '${' THEN ''
        WHEN ptok = '}' AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN tok IN ('(', '[') AND (ptyp IN ('identifier', 'type_identifier', 'field_identifier', 'primitive_type') OR ptok IN (')', ']')) THEN ''
        ELSE ' '
      END || tok,
      '' ORDER BY rn
    ) AS source
  FROM seq CROSS JOIN srcs s
  GROUP BY seq.file_path
);


)SQLMACRO"
        R"SQLMACRO(
-- ----------------------------------------------------------------------------
-- ast_unparse_custom: Reconstruct source text using caller-supplied formatting rules
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse_custom(ast_table, rules_table) AS TABLE (
  WITH ast AS (
    SELECT * FROM query_table(ast_table)
    -- Rows from a table without byte positions get NULL ones; the lexical-unit rule then does not fire.
    UNION ALL BY NAME (SELECT NULL::BIGINT AS start_byte, NULL::BIGINT AS end_byte, NULL::SEMANTIC_TYPE AS semantic_type WHERE false)
  ),
  rules AS (
    SELECT language, rule, target, int_arg, str_arg FROM query_table(rules_table)
  ),
  tight_rules AS (
    SELECT
      language,
      target,
      bool_or(rule = 'TIGHT_BEFORE') AND NOT bool_or(rule = 'SPACE_BEFORE') AS tight_before,
      bool_or(rule = 'TIGHT_AFTER') AND NOT bool_or(rule = 'SPACE_AFTER') AS tight_after
    FROM rules
    WHERE rule IN ('TIGHT_BEFORE', 'TIGHT_AFTER', 'SPACE_BEFORE', 'SPACE_AFTER')
    GROUP BY language, target
  ),
  indent_rules AS (
    SELECT
      language,
      str_arg AS indent_str
    FROM (
      SELECT language, str_arg, row_number() OVER () AS rnum
      FROM rules
      WHERE rule = 'INDENT_STRING'
    )
    QUALIFY row_number() OVER (PARTITION BY language ORDER BY rnum DESC) = 1
  ),
  blk AS (
    SELECT a.file_path, a.node_id, a.descendant_count, r.int_arg AS indent_level
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'INDENT_BLOCK'
  ),
  unit AS (
    -- LEXICAL_UNIT rules: the target node type is one lexical unit (a shell word part, a string form
    -- whose semantic type is not LITERAL_STRING).
    SELECT a.file_path, a.node_id, a.descendant_count, a.type AS unit_type
    FROM ast a
    JOIN rules r ON (a.language = r.language OR r.language = '*')
                AND a.type = r.target
                AND r.rule = 'LEXICAL_UNIT'
  ),
  lit AS (
    -- A string, template or interpolated string is one lexical unit.
    SELECT file_path, node_id, descendant_count FROM ast WHERE is_string_literal(semantic_type)
  ),
  -- Outermost lit/unit nodes only (ranges nest, so a node is outermost when it starts after every earlier range ended).
  -- A leaf then finds its root with one ASOF join, not a correlated subquery per leaf.
  lit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM lit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  unit_top AS (
    SELECT file_path, node_id, node_id + descendant_count AS e, unit_type FROM (
      SELECT *, max(node_id + descendant_count) OVER (PARTITION BY file_path ORDER BY node_id
                ROWS BETWEEN UNBOUNDED PRECEDING AND 1 PRECEDING) AS pmax FROM unit)
    WHERE pmax IS NULL OR node_id > pmax
  ),
  -- Carry the latest outermost lit/unit root forward in node order; a leaf is inside it while node_id <= its end.
  ast_w AS (
    SELECT *,
      last_value(lt_id IGNORE NULLS) OVER w AS clt_id, last_value(lt_e IGNORE NULLS) OVER w AS clt_e,
      last_value(ut_id IGNORE NULLS) OVER w AS cut_id, last_value(ut_e IGNORE NULLS) OVER w AS cut_e,
      last_value(ut_type IGNORE NULLS) OVER w AS cut_type
    FROM (
      SELECT a.*, lt.node_id AS lt_id, lt.e AS lt_e, ut.node_id AS ut_id, ut.e AS ut_e, ut.unit_type AS ut_type
      FROM ast a
      LEFT JOIN lit_top lt ON a.file_path = lt.file_path AND a.node_id = lt.node_id
      LEFT JOIN unit_top ut ON a.file_path = ut.file_path AND a.node_id = ut.node_id)
    WINDOW w AS (PARTITION BY file_path ORDER BY node_id ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW)
  ),
  leaves AS (
    SELECT
      l.file_path, l.language, l.node_id, l.start_line, l.end_line, l.end_byte,
      -- tree-sitter-bash gives some tokens a span that starts at the whitespace before them: trust the token text.
      GREATEST(l.start_byte, l.end_byte - strlen(COALESCE(NULLIF(l.name, ''), l.type))) AS start_byte,
      CASE WHEN l.node_id <= l.clt_e THEN l.clt_id END AS lit_root,
      CASE WHEN l.node_id <= l.cut_e THEN l.cut_id END AS unit_root,
      CASE WHEN l.node_id <= l.cut_e THEN l.cut_type END AS unit_type,
      l.type AS typ,
      is_syntax_only(l.flags::UTINYINT) AS is_syntax,
      COALESCE(NULLIF(l.name, ''), l.type) AS tok,
      COALESCE((SELECT sum(b.indent_level)::BIGINT FROM blk b
                WHERE b.file_path = l.file_path
                  AND b.node_id <= l.node_id
                  AND l.node_id <= b.node_id + b.descendant_count), 0::BIGINT) AS indent
    FROM ast_w l
    WHERE l.children_count = 0
  ),
  leaf_sp AS (
    SELECT l.*,
      COALESCE(tb_lang.tight_before, tb_star.tight_before, false) AS tight_before,
      COALESCE(tb_lang.tight_after, tb_star.tight_after, false) AS tight_after,
      COALESCE(ir_lang.indent_str, ir_star.indent_str, '    ') AS indent_str
    FROM leaves l
    LEFT JOIN tight_rules tb_lang ON tb_lang.language = l.language AND tb_lang.target = l.typ
    LEFT JOIN tight_rules tb_star ON tb_star.language = '*' AND tb_star.target = l.typ
    LEFT JOIN indent_rules ir_lang ON ir_lang.language = l.language
    LEFT JOIN indent_rules ir_star ON ir_star.language = '*'
  ),
  seq AS (
    SELECT *,
      row_number()      OVER (PARTITION BY file_path ORDER BY node_id) AS rn,
      LAG(tok)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptok,
      LAG(typ)          OVER (PARTITION BY file_path ORDER BY node_id) AS ptyp,
      LAG(is_syntax)    OVER (PARTITION BY file_path ORDER BY node_id) AS prev_is_syntax,
      LAG(end_byte)     OVER (PARTITION BY file_path ORDER BY node_id) AS pend,
      LAG(lit_root)     OVER (PARTITION BY file_path ORDER BY node_id) AS plit,
      LAG(unit_root)    OVER (PARTITION BY file_path ORDER BY node_id) AS punit,
      LAG(end_line)     OVER (PARTITION BY file_path ORDER BY node_id) AS pel,
      LAG(indent)       OVER (PARTITION BY file_path ORDER BY node_id) AS prev_indent,
      LAG(tight_after)  OVER (PARTITION BY file_path ORDER BY node_id) AS prev_tight_after,
      MAX(COALESCE(start_line, 0)) OVER (PARTITION BY file_path) = 0 AS is_synthetic
    FROM leaf_sp
  )
  SELECT
    file_path,
    string_agg(
      CASE
        WHEN ptok IS NULL            THEN ''
        WHEN is_synthetic AND (ptok IN ('{', ';') OR tok IN ('}') OR (ptok = ':' AND indent > prev_indent))
          THEN chr(10) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        -- Inside one lexical unit, and against a LEXICAL_UNIT neighbour, keep the source gap as it was.
        WHEN start_byte IS NOT NULL AND pend IS NOT NULL
             AND ((lit_root IS NOT NULL AND lit_root = plit) OR (unit_root IS NOT NULL AND unit_root = punit))
          THEN CASE WHEN start_line > pel THEN repeat(chr(10), (start_line - pel)::BIGINT)
                    WHEN start_byte <= pend THEN ''
                    -- Bytes of the gap that no leaf carries (a format spec such as `.2f`) are copied from the
                    -- source when it is at hand. Without source text, keep the byte count as spaces, except
                    -- inside a string next to `{ } {{ }} : , !`, where the gap is spec text or an escape (`{{`): write nothing.
                    ELSE CASE WHEN ((lit_root IS NOT NULL AND lit_root = plit)
                                    OR (unit_root IS NOT NULL AND unit_root = punit AND unit_type LIKE '%string%'))
                                   AND (ptok IN ('{', '}', '{{', '}}', ':', ',', '!') OR tok IN ('{', '}', '{{', '}}', ':', ',', '!'))
                                   -- A real space between a field's `{` and an inner `{` (a dict or set literal), or between two `}`, stays.
                                   AND NOT ((ptok = '{' AND tok = '{') OR (ptok = '}' AND tok = '}')) THEN ''
                                ELSE repeat(' ', GREATEST(0, start_byte - pend)::BIGINT) END END
        WHEN start_byte IS NOT NULL AND start_byte = pend AND (unit_root IS NOT NULL OR punit IS NOT NULL) THEN ''
        WHEN start_line > pel        THEN repeat(chr(10), (start_line - pel)::BIGINT) || repeat(indent_str, CASE WHEN tok IN ('}', ']', ')') THEN GREATEST(0, indent - 1)::BIGINT ELSE indent::BIGINT END)
        WHEN prev_tight_after OR tight_before THEN ''
        WHEN ptok IN ('"', '''', '`') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok IN ('"', '''', '`') THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN ptok IN ('"', '''', '`') AND tok IN ('"', '''', '`') AND NOT (start_byte > pend) THEN ''
        WHEN ptyp IN ('string_content', 'string_fragment', 'escape_sequence') AND tok = '${' THEN ''
        WHEN ptok = '}' AND typ IN ('string_content', 'string_fragment', 'escape_sequence') THEN ''
        WHEN tok IN ('(', '[') AND (ptyp IN ('identifier', 'type_identifier', 'field_identifier', 'primitive_type') OR ptok IN (')', ']')) THEN ''
        ELSE ' '
      END || tok,
      '' ORDER BY rn
    ) AS source
  FROM seq
  GROUP BY file_path
);

-- ============================================================================
-- Byte-exact unparse — ast_unparse_exact* (tracker 047 "4b", first half)
-- ============================================================================
-- The macros above are the RULES-BASED unparser. They reconstruct source from
-- node types and names alone and deliberately never read a position column, so
-- they satisfy only the structural law
--
--     read_ast(write_ast(read_ast(x))) = read_ast(x)
--
-- and normalise inter-token whitespace. That is conformant, not a bug (#89):
-- `write_ast(read_ast(x)) = x` is explicitly NOT required below
-- `source := 'full'`. Nothing below changes them.
--
-- The macros in THIS section implement the other, stronger law, the one that
-- `source := 'full'` buys (docs/planning/v2-architecture.md, "write_ast laws",
-- settled 2026-10-07):
--
--     write_ast(read_ast(x, source := 'full')) = x          -- byte for byte
--
-- HOW: A SPLICE, NOT A RECONSTRUCTION
-- -----------------------------------
-- Nothing is reconstructed from node types. The output is assembled from byte
-- ranges of the original bytes, in one ordered pass over the tree's LEAF
-- FRONTIER (the rows with no descendants — an antichain, so their spans are
-- disjoint):
--
--     for each leaf, in (start_byte, end_byte, node_id) order:
--         emit bytes [previous leaf's end_byte, this leaf's start_byte)   -- the GAP
--         emit bytes [this leaf's start_byte,   this leaf's end_byte)     -- the LEAF
--     emit bytes [last leaf's end_byte, EOF)                             -- the TAIL
--
-- Two consequences are worth stating because they are what this formulation
-- buys over the obvious alternative ("slice the root's whole span"):
--
--  1. It is a TILING PROOF, not just an equality. Every byte of the file is
--     emitted exactly once, attributed either to a leaf or to a gap. A whole-
--     span slice of the root would also be byte-exact for an unmodified tree
--     while proving nothing at all about the tree, and would not generalise.
--  2. It is the shape a MODIFIED tree needs. Replace one leaf's slice with new
--     text and everything around it still comes from the original bytes — the
--     "untouched subtrees keep their text" splice the v2 RFC describes. (Doing
--     that well — layout for SYNTHESIZED nodes — is the second half of 047's
--     4b and is NOT implemented here.)
--
-- GAPS ARE COMPUTED FROM OFFSETS, NOT FROM GRAMMAR, which dissolves a limit
-- 047 recorded as structural. tree-sitter-kotlin's `string_literal` has no
-- child node for its quote characters, so leaf CONCATENATION cannot recover
-- them. Here those bytes are simply not inside any leaf, so they fall into the
-- gap before the first inner leaf and are emitted verbatim. The same holds for
-- every other hidden delimiter, for inter-token whitespace, and for leading
-- and trailing whitespace outside the root's own span. No per-language
-- knowledge is involved at any point: the splice is language-agnostic, exactly
-- as the RFC says the engine-owned textual law should be.
--
-- WHERE THE BYTES COME FROM
-- -------------------------
-- No extraction configuration retains per-node source text (v2 RFC, "Substrate
-- gap"), and `peek` is presentation, never a correctness substrate. So the
-- bytes are re-read: from the file for `ast_unparse_exact` /
-- `ast_unparse_exact_from`, and from the string argument itself for
-- `ast_unparse_exact_code`. The stated law takes a PATH, and a path is
-- re-readable; per-node retention is only needed for tables that outlive their
-- files, and is not attempted here.
--
-- HONEST FAILURE (#89) — every one of these ERRORS, none falls back to the
-- normalising unparser, because silently returning normalised text where
-- byte-exact text was asked for is the one outcome worse than no answer:
--
--   * the table carries more than one `language`            -> error
--   * the table carries more than one `file_path`           -> error
--   * `start_byte`/`end_byte` are NULL (parsed below 'full')-> error
--     (parsed below 'full' WITHOUT `+schema` the columns do not exist at all,
--      and the macro fails to bind — also an error, with DuckDB's message)
--   * no root row, or more than one                         -> error
--   * the table is not a complete tree (a filtered subset)  -> error
--   * the file is not readable via the `files` argument     -> error

)SQLMACRO"
        R"SQLMACRO(
--   * the file's length no longer matches the parse         -> error (staleness)
--   * any `end_byte` past end of file                       -> error (staleness)
--   * leaf spans overlap                                    -> error
--
-- STALENESS, AND WHAT IT CANNOT CATCH. The guard is
-- `root.end_byte = octet_length(file)`: tree-sitter's root node ends at EOF
-- (measured for all 26 tree-sitter languages, including empty, whitespace-only
-- and no-trailing-newline files), so any change to the file's LENGTH is
-- detected and errors. A same-length edit is invisible, exactly as for
-- `ast_patch` — parse and unparse in one motion; do not cache a node table
-- across a file change. `ast_unparse_exact(path)` does both in one statement
-- for precisely this reason.
--
-- NOT SERVED: input that is not valid UTF-8. `source` is VARCHAR and DuckDB
-- requires VARCHAR to be valid UTF-8, so such a file cannot be returned
-- byte-exactly at all and decode() raises a conversion error. Honest failure,
-- not corruption — and worth contrasting: read_ast PARSES such a file happily
-- (tree-sitter works on bytes) and the rules-based ast_unparse returns a string
-- for it, having silently dropped the offending bytes. Serving it would need a
-- BLOB-returning variant.
--
-- NOT SERVED: the `duckdb` language adapter, for two reasons that both
-- outlive #197. (#197's constant-zero children_count / sibling_index / depth
-- were fixed by PR #205, so the tree structure is now correct and the
-- single-root guard no longer fires — the premise changed, the conclusion did
-- not.) Re-measured against #205 on an 84-byte, 7-statement SQL file:
--   * it reports start_byte = end_byte = 0 for EVERY node, and an empty
--     file_path, so there is nothing to slice and nothing to re-read; and
--   * its tree is an AST, not a CST. 15 nodes for that file, with no node for
--     any keyword, punctuation or comment, and ORDER BY / LIMIT absent
--     entirely. No leaf frontier over such a tree could tile the text, so byte
--     offsets alone would not make it serveable.
-- Both conditions error (a dedicated guard reports the zero offsets rather
-- than letting the readability or staleness guard misdiagnose it). Byte
-- offsets are a tree-sitter-backed property.
--
-- MULTI-FILE IS AN ERROR HERE, unlike `ast_unparse(glob)` which returns one
-- row per file. That is deliberate, not an oversight: the textual law is
-- stated over a single `x`, and the same writer has to serve the COPY sink
-- (045/#174) where a single destination means a single textual answer. Scope
-- to one file, or pass `file_path := '<path>'`.
-- ============================================================================

-- ----------------------------------------------------------------------------
-- ast_unparse_exact_splice — the shared core. You normally want
-- `ast_unparse_exact(path)`; this is exposed because it is the one place the
-- splice lives, and because it is useful on its own.
--
--   ast_table  — name of a relation (table or CTE, resolved via query_table())
--                holding UNFILTERED `read_ast(..., source := 'full')` output.
--                Must expose file_path, language, node_id, depth,
--                descendant_count, start_byte, end_byte.
--   blob_table — name of a relation exposing exactly two columns:
--                  fp    VARCHAR -- file path, matching ast_table.file_path
--                                -- (matched separator- and './'-insensitively;
--                                --  see PATH MATCHING below)
--                  cblob BLOB    -- that file's pristine bytes
--                A relation rather than a path because DuckDB table functions
--                (read_blob) accept only literal arguments — no per-row
--                lateral paths. The same constraint `ast_patch` documents.
--
--                THIS ARGUMENT IS TRUSTED. The macro verifies that the bytes
--                are the right LENGTH for the parse (the staleness guard) but
--                cannot verify they are that path's bytes at all: hand it a
--                same-length blob from somewhere else and it will splice that,
--                which is exactly what test/sql/ast_unparse_exact.test §5g
--                does on purpose to make the guard fire. `ast_unparse_exact`
--                and `ast_unparse_exact_from` exist because they establish the
--                bytes themselves from a path; prefer them.
--   language   — optional override / disambiguator (the law: inferred from the
--                data, never required). Filters rows to that language.
--   file_path  — optional scoping disambiguator for a multi-file table.
--                Matched separator-insensitively, so the forward-slash spelling
--                you handed read_ast works on Windows too.
--
-- Returns (file_path, source), one row. An empty ast_table yields no rows.
--
-- PATH MATCHING. Three relations have to agree on one join key: the node
-- table's `file_path`, the blob relation's `fp`, and the `file_path :=`
-- argument. They can disagree on spelling without disagreeing on the file:
--
--   * DuckDB's globber returns './'-prefixed relative paths while an exact
--     path passes through verbatim, so one file has two spellings;
--   * ON WINDOWS the globber returns NATIVE separators — a table built from
--     read_ast('test/data/*') carries `test\data\x.py` — while an exact path
--     and any hand-written `file_path :=` keep their forward slashes. Mixing a
--     globbed node table with an exact `files` path therefore made the blob
--     join miss on Windows and the macro report the file as unreadable, which
--     was a wrong diagnosis of a correct input.
--
-- So all three are normalised for MATCHING only: leading './' stripped,
-- backslashes folded to forward slashes. The `file_path` COLUMN RETURNED is
-- the spelling your node table carried, untouched, so it still joins back to
-- that table. (A path that genuinely contains a backslash — legal on POSIX,
-- pathological — would be folded together with its forward-slash twin. The
-- same trade `ast_patch` makes for './'.)
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse_exact_splice(ast_table, blob_table,
                                                 language := NULL,
                                                 file_path := NULL) AS TABLE
    WITH
        -- Rename the two columns whose names collide with this macro's own
        -- parameters BEFORE any filtering, in a CTE that references nothing
        -- unqualified. A bare `language` in a scope that also has a `language`
        -- column would bind to the column and turn the filter into a silent
        -- no-op; after this CTE no such column exists, so `language` and
        -- `file_path` can only mean the parameters.
        --
        -- `fp` is the normalised MATCHING key (see PATH MATCHING above);
        -- `fp_raw` is the spelling the node table carried, which is what gets
        -- returned and what error messages name.
        __sdx_all AS (
            SELECT replace(regexp_replace(t.file_path, '^\./', ''), '\', '/') AS fp,
                   t.file_path                             AS fp_raw,
                   t.language                              AS node_language,
                   t.node_id                               AS node_id,
                   t.depth                                 AS depth,
                   t.descendant_count                      AS descendant_count,
                   t.start_byte                            AS start_byte,
                   t.end_byte                              AS end_byte
            FROM (SELECT * FROM query_table(ast_table)) t
        ),
        __sdx_nodes AS (
            SELECT * FROM __sdx_all
            WHERE (language  IS NULL OR node_language = language)
              AND (file_path IS NULL
                   OR fp = replace(regexp_replace(file_path, '^\./', ''), '\', '/'))
        ),
        __sdx_bytes AS (
            SELECT DISTINCT ON (fp) *
            FROM (SELECT replace(regexp_replace(b.fp, '^\./', ''), '\', '/') AS fp,
                         b.cblob                           AS cblob,
                         octet_length(b.cblob)             AS nbytes
                  FROM (SELECT * FROM query_table(blob_table)) b)
            WHERE fp IN (SELECT fp FROM __sdx_nodes WHERE fp IS NOT NULL)
        ),
        __sdx_root AS (
            SELECT fp, start_byte AS root_start, end_byte AS root_end,
                   descendant_count AS root_dc
            FROM __sdx_nodes WHERE depth = 0
        ),
        -- The LEAF FRONTIER. `descendant_count = 0` rather than
        -- `children_count = 0`: it is definitionally "no descendant rows
        -- exist", which is the antichain property the splice needs, and it is
        -- immune to an adapter that miscounts children — which the `duckdb`
        -- adapter did until PR #205 (#197). Measured to select exactly the same
        -- rows as `children_count = 0` on all 26 tree-sitter languages.
        __sdx_leaves AS (
            SELECT fp, fp_raw, node_id, start_byte, end_byte,
                   COALESCE(lag(end_byte) OVER (PARTITION BY fp
                       ORDER BY start_byte, end_byte, node_id), 0) AS prev_end
            FROM __sdx_nodes
            WHERE descendant_count = 0
        ),
        __sdx_stats AS (
            SELECT count(*)                      AS n_rows,
                   count(DISTINCT fp)            AS n_files,
                   count(DISTINCT node_language) AS n_langs,
                   count(*) FILTER (WHERE start_byte IS NULL OR end_byte IS NULL) AS n_null_pos,
                   count(*) FILTER (WHERE depth = 0)  AS n_roots,
                   count(*) FILTER (WHERE fp IS NULL) AS n_null_fp,
                   count(*) FILTER (WHERE fp = '')    AS n_empty_fp,
                   min(node_language) AS lang_lo, max(node_language) AS lang_hi,
                   -- the node table's own spelling, so a message names the path
                   -- the caller wrote rather than a normalised rewrite of it
                   min(fp_raw) AS fp_lo, max(fp_raw) AS fp_hi,
                   max(end_byte) AS max_end
            FROM __sdx_nodes
        ),
        -- One CASE, in priority order, so that when several things are wrong
        -- the message is deterministic (independent CTEs have no guaranteed
        -- evaluation order).
        --
        -- Every scalar subquery below is wrapped in an AGGREGATE even where a
        -- single row is expected. CASE short-circuits its *result* expressions,
        -- but a scalar subquery is materialized by the planner whether or not
        -- its branch is taken — so a bare `(SELECT nbytes FROM __sdx_bytes)`
        -- on a two-file table raises DuckDB's own "more than one row returned
        -- by a subquery" before the n_files branch can produce the message
        -- that actually explains the problem. max() keeps every probe
        -- single-row so the diagnosis, not the symptom, is what surfaces.
        __sdx_validate AS (
            SELECT CASE
                WHEN s.n_langs > 1
                    THEN error('ast_unparse_exact: the node table carries ' ||
                               s.n_langs::VARCHAR || ' distinct languages (including ''' ||
                               s.lang_lo || ''' and ''' || s.lang_hi || '''), so there is no ' ||
                               'single textual answer. Scope the table to one language, or ' ||
                               'pass language := ''<lang>'' to disambiguate.')
                WHEN s.n_files > 1
                    THEN error('ast_unparse_exact: the node table carries ' ||
                               s.n_files::VARCHAR || ' distinct file_paths (including ''' ||
                               s.fp_lo || ''' and ''' || s.fp_hi || '''), so there is no ' ||
                               'single textual answer. Scope the table to one file, or pass ' ||
                               'file_path := ''<path>'' to disambiguate. (ast_unparse(glob) ' ||
                               'returns one row per file; the byte-exact law is stated over ' ||
                               'a single input.)')
                -- A parser that reports no byte positions at all. The
                -- n_rows > 1 conjunct is what keeps this off a legitimately
                -- EMPTY file, which also has max(end_byte) = 0: MEASURED, all
                -- 26 tree-sitter languages return exactly ONE node for empty
                -- input (parse_ast('', <lang>) -> 1 row, end_byte 0), and
                -- test/sql/ast_unparse_exact.test pins that, so a grammar bump
                -- producing a root PLUS an ERROR node for empty input fails
                -- where the premise is stated rather than by erroring on every
                -- empty file of that language.
                --
                -- Checked FIRST among the substrate guards: the `duckdb`
                -- adapter also reports an empty file_path, and the readability
                -- and staleness guards would fire too. All three are symptoms;
                -- this is the cause, and the only one with an actionable
                -- instruction. A table parsed below 'full' has NULL offsets
                -- rather than zero ones, so this cannot shadow the
                -- NULL-positions message.
                WHEN s.n_rows > 1 AND s.max_end = 0
                    THEN error('ast_unparse_exact: every node reports ' ||
                               'start_byte = end_byte = 0, so this parser surfaces no byte ' ||
                               'positions and there is nothing to slice. Byte offsets are a ' ||
                               'tree-sitter-backed property; the `duckdb` adapter wraps ' ||

)SQLMACRO"
        R"SQLMACRO(
                               'DuckDB''s own parser and has none (and its tree is an AST, ' ||
                               'not a CST — no keyword, punctuation or comment nodes — so ' ||
                               'even with offsets its leaves could not cover the text). ' ||
                               'Parse with a tree-sitter language.')
                WHEN s.n_null_fp > 0
                    THEN error('ast_unparse_exact: ' || s.n_null_fp::VARCHAR || ' node rows ' ||
                               'have a NULL file_path, so their bytes cannot be located.')
                WHEN s.n_empty_fp > 0
                    THEN error('ast_unparse_exact: ' || s.n_empty_fp::VARCHAR || ' node rows ' ||
                               'have an empty file_path, so their bytes cannot be located.')
                WHEN s.n_null_pos > 0
                    THEN error('ast_unparse_exact: ' || s.n_null_pos::VARCHAR || ' node rows ' ||
                               'have a NULL start_byte/end_byte. Byte offsets exist only under ' ||
                               'source := ''full'' (a ''<level>+schema'' parse declares the ' ||
                               'columns but fills them with NULL). Re-parse with ' ||
                               'read_ast(..., source := ''full'').')
                WHEN s.n_rows > 0 AND s.n_roots <> 1
                    THEN error('ast_unparse_exact: expected exactly one root row (depth = 0), ' ||
                               'found ' || s.n_roots::VARCHAR || '. Byte-exact unparse ' ||
                               'reproduces one whole parse; pass unfiltered ' ||
                               'read_ast(..., source := ''full'') output.')
                WHEN s.n_rows > 0 AND s.n_rows <> (SELECT max(root_dc) FROM __sdx_root) + 1
                    THEN error('ast_unparse_exact: the node table is not a complete tree — ' ||
                               s.n_rows::VARCHAR || ' rows, but the root reports ' ||
                               ((SELECT max(root_dc) FROM __sdx_root) + 1)::VARCHAR ||
                               ' nodes. A filtered subset has no byte-exact answer (its ' ||
                               'missing nodes would be silently absorbed into the gaps and ' ||
                               'the output would look right while proving nothing). Pass ' ||
                               'unfiltered read_ast(..., source := ''full'') output.')
                WHEN s.n_rows > 0 AND (SELECT count(*) FROM __sdx_bytes) = 0
                              AND s.fp_lo = '<inline>'
                    THEN error('ast_unparse_exact: the node table is in-memory parse_ast() ' ||
                               'output (file_path = ''<inline>''), which has no file to ' ||
                               're-read. Use ast_unparse_exact_code(source_code, language) to ' ||
                               'splice against the string itself, or parse from a file with ' ||
                               'read_ast(path, source := ''full'').')
                WHEN s.n_rows > 0 AND (SELECT count(*) FROM __sdx_bytes) = 0
                    THEN error('ast_unparse_exact: ''' || s.fp_lo || ''' was not readable as ' ||
                               'bytes — pass the same path/glob used for read_ast. Byte-exact ' ||
                               'unparse needs the original bytes; there is no fallback to the ' ||
                               'normalising unparser, because returning normalised text where ' ||
                               'byte-exact text was asked for would be a silent wrong answer.')
                WHEN s.n_rows > 0 AND (SELECT max(root_end) FROM __sdx_root)
                                      <> (SELECT max(nbytes) FROM __sdx_bytes)
                    THEN error('ast_unparse_exact: ''' || s.fp_lo || ''' is now ' ||
                               (SELECT max(nbytes) FROM __sdx_bytes)::VARCHAR || ' bytes but the ' ||
                               'parse covers ' || (SELECT max(root_end) FROM __sdx_root)::VARCHAR ||
                               ' — the file changed since it was parsed, so any output would ' ||
                               'be stale text dressed up as a round trip. Re-parse and ' ||
                               'unparse in one statement (ast_unparse_exact(path) does).')
                WHEN s.n_rows > 0 AND s.max_end > (SELECT max(nbytes) FROM __sdx_bytes)
                    THEN error('ast_unparse_exact: a node ends at byte ' ||
                               s.max_end::VARCHAR || ' but ''' || s.fp_lo || ''' is only ' ||
                               (SELECT max(nbytes) FROM __sdx_bytes)::VARCHAR || ' bytes — the ' ||
                               'file changed since it was parsed. Re-parse and unparse in ' ||
                               'one statement.')
                WHEN EXISTS (SELECT 1 FROM __sdx_leaves WHERE start_byte < prev_end)
                    THEN error('ast_unparse_exact: leaf spans overlap in ''' || s.fp_lo ||
                               ''' (a leaf starts before the previous leaf ends), so the ' ||
                               'frontier is not an antichain and a splice would duplicate or ' ||
                               'drop bytes. An adapter reporting children_count = 0 for every ' ||
                               'node produces exactly this — which is what the `duckdb` ' ||
                               'adapter did before PR #205 fixed it (issue #197).')
                ELSE true
            END AS ok
            FROM __sdx_stats s
        ),
        -- Reassembly: one ordered pass, gap then leaf, over disjoint ranges.
        -- Slicing is `blob[i:j]` on a BLOB, which is 1-based inclusive and
        -- BYTE-indexed (the same primitive ast_patch uses, and unicode-safe
        -- for the same reason). NOT substring(): on VARCHAR that counts
        -- CHARACTERS, and DuckDB v1.5.6 has no substring(BLOB, ...) overload,
        -- so the obvious spelling is silently wrong on multi-byte input.
        -- (API_REFERENCE documents a from_hex(substring(to_hex(...))) spelling
        -- for the same job; the two were verified to agree byte for byte on
        -- the CRLF + multi-byte fixtures. BLOB slicing is used here because it
        -- is O(slice) rather than O(file) per slice.)
        --
        -- decode() is safe on every piece: both ends of every gap and every
        -- leaf are node boundaries, hence character boundaries. A boundary
        -- that split a UTF-8 sequence (only reachable from a stale or
        -- hand-built table) fails decode() loudly rather than corrupting
        -- output.
        __sdx_assembled AS (
            SELECT l.fp,
                   -- min() rather than any_value() so the returned spelling is
                   -- deterministic if one file somehow arrived under two
                   -- spellings (it cannot from a single read_ast call).
                   min(l.fp_raw) AS fp_raw,
                   string_agg(decode(b.cblob[l.prev_end   + 1 : l.start_byte]) ||
                              decode(b.cblob[l.start_byte + 1 : l.end_byte]),
                              '' ORDER BY l.start_byte, l.end_byte, l.node_id) AS head,
                   max(l.end_byte) AS last_end
            FROM __sdx_leaves l JOIN __sdx_bytes b USING (fp)
            GROUP BY l.fp
        )
    SELECT a.fp_raw AS file_path,
           a.head || decode(b.cblob[a.last_end + 1 : ]) AS source
    FROM __sdx_assembled a
    JOIN __sdx_bytes b USING (fp)
    WHERE (SELECT ok FROM __sdx_validate)
    ORDER BY a.fp;

-- ----------------------------------------------------------------------------
-- ast_unparse_exact(path, language := NULL) — the law, in one statement.
--
--     SELECT source FROM ast_unparse_exact('src/main.py');
--
-- Parses with source := 'full' and re-reads the bytes in the SAME statement,
-- which is the narrowest possible staleness window. `language` is an override;
-- omitted, it is detected from the path exactly as read_ast does.
-- A glob matching more than one file errors (see the section header).
-- ----------------------------------------------------------------------------
-- ----------------------------------------------------------------------------
-- ast_unparse_exact: Reproduce a file byte-for-byte from its AST, or refuse — no normalising
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse_exact(path, language := NULL) AS TABLE
    WITH __sdx_src AS (
        SELECT * FROM read_ast(path, language, source := 'full', peek := 'none')
    ),
    __sdx_file AS (
        SELECT filename AS fp, content AS cblob FROM read_blob(path)
    )
    SELECT * FROM ast_unparse_exact_splice('__sdx_src', '__sdx_file');

-- ----------------------------------------------------------------------------
-- ast_unparse_exact_from(ast_table, files, language := NULL, file_path := NULL)
--
-- For a node table you already have. `files` is a path/glob/list covering the
-- file, passed to read_blob() — required because DuckDB table functions take
-- only literal arguments (no per-row lateral paths); pass the same path used
-- for read_ast. Beware the staleness window this opens: the file is read now,
-- the table was parsed whenever it was parsed. The length guard catches a
-- change of size and nothing else.
-- ----------------------------------------------------------------------------
-- ----------------------------------------------------------------------------
-- ast_unparse_exact_from: Reproduce files byte-for-byte from an existing AST table
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse_exact_from(ast_table, files,
                                               language := NULL,
                                               file_path := NULL) AS TABLE
    WITH __sdx_from_file AS (
        SELECT filename AS fp, content AS cblob FROM read_blob(files)
    )
    SELECT * FROM ast_unparse_exact_splice(ast_table, '__sdx_from_file',
                                           language := language,
                                           file_path := file_path);

-- ----------------------------------------------------------------------------
-- ast_unparse_exact_code(source_code, language) — byte-exact for an in-memory
-- parse. There is no file and therefore no staleness: the bytes spliced
-- against are the string argument itself.
--
--     SELECT source = $code FROM ast_unparse_exact_code($code, 'python');
--
-- This goes beyond the law as stated (which is path-scoped) and is the cheapest
-- way to test it: `ast_unparse_exact_code(s, l) = s` for any s that parses.
-- ----------------------------------------------------------------------------
-- ----------------------------------------------------------------------------
-- ast_unparse_exact_code: Reproduce a code string byte-for-byte through a parse round-trip
-- ----------------------------------------------------------------------------
CREATE OR REPLACE MACRO ast_unparse_exact_code(source_code, language) AS TABLE
    WITH __sdx_code_src AS (
        SELECT * FROM parse_ast(source_code, language, source := 'full', peek := 'none')
    ),
    __sdx_code_file AS (
        SELECT '<inline>' AS fp, encode(source_code) AS cblob
    )
    SELECT * FROM ast_unparse_exact_splice('__sdx_code_src', '__sdx_code_file');
)SQLMACRO"},
};

// Per-macro documentation, lifted from the `-- <name>: <summary>` banners and
// `-- Usage:` blocks in core/sql_macros/*.sql. Macros without a banner naming
// themselves are absent rather than guessed at -- see extract_macro_docs().
struct EmbeddedMacroDoc {
	const char *name;
	const char *description;
	std::vector<std::string> examples;
};

static const std::vector<EmbeddedMacroDoc> EMBEDDED_MACRO_DOCS = {
    {"ast_get_source", "Raw source text for a line range of a file", {}},
    {"ast_get_source_numbered", "Source text for a line range, each line prefixed with its number", {}},
    {"ast_source_of_from", "Source text for matched nodes in a parsed AST table, read from files", {"SELECT * FROM ast_source_of_from('my_ast', 'src/**/*.py', 'process_payment');", "SELECT * FROM ast_source_of_from('my_ast', 'src/**/*.py', 'MyClass', kind := 'class');"}},
    {"ast_source_of", "Source text for matched nodes, keyed by file pattern", {"SELECT * FROM ast_source_of('src/**/*.py', 'process_payment');", "SELECT * FROM ast_source_of('src/**/*.py', 'MyClass', kind := 'class');", "SELECT * FROM ast_source_of('src/**/*.py', 'handler', language := 'python', kind := 'function');"}},
    {"ast_get_source_line", "A single line of source text from a file", {}},
    {"ast_children", "Direct children of a node in a parsed AST table", {}},
    {"ast_call_arguments", "Argument nodes of a call, from its argument_list child", {}},
    {"ast_definitions_from", "Every definition (function, class, variable, module) in a parsed AST table", {"SELECT * FROM ast_definitions_from('my_ast')"}},
    {"ast_definitions", "Every definition (function, class, variable, module) in the source", {}},
    {"ast_descendants", "Every node beneath an ancestor, via its descendant_count range", {}},
    {"ast_ancestors", "The ancestor chain from a node up to the root", {}},
    {"ast_siblings", "Nodes sharing a parent with the target node", {}},
    {"ast_containing_line_from", "Nodes of a parsed AST table whose source span covers a given line number", {"SELECT * FROM ast_containing_line_from('my_ast', 42)"}},
    {"ast_containing_line", "Nodes whose source span covers a given line number", {}},
    {"ast_in_range_from", "Nodes of a parsed AST table whose source span falls inside a line range", {"SELECT * FROM ast_in_range_from('my_ast', 10, 20)"}},
    {"ast_in_range", "Nodes whose source span falls inside a line range", {}},
    {"ast_function_scope", "Every node inside one function definition", {}},
    {"ast_class_members", "Members declared directly inside one class", {}},
    {"ast_definition_parent", "The nearest enclosing definition for every node in an AST table", {}},
    {"ast_resolve_entity", "Find a named entity by name and optional kind, within one file", {"SELECT * FROM ast_resolve_entity('src/app.py', 'run', kind := 'function');"}},
    {"ast_function_metrics", "Per-function size and complexity: lines, return_count, conditionals, loops, cyclomatic", {}},
    {"ast_functions_containing", "Functions that contain at least one node of a given type", {}},
    {"ast_nesting_analysis", "Per-function nesting depth: max_depth, avg_depth, deep_nodes, total_nodes", {}},
    {"ast_security_audit", "Risk-pattern findings per function: risk_category, risk_level, finding, matched_pattern", {}},
    {"ast_dead_code", "Definitions with no reference elsewhere in the source, with the reason", {}},
    {"ast_get_calls", "Call sites in the source, with the enclosing function", {}},
    {"ast_call_graph", "Caller to callee edges derived from the call sites", {}},
    {"ast_pattern", "Parse a pattern string into its node sequence", {}},
    {"ast_pattern_list", "Parse a pattern string into a list of pattern tokens", {}},
    {"ast_match", "Find nodes matching a structural pattern, with wildcard captures", {"SELECT * FROM ast_match('src/**/*.py', 'my_func(__X__)');", "SELECT * FROM ast_match('src/main.py', 'my_func(__X__)', match_syntax := true);", "SELECT * FROM ast_match('src/**/*.py', '__F__(__X__)', match_by := 'semantic_type');"}},
    {"ast_capture", "Pull one named capture out of a match captures map", {}},
    {"ast_has_from", "Nodes of one type that contain a node of another type, in a parsed AST table", {"SELECT * FROM ast_has_from('my_ast', 'function_definition', 'return_statement')"}},
    {"ast_has", "Nodes of one type that contain a node of another type", {}},
    {"ast_not_has_from", "Nodes of one type that do NOT contain a node of another type, in a parsed AST table", {"SELECT * FROM ast_not_has_from('my_ast', 'function_definition', 'return_statement')"}},
    {"ast_not_has", "Nodes of one type that do NOT contain a node of another type", {}},
    {"ast_inside_from", "Nodes of one type that sit inside a node of another type, in a parsed AST table", {"SELECT * FROM ast_inside_from('my_ast', 'call', 'function_definition', 'load_sql')"}},
    {"ast_inside", "Nodes of one type that sit inside a node of another type", {}},
    {"ast_precedes_from", "Nodes of one type that appear before a node of another type, in a parsed AST table", {"SELECT * FROM ast_precedes_from('my_ast', 'comment', 'function_definition')"}},
    {"ast_precedes", "Nodes of one type that appear before a node of another type", {}},
    {"ast_follows_from", "Nodes of one type that appear after a node of another type, in a parsed AST table", {"SELECT * FROM ast_follows_from('my_ast', 'expression_statement', 'function_definition')"}},
    {"ast_follows", "Nodes of one type that appear after a node of another type", {}},
    {"parse_ast_list_table", "Table-macro wrapper for parse_ast_list", {}},
    {"ast_select_from_legacy", "Internal and deprecated. The SQL macro that the C++ table function ast_select_from replaced", {}},
    {"ast_select", "convenience wrapper that parses source files and then runs the selector engine. For one-off queries this is the simplest API. For repeated queries, use ast_select_from with a pre-parsed table", {}},
    {"ast_selector_model", "Debug only. Selector model relations of the SQL macro, one row per relation row", {}},
    {"ast_selector_model_cpp", "Debug only. Selector model relations from the C++ parser, same shape as ast_selector_model", {}},
    {"ast_select_from_unguarded", "Internal. The selector engine without checks 1-14; use ast_select_from", {}},
    {"ast_select_lint", "report what is wrong with a selector, before it runs", {"SELECT * FROM ast_select_lint('function_defintion:not(zzz)', language := 'python');"}},
    {"ast_selector_for", "node -> selector (\"Copy selector\", as in browser devtools)", {"SELECT * FROM ast_selector_for('my_ast', 'src/app.py', 42);"}},
    {"ast_select_rules", "Run several CSS selector rules at once, one row per match", {}},
    {"ast_select_list", "nested form, one row per rule with matches packed as LIST", {}},
    {"ast_exports", "Module-level definitions visible outside the file", {"SELECT * FROM ast_exports('src/**/*.py');", "SELECT name, type FROM ast_exports('src/*.go') WHERE name = upper(left(name, 1)) || right(name, -1);"}},
    {"ast_imports", "Import statements with source module and imported names", {"SELECT * FROM ast_imports('src/**/*.py');", "SELECT source_module, imported_name FROM ast_imports('src/*.js');"}},
    {"ast_import_aliases", "one row per imported name, with the alias it is bound to", {"SELECT * FROM ast_import_aliases('src/**/*.rs');", "SELECT module, imported_name, alias FROM ast_import_aliases('src/*.ts') WHERE alias IS NOT NULL;"}},
    {"ast_resolve", "Resolve references to their definitions via scope chain", {"SELECT * FROM ast_resolve('src/main.py');", "SELECT r.ref_name, r.def_line, r.scope_hops FROM ast_resolve('src/*.py') r;"}},
    {"ast_callees", "What does each function call?", {"SELECT * FROM ast_callees('src/**/*.py');", "SELECT caller, callee FROM ast_callees('src/*.py') WHERE caller = 'main';"}},
    {"ast_callers", "Who calls a given function?", {"SELECT * FROM ast_callers('src/**/*.py');", "SELECT caller, callee FROM ast_callers('src/*.py') WHERE callee = 'execute';"}},
    {"ast_callers_of", "Who calls `name`, through its bare name, an alias, or a module?", {"SELECT file_path, call_line, caller FROM ast_callers_of('src/**/*.rs', 'emit_event');", "SELECT * FROM ast_callers_of('app/*.go', 'EmitEvent', module := 'events');"}},
    {"ast_find_references", "Find all uses of a symbol via scope-chain resolution", {"SELECT * FROM ast_find_references('src/**/*.py', 'process');", "SELECT * FROM ast_find_references('src/**/*.py', 'process', follow_imports := true);", "SELECT * FROM ast_find_references('src/main.py', 'x') WHERE ref_kind = 'call';", "SELECT * FROM ast_find_references('src/*.py', 'Service', language := 'python');"}},
    {"ast_to_blocks_from", "the converter engine, operates on a pre-parsed AST table (name resolved via query_table). Parse once with read_ast(..., peek := 'full'), convert many times with different styles", {}},
    {"ast_to_blocks", "convenience wrapper that parses source files (with the peek := 'full' that complete bodies require) and delegates to the converter engine. Same CTE-delegation pattern as ast_select -> ast_select_from", {}},
    {"ast_to_blocks_list", "one row per file with the blocks pre-aggregated into a LIST(duck_block) ready for consumers that take a whole document, e.g. duck_block_utils rendering:", {}},
    {"ast_node_edit", "build a well-formed edit STRUCT from an AST row's location columns. `node` is any STRUCT/row with file_path, start_line, start_column, end_line, end_column — pass the table alias of a read_ast(...) scan directly. Expand to columns with unnest(...):", {"SELECT unnest(ast_node_edit(r, 'replace', 'renamed_fn'))", "SELECT unnest(ast_node_edit(r, 'replace', 'new_text'))"}},
    {"ast_patch", "apply edit rows to their files, returning patched text", {"SELECT * FROM ast_patch('edits', 'src/main.py');"}},
    {"ast_replace", "one-shot selector-driven replacement — match nodes with a CSS selector (the ast_select engine), replace each match's exact byte range with new_text, return the patched text per file", {}},
    {"ast_unparse_from", "Reconstruct source text from an AST table, using a formatting preset", {}},
    {"ast_unparse", "Reconstruct source text from a file path, using a formatting preset", {}},
    {"ast_unparse_code", "Reconstruct source text from a code string, using a formatting preset", {}},
    {"ast_unparse_custom", "Reconstruct source text using caller-supplied formatting rules", {}},
    {"ast_unparse_exact_splice", "the shared core. You normally want `ast_unparse_exact(path)`; this is exposed because it is the one place the splice lives, and because it is useful on its own", {}},
    {"ast_unparse_exact", "Reproduce a file byte-for-byte from its AST, or refuse — no normalising", {}},
    {"ast_unparse_exact_from", "Reproduce files byte-for-byte from an existing AST table", {}},
    {"ast_unparse_exact_code", "Reproduce a code string byte-for-byte through a parse round-trip", {}},
};

} // namespace duckdb
