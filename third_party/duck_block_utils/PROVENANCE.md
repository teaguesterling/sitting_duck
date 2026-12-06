# Vendored from duckdb_duck_block_utils

These files are a **vendored copy** — do not edit here; re-sync from upstream.

- **Source repo:** teaguesterling/duckdb_duck_block_utils
- **Source repo tag / commit:** `v4.3.0` = `5c0ffad` (`5c0ffad6b692628dde492ace132c9cffda8e12a6`,
  tagged 2026-12-05, synced 2026-12-06). Both files are taken from this commit with
  `git show <sha>:<path>`. The conformance SQL is the upstream file byte for byte. The
  vocabulary header is the upstream file plus a 5-line provenance banner (lines 3-7).
  Since `bf87dc4` (the previous pin, 9 commits) only the conformance SQL changed.
  The vocabulary header is unchanged apart from the banner line.
  Earlier pin: `bf87dc4` (`bf87dc48a7706c53a9aa4f4b3f90b0fac103e9d3`, synced 2026-12-04):
  spec 1.6, PR #98 merge; no tag yet. The conformance SQL is byte-identical between
  `c978e07` (`v4.2.0`) and `bf87dc4`; only the vocabulary header changed.
- **SPEC_VERSION:** `1.6` (public; supersedes the retired internal `6.6` line — see the
  "TWO NUMBER LINES" note in `duck_block_vocabulary.hpp`. sitting_duck previously
  vendored `1.4` = commit `c978e07`, `1.3` = commit `079123d`, `1.2` = commit `1c5f2a6`, and before that `6.5` =
  public `1.1`.)
- **Files:** `duck_block_vocabulary.hpp` (type/encoding vocabulary + SPEC_VERSION +
  `ImplicitParentOf`/`RequiresAncestor`; from upstream `src/include/`),
  `duck_block_conformance.sql` (`duck_blocks_validate()` + list-level rules; from
  upstream `vendor/`).

sitting_duck's `ast_to_blocks` emits duck_blocks conforming to this version; the
conformance test in `test/sql/duck_blocks_conformance.test` runs the validator here
over real `ast_to_blocks` output so producer/spec drift is caught (see tracker/bugs/014).

**v4.3.0 note (still SPEC_VERSION 1.6):** `duck_blocks_errors` in the conformance SQL
(upstream `6bdc998`, `fb2350b`) allows `level = 0` for one element only, the document root
(`kind = 'block'`, `element_type = 'document'`), and its error text says so: "level N is
below 1; top level is 1, and level 0 is only the document root: a kind='block'
element_type='document' element". No other rule changed.

**1.6 note (PR #98, unreleased at the `bf87dc4` pin; released in `v4.3.0`):** additive over 1.4; 38 names added,
none removed or renamed. 1.5 declares twelve `section` roles for record streams (chat
log and log hierarchy). 1.6 lets `attributes['role']` sit on any element type and
declares the source-code roles: heading `function`/`class`/`variable`/`module`/`type`,
code `body`, metadata `source_file`, and the span token roles (`comment`, `keyword`,
`string`, `number`, `constant`, `name.definition`, `name.parameter`, `name`,
`type.ref`, `operator`, `punctuation`). It also declares `ATTR_CLASS`.
`PREDICATE_REVISION` is unchanged and the validator is byte-identical, so this bump
changes no `ast_to_blocks` output and no conformance rule.

**v4.2.0 note (still SPEC_VERSION 1.4):** the conformance SQL changes behaviour once
(upstream `332353b`, #62). `duck_block_is_valid` now admits `level = 0` for
`kind = 'block' AND element_type = 'document'`, the optional explicit document root of
the 1.4 amendment. `'document'` joins `duck_block_declared_types()`. Every other
element still needs `level >= 1`. The vocabulary header gains `TYPE_DOCUMENT` (#41),
`ATTR_ID`/`ATTR_NAME` (#56), the multi-root rule (#42) and a `clang-format off` marker above
`#pragma once` (#48). sitting_duck compiles nothing from this header, so it changes no
build output.

**1.3 note (PR #32):** additive over 1.2 — one new predicate, `struct shape and
validator unchanged`. `IsBody(kind, element_type)` names the document BODY as
`kind IN (block, inline) AND element_type <> 'metadata'`. The point is that a `kind`
filter alone does NOT give you the body: the verbatim `metadata` blob is `kind='block'`
(it has a level + source position) yet is not prose, so a renderer/indexer/embedder that
filters on kind leaks frontmatter into the body. It was found when duck_block_utils'
own `duck_blocks_to_text` and duckeye's renderer both printed a markdown file's
frontmatter above its first heading (2026-09-11). Upstream now ships the predicate at
three layers — C++ `BlockTypes::IsBody`, the SQL scalar `duck_block_is_body(kind,
element_type)`, and the reference renderer routing through it. **sitting_duck is a
producer, not a consumer**, so this bump is mechanical for us: it changes no
`ast_to_blocks` output and adds no new conformance rule (the validator is byte-identical
to 1.2). Any sitting_duck-side body-aware *reader* should consume the canonical
`duck_block_is_body` rather than mint a fourth copy of the predicate.

**1.2 note (PR #30):** version guidance changed to `major == 1 AND minor >= N` (not
whole-string equality). The spec adds, over 6.5:
- **Fragments are legal input** — a consumer must handle/wrap a fragment, never drop it.
- **Implicit-parent table** — `ImplicitParentOf(type, kind)` / `RequiresAncestor(...)`
  (constexpr, C++11-safe); exposed upstream as `duck_block_implicit_parent`.
- **Validation over the LIST** (`field = 'list'`): L1 dense `element_order` from 0 in
  list position, L2 shallowest level 1, L3 no level jump > 1, L4 required ancestor,
  L5 inline under a block/value.
- **One shape per element_type binds EVERY producer** (tight list item: content = Plain,
  paragraph child = Para).

The **struct shape is unchanged** (same 7-field layout / index constants). This sync
therefore updates the vocabulary + validator; whether `ast_to_blocks` output already
satisfies the new list-level rules is checked by the conformance test. The optional
`vendor/duck_block_normalize.hpp` transform (collapse a lone `plain` into its container)
is NOT vendored here — add it only if the producer needs to normalize its output.
