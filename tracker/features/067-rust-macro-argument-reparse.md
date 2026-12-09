# 067 — Parse the arguments of known Rust macros as expressions

**Status:** proposal. Not started.
**Filed:** 2026-12-09, from the rust2bash proof of concept.

## Problem

In a Rust file, the body of every `macro_invocation` is one flat
`token_tree`. `format!("{}", a + b)` gives a string token, a comma and three
loose tokens, not a `binary_expression`. Queries cannot see calls,
variables or operators inside `format!`, `println!`, `vec!`, `assert_eq!`
and similar macros.

## Cause

This is not a defect in the parser of sitting_duck, and tree-sitter-rust
cannot fix it. A Rust macro can take any token sequence, so the grammar
cannot know the structure before macro expansion. tree-sitter-rust keeps the
body as a token tree on purpose.

## What the proof of concept does in SQL

For each `macro_invocation`, it wraps the token tree in a call and parses the
result again:

```sql
parse_ast_list('fn __m() { __m' || tokens || '; }', 'rust')
```

The `arguments` node of the wrapper call (depth 5) holds the macro
arguments as real expressions. The query then puts that subtree in place of
the `token_tree`, with new node ids and adjusted depths. This step takes
most of the 3 seconds that the SQL transpiler needs per file.

## Proposal

Do the same in sitting_duck, for a fixed list of std macros whose arguments
are expressions:

`format!`, `print!`, `println!`, `eprint!`, `eprintln!`, `write!`,
`writeln!`, `panic!`, `assert!`, `assert_eq!`, `assert_ne!`,
`debug_assert!`, `vec!`, `dbg!`, `todo!`, `unreachable!`.

Two places can hold it:

1. **The Rust adapter (C++).** After the parse, parse each listed macro body
   again with the wrapper and put the subtree in place of the token tree.
   The rows then look like ordinary call arguments. A flag can mark them as
   macro arguments.
2. **A SQL macro**, for example `ast_rust_expand_macros(table)`. This is
   cheaper to write, but each user must call it, and it repeats a parse that
   the C++ side can do in one pass.

Option 1 is the better default. Option 2 is a good first step because the
proof of concept already has the SQL.

## The general form: injections

Re-parsing a node's text with a wrapper is one case of injections: "parse
the text of this node as language X". Other cases are SQL in Python
strings, and JavaScript or CSS in HTML. sitting_duck has no injection
support now. A small rule table (language, node type, match on the macro
name, wrapper text, target language) could serve the Rust macros and the
other cases.

Open questions:

- `vec![x; n]` has a `;`, so the wrapper must be `[ ... ]`, not a call.
- `write!` and `writeln!` take a writer as the first argument. That is a
  plain expression, so it needs no special case.
- Do user macros stay as token trees? Yes, unless a rule names them.
