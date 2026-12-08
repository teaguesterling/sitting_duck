# 061 — Spike: a pack carries native extraction through an adapter factory

**Status:** PLAN, awaiting Teague's approval. No code is written. Under
CLAUDE.md, no code in `core/`, `languages/` or CI changes for this work. The
spike lives only in `workspace/sandbox/061-pack-factory/`.

**Scope source:** `docs/planning/v2-architecture.md`, "Open questions",
decision 1 (Teague, 2026-12-07): packs support native extraction as a
first-class door, even if the module ABI must change.

**Measured on:** to be measured. Target DuckDB `v2.0.0` (submodule
`d54cbbe3`), `linux_amd64` first.

---

## 1. Goal

Prove or refute, with two separately built DuckDB extensions, the three
premises that decision 1 rests on. Each premise has its own pass condition.
A refuted premise is a valid result: it changes the design, not the decision.

**Principle:** the handshake is C. The payload can be C++ only when both sides
prove they were built against the same contract.

## 2. The two extensions

| extension | contents | built as |
|---|---|---|
| `spike_host` | duckling as it is today: `-DSITTING_DUCK_LANGUAGES=duckdb`, plus a temporary registry hand-off (§3, premise A) | its own CMake project in the sandbox |
| `spike_pack` | one tree-sitter language with native extraction, copied from `languages/<lang>/`, plus the `sitting_duck_module_v1()` descriptor | a second CMake project, built separately |

Use `go` as the pack language. It declares native extraction and has
conformance fixtures. Any language with native extraction and a clean
fixture is a valid alternative.

**Oracle:** the full extension, with the same language compiled in. For each
fixture, `read_ast` output from host + pack must equal the oracle output,
column for column, including `parameters`, `signature_type` and `modifiers`.

## 3. The three premises

### A. A registry home that lives as long as the database

The pack must find the host's registry. It cannot use
`LanguageAdapterRegistry::GetInstance()`, because each extension is its own
shared library with its own statics.

`ObjectCache` is an LRU cache in DuckDB v2.0
(`src/include/duckdb/storage/object_cache.hpp`), so an entry there can be
evicted. Do these steps in order and stop at the first that passes:

1. List the per-database state slots in DuckDB v2.0 that never evict. Search
   `DatabaseInstance`, `DBConfig` and the extension loader for them.
2. If none exists, test whether an `ObjectCache` entry with zero estimated
   memory is ever evicted under memory pressure.
3. Fallback: the host registers a table function, and the pack's `Load` calls
   it through a `Connection` with the descriptor address as a `UBIGINT`. This
   needs no shared state.

**Pass:** the pack registers, then a query under memory pressure
(`SET memory_limit` low, a large scan) still finds the language.

### B. C++ objects cross safely between two extensions

Both extensions are built by the same extension-ci-tools toolchain. Every CPP
extension already relies on this with DuckDB itself. The spike tests it
between two extensions.

1. The pack creates a `LanguageAdapter` subclass and a parsing function with
   its own template instantiation. It returns both through the descriptor.
2. The host calls the adapter's virtual methods and the parsing function, and
   fills an `ASTResult`.
3. The host destroys the adapter through the pack's destroy pointer.

**Pass:** oracle equality on every fixture, and a clean run under valgrind
(no invalid reads, no mismatched frees).

**Negative control (required):** build the pack with a changed layer-3
fingerprint. **Pass:** the host refuses the pack with an error that names
both fingerprints. A spike whose control does not fire is void, not green.

### C. WASM side modules

**Pass:** the same fixtures give oracle equality in duckdb-wasm (`wasm_eh`),
with host and pack loaded as two side modules.

If the WASM toolchain cannot load two side modules that share C++ types,
record the reason. That is a valid result: WASM keeps the batteries-included
composition, as the RFC's risk section already says.

## 4. What each result decides

| A | B | C | next step |
|---|---|---|---|
| pass | pass | pass | Specify the descriptor and layer-3 fingerprint in `spec/abi/module-abi.yaml`, as ABI 2.0.0 or as an optional symbol in a 1.x minor |
| pass | pass | fail | Same as above; WASM packs are out of scope, WASM users take proper |
| fail | any | any | Use the §3.A step 3 fallback, or bring the registry home to DuckDB upstream |
| any | fail | any | Native extraction crosses as a pure-C callback table. This gives up the templated hot loop; measure the cost before deciding |

## 5. Not in scope

- Changes to `core/`, `languages/`, `spec/abi/` or CI.
- Distribution and signing of packs (`053`).
- Platforms other than `linux_amd64` and `wasm_eh`.
- Performance tuning. Record parse time against the oracle, but do not
  optimise.

## 6. Approval

Approve this plan before any code is written. The first concrete step after
approval: create `workspace/sandbox/061-pack-factory/` and get `spike_host`
to build and load with no pack.
