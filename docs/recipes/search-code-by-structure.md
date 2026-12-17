# Search code by structure with a CSS selector

Use this when a text search cannot say what you mean, such as "a function that contains a loop".

## Install

```sql
INSTALL sitting_duck FROM community;
LOAD sitting_duck;
```

## Make the input

```bash
mkdir -p src
cat > src/shop.py <<'EOF'
import json


class Cart:
    def __init__(self):
        self.items = []

    def add(self, price, qty=1):
        self.items.append((price, qty))

    def total(self):
        return round(sum(p * q for p, q in self.items), 2)


def load_cart(path):
    cart = Cart()
    for row in json.load(open(path)):
        cart.add(row["price"], row["qty"])
    return cart


def old_total(items):
    return sum(items)
EOF
cat > src/report.py <<'EOF'
from shop import load_cart


def report(path):
    return f"total: {load_cart(path).total()}"


def main():
    try:
        print(report("cart.json"))
    except:
        pass


main()
EOF
```

## Query

```sql
-- Functions that contain a loop
SELECT file_path, start_line, name
FROM ast_select('src/*.py', '.func:has(.loop)')
ORDER BY file_path, start_line;

-- Methods of a class
SELECT file_path, start_line, name
FROM ast_select('src/*.py', '.class .func')
ORDER BY file_path, start_line;

-- "except" blocks, with their text
SELECT file_path, start_line, replace(peek, chr(10), ' ') AS code
FROM ast_select('src/*.py', 'except_clause', peek := 'full')
ORDER BY file_path, start_line;
```

## Output

```text
┌─────────────┬────────────┬───────────┐
│  file_path  │ start_line │   name    │
├─────────────┼────────────┼───────────┤
│ src/shop.py │ 11         │ total     │
│ src/shop.py │ 15         │ load_cart │
└─────────────┴────────────┴───────────┘
┌─────────────┬────────────┬──────────┐
│  file_path  │ start_line │   name   │
├─────────────┼────────────┼──────────┤
│ src/shop.py │ 5          │ __init__ │
│ src/shop.py │ 8          │ add      │
│ src/shop.py │ 11         │ total    │
└─────────────┴────────────┴──────────┘
┌───────────────┬────────────┬──────────────────────┐
│   file_path   │ start_line │         code         │
├───────────────┼────────────┼──────────────────────┤
│ src/report.py │ 11         │ except:         pass │
└───────────────┴────────────┴──────────────────────┘
```

## Notes and limits

- `.func`, `.class`, `.loop` and `.call` select by meaning, not by the node name of one grammar (tested on Python). `except_clause` is the node name of the Python grammar.
- `:has(X)` keeps a node that contains `X`. A space (`.class .func`) selects `.func` inside `.class`.
- Pass `peek := 'full'` to get the whole source text of a node.

Combines with: `duck_tails`, to search the files of an old commit (not tested on this page).

Tested on DuckDB 2.0.1, sitting_duck 1.23.2 (community builds).
