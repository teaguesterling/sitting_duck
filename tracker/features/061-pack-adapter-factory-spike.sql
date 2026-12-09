-- tracker 061: the spike's test scripts, run from the root of the spike tree
-- (sitting_duck at 9bea6b2 with 061-pack-adapter-factory-spike.patch applied).
-- corpus/ holds the 132 Go files listed in 061 §7; vg/ holds the 12-file valgrind subset.

-- ===== oracle.sql =====
LOAD 'build/release/extension/sitting_duck/sitting_duck.duckdb_extension';
LOAD 'build/release/extension/sitting_duck/spike_pack.duckdb_extension';
.mode line
CREATE TABLE ctx AS SELECT unnest(['native','normalized','none']) AS c;
-- one table per (context, side); compare everything except the language column
CREATE TABLE a_native AS SELECT * EXCLUDE (language) FROM read_ast('corpus/*.go', language:='go');
CREATE TABLE b_native AS SELECT * EXCLUDE (language) FROM read_ast('corpus/*.go', language:='go_pack');
CREATE TABLE a_norm AS SELECT * EXCLUDE (language) FROM read_ast('corpus/*.go', language:='go', context:='normalized');
CREATE TABLE b_norm AS SELECT * EXCLUDE (language) FROM read_ast('corpus/*.go', language:='go_pack', context:='normalized');
SELECT (SELECT count(*) FROM a_native) AS rows_builtin_native,
       (SELECT count(*) FROM b_native) AS rows_pack_native,
       (SELECT count(*) FROM (FROM a_native EXCEPT ALL FROM b_native)) AS only_builtin_native,
       (SELECT count(*) FROM (FROM b_native EXCEPT ALL FROM a_native)) AS only_pack_native,
       (SELECT count(*) FROM a_norm) AS rows_builtin_norm,
       (SELECT count(*) FROM (FROM a_norm EXCEPT ALL FROM b_norm)) AS only_builtin_norm,
       (SELECT count(*) FROM (FROM b_norm EXCEPT ALL FROM a_norm)) AS only_pack_norm,
       (SELECT count(DISTINCT file_path) FROM b_native) AS files,
       (SELECT count(*) FROM b_native WHERE parameters IS NOT NULL AND len(parameters) > 0) AS pack_rows_with_parameters,
       (SELECT count(*) FROM b_native WHERE signature_type IS NOT NULL AND signature_type <> '') AS pack_rows_with_signature_type,
       (SELECT count(*) FROM b_native WHERE modifiers IS NOT NULL AND len(modifiers) > 0) AS pack_rows_with_modifiers;
DESCRIBE a_native;

-- ===== negative.sql =====
LOAD 'build/release/extension/sitting_duck/sitting_duck.duckdb_extension';
LOAD 'build/release/extension/sitting_duck/spike_pack_bad.duckdb_extension';
SELECT count(*) FROM read_ast('corpus/*.go', language:='go_bad');

-- ===== nohost.sql =====
LOAD 'build/release/extension/sitting_duck/spike_pack.duckdb_extension';

-- ===== lowmem.sql =====
LOAD 'build/release/extension/sitting_duck/sitting_duck.duckdb_extension';
SELECT sd_spike_cache_probe() AS before_pressure;
SET memory_limit='32MB';
SET threads=1;
-- push the object cache: load lots of data through parquet/csv readers and big sorts
CREATE TABLE junk AS SELECT range AS i, repeat('x', 200) AS s FROM range(400000);
SELECT count(*) FROM (SELECT * FROM junk ORDER BY s DESC, i);
CREATE TABLE junk2 AS SELECT * FROM junk ORDER BY random();
DROP TABLE junk; DROP TABLE junk2;
SELECT sd_spike_cache_probe() AS after_pressure;
LOAD 'build/release/extension/sitting_duck/spike_pack.duckdb_extension';
SELECT count(*) AS pack_rows_after_pressure FROM read_ast('corpus/*.go', language:='go_pack');

-- ===== valgrind.sql =====
LOAD 'build/release/extension/sitting_duck/sitting_duck.duckdb_extension';
LOAD 'build/release/extension/sitting_duck/spike_pack.duckdb_extension';
SELECT count(*) FROM read_ast('vg/*.go', language:='go_pack');
SELECT count(*) FROM parse_ast('func f(a int) error { return nil }', 'go_pack');
