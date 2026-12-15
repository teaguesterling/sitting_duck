# Find functions that nothing calls

Use this to find code that you can remove.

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
SELECT file_path, start_line, name, reason
FROM ast_dead_code('src/*.py')
ORDER BY file_path, start_line;
```

## Output

```text
┌─────────────┬────────────┬───────────┬──────────────────────────────┐
│  file_path  │ start_line │   name    │            reason            │
├─────────────┼────────────┼───────────┼──────────────────────────────┤
│ src/shop.py │ 22         │ old_total │ Never referenced in codebase │
└─────────────┴────────────┴───────────┴──────────────────────────────┘
```

## Notes and limits

- Give all the source files in one pattern. A function that only a file outside the pattern calls is reported as unused.
- The result is a list of candidates. A call by a built string, or a call from outside the files, is not seen (not tested on this page).
- In version 1.23.2, the selector `.func:not(:is-called)` looks at one file at a time. Use `ast_dead_code` for more than one file.

Combines with: `duck_tails`, to see how old a candidate is (not tested on this page).

Tested on DuckDB 2.0.1, sitting_duck 1.23.2 (community builds).
