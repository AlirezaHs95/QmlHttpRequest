# C++ Classes, Types, and Enumerations

Use types to represent domain concepts and establish valid object states. Choose class boundaries, copy and move behavior, and enum representations so callers can tell which operations and values are valid.

## Minimum acceptable standard

- **Invariants** Establish class invariants during construction and preserve them across public operations, including failure paths.
- **Copy and Move meaning.** Define what copying and moving mean for the type.
- **Struct.** Use struct for packing related, public-only variables
- **Scoped enums.** Use scoped enums for named choices and validate values received from outside the program.

See the [Core C++ Guidelines](core_guidelines.md).

## Classes and structs

| Situation | Use | Why |
| --- | --- | --- |
| Changing one field can invalidate another. | `class` with private state | Public operations can enforce the invariant. |
| The fields of a simple record can vary independently. | `struct` | Callers can access the fields directly. |
| An existing type needs a clearer name. | Type alias | The new name has the same type and accepts the same values. |
| Values with different roles must be kept separate. | Distinct types | The compiler can reject a value used in the wrong role. |

- **Avoid unnecessary classes.** Use a class when it protects an invariant, manages a resource's lifetime, coordinates state across dependent calls, provides needed polymorphism, or satisfies a framework requirement. Prefer free functions for stateless operations and plain `struct` types for records with independent fields. Pass arguments directly when they are needed for a single call.
- **Keep the member interface small.** Use a member function when the operation needs direct access to the representation or must be a member. Use a free function for operations that work through the public interface.
- **Method placement.** Declare methods inside the class and define their bodies outside it. Put inline definitions after the class in the same header and non-inline definitions in the corresponding `.cpp` file. For templates that callers instantiate, keep the out-of-class definitions visible in the header.
- **Keep read-only getters explicit.** Specify the return type and mark the getter `const`. Mark simple header-defined getters `inline`.

See the [public API guide on types and parameters](interfaces_and_public_api_design.md#types-and-parameters).

## Construction and invariants

- **Direct initialization.** Initialize members in the constructor's initializer list. Use an in-class initializer when the same default applies across constructors.
- **Initialization order.** C++ initializes non-static data members in declaration order. Declare dependencies first and write constructor initializers in the same order. See the [C++ initialization rules](https://eel.is/c++draft/class.base.init).
- **Invariant checks.** Document non-obvious invariants on the class. Report failed construction through the interface's error policy. Use assertions to check programmer assumptions and validate external input in every build.
- **Virtual calls.** Avoid calling virtual functions on an object from its constructor or destructor, including through a helper. Dispatch uses the class whose constructor or destructor is running. Run work that needs derived behavior after construction or before destruction. See the [C++ construction and destruction rules](https://eel.is/c++draft/class.cdtor).

This type establishes the ordering of its bounds when constructed. Its members support ordinary value semantics, so it needs no custom copy, move, or destruction logic.

In `closed_interval.hpp`, the class declaration is followed by the inline definitions.

```cpp
/*!
 * \brief Represents an interval that includes both endpoints.
 * \invariant The lower endpoint is less than or equal to the upper endpoint.
 */
class ClosedInterval
{
public:
    /*!
     * \brief Constructs an interval from its inclusive endpoints.
     * \throws std::invalid_argument if lower is greater than upper.
     */
    ClosedInterval(int lower, int upper);

    int lower() const noexcept;
    int upper() const noexcept;

private:
    int m_lower;
    int m_upper;
};

inline int ClosedInterval::lower() const noexcept
{
    return m_lower;
}

inline int ClosedInterval::upper() const noexcept
{
    return m_upper;
}

inline bool contains(const ClosedInterval& interval, int value) noexcept
{
    return interval.lower() <= value && value <= interval.upper();
}
```

In `closed_interval.cpp`, the constructor validates the bounds.

```cpp
#include "closed_interval.hpp"

#include <stdexcept>


ClosedInterval::ClosedInterval(int lower, int upper)
    : m_lower { lower }
    , m_upper { upper }
{
    if (lower > upper) {
        throw std::invalid_argument("lower endpoint exceeds upper endpoint");
    }
}
```

## Copying, moving, and destruction

| Guideline | What to do |
| --- | --- |
| Rule of zero | Prefer member types that already provide the desired ownership and value semantics. Let the compiler generate copy, move, and destruction behavior when the resulting operations preserve the type's contract. |
| Rule of three | If a type needs a custom destructor, copy constructor, or copy assignment operator, review all three together. A type that cannot be copied safely should delete its copy operations. |
| Rule of five | For a type with custom ownership or special member behavior, review the move constructor and move assignment operator as well. Default, delete, or implement each of the five operations according to the contract. |

- **Check implicit moves after declaring special members.** A user-declared destructor, copy constructor, or copy assignment operator suppresses implicit move operations, even with `= default`.
- **Review moves when adding a destructor.** Common cases include a virtual destructor for a base class and an out-of-line destructor for a class with a `std::unique_ptr` to a forward-declared implementation.
- **Check invariants after a move.** Defaulted moves must preserve any guarantees that depend on multiple members, including guarantees about the moved-from object.

See the [C++ Core Guidelines on default operations](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#Rc-zero).

## Class templates

| Situation | Use |
| --- | --- |
| The operation supports one domain type. | A concrete type. |
| The abstraction applies to multiple types. | A template constrained by the capabilities it needs. |
| The constraint names a recognizable capability or is shared across declarations. | A standard or named custom concept. |
| A short constraint applies in one place. | A local `requires` clause. |

Document semantic requirements that the compiler cannot check. See the [public API guide on templates](interfaces_and_public_api_design.md#template-interfaces).

## Enumerations

- **Scope and naming.** Use `enum class` and name the enum type and its enumerators in PascalCase. Keep values typed as the enum through ordinary program logic.
- **Representation.** Prefer an explicit underlying type. The scoped default of `int` is suitable for ordinary named choices. For a file format or binary interface, choose the width and signedness required by the contract and assign any external numeric codes explicitly. See the [C++ enumeration rules](https://eel.is/c++draft/dcl.enum).
- **Encoding.** Convert to the underlying type at a boundary that needs the number. Use `std::to_underlying` from `<utility>` in C++23. In C++20, use a small constrained helper if the conversion is repeated. See the [`std::to_underlying` reference](https://en.cppreference.com/cpp/utility/to_underlying).
- **Decoding.** Check wider inputs before narrowing and confirm that the format accepts the code. An integer can fit the underlying type without naming an allowed enumerator.
- **Switch coverage.** List every enumerator in an exhaustive switch, grouping cases that share behavior. Omit `default` so compiler warnings can flag newly added enumerators. Use `default` when the interface deliberately defines fallback behavior for a partial selection.

The decoder rejects unknown byte codes. The name lookup handles unnamed values after the switch, leaving the compiler able to warn about a missing case when a new enumerator is added.

```cpp
#include <string_view>
#include <type_traits>
#include <optional>
#include <cstdint>


enum class RecordKind : std::uint8_t {
    Item = 1,
    Group = 2,
};

template <typename Enum>
    requires std::is_enum_v<Enum>
constexpr std::underlying_type_t<Enum> toUnderlying(Enum value) noexcept
{
    return static_cast<std::underlying_type_t<Enum>>(value);
}

constexpr std::optional<RecordKind> decodeRecordKind(std::uint8_t code)
{
    switch (code) {
    case toUnderlying(RecordKind::Item):
        return RecordKind::Item;
    case toUnderlying(RecordKind::Group):
        return RecordKind::Group;
    default:
        return std::nullopt;
    }
}

constexpr std::string_view recordKindName(RecordKind kind) noexcept
{
    switch (kind) {
    case RecordKind::Item:
        return "Item";
    case RecordKind::Group:
        return "Group";
    }

    return "Unknown";
}
```

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Establishing invariants and choosing a simple type design |
| [3. Documentation](documentation.md) | Documenting class invariants and constructor failures |
| [4. Variables, initialization, and type conversions](variables_initialization_and_type_conversions.md) | Initializing members and checking representability before conversion |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Designing strong types, abstract interfaces, and stable library boundaries |
| [6. Functions and lambdas](functions_and_lambdas.md) | Choosing free or member functions and explicit return types |
| [8. Resource management](resource_management.md) | Choosing ownership types and cleanup behavior |
| [10. Safety and defensive programming](safety_and_defensive_programming.md) | Validating external values and preserving valid state on failure |
