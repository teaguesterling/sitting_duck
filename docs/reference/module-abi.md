# Module ABI

A language module is the complete implementation of one language: a grammar, a
semantic mapping, and the native extraction that fills the signature columns.
This page is the contract a module must satisfy. The machine-checkable half is
[`spec/abi/module-abi.yaml`](https://github.com/teaguesterling/sitting_duck/blob/main/spec/abi/module-abi.yaml),
and `scripts/verify_module_abi.py` gates the sources against it.

**ABI version: 1.0.0.** It is versioned apart from the extension version. A
mechanism for a module to *declare* the range it builds against is M2 intent,
not something that exists today — this version is a statement about the
interface, and the gate is what keeps the statement true.

The contract has three layers. They are independent. A module can satisfy one
and not the others, and only the third is C++.

## Layer 1 — the binary contract

This is what crosses a shared-library boundary. It is deliberately one symbol:

```c
const TSLanguage *tree_sitter_<language>(void);
```

`register_language()` is a table function. It resolves the symbol you name,
calls it, and checks the grammar's own version:

```sql
SET sitting_duck_enable_runtime_grammars = true;
SELECT * FROM register_language('mylang', '/path/libtree-sitter-mylang.so',
                                symbol := 'tree_sitter_mylang',
                                config := 'mylang_types.json',
                                extensions := ['mylang'],
                                aliases := ['ml']);
```

`ts_language_version()` must fall within
`TREE_SITTER_MIN_COMPATIBLE_LANGUAGE_VERSION..TREE_SITTER_LANGUAGE_VERSION`, and
a grammar outside that range is refused at registration rather than mid-query.
Registration also smoke-parses the empty string, so a library that loads but
cannot parse fails before any user query reaches it.

**No C++ type crosses this boundary.** The methods in layer 3 pass `string`,
`vector`, `unordered_map` and `unique_ptr`, none of which has a stable layout
across separately compiled binaries. That is why layer 3 is not part of the
binary contract, and why semantics arrive as data instead — layer 2.

Adding a second required symbol is a MAJOR bump.

To build a library that satisfies this, see
[Custom languages](../how-to/custom-languages.md) — one `cc` invocation, plus
`scanner.c` where the grammar has an external scanner, which 17 of the 28
in-tree grammars do.

## Layer 2 — the data contract

An out-of-tree module declares its semantics as JSON, not as C++. This is the
layer third-party modules actually use: `DynamicLanguageAdapter` implements the
whole of layer 3 from it, so a module needs no compiled adapter at all.

The config is `{"language": …, "node_types": {…}}`, and each node type carries:

| field | meaning |
|---|---|
| `semantic_type` | the universal type, from the taxonomy |
| `refinement` | integer refinement within that type |
| `name_strategy` | how to find this node's name |
| `flags` | array of flag names (`NAME_DEFINITION`, `IS_SCOPE`, …) |

```json
{ "language": "jsond",
  "node_types": {
    "pair": { "semantic_type": "DEFINITION_VARIABLE",
              "name_strategy": "FIRST_CHILD",
              "flags": ["NAME_DEFINITION"] } } }
```

The names those fields may use are **not free text**. They are defined in
[`spec/taxonomy/taxonomy.yaml`](https://github.com/teaguesterling/sitting_duck/blob/main/spec/taxonomy/taxonomy.yaml),
the C++ tables are generated from it, and a config naming something it does not
define is **refused** rather than silently dropped — `Unknown semantic_type`,
`Unknown name_strategy`, `Unknown flag`, each naming the node type.

**Native extraction is not in this layer, deliberately.** A runtime config that
sets `native_strategy` is refused outright, rather than accepted and ignored,
so a config author cannot be left believing native context extraction is
active when it is not. `CUSTOM` is refused for the same reason: it needs native
C++ logic that cannot be loaded at runtime. An out-of-tree module therefore gets
semantic types, names and flags, and the signature columns stay empty until the
module is compiled in.

This layer is additive only. Removing a field, or renaming a strategy, is a
MAJOR bump.

## Layer 3 — the source contract

A compiled-in module implements `LanguageAdapter`. Ten methods are pure virtual,
so the compiler enforces them:

`GetLanguageName`, `GetAliases`, `GetParsingFunction`, `GetNormalizedType`,
`ExtractNodeName`, `ExtractNodeValue`, `IsPublicNode`, `GetNodeConfigs`,
`InitializeParser`, `CreateFreshParser`.

`GetAnonNodeConfigs` has a default that returns an empty map. A module needs it
only when its grammar has a named rule and an anonymous token with the same
`raw_type` — ruby's `if` is both the if-statement and the bare keyword (#215).

Adding a pure virtual is a MAJOR bump. Adding a defaulted virtual is MINOR.

### The half the compiler does not enforce

Native context extraction is declared by **template specialization**, not by an
override. A module declares it in three places:

```cpp
// 1. the extractor itself, in <lang>_native_extractors.hpp
template <NativeExtractionStrategy Strategy> struct MyLangNativeExtractor;

// 2. the mapping from adapter to extractor
template <> struct NativeExtractionTraits<MyLangAdapter> {
    template <NativeExtractionStrategy Strategy>
    using ExtractorType = MyLangNativeExtractor<Strategy>;
};

// 3. optional: bare name-binding rules (#64), both defaulting to false
template <> inline bool IsBareNameDefinitionParent<MyLangAdapter>(const char *parent_type);
template <> inline bool IsBareNameDefinitionField<MyLangAdapter>(TSNode, TSNode, const char *);
```

**A missing mapping is not a compile error.** `ExtractNativeContextTemplated`
falls back to the base `NativeExtractor<Strategy>`, which returns an empty
`NativeContext`. The `.def` file still declares the strategy, the query still
runs, and the `parameters` column simply comes back empty.

That is #220: kotlin, lua and sql each declared function-shaped strategies with
no extractor, in three languages, with no compile error, link error or warning.
It is also why the gate exists — and why the spec lists, under
`native_extraction.unmapped`, every language that is in that condition today.

Two strategy rules follow from the same mechanism:

- A strategy the dispatcher has **no case for** reaches `default:` and returns
  an empty context. The spec lists those under `reserved`; declaring one in a
  `.def` fails the gate.
- A strategy under `dispatched` must have a case. The gate compares both ways,
  so a stale spec entry cannot make its own check pass.

## Registration

Four doors reach one registry, `LanguageAdapterRegistry`:

| door | mechanism | layers used |
|---|---|---|
| compiled-in | `module.cmake` composition, per-language since #92 | 2 + 3 |
| runtime `.so` | `register_language()` (#80) | 1 + 2 |
| pack extension | `INSTALL sitting_duck_<lang>` | 1 + 2, or 1 + 2 + 3 through the pack handshake (proposed) |
| WASM engine | opt-in engine module, v2.x | 1 + 2 |

Only the compiled-in door uses layer 3 today. The pack handshake below would give
the pack door layer 3 as well.

## The pack handshake (proposed)

**Not implemented.** RFC #93 decided on 2026-12-08 that a pack carries full
native extraction, not only layers 1 and 2. This section is the contract that
decision needs. It is in the spec under `pack_handshake`, with
`status: proposed`, and no gate reads it yet. When it is implemented, the ABI
becomes 1.1.0. The handshake is an optional second path, so a pack that uses
only layers 1 and 2 does not change.

**The handshake is C. The payload may be C++ only when both sides prove they
were built against the same layer 3.** Layer 1's rule, that no C++ type
crosses, holds for everything up to that proof.

### How the pack finds the host

Not by symbol. A distributed C++ loadable links DuckDB in, hides its symbols
and is opened `RTLD_LOCAL`, so the host's registry is invisible to the pack by
name. That isolation is correct, and the handshake does not work around it.

The host leaves a C table, `sd_pack_host_v1`, in DuckDB's object cache under
`sitting_duck.pack_host.v1`. The entry reports no size estimate, which puts it
in DuckDB's non-evictable map, so memory pressure cannot remove it. The pack
pushes. Its own init function looks up the table and calls
`register_module()` with its descriptor:

```c
typedef void (*sd_pack_fn)(void);     /* generic function pointer */

typedef struct sd_pack_module_v1 {
    uint32_t    abi_version;          /* 1 */
    const char *layer3_fingerprint;
    const char *language;
    void *(*create_adapter)(void);    /* returns LanguageAdapter*  */
    void  (*destroy_adapter)(void *); /* the host frees through this */
    sd_pack_fn  parse_with_config;    /* cast back to ASTResult(*)(content, language, path, const ExtractionConfig&) */
} sd_pack_module_v1;

const sd_pack_module_v1 *sitting_duck_module_v1(void);
```

`parse_with_config` is required. `read_ast` calls the registry with an
`ExtractionConfig`, and `GetParsingFunction` has only the older
`(peek_size, peek_mode)` signature, so without it a pack would never see the
caller's context level. The field is a C function pointer, `sd_pack_fn`, not
`void *`: ISO C lets any function pointer convert to another function-pointer
type and back, but not to `void *`. The host casts it back to the C++
signature only after the fingerprint matches. The pack's parse function runs its own copy of
`ParseToASTResultTemplated<Adapter>`, so the hot loop still makes no virtual
call per node.

### The fingerprint

A short hash over every header in `core/include`, the compiler id and version,
and the DuckDB version. The host accepts an exact match only. On a mismatch it
refuses the pack at `LOAD`, and the error names both fingerprints.

The cost is stated plainly: **a pack is rebuilt for every engine release.**
That is the price of a templated hot loop that lives in the pack.

### Evidence

Tracker 061 tested this on 2026-12-08 in a scratch build of sitting_duck
`9bea6b2` with DuckDB `8d78114e` (v2.0.1), on Linux with GCC 13.3. Its §7 has
the build, the commands and the figures, and the spike patch and scripts are
next to it. A Go pack and the built-in Go adapter read the same 132 files,
715,414 rows, and matched in every column except `language`, in both `native`
and `normalized` context. valgrind memcheck reported 0 errors and 0 bytes lost.
A pack built with another fingerprint was refused at `LOAD`. The host table
survived a 32 MB `memory_limit` run that evicted a 16 MiB entry that reports
its size.

### Open before it leaves "proposed"

- **Process versus database.** The registry is one per process. The host table
  is one per database. A second database in the same process, as in Python,
  would collide when its pack registers. Not tested.
- **WASM.** Not tested.
- **The legacy path** (`CreateAdapter` and `GetParsingFunction`) is wired to
  packs but was not exercised on its own.
- **Windows.** Separate C runtimes are why `destroy_adapter` exists. The test
  ran on Linux only, and it did not use `destroy_adapter`: the spike host freed
  each adapter with its own `delete` (061 §7, finding 4).
- **What the fingerprint can see.** The negative control proves only that a
  different fingerprint string is refused. The inputs are the header text, the
  compiler and the DuckDB version. Layout drift from anything else is not
  caught: standard-library ABI macros such as `_GLIBCXX_USE_CXX11_ABI`, a
  debug build against a release build, or other build-wide defines.

## Conformance

A module either passes the conformance kit or it is not a module:

```bash
bash scripts/conformance_kit.sh --binary build/release/duckdb
```

The kit judges each language against the capabilities it **declares** — call
nodes are named, modifiers and signatures populate, raw-AST-join agreement, no
silent-empty. It exits 3 if any declared capability is undelivered and 4 if one
of its own negative controls stops firing, so a run that cannot fail is reported
rather than counted.

The native-context check judges each **declaring node type**, not each
language, and measures them against
`spec/conformance/native-decl-baseline.tsv`: the declared-and-undelivered pairs
that are already known, each with the measurement that found it and the reason
it is listed. That baseline is bidirectional, and exit 3 covers both
directions — an unlisted failure, and a listed pair that no longer reproduces
(including one the corpus stopped exercising, which is a coverage loss rather
than a fix). An out-of-tree module judges every pair with
`--decl-baseline ''`, or ships a baseline of its own.

It takes an out-of-tree module through `--extension`, `--def-source` and
`--corpus`. The native-context axis **used to be in-tree only**, because
`native_strategy` was not surfaced anywhere at run time and the kit had to scan
this repository's `DEF_TYPE` tables for it. `ast_type_map()` now reports
`native_strategy` beside `name_strategy`, so that capability is derivable from a
loaded module alone.

That also removed a defect the source scan had, not only a limitation: a scan
attributes each row to a language by the file's own basename, so it could not
see a table the preprocessor assembles. `languages/typescript/typescript_types.def`
`#include`s javascript's table, and the scan found **5** of the **13**
function-shaped declarations typescript's loaded map holds. A runtime config
still cannot declare native extraction at all (see layer 2).

## Trust boundary

`register_language()` executes native code, so the boundary is stated plainly:
the gate controls **whether** and **from where**, never **what**.

- **Whether**: `sitting_duck_enable_runtime_grammars` is **default-off**. With
  it off, the function refuses.
- **From where**: the library path must satisfy `allowed_directories` /
  `enable_external_access`, checked before any registry mutation, so a refused
  path leaves previously registered languages untouched.
- **What**: nothing. No pre-execution check can vet a `.so`. This is identical
  to DuckDB's own unsigned-`LOAD` model.

Reaching the function at all requires session `SET` privilege — a caller who
could already `LOAD` an extension — so there is **no privilege escalation**.

This is a settled decision, and additional gates are deliberately absent: they
add friction rather than safety. Signing is the only lever that would add real
assurance, and tree-sitter grammars cannot realistically be signed, which is
why this is a dedicated setting rather than `allow_unsigned_extensions`.

The loaded library is never closed. Adapters and in-flight parses hold pointers
into the loaded `TSLanguage`, so unloading would crash the process.

## Shared conventions

A module that breaks one of these produces plausible, wrong output rather than
an error, so they are part of the contract:

- **Annotations carry their `@`.** Decorator and annotation text is always
  `@`-prefixed, so `SplitAnnotations` can separate them from keyword modifiers.
- **Byte offsets are 0-based and half-open**, under `source := 'full'`.

## Related

- [Custom languages: build one and load it](../how-to/custom-languages.md) — the
  how-to for this page's layers 1 and 2: compiling a grammar to a shared library
  (including the `scanner.c` step), writing the config, and what fails
- [`tracker/features/044-v2-m1-contract.md`](https://github.com/teaguesterling/sitting_duck/blob/main/tracker/features/044-v2-m1-contract.md) — the M1 milestone this contract closes
- [`docs/planning/v2-architecture.md`](https://github.com/teaguesterling/sitting_duck/blob/main/docs/planning/v2-architecture.md) — where the module layout is going (M2, M3)
- [`register_language()`](functions.md#register_language) — the full parameter reference for the runtime door described in layer 1
- [Semantic Types](semantic-types.md) — the taxonomy the data layer names
