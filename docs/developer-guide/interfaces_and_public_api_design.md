# C++ Interfaces and Public API Design

Design interfaces so callers can tell what an operation needs, what it guarantees, and how it can fail. Use types to make incorrect calls difficult to express and keep implementation changes behind the public boundary.

## Minimum acceptable standard

- **Visibility.** Make inputs, outputs, dependencies, and ownership visible in the interface.
- **Contracts.** State caller obligations and guarantees that the types cannot express.
- **Compatibility.** Preserve documented behavior and compatibility promises when changing a public interface.

See the [Core C++ Guidelines](core_guidelines.md) and the [interface rules in the C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-interfaces).

## Dependencies and global state

- **Expose dependencies (I.1).** Pass values and dependencies into the function or the object that owns the operation. For example, `exceedsLimit(value, limit)` makes the threshold visible at the call site. When several operations share a threshold, give it to the object at construction.
- **Avoid non-`const` globals (I.2).** Keep mutable state with an owner that controls its lifetime and access. Pass the state explicitly so callers and tests can see which state an operation uses.
- **Keep global initialization simple (I.22).** Prefer constant initialization for global objects, including read-only ones. Load configuration, open resources, and construct interdependent services during explicit startup so initialization order and failure handling are visible.

## Types and parameters

- **Choose types that express meaning (I.4).** Use `std::chrono::milliseconds` for a millisecond duration, a scoped enum for a closed set of choices, and distinct types for values with different roles. Express mutability and optionality in the signature.
- **Keep argument lists short (I.23).** Split operations with separate responsibilities. Group parameters into a named type when they describe one concept, such as a rectangle's origin and size or an operation's options.
- **Make argument order hard to confuse (I.24).** When swapping adjacent arguments changes behavior and both orders would compile, give the roles distinct types or use a parameter object with named fields. Parameter names alone are invisible at a positional call site.

    ```cpp
    #include <filesystem>

    struct SourcePath
    {
        std::filesystem::path value;
    };

    struct DestinationPath
    {
        std::filesystem::path value;
    };

    void copyFile(const SourcePath& source, const DestinationPath& destination);

    void copyReport()
    {
        copyFile(SourcePath { "draft.txt" }, DestinationPath { "published.txt" });
    }
    ```

### Ownership and arrays

- **Express ownership transfer in the type (I.11).** Never transfer ownership through `T*` or `T&`.
- **Keep an array's extent with its elements (I.13).** A parameter written as `T values[10]` is adjusted to a pointer and loses the bound.

| Intent | Interface type |
| --- | --- |
| Return an owned result | Return a value where practical. |
| Transfer exclusive ownership | Pass or return `std::unique_ptr<T>` by value. |
| Participate in shared ownership | Use `std::shared_ptr<T>`. |
| Borrow an object | Use a pointer or reference. Document nullability and lifetime requirements where needed. |
| Read a contiguous sequence | Use `std::span<const T>` to carry its extent. Keep the elements alive during use and check indices before indexing. |
| Modify elements in a contiguous sequence | Use `std::span<T>` with the same lifetime and bounds requirements. |

## Contracts and failures

- **State preconditions (I.5).** Document what must be true before the call, including valid ranges, object state, or lifetime requirements. Put the obligation where callers can see it and use `\pre` when writing Doxygen.
- **Prefer assertions for checkable preconditions (I.6).**
  - Put checks near the start of the operation and keep them free of side effects.
  - Use a project contract facility such as `Expects()` when available, or `assert` for internal programmer errors.
  - Validate external input and handle recoverable errors in all builds. `NDEBUG` can disable `assert`.
- **State postconditions (I.7).** Document what the caller can rely on after successful completion, including the result, state changes, or observable effects. State any guarantees on failure separately.
- **Throw when a required task cannot be completed (I.10).**
  - In an exception-enabled interface, throw when an operation cannot fulfill its contract, such as when a required file cannot be opened. Document when the exception can reach callers and what state they can rely on afterward.
  - Represent ordinary outcomes such as an absent lookup result with a return value.
  - Use an explicit error result at boundaries where exceptions cannot propagate.

```cpp
#include <algorithm>
#include <cassert>

/*!
 * \brief Limits a value to the range starting at zero.
 * \pre upperBound is nonnegative.
 * \post The returned value is in [0, upperBound].
 */
int boundValue(int value, int upperBound)
{
    assert(upperBound >= 0);
    return std::clamp(value, 0, upperBound);
}
```

## Template interfaces

- **Constrain parameters with concepts (I.9).** Use a standard concept when it fits, or name a custom concept when the name clarifies the requirements.
- **Document semantic requirements.** State what the compiler cannot check, such as the consistency of an ordering relation.

```cpp
#include <concepts>
#include <ostream>

template <typename T>
concept StreamWritable = requires(std::ostream& output, const T& value) {
    { output << value } -> std::same_as<std::ostream&>;
};

template <StreamWritable T>
void writeValue(std::ostream& output, const T& value)
{
    output << value;
}
```

## Polymorphism and binary compatibility

- **Prefer stateless abstract interfaces (I.25).** When clients need runtime polymorphism across a class hierarchy, expose an abstract base with pure virtual operations and no instance data. Use a public virtual destructor when callers can destroy derived objects through the base.
- **Consider Pimpl for a stable library ABI (I.27).**
  - Put private data in an implementation object defined in the `.cpp` file. Hold it through an owning pointer in the public class.
  - With `std::unique_ptr`, define the public class's destructor out of line where the implementation type is complete.
  - Weigh layout stability against indirection and usually an allocation. Public signatures and the supported platform and toolchain ABI still govern binary compatibility.
- **Encapsulate necessary rule violations (I.30).** Keep unavoidable legacy or low-level operations inside the smallest implementation boundary and document why the exception is needed. For example, a private adapter can immediately wrap an owning C handle in an RAII type with the matching release function. The public interface then expresses ownership through the wrapper's type.

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Balancing correctness, lifetime safety, and compatibility |
| [3. Documentation](documentation.md) | Writing caller-facing contracts and documenting failures |
| [4. Variables, initialization, and type conversions](variables_initialization_and_type_conversions.md) | Choosing value types, expressing mutability, and controlling conversions |
| [6. Functions and lambdas](functions_and_lambdas.md) | Designing callables and choosing parameter and return semantics |
| [7. Classes, types, and enumerations](classes_types_and_enumerations.md) | Designing class invariants, value types, and inheritance |
| [8. Resource management](resource_management.md) | Managing ownership, borrowing, and resource cleanup |
