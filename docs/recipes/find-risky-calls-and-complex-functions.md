# Find the calls to risky functions and the most complex functions

Use this for a quick code review of a source tree.

## Install

```sql
INSTALL sitting_duck FROM community;
LOAD sitting_duck;
```

## Make the input

```bash
mkdir -p src
cat > src/app.py <<'EOF'
def load(path):
    return open(path).read()

def parse(text):
    return eval(text)

def main():
    print(parse(load("x.cfg")))
EOF
cat > src/util.py <<'EOF'
from app import parse

def check(s):
    if s:
        for c in s:
            if c:
                return parse(c)
EOF
```

## Query

```sql
SELECT file_path, caller, call_line, callee
FROM ast_callers('src/*.py')
WHERE callee IN ('eval', 'exec', 'open')
ORDER BY file_path, call_line;

SELECT name, file_path, lines, cyclomatic
FROM ast_function_metrics('src/*.py')
ORDER BY cyclomatic DESC, name
LIMIT 3;
```

## Output

```text
┌────────────┬────────┬───────────┬────────┐
│ file_path  │ caller │ call_line │ callee │
├────────────┼────────┼───────────┼────────┤
│ src/app.py │ load   │ 2         │ open   │
│ src/app.py │ parse  │ 5         │ eval   │
└────────────┴────────┴───────────┴────────┘
┌───────┬─────────────┬───────┬────────────┐
│ name  │  file_path  │ lines │ cyclomatic │
├───────┼─────────────┼───────┼────────────┤
│ check │ src/util.py │ 5     │ 4          │
│ load  │ src/app.py  │ 2     │ 1          │
│ main  │ src/app.py  │ 2     │ 1          │
└───────┴─────────────┴───────┴────────────┘
```

## Notes and limits

- `ast_callers` matches a call by its name. It does not resolve types: `model.eval()` also matches `eval`.
- A call through another name (`g = eval; g("1")`) is reported as `g`.

Combines with: `duck_tails`, to measure only the files that change often (see [complexity of changed files](complexity-of-changed-files.md)).

Tested on DuckDB 2.0.1, sitting_duck 1.23.2 (community builds).
