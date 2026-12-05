-- Fixture for the MIRROR guard in test/sql/ast_select_lint.test (#403).
-- Not a macro: the guard reads name lists from source text, and this file
-- gives it a list whose names hold digits, upper case and an underscore.
WITH
        known_pseudo_class_names(name) AS (
            VALUES ('first-child'), ('h1'), ('nth-2'),
                   ('x-3d'), ('Upper'), ('snake_case')
        ),
SELECT 1;
