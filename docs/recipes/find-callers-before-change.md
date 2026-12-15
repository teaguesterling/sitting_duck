# Find who calls a function before you change it

Use this before you change the arguments or the result of a function.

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
SELECT file_path, caller, call_line, callee
FROM ast_callers('src/*.py')
WHERE callee IN ('total', 'load_cart', 'add')
ORDER BY callee, file_path, call_line;
```

## Output

```text
┌───────────────┬───────────┬───────────┬───────────┐
│   file_path   │  caller   │ call_line │  callee   │
├───────────────┼───────────┼───────────┼───────────┤
│ src/shop.py   │ load_cart │ 18        │ add       │
│ src/report.py │ report    │ 5         │ load_cart │
│ src/report.py │ report    │ 5         │ total     │
└───────────────┴───────────┴───────────┴───────────┘
```

## Notes and limits

- `ast_callers` matches by name. A method call such as `cart.add(...)` matches every function named `add`.
- In version 1.23.2, `ast_find_references` did not report calls from other files in the test for this page. Use `ast_callers` across files.

Combines with: `duck_tails`, to see when each caller last changed (not tested on this page).

Tested on DuckDB 2.0.1, sitting_duck 1.23.2 (community builds).
