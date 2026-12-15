# Measure the complexity of the files that change most often

Use this to choose what to simplify or test first.

## Install

```sql
INSTALL sitting_duck FROM community;
LOAD sitting_duck;
INSTALL duck_tails FROM community;
LOAD duck_tails;
```

## Make the input

```bash
git init -q -b main .
git config user.name Ana && git config user.email ana@example.com
save() { git add -A && GIT_AUTHOR_DATE="$1T12:00:00Z" GIT_COMMITTER_DATE="$1T12:00:00Z" git commit -qm "$2"; }
mkdir src
printf 'def price(x):\n    return x\n' > src/price.py
printf 'def name(x):\n    return x\n' > src/name.py
save 2026-01-05 "start"
printf 'def price(x, sale):\n    if sale:\n        return x * 0.9\n    return x\n' > src/price.py
save 2026-02-10 "sale prices"
printf 'def price(x, sale, items):\n    total = 0\n    for i in items:\n        if sale and i > 1:\n            total += x * 0.9\n        elif i:\n            total += x\n    return total\n' > src/price.py
save 2026-03-02 "bulk prices"
```

## Query

```sql
WITH changes AS (
  SELECT d.file_path, count(*) AS commits
  FROM git_log('.') l, LATERAL git_diff_tree_each(l.repo_path, l.commit_hash || '~1', l.commit_hash) d
  WHERE l.parent_count = 1
  GROUP BY d.file_path
)
SELECT m.file_path, m.name, c.commits, m.cyclomatic, c.commits * m.cyclomatic AS score
FROM ast_function_metrics('src/*.py') m
JOIN changes c USING (file_path)
ORDER BY score DESC, m.file_path;
```

## Output

```text
┌──────────────┬───────┬─────────┬────────────┬───────┐
│  file_path   │ name  │ commits │ cyclomatic │ score │
├──────────────┼───────┼─────────┼────────────┼───────┤
│ src/price.py │ price │ 2       │ 4          │ 8     │
└──────────────┴───────┴─────────┴────────────┴───────┘
```

## Notes and limits

- Run the query from the top folder of the repository, so that the paths of the two tables match.
- `score` is only a ranking: commits multiplied by cyclomatic complexity.
- The first commit and merge commits are not counted.
- A file that changed only in the first commit does not appear, such as `src/name.py` here.

Combines with: `duck_tails`, which gives the commit history.

Tested on DuckDB 2.0.1, sitting_duck 1.23.2, duck_tails 1.9.0 (community builds).
