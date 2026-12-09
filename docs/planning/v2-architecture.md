# RFC: sitting_duck v2.0 architecture — engine, languages, compositions

Status: DRAFT for review · Tracking: #87 · Prior art: #80 (runtime grammars), #92 (compile-time language selection), #86 (structural receiver), #71 (macro extraction)

## Goal

Refactor the monolithic extension into an engine (**sitting_duckling**), a languages
source tree (**sitting_duck_languages**), and compositions (**sitting_duck** proper,
duckling, on-demand packs) — so languages can be built, shipped, and created
independently, without multiplying repos or CI beyond what we can maintain.

## End state: 3 repos

| Repo | Identity | Ships |
|---|---|---|
| `sitting_duckling` | The engine AND the lightweight DIY foundation product (one identity — the engine's build output *is* the slim extension) | `sitting_duckling.duckdb_extension`: AST backend, registry + module ABI, core accessor macros, splice/rewrite, runtime grammar loader, **plus the native host-language modules** (duckdb SQL today; DuckPL when it exists) — no tree-sitter languages |
| `sitting_duck_languages` | Languages monorepo: source + recipes, **no release matrix** | Nothing by default. Each `languages/<lang>/` builds on demand to: a static lib (composition), a standalone pack extension, or a loadable grammar |
| `sitting_duck` | The existing repo, refitted as the batteries-included composition — keeps issues, docs, stars, and the community-extensions registration | The full 27-language extension (today's product), pinning duckling + languages as submodules |

Git submodules we own: 2 (duckling + languages, pinned by proper). Submodule refs we
don't own: ~29 upstream `tree-sitter-<lang>` repos referenced from languages
(replacing today's vendored copies — this *reduces* owned surface).

**Packs are build outputs, not repos.** We do not ship per-language extensions by
default. The DIY story: clone languages, `make <lang>.so`, `register_language` it —
or add it as a build module to your own duckling. One or two flagship packs get
built to prove the `INSTALL` path; demand pulls the rest.

## Language module anatomy

```
languages/<lang>/
  grammar/          # git submodule → upstream tree-sitter-<lang>
  parser/           # generated parser.c (or generated at build)
  adapter.cpp       # native semantic extraction — travels WITH the grammar
  <lang>.def        # semantic taxonomy mapping
  conformance/      # the module's conformance suite (below)
  module.cmake      # build declaration (evolution of cmake/BuiltinLanguages.cmake)
```

A module is the **complete** language implementation: an independently built module
has full native semantics, because grammar + adapter + config move together. (This
supersedes the earlier idea of keeping adapters in core — no degraded tier.)

**Module placement rule** (mirror of the macro rule): a language module lives in
duckling iff its parser depends only on the host engine — i.e. NATIVE-kind
adapters with no external grammar (duckdb SQL today; DuckPL when it exists).
External-grammar (tree-sitter) modules live in `sitting_duck_languages`, which
keeps that repo's anatomy uniform (every module there has a grammar submodule +
generated parser). A side effect worth having: a bare duckling can parse and
introspect the language it is embedded in.

## Engine principles (carried into v2 from the 1.x line)

1. **No silent empties** (#89): when the engine can't honor a query's semantics,
   it says so — 0 rows always means "searched correctly, not there."
2. **Peek is presentation, not correctness substrate**: peek may feed features
   whose *output is presentation* (e.g. `ast_to_blocks` rendering bodies) or
   whose *semantics are about peek* (`ast_select`'s `[peek…]` filters). It may
   NEVER feed correctness features — patching, unparse, or anything claiming
   textual fidelity — which key off **source retention** (`source := 'full'`)
   or the original file. Corollary: presentation consumers must not pass off
   truncated peek as full content (smart-peek bodies error with a re-parse
   hint, per principle 1).

## The contract (duckling's most important deliverable)

1. **Module ABI**: versioned C++ interface for adapters — registration, extraction
   strategies, flag/strategy enums. Semver'd independently of the extension version.
2. **Taxonomy spec**: the universal `semantic_type` system and flag layout as a
   versioned data artifact; enum tables and `language_config_json` name tables are
   **generated from the spec** (retires the hand-sync parity risk flagged in #80's
   review).
3. **Conformance kit**: generalization of the #91 test pattern — every module must
   prove: call nodes are named (`#name` binds), modifiers/signatures populate per
   its declared capabilities, raw-AST-join agreement, and no silent-empty behavior
   (#89 principle). A module either passes conformance or it isn't a module.
   Out-of-tree/third-party modules run the same kit.
4. **Trust-boundary doc**: `register_language` (#80) executes native code, so the
   contract must state the boundary plainly — the gate controls *whether*
   (default-off `sitting_duck_enable_runtime_grammars`) and *from where*
   (`allowed_directories`/`enable_external_access`), never *what*: no
   pre-execution check can vet a `.so`, identical to DuckDB's own unsigned-`LOAD`
   model. Reaching the function requires session `SET` privilege, i.e. a caller
   who could already `LOAD` an extension — no privilege escalation. This is a
   settled decision (no additional gates: they add friction, not safety);
   capturing it here so the doc gets written with the module contract rather
   than as a standalone task. Signing is the only lever that would add real
   assurance, and grammars can't realistically be signed — hence the
   dedicated-setting model over `allow_unsigned_extensions`.

## Four doors into one registry

| Door | Mechanism | Status |
|---|---|---|
| Compiled-in | `module.cmake` composition (today's model, per-language since #92) | shipped |
| Runtime `.so` | `register_language()` — #80 | in review |
| Pack extension | `INSTALL sitting_duck_<lang>` — a compiled module wrapped as its own DuckDB extension; rides DuckDB signing/distribution | flagship proof only |
| WASM grammar engine | opt-in engine module executing tree-sitter WASM grammars (benchmarked in #80 discussion: ~2× slower, +9MB) — enables **`create_parser(grammar, config)` with no toolchain**, and works where dlopen can't (incl. WASM builds) | v2.x capability |

## Macro layer: split between duckling and proper

**Split rule (not a judgment call):** a macro belongs in duckling iff it is
language-agnostic and depends only on the AST schema. Anything that depends on a
language module or embodies an analysis opinion is an add-on.

- **Duckling (core accessors)**: tree navigation (`ast_descendants`, `ast_ancestors`,
  `ast_children`, `ast_function_scope`), `ast_definition_parent`, semantic
  predicates (`is_function_definition`, …), schema helpers (`+schema` suffix
  machinery).
- **Proper (add-ons)**: the CSS selector layer (`ast_select`, `ast_select_from`) —
  which is *forced* out of duckling because it parses selectors with sitting_duck's
  own CSS grammar, i.e. it depends on a language module; pattern matching
  (`ast_match`); analysis macros (`ast_security_audit`, `ast_function_metrics`,
  `ast_dead_code`, call-graph macros, scope resolution).
- #71 (extraction to fledgling) then concerns specific add-ons, never the engine.
- The SQL surface consumed by fledgling/squackit is a compatibility contract:
  composition-level tests pin it.

## New capabilities (v2.x line, after the split)

1. **Grammar-language modules**: parsers for `grammar.js`/`grammar.json`, EBNF,
   ANTLR `.g4`, yacc — ordinary language modules (first stress test of the module
   system) and the front half of the on-demand pipeline.
2. **On-demand parsers**: `create_parser(grammar, metadata)` via the WASM engine —
   no `.so`, no toolchain. Direct grammar interpretation (Earley/GLR) stays
   parked as research; the WASM tier delivers the capability sooner.
3. **Patch / unparse / rewrite** (in that order):
   - **Patch tools first (v1.x, no schema or .def changes)**: edits-as-data
     (node-anchored replace/wrap/delete/insert rows), `ast_patch(source, edits)`
     applying them via line/column positions plus retained source
     (`source := 'full'`) or the original file — never peek (see the peek
     principle below); `ast_patch` over a table with neither retained source
     nor a readable file *errors*, per the #89 principle. Plus
     `ast_replace(source, pattern, replacement)` generating edits from the
     pattern matcher — codemods in SQL before any unparser exists.
   - **`write_ast` — declarative, .def-driven unparse.** Two laws, split by
     whether the parse retained the source. **Settled by Teague 2026-10-07**;
     this supersedes the earlier "universal structural law + conditional
     textual law" framing, which demanded more of the no-source case than is
     either achievable or useful.
     - **`source := 'full'` — textual law (exact, engine-owned)**:

           write_ast(read_ast(x, source := 'full')) = x

       Verbatim reproduction, byte for byte. Delivered by the engine's splice
       layer (untouched subtrees keep their text; only synthesized nodes are
       generated). Language-agnostic, no module involvement.
     - **Anything less than `'full'` — structural law only (per-module)**:

           read_ast(write_ast(read_ast(x))) = read_ast(x)

       A **pseudo-inverse**: the tree must survive the round trip, the text
       need not. `write_ast(read_ast(x)) = x` is explicitly **NOT** required
       here — whitespace and formatting may normalise. This is the only
       requirement a write-capable module owes. Serialization rules
       (delimiters, separators, keyword tokens) are DATA in each module's
       `.def` — "how to write" lives beside "how to read"; the engine is a
       generic walker with no language knowledge. Enforced by the
       **conformance kit** over each module's fixtures.
     - Why the split matters: it resolves the open design question that has
       been blocking 047's 4b (node templates) — *is byte-exact in scope, or
       is normalized reconstruction the target?* **Both are, at different
       retention levels.** 4b can now be designed against a definite target.
       It also keeps the no-source case honest: a module that normalises
       whitespace is conformant, and nothing pretends otherwise (#89).
     - **Language is inferred, not required.** `read_ast`/`parse_ast` already
       emit a `language` column per row, so `write_ast` takes its language
       from the data. An explicit `language :=` is an override and a
       disambiguator, not a requirement:

           write_ast(read_ast(x, source := 'full'))                      -- inferred
           write_ast(read_ast(x, source := 'full'), language := 'c')     -- forced

       A table carrying more than one distinct `language` is an error unless
       `language :=` resolves it, per #89 (never guess which one was meant).
       The same applies to `file_path`: a multi-file table has no single
       textual answer, so `write_ast` errors unless scoped to one file.
     - **COPY form (level 5, `045`/#174)** — the same writer, addressed as a
       sink rather than a scalar:

           COPY (FROM read_ast(x, source := 'full')) TO 'x2' (FORMAT ast, LANGUAGE 'c')

       `LANGUAGE` is likewise optional when the table's `language` column is
       unambiguous. Because a COPY writes a file someone will keep, level 5
       must land **after** 047's 4a: writing lossy output to disk is worse
       than returning it in a result set, because it looks authoritative.
     - **Substrate gap (verified 2026-07-23, PR #94 investigation)**: today
       `source :=` controls *location columns only* (`'full'` adds
       start/end_column — and, since PR #198 landed 2026-10-07,
       `start_byte`/`end_byte` too; see the byte-offsets note below);
       **no extraction config retains per-node source
       text**. Peek is the only per-node text, and exact source requires
       re-reading files (fails for in-memory `parse_ast` and moved files).
       So source-text retention is *new engine work* — either a real
       retention level on `source :=` or a documented file-re-read path with
       staleness semantics — and is a prerequisite for the textual law and
       for `ast_patch` over non-file inputs. This belongs in M1's contract
       scope.
     - **Scope note on the gap (2026-10-07).** The textual law as stated is
       `write_ast(read_ast(x, source := 'full')) = x` where `x` is a *path*,
       and that case is satisfiable by **re-reading the file** — no per-node
       text retention needed, only honest staleness semantics (the file must
       not have changed since the parse; detect and error rather than emit
       stale text, per #89). Per-node retention is required only for the
       harder cases: `parse_ast` over an in-memory string, and tables that
       outlive or move away from their files. So the gap splits into two
       pieces of very different size, and the *file-backed* half — the half
       the stated law needs — is the smaller one and can land on v1.x.
     - **Byte offsets vs line/column.** Reconstructing inter-token gaps from
       `start_line`/`start_column` requires re-deriving byte positions from
       the text, which is error-prone with multi-byte characters and varying
       line endings. tree-sitter already provides `start_byte`/`end_byte`
       natively. Exposing those under `source := 'full'` makes exact slicing
       a `substring()` rather than a reconstruction, and is a prerequisite
       worth landing before 4b rather than during it.
       **LANDED 2026-10-07, PR #198**: `source := 'full'` now emits four
       positional columns — `start_column`, `end_column` (1-based) and
       `start_byte`, `end_byte` (0-based, half-open). So 4b's substrate is in.
4. **Incremental reparse**: tree-sitter's edit-aware reparsing, exposed for
   edit-and-requery loops (agent workflows).
5. **New languages (DuckPL, …)**: the architecture's acceptance test — *one module,
   one day, conformance-green*, from the module template + onboarding doc.
6. **Interop: duck_blocks** (`ast_to_blocks`): render code structure as readable
   documents — definitions → headings (level from scope depth), bodies → code
   blocks, with style/tuning parameters. duck_blocks is a *spec, not a
   dependency* (conforming STRUCTs, no LOAD required), so this is a pure
   producer; duck_block_utils then supplies TOC/filter/validate and terminal
   rendering (`db_render_blocks`). Placement: add-on in proper, per the macro
   rule. The inverse already works for free: markdown code blocks →
   `parse_ast(content, attributes['language'])` — documents' code is queryable,
   code's structure is documentable. Exact-source extraction for code blocks
   rides in with the splice/rewrite work (item 3).

## Migration sequencing (each milestone shippable)

- **M1 — Contract extraction (in-tree, current repo).** Define module ABI +
  taxonomy spec + conformance kit against the existing layout. Generate the enum/
  name tables from the spec. Merge #80 here (the runtime door is part of the
  contract). **No files move.**
- **M2 — In-tree layout.** `core/` + `languages/<lang>/` directories, grammar
  submodule refs replace vendored copies, `module.cmake` per language. The #92
  invariance test (default build byte-equivalent, canonical registration order)
  is the safety net. Macro split lands here (core accessors vs add-ons).
  → tag **v2.0.0-alpha**.
- **M3 — Repo split + compositions.** `git filter-repo` extracts duckling and
  languages with per-directory history intact; proper pins both and builds the
  full extension + duckling targets. Duckling registers with community-extensions
  as a second descriptor. First flagship pack proves `INSTALL`.
  → tag **v2.0.0**.
- **M4 — Capabilities.** WASM engine, splice/rewrite + `ast_rewrite`,
  grammar-language modules, incremental reparse, DuckPL — as v2.x minors.

**Split-after-stability rule:** the repo split (M3) happens only once the M1
contract has stopped moving (measured: no ABI-breaking change for a full
milestone). Splitting earlier makes every interface iteration a three-repo dance
during exactly the phase when the interface churns most.

## Versioning & release trains

- Module ABI: semver'd in duckling; languages declares the ABI range it builds
  against; conformance runs against the pinned duckling in languages CI.
- The composition repo is the single lockstep point: "duckling X + languages Y =
  sitting_duck Z" is asserted and matrix-tested there. Packs inherit their
  compatibility claim from that assertion (answers #87's coupling question).
- v1.x remains the maintenance line until M3 tags v2.0.0.

## Risks & costs (accepted, with mitigations)

- **Cross-repo friction** (a core+adapter change = 2–3 PRs + submodule bumps):
  accepted as the price of independent builds; mitigated by contract-first
  sequencing, the conformance kit, and the split-after-stability rule.
- **WASM builds can't dlopen**: proper (batteries) remains the WASM answer; the
  WASM grammar engine is the eventual WASM-native extensibility path.
- **History/identity churn**: mitigated by keeping `sitting_duck` as the living
  repo (issues, docs, community-extensions ref) and extracting rather than
  replacing.
- **Silent scope creep into non-code formats** (logs, diffs): out of scope; the
  suite has duck_hunt/duck_tails for that. Grammar-language modules are in scope
  because they serve the on-demand pipeline.

## Open questions — settled 2026-12-08

All four questions have a decision. Two were already settled by work on main.
Teague decided the other two in review of this section, outside #93: Q4 on
2026-12-07, and Q1 on 2026-12-08. The spike for Q1's mechanism ran on
2026-12-08 (`tracker/features/061`).

1. **Pack payload mechanics — native extraction, through an adapter
   factory.** Packs support native extraction as a first-class door, even if
   the module ABI must change. This keeps the "no degraded tier" rule in
   "Language module anatomy". Principle: the handshake is C; the payload can
   be C++ only when both sides prove they were built against the same
   contract. Sketch, confirmed by a two-extension spike (061):
   - Each pack exports one C symbol, `sitting_duck_module_v1()`. It returns a
     C struct: a descriptor version, a fingerprint of the layer-3 headers, the
     language name, and C pointers that create and destroy the
     `LanguageAdapter`. The registry wraps the create pointer as its
     `AdapterFactory`, which is a `std::function` and cannot cross as is.
   - The loaded composition (duckling or proper) gives its registry to the
     pack as a C function table through DuckDB, not as a C++ singleton. Each
     extension is its own shared library with its own statics.
   - The registry admits a pack only if the fingerprints match exactly. On a
     mismatch it refuses with an error that names both versions (principle 1).
   - The pack compiles its own hot loop against duckling's headers and hands
     it over through a descriptor entry that takes the caller's
     `ExtractionConfig` (`parse_with_config`), so packs keep the
     zero-virtual-call path. `GetParsingFunction()` cannot do this: it has
     only the legacy peek parameters.

   Costs: the pack door moves from layers 1+2 to 1+2+3, and layer 3 gets a
   version; a second required binary symbol is a MAJOR bump, an optional one
   can be MINOR. Every layer-3 change rebuilds every pack, and a CPP pack loads
   only in the DuckDB version it was built for (`tracker/features/053`).
   The spike (061) passed two of its three premises. A registry home that
   lives as long as the database exists: an `ObjectCache` entry with an
   invalid size estimate is never evicted. C++ objects cross between two
   extensions from the same toolchain: a Go pack matched the built-in output
   row for row. The WASM side-module case is not tested. Not chosen: a pure-C
   callback table for native extraction, which would survive toolchain
   changes but give up the templated hot loop.
2. **`ast_match` placement — proper.** Settled by M2 stage 3, the macro split
   (`b0a93c0`, `tracker/features/057`). `ast_match` is an add-on. It stays,
   because it is the only surface that binds named captures. Its
   `language := 'python'` default is a known wart.
3. **Conformance capability declarations — no separate manifest.** Settled in
   practice by the conformance kit. The declaration tables are the manifest:
   the kit reads `ast_type_map()` (`name_strategy`, and `native_strategy`
   since 2026-11-04), falls back to a `.def` scan in-tree, and accepts
   `--force-capability` for out-of-tree modules, marked `*`. A capability that
   a module does not declare is reported `n/a`, not failed. Two gaps remain
   and do not block the split: `ast_supported_languages()` does not return a
   module's capability set in one query, and the `duckdb` adapter has no
   declaration source (5 UNDECL rows).
4. **CI for `sitting_duck_languages` — conformance only, but required.** The
   languages repo runs conformance against the pinned duckling and nothing
   else. It is a required check: per PR for each changed `languages/<lang>/`,
   and in full nightly. Principle: a module either passes conformance or it is
   not a module, so the gate lives where modules change. Evidence: when
   nothing ran the kit, it sat at `FAIL=2` with nobody noticing until
   2026-11-18 (`tracker/features/044`). Proper's matrix sees a break only at
   the next submodule bump, far from its cause.
