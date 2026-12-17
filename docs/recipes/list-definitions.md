# List every class and function in a source tree

Use this to get a map of code that you do not know.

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

mkdir -p web
cat > web/ui.js <<'EOF'
export function render(total) {
  return `Total: ${total}`;
}

const double = (x) => x * 2;
EOF
```

## Query

```sql
SELECT file_path, definition_type, name, start_line, end_line
FROM ast_definitions(['src/*.py', 'web/*.js'])
WHERE definition_type IN ('class', 'function')
ORDER BY file_path, start_line;
```

## Output

```text
┌───────────────┬─────────────────┬───────────┬────────────┬──────────┐
│   file_path   │ definition_type │   name    │ start_line │ end_line │
├───────────────┼─────────────────┼───────────┼────────────┼──────────┤
│ src/report.py │ function        │ report    │ 4          │ 5        │
│ src/report.py │ function        │ main      │ 8          │ 12       │
│ src/shop.py   │ class           │ Cart      │ 4          │ 12       │
│ src/shop.py   │ function        │ __init__  │ 5          │ 6        │
│ src/shop.py   │ function        │ add       │ 8          │ 9        │
│ src/shop.py   │ function        │ total     │ 11         │ 12       │
│ src/shop.py   │ function        │ load_cart │ 15         │ 19       │
│ src/shop.py   │ function        │ old_total │ 22         │ 23       │
│ web/ui.js     │ function        │ render    │ 1          │ 3        │
│ web/ui.js     │ function        │ double    │ 5          │ 5        │
└───────────────┴─────────────────┴───────────┴────────────┴──────────┘
```

## Notes and limits

- One call reads several languages. The file name selects the parser.
- Without the `WHERE` clause, the result also lists variables and parameters.
- The arrow function `double` is listed as a function.

Combines with: `markdown`, to write the list to a file (not tested on this page).

Tested on DuckDB 2.0.1, sitting_duck 1.23.2 (community builds).
