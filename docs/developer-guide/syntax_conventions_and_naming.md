# C++ Syntax, Code Conventions, and Naming

This guide defines how to name C++ entities, organize includes, and lay out statements. Consistent spelling helps readers distinguish types, operations, and stored values wherever they appear.

## Minimum acceptable standard

- **Scope.** Apply these conventions to new declarations and to the statements you change.
- **Compatibility.** Preserve names that callers depend on, including names used through bindings or serialization. A public rename is an API change.
- **Formatting.** Use the project's formatter settings where available. Review naming, include groups, and braces explicitly when the formatter does not enforce them.

See the [Core C++ Guidelines](core_guidelines.md).

## Naming conventions

| Entity | Convention | Examples |
| --- | --- | --- |
| Source file names | snake_case with `.hpp`/`.cpp` for C++ files and `.h`/`.c` for C files | `file_logger.hpp/.cpp`
| Namespaces | camelCase for each namespace name | `inventory::stockPolicies` |
| Classes, structs, enum types, type aliases, and concepts | PascalCase | `Inventory`, `StockLevel`, `ItemList`, `Sortable` |
| Enumerators | PascalCase within the enum's scope | `StockLevel::OutOfStock` |
| Free and member functions | camelCase at every access level | `removeItems()`, `isEmpty()` |
| Parameters, local variables, and public data members | camelCase | `itemCount`, `remainingItems` |
| Private and protected data members | Prefix the camelCase name with `m_` | `m_itemCount` |
| Named constants | Follow the variable convention for their scope | `defaultTimeoutMs` |
| Template type parameters | PascalCase. Choose a name that describes the type's role, or use `T` for a single general-purpose type | `Predicate`, `ValueType`, `T` |
| C++ filenames | Lowercase, with `.hpp` for headers and `.cpp` for source files | `inventory.hpp`, `inventory.cpp` |

- **Nested namespaces.** Use a shared parent for related groups, such as `inventory::policies` and `inventory::controllers`.
- **Boolean names.** Use predicate-style camelCase that reads naturally in a condition, such as `isEmpty()`, `hasValue`, or `canRemove()`. Keep the member prefix where it applies, as in `m_isLocked`.
- **Related declarations.** Reuse the same domain term. In Qt, use camelCase for properties, slots, and signals. For example, `itemCount` can have a reader named `itemCount()`, a backing member named `m_itemCount`, and a change signal named `itemCountChanged()`.

## Header guards

Use `#pragma once` before includes and declarations in each C++ header.

## Include order

- **Direct dependencies.** Include the headers the file directly depends on.
- **Matching header.** In an implementation file, put its matching header first in the project group so missing dependencies in that header surface early.
- **Group spacing.** Follow the order in the table, omit empty groups, and leave exactly one blank line between groups.
- **After the includes.** In headers and source files, leave exactly two blank lines between the final include group and the next line of code or documentation.
- **Within each group.** Order headers by the length of the path inside the quotes or angle brackets, longest first. The matching header keeps its first position.

| Order | Header group | Example |
| --- | --- | --- |
| 1 | Project-owned headers | `#include "inventory.hpp"` |
| 2 | Framework headers, when applicable | `#include <QObject>` for Qt |
| 3 | C and C++ standard library headers | `#include <chrono>` |
| 4 | Other third-party library headers, operating-system headers, and compiler-specific headers | `#include <gtest/gtest.h>`, `#include <windows.h>`, `#include <intrin.h>` |

In `inventory.cpp`, the matching header leads the first group.

```cpp
#include "inventory.hpp"
#include "stock_level.hpp"

#include <QObject>

#include <chrono>

#include <fmt/format.h>
#include <windows.h>
#include <intrin.h>
```

## Statements and block layout

- Enclose each `if`, `else`, and loop body in braces, including a single statement or early return.
- Place the opening brace on the control-statement line. For an out-of-line function definition, place it on the following line.
- Use four spaces per indentation level and a default line limit of 100 columns. In declarations, attach pointer and reference symbols to the type, as in `Inventory*` and `const Inventory&`.
- Give each variable its own declaration and choose names that remain distinct in nested scopes. Declare locals close to their first use.

```cpp
bool Inventory::canRemove(unsigned int itemCount) const
{
    if (m_isLocked) {
        return false;
    }

    return itemCount <= m_itemCount;
}
```

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Resolving a conflict between a style preference and an existing contract |
| [3. Documentation](documentation.md) | Writing public Doxygen comments and explaining private implementation decisions |
| [4. Variables, initialization, and type conversions](variables_initialization_and_type_conversions.md) | Choosing types, initializers, `auto`, and casts |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Designing or changing names and contracts exposed to callers |
