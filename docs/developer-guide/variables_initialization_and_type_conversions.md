# C++ Variables, Initialization, and Type Conversions

Declare variables where their purpose is clear. Use their types and initializers to show which values they can represent, whether they can change, and when they borrow or own data.

## Minimum acceptable standard

- **Initialization.** Initialize each variable when you define it, using a value that is valid for its intended use. Never have uninitialized variables
- **Small scope.** Keep local scope small and declare when needed (Push local variables down in the code)
- **Conversions.** make meaningful conversions visible and easy to spot
- **Narrowing.** Check that values can be represented before narrowing them.

See the [Core C++ Guidelines](core_guidelines.md).

## Variable declarations

- **Declare at use.** Declare a local variable close to its first use, where the information needed to initialize it is available. If only one branch needs the variable, declare it in that branch.
- **One variable per statement.** Declare one variable per statement. Use a structured binding when the names describe parts of a single result.
- **Watch for shadowing.** Avoid shadowing names from an enclosing scope. Choose names that distinguish the values by their role.

## Initialization

| Form | When to use it |
| --- | --- |
| Braces, `T value { ... }` | Scalars, aggregates, container elements, and arguments that directly give the value, as in `std::string title { "Summary" }`. Use empty braces when the resulting default or empty state is valid. |
| Parentheses, `T value(...)` | Constructor instructions or configuration, such as a container's size and fill value, or a mutex passed to a lock. |
| Equals, `auto value = expression` | Function and factory results when type deduction makes the declaration clearer. |

- **Narrowing.** Braces reject narrowing conversions in list initialization.
- **Overload selection.** Braces can select an initializer-list overload. The following vectors contain different elements because they use different constructors. See the [C++ rules for list initialization](https://eel.is/c++draft/dcl.init.list).

```cpp
const std::vector<int> explicitValues { 10, 2 }; // Two elements: 10 and 2.
const std::vector<int> repeatedValues(10, 2);    // Ten elements, each equal to 2.
const std::string divider(50, '-');
```

- **Designated initializers.** Use them to show which values initialize which aggregate members. Write the designators in declaration order.
- **Empty initialization.** Use `Options options {};` to initialize an object with an empty initializer. The spelling `Options options();` declares a function.

```cpp
struct PageSize
{
    int width;
    int height;
};

const PageSize pageSize {
    .width = 210,
    .height = 297,
};
```

## Type deduction

| Form | When to use it |
| --- | --- |
| `auto` | When the initializer shows the type or ownership, as with `std::make_unique<Widget>()` or a named cast. Also use it when the exact spelling adds little information, as with iterators, lambdas, structured bindings, range-loop variables, and views. |
| Explicit variable type | For scalars, especially when signedness, width, or precision matters. Also spell out a domain type, intended conversion, or ownership relationship that the initializer would otherwise hide. |
| Explicit return type | For getters and public functions whose return type is part of their contract. |
| `const auto&` | To borrow for observation when the object will remain alive for the duration of the borrow. |
| `auto&` | To borrow for mutation under the same lifetime requirement. |

Plain `auto` declares a value even when the initializer returns a reference.

```cpp
const auto timeout = std::chrono::seconds { 5 };
const auto report = std::make_unique<Report>(); // Ownership is visible in the factory.
const auto& settings = report->settings();     // Borrow settings from the report.
```

### Views and proxy values

A value deduced with `auto` can still refer to another object's storage.

| Deduced value | What it refers to | Independent copy |
| --- | --- | --- |
| `std::string_view` | Characters owned elsewhere. | Construct a `std::string`. |
| Proxy from indexing a mutable `std::vector<bool>` | The underlying element, which assignment through the proxy can change. | Initialize a `bool`. |

Keep the source alive and avoid operations that invalidate the view or proxy while it is in use. See the [string view](https://eel.is/c++draft/string.view) and [vector proxy](https://eel.is/c++draft/vector.bool) specifications.

```cpp
const std::string label { "Draft report" };
const auto prefix = std::string_view { label }.substr(0, 5);
const std::string prefixCopy { prefix };

std::vector<bool> flags { true };
auto firstFlag = flags[0];
const bool wasEnabled { flags[0] };
firstFlag = false; // Writes to flags[0]. The snapshot remains true.
```

## Constness

- Use `const` for local variables whose values stay fixed after initialization. Keep mutable state local and avoid mutable global variables.
- Use `const auto&` for read-only access to existing nontrivial objects when a copy serves no purpose. The same applies to range loops and structured bindings over existing data.
- Mark read-only member functions, including getters, `const`.
- Use `const T*` to prevent mutation through a pointer and `T* const` to prevent reseating it. Combine the two as `const T* const` when both restrictions apply.

### Constness and initialization timing

| Specifier | When to use it |
| --- | --- |
| `const` | The object is read-only after initialization. The initializer may depend on runtime data. |
| `constexpr` | The variable is a compile-time constant. Its initializer must satisfy constant-expression requirements, and the variable is implicitly `const`. |
| `constinit` | A variable with static or thread storage duration must be initialized during static initialization. The variable can still be mutable. See the [C++ rules for constinit](https://eel.is/c++draft/dcl.constinit). |

```cpp
#include <atomic>

constexpr unsigned int firstTicket { 1 };

unsigned int nextTicket()
{
    static constinit std::atomic<unsigned int> sequence { firstTicket };
    const unsigned int ticket { sequence.fetch_add(1) };
    return ticket;
}
```

## Type conversions and casts

- **Implicit conversions.** Use them when they preserve the intended meaning and are clear at the call site.
- **Converting constructors and conversion operators.** Declare them `explicit` by default. Allow implicit conversion when it is a deliberate part of the type's interface.
- **Cast syntax.** Avoid C-style casts and function-style casts that obscure the conversion. Use direct initialization to construct values and named casts to make conversions visible.

| Cast | When to use it |
| --- | --- |
| `static_cast` | An explicit numeric or enum conversion, or a class hierarchy conversion whose validity is already established. For a downcast, the code must guarantee the object's dynamic type. |
| `dynamic_cast` | A checked downcast or cross-cast in a polymorphic hierarchy. Handle `nullptr` for pointer casts and account for `std::bad_cast` when casting to a reference. See the [C++ rules for dynamic casts](https://eel.is/c++draft/expr.dynamic.cast). |
| `reinterpret_cast` | A low-level conversion required by a documented representation or platform contract. Verify the applicable alignment, lifetime, and permitted access before using the result. |
| `qobject_cast` | In Qt code, a checked cast to an eligible `QObject` subclass. Handle a null result. See the [Qt cast documentation](https://doc.qt.io/qt-6/qobject.html#qobject_cast). |

A numeric cast performs the conversion without checking that the input fits.

- **Integer narrowing.** Check range and signedness before the cast. Use `std::in_range` to check integer representability. See the [C++ integer comparison utilities](https://eel.is/c++draft/utility.intcmp).
- **Integer-to-enum conversions.** Also check whether the value is allowed by the API or data format.

```cpp
#include <cstdint>
#include <optional>
#include <utility>

constexpr std::optional<std::uint16_t> toEncodedLength(std::int64_t length)
{
    if (!std::in_range<std::uint16_t>(length)) {
        return std::nullopt;
    }

    return static_cast<std::uint16_t>(length);
}
```

### Arithmetic before conversion

- **Check the operand types.** They determine how built-in arithmetic is evaluated. A wider destination or a cast around the result applies after the operation. For example, `50'000 * 50'000` has undefined behavior when evaluated as signed 32-bit arithmetic.
- **Widen before computing.** Widen an operand before the operation if the wider type can represent every possible result. Otherwise, check the bounds before computing.

See the [usual arithmetic conversions](https://eel.is/c++draft/expr.arith.conv) and [expression rules](https://eel.is/c++draft/expr.pre).

```cpp
#include <cstdint>

constexpr std::int64_t multiply(std::int32_t left, std::int32_t right)
{
    return static_cast<std::int64_t>(left) * right;
}

static_assert(multiply(50'000, 50'000) == 2'500'000'000);
```

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Choosing types and initialization that express intent and preserve invariants |
| [2. Syntax, code conventions, and naming](syntax_conventions_and_naming.md) | Naming variables and formatting declarations |
| [3. Documentation](documentation.md) | Explaining units, lifetime requirements, or conversion failures in a contract |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Designing explicit conversions and choosing public parameter and return types |
| [7. Classes, types, and enumerations](classes_types_and_enumerations.md) | Establishing member defaults, constructor invariants, and enum domains |
| [10. Safety and defensive programming](safety_and_defensive_programming.md) | Validating external values before conversion |
