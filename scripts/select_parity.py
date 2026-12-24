#!/usr/bin/env python3
"""Row parity of the specialised ast_select_from against the unguarded macro (#160 phase 2a).

For every selector of a corpus, over one source table:
  - the selector raises            -> counted as "error" (both paths raise at bind time, not compared here);
  - ast_select_from_sql() is empty -> counted as "fallback" (the same macro runs: equal by construction);
  - otherwise                      -> the rows (md5 of the ordered rows) and DESCRIBE of
                                      ast_select_from and ast_select_from_unguarded must be equal.
Exit 1 if any specialised selector differs. Usage:
  python3 scripts/select_parity.py --duckdb build/release/duckdb --db tables.duckdb --source t --corpus test/data/selector_corpus.csv
"""
import argparse
import csv
import json
import queue
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor


def lit(s):
    return "'" + s.replace("'", "''") + "'"


def run(duckdb, db, sql):
    p = subprocess.run([duckdb, "-no-agent", "-unsigned", "-csv", "-noheader", db],
                       input=sql, capture_output=True, text=True, timeout=600)
    return p.returncode, p.stdout.strip(), p.stderr.strip()


ROWS = "SELECT md5(string_agg(CAST(r AS VARCHAR), '|')), count(*) FROM (SELECT * FROM {fn}({src}, {sel})) r;"
DESC = ("SELECT md5(string_agg(column_name || ':' || column_type, ',')) "
        "FROM (DESCRIBE SELECT * FROM {fn}({src}, {sel}));")


def check(args, selector):
    db = args.pool.get()  # loading the extension registers its macros, which writes: one copy per worker
    try:
        return check_on(args, db, selector)
    finally:
        args.pool.put(db)


def check_on(args, db, selector):
    src, sel = lit(args.source), lit(selector)
    rc, out, err = run(args.duckdb, db, f"SELECT ast_select_from_sql({src}, {sel}) = '';")
    if rc != 0 or "Error" in err:
        return {"selector": selector, "kind": "error", "detail": err.splitlines()[0] if err else out}
    if out == "true":
        return {"selector": selector, "kind": "fallback"}
    sides = []
    for fn in ("ast_select_from", "ast_select_from_unguarded"):
        rc, out, err = run(args.duckdb, db,
                           ROWS.format(fn=fn, src=src, sel=sel) + "\n" + DESC.format(fn=fn, src=src, sel=sel))
        if rc != 0 or err:
            return {"selector": selector, "kind": "differs", "detail": f"{fn}: {err}"}
        sides.append(out)
    return {"selector": selector, "kind": "equal" if sides[0] == sides[1] else "differs",
            "detail": "" if sides[0] == sides[1] else f"specialised {sides[0]!r} vs macro {sides[1]!r}"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--duckdb", required=True)
    ap.add_argument("--db", required=True)
    ap.add_argument("--source", required=True)
    ap.add_argument("--corpus", required=True)
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--json")
    args = ap.parse_args()
    with open(args.corpus, newline="", encoding="utf-8") as f:
        selectors = [row[0] for row in list(csv.reader(f))[1:]]
    scratch = tempfile.mkdtemp(prefix="select_parity_")
    args.pool = queue.Queue()
    for i in range(args.jobs):
        copy = f"{scratch}/db{i}.duckdb"
        shutil.copy(args.db, copy)
        args.pool.put(copy)
    with ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda s: check(args, s), selectors))
    shutil.rmtree(scratch)
    counts = {}
    for r in results:
        counts[r["kind"]] = counts.get(r["kind"], 0) + 1
    summary = {"source": args.source, "selectors": len(selectors), **counts}
    print(json.dumps(summary))
    for r in results:
        if r["kind"] == "differs":
            print("DIFFERS", json.dumps(r))
    if args.json:
        with open(args.json, "w") as f:
            json.dump({"summary": summary, "results": results}, f, indent=1)
    sys.exit(1 if counts.get("differs") else 0)


if __name__ == "__main__":
    main()
