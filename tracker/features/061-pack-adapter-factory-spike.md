# 061 — Spike: a pack carries native extraction through an adapter factory

**Status:** RAN 2026-12-08. Premises A and B pass. Premise C (WASM) is not
run. Teague approved the plan on 2026-12-08. The spike code lived in a scratch
copy of the repo, outside the tree, and is not merged anywhere. It is recorded
here as `061-pack-adapter-factory-spike.patch`, with its test scripts in
`061-pack-adapter-factory-spike.sql`. Results are in §7.

**Scope source:** `docs/planning/v2-architecture.md`, "Open questions",
decision 1 (Teague, 2026-12-08): packs support native extraction as a
first-class door, even if the module ABI must change.

**Measured on:** sitting_duck `9bea6b2`, DuckDB submodule `8d78114e` (the
`v2.0.1` pin on main), `linux_amd64`, GCC 13.3.0, Release build. Results
re-run on 2026-12-09 from the same build.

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

`ObjectCache` (`src/include/duckdb/storage/object_cache.hpp`) evicts only
entries that report a size. `GetOrCreate` and `Put` put an entry into
`non_evictable_entries` when its `GetEstimatedCacheMemory()` returns an
invalid `optional_idx`. An entry that reports a size, zero included, goes into
the LRU and can be evicted. Do these steps in order and stop at the first that
passes:

1. List the per-database state slots in DuckDB v2.0 that never evict. Search
   `DatabaseInstance`, `DBConfig` and the extension loader for them.
2. If none exists, test whether an `ObjectCache` entry whose
   `GetEstimatedCacheMemory()` returns an invalid `optional_idx` survives
   memory pressure, next to a control entry that reports a size.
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
   The parsing function takes the caller's `ExtractionConfig`, because
   `GetParsingFunction()` has only the legacy peek parameters.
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

Teague approved this plan on 2026-12-08, and the spike ran the same day.

## 7. Results

### How it was built

The patch applies to sitting_duck `9bea6b2`. It adds:

- `core/include/sd_pack_abi.h`: the C descriptor `sd_pack_module_v1`
  (version, fingerprint, language, `create_adapter`, `destroy_adapter`,
  `parse_with_config`) and the host table `sd_pack_host_v1`
  (version, fingerprint, `register_module`).
- `core/sd_pack_host.cpp` and `core/include/sd_pack_host_entry.hpp`: the
  host puts its table in `ObjectCache` under `sitting_duck.pack_host.v1`, in
  an entry whose `GetEstimatedCacheMemory()` returns an invalid
  `optional_idx`. `register_module` checks the version and the fingerprint.
  A test scalar, `sd_spike_cache_probe()`, reports whether the host table and
  a 16 MiB control entry that reports its size are still in the cache.
- `core/language_adapter_registry_init.cpp`: `RegisterPackLanguage` and a
  pack branch in both `ParseContentTemplated` overloads.
- `spike_pack/pack_entry.cpp`: the `go` adapter repackaged as language
  `go_pack`, with `PackParse` calling
  `UnifiedASTBackend::ParseToASTResultTemplated<GoAdapter>`.
- `CMakeLists.txt`: the fingerprint, which is the first 16 hex characters of
  SHA-256 over the `core/include` header hashes, the compiler id and version,
  and `DUCKDB_NORMALIZED_VERSION` (here `b921e5a82e68421a`). Two loadable
  extensions: `spike_pack`, and `spike_pack_bad`, which is the same code with
  the fingerprint `0000badfeed00000` and language `go_bad`.
- `extension_config.cmake`: sitting_duck is not linked into the `duckdb`
  binary, so it loads as a `.duckdb_extension`, as in a real install.

Build: `make release EXT_FLAGS='-DSITTING_DUCK_LANGUAGES="duckdb;go"'`.
Both extensions are built with `EXTENSION_STATIC_BUILD=1`, as distributed
Linux CPP extensions are: each carries its own DuckDB copy, with hidden
visibility and `--exclude-libs`. So a pack cannot reach the host's registry
singleton by symbol, and the hand-off must go through DuckDB.

Corpus: 132 Go files. 37 are the repo's own `.go` files; 95 are from the
Go 1.24.7 standard library (`net/http`, `encoding/json`, `go/parser`). The
valgrind run uses a 12-file subset.

Commands: `build/release/duckdb -unsigned < <script>.sql` for each script in
`061-pack-adapter-factory-spike.sql`.

### Figures

| check | result |
|---|---|
| Oracle, native context | built-in `go` 715,414 rows, `go_pack` 715,414 rows; `EXCEPT ALL` both ways = 0, all columns but `language` |
| Oracle, normalized context | 715,414 rows; `EXCEPT ALL` both ways = 0 |
| Native columns filled by the pack | `parameters` 20,672 rows, `signature_type` 3,688, `modifiers` 1,749 |
| The pack's code runs | gdb breaks in `PackParse` inside `spike_pack`, called from `ParseContentTemplated` in `sitting_duck` |
| valgrind 3.22.0 memcheck, 12 files + `parse_ast` | `ERROR SUMMARY: 0 errors`; definitely, indirectly and possibly lost: 0 bytes |
| Negative control | `LOAD spike_pack_bad` fails: "pack 'go_bad' was built against layer-3 0000badfeed00000, but this sitting_duck is b921e5a82e68421a; rebuild the pack against this release" |
| Pack without host | `LOAD spike_pack` fails: "this pack needs sitting_duck: LOAD sitting_duck first" |
| Memory pressure (`memory_limit` 32 MB, 1 thread) | two queries fail with Out of Memory; after them the probe reads `host_table=present control=evicted`; `go_pack` then parses all 715,414 rows |

### What it decides

| A | B | C |
|---|---|---|
| pass | pass | not run |

The §4 row is "specify the descriptor and layer-3 fingerprint in
`spec/abi/module-abi.yaml`". The WASM row waits on premise C, which needs
`emcc`; it is not installed in the environment that ran the spike.

Findings that change the design:

1. The descriptor needs a parse entry that takes `ExtractionConfig`
   (`parse_with_config`). `read_ast` calls `ParseContentTemplated(…, const
   ExtractionConfig &)`, and `GetParsingFunction()` has only the legacy
   `(peek_size, peek_mode)` parameters.
2. `LanguageAdapterRegistry::GetInstance()` is process-global, but the host
   table is per database. Two databases in one process may collide on pack
   registration. Not tested.
3. The legacy path (`CreateAdapter` plus `GetParsingFunction`) is wired in the
   patch but was not exercised separately.
4. §3.B step 3 was not exercised. The spike host wraps each adapter from
   `create_adapter` in a `unique_ptr<LanguageAdapter>` and frees it with its
   own `delete`. It never calls `destroy_adapter`, so `PackDestroyAdapter`
   did not run. On Linux, with one C runtime, this passes. It is the case
   that `destroy_adapter` exists to prevent on Windows. The implementation
   must free through `destroy_adapter`.
5. The spike descriptor in the patch declares `void *parse_with_config`. The
   spec (`docs/reference/module-abi.md`) declares it as `sd_pack_fn`, because
   ISO C does not allow a function pointer to pass through `void *`. The
   pointer is the same; only its C type differs.
