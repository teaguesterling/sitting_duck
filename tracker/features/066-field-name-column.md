# 066 — Emit tree-sitter field names as a column

**Status:** proposal. Not started.
**Filed:** 2026-12-09, from the rust2bash proof of concept (a Rust-to-bash
transpiler written in SQL over `read_ast` rows).

## Problem

`read_ast` rows have no field names. A row tells you the parent and the
position (`sibling_index`), but not the role of the child. For example, it
does not tell you which child of an `if_expression` is the `condition` and
which is the `consequence`.

A query that needs the role must use child position or child type instead.
Position is fragile: an optional child (an attribute, `mut`, a type
annotation, an `else` clause) moves the index of the children after it.
Type is ambiguous: `binary_expression` has two expression children, and both
can have the same type.

`context := 'native'` does not close this gap. It adds the function name,
the return type, typed parameters, the `let` name with its annotation, the
call name and the receiver. It has no per-child role.

## What exists now

The C++ side already reads field names. The native extractors call
`ts_node_child_by_field_name` (for example `core/language_adapter.cpp:139`
and `:471`). The tree walk does not keep them.

## Proposal

Add a `field_name VARCHAR` column, NULL when the child has no field.

1. In the tree walk (`core/include/unified_ast_backend_impl.hpp`, near line
   570), get the name with `ts_node_field_name_for_child(entry.node, i)`
   when the code pushes each child onto the stack.
2. Store it on the stack entry and copy it to the output row.
3. The return value is a static string that the grammar owns, so the walk
   does not allocate.

Open questions:

- Is it a new column at the default structure level, or only at `FULL`?
- `ast_unparse` and the node templates of 047 part 3b can key on it. Do
  that in the same change, or later?
- `parse_ast_list` and the struct format (`read_ast_objects`) need the same
  field.

## Who uses it

- Transpilers and linters written in SQL: "the condition of this `if`" is a
  plain join on `field_name = 'condition'`.
- The AST builders for unparse: a builder can name roles, not positions.
- The selector engine (046) could support tree-sitter's `field:` syntax.
