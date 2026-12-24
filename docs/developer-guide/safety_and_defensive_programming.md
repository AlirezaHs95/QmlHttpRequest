# C++ Safety and Defensive Programming

Design code so invalid input, failed operations, and unexpected state cannot silently produce an invalid object or an unsafe access. Establish which conditions the type system enforces, which checks need to run in production, and what callers can rely on after failure.

## Minimum acceptable standard

- **Validate at the boundary.** Check external values before indexing, narrowing, allocating, or changing state. Keep those checks active in every build.
- **Preserve invariants.** Initialize objects before use and define what remains valid after failure or cancellation.
- **Check bounds and lifetimes.** Every access must refer to a live object or valid element. A pointer, iterator, or view needs a lifetime guarantee as well as a valid address or position.
- **Check arithmetic before computing.** Verify that operands and intermediate results stay within the intended domain.
- **Expose failures.** Make rejected inputs, failed operations, and partial effects visible through the interface's documented error policy.

See the [Core C++ Guidelines](core_guidelines.md) and the [upstream C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines), especially the type, bounds, and lifetime profiles and their rules on expressions and error handling.

## Validate inputs at the boundary

Apply the format's syntactic rules and the application's semantic constraints before handing data to code that assumes both hold. Treat user input, network data, local file contents, and deserialized values as external input.

| Input | Check before use |
| --- | --- |
| Text and fields | Check required fields, encoding or grammar where applicable, and allowed values. For a numeric field, require the entire field to parse successfully. |
| Indices, offsets, and lengths | Reject negative values where prohibited. Check representability and bounds before conversion or access. Validate ranges against the actual available data. |
| Counts and resource sizes | Check application limits and the arithmetic used to calculate allocation sizes. Bound work that grows with input, such as decoding, nesting, or expansion. |
| Encoded enums | Validate the numeric representation and check membership in the values accepted by the format. A value can fit the underlying type while being outside the allowed domain. |
| Paths | Define which path forms and locations are allowed. Check components, roots, and platform-specific interpretation. If directory confinement is a security boundary, enforce it during resolution or opening with a platform-appropriate mechanism. Account for symbolic links and changes between validation and use. |

Use an ordinary runtime check with a documented error outcome when inputs can be invalid. A string prefix check alone cannot establish that a path stays inside a directory. See the [CWE guidance on restricted paths](https://cwe.mitre.org/data/definitions/22.html) and [filesystem check/use races](https://cwe.mitre.org/data/definitions/367.html).

### Parse a bounded count

- **Syntax.** Require a nonempty decimal count and reject trailing characters.
- **Range.** Check both the destination type's representable range and the caller's application limit.
- **Failure.** Return an empty result when the field is rejected. Use a typed error result if callers need to distinguish rejection reasons.

```cpp
#include <system_error>
#include <string_view>
#include <charconv>
#include <optional>
#include <cstddef>

std::optional<std::size_t> parseItemCount(std::string_view text, std::size_t maxItems)
{
    if (text.empty()) {
        return std::nullopt;
    }

    std::size_t count { 0 };
    const char* const end { text.data() + text.size() };
    const auto [next, error] = std::from_chars(text.data(), end, count);
    if (error != std::errc {} || next != end || count > maxItems) {
        return std::nullopt;
    }

    return count;
}
```

See the [C++ rules for `std::from_chars`](https://eel.is/c++draft/charconv.from.chars).

## Bounds, lifetime, and type safety

| Risk | Rule |
| --- | --- |
| Out-of-bounds access | Prefer ranges, algorithms, or container interfaces that carry the extent (I.13, ES.42, ES.55). Check a dynamic index before indexing or use an accessor with the required checked behavior. A C++20 `std::span` carries a size, and `operator[]` requires the index to be valid. |
| Uninitialized read | Initialize locals and data members on every construction path (ES.20, ES.22, C.48). If an API fills storage, use the result only when its contract says the write succeeded. |
| Null or dangling access | Confirm presence, ownership, and lifetime before using a pointer, reference, iterator, or view (ES.65, Pro.lifetime). Check the owner's lifetime separately from pointer nullability. Reassigning one observer leaves other aliases as they were. |
| Iterator or view invalidation | Check the specific container operation's invalidation rules. After an operation invalidates a borrow, obtain a fresh one. During erasure, use a returned next iterator where the API supplies one, or use a container algorithm such as `std::erase_if` when it fits. |
| Double destruction or mismatched release | Use one ownership mechanism per resource and match acquisition to release (R.1, R.20). Treat raw handles obtained from an owner as borrows. Respect a framework's existing destruction policy. |
| Incorrect type or inactive alternative | Prefer meaningful types, checked conversions, and `std::variant` for alternative values (I.4, ES.48–ES.50, C.181). Read an alternative only after checking which one is active. Decode raw bytes according to their format. Accessing them as a C++ object requires valid type, alignment, representation, and lifetime. |
| Data race | Apply the same synchronization discipline to every conflicting access to shared mutable data (CP.2). Keep borrowed state alive through all concurrent use. |

### Check a byte range before slicing

- **Representability.** Check both signed inputs before converting to the size type.
- **Bounds.** Check the start before subtracting it from the buffer size. Compare the length against the remaining size to avoid forming a sum that could wrap.
- **Lifetime.** An empty range at the end is valid. The returned span borrows the input storage, which must remain valid while the slice is used.

```cpp
#include <optional>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <span>

constexpr std::optional<std::span<const std::byte>> checkedByteRange(
    std::span<const std::byte> bytes, std::int64_t offset, std::int64_t length) noexcept
{
    if (!std::in_range<std::size_t>(offset) || !std::in_range<std::size_t>(length)) {
        return std::nullopt;
    }

    const std::size_t start { static_cast<std::size_t>(offset) };
    const std::size_t count { static_cast<std::size_t>(length) };

    if (start > bytes.size() || count > bytes.size() - start) {
        return std::nullopt;
    }

    return bytes.subspan(start, count);
}
```

## Safe arithmetic and conversions

| Risk | Rule |
| --- | --- |
| Signed overflow (ES.103, ES.104) | Check the operation's range before evaluating it, or widen an operand first when the wider type covers every possible result. Signed overflow has undefined behavior. |
| Unsigned wraparound (ES.103, ES.104) | Unsigned arithmetic wraps modulo the type's range. Prevent wraparound in lengths, allocation sizes, and counters unless modulo arithmetic is intentional. Check before decrementing zero. |
| Mixed signedness (ES.100, ES.106) | Keep arithmetic in the intended domain. Reject negative values before converting to an unsigned size. Check representability with `std::in_range` and use the C++20 integer comparison utilities when mixed signedness is unavoidable. |
| Division or remainder (ES.105) | Reject a zero divisor. Also reject an unrepresentable signed quotient, such as the minimum signed value divided by `-1`. The same check applies to remainder. |
| Allocation size | Apply an application limit to counts and byte sizes. Before multiplying a count by an element size, check that the product fits the allowed byte budget using checked arithmetic or a validated division bound. |

See the C++ rules for [integer types](https://eel.is/c++draft/basic.fundamental) and [division and remainder](https://eel.is/c++draft/expr.mul).

### Check both integer division failure cases

```cpp
#include <optional>
#include <limits>

constexpr std::optional<int> checkedDivide(int dividend, int divisor) noexcept
{
    if (divisor == 0) {
        return std::nullopt;
    }

    if (dividend == std::numeric_limits<int>::min() && divisor == -1) {
        return std::nullopt;
    }

    return dividend / divisor;
}
```

## Preconditions, failures, and recovery

| Situation | Handling |
| --- | --- |
| A property can be checked at compile time | Express it through a type, concept, or `static_assert` where practical. |
| A caller-controlled precondition can be violated by external input | Check it at runtime before invoking the operation that assumes it. Reject the input using the documented error policy. |
| An internal assumption should already hold | Use a side-effect-free assertion where it helps catch a programming error (I.5, I.6, E.7). All logic required in production must still execute with `NDEBUG` defined. |
| A required operation fails | Report the failure through the interface's established policy. Use RAII for cleanup. Preserve the invariants of any object that remains in use (I.10, E.4, E.6). |
| A change must leave state intact on failure | Prepare and validate the replacement before committing it. Make the commit step non-throwing or provide a rollback that preserves the promised state. |
| The operation can have partial effects | Document which effects may remain and which errors are safe to retry. Check these guarantees on both failure and cancellation paths. |

- **Basic exception guarantee.** Resources remain correctly owned or are released, and surviving objects remain valid. The operation may have changed state.
- **Strong exception guarantee.** On failure, the state covered by the operation's guarantee is unchanged. State which effects the guarantee covers.
- **Error boundaries.** Handle failures at a layer that can recover, translate them into the interface's error type, or report them with useful context.

## Verification

| Review or test | What to exercise |
| --- | --- |
| Boundary tests | Empty input, exact limits, one past a limit, malformed values, short buffers, and numbers that cannot fit. |
| Lifetime tests | Expired observers, invalidation after container changes, and resources released during early returns or exceptions. |
| Failure and cancellation tests | Rejected inputs and interrupted operations. Check the reported error, cleanup, remaining state, and any documented retry behavior. |
| Production-style builds | Confirm runtime checks still work when assertions are disabled. |
| Compiler warnings and static analysis | Review diagnostics for uninitialized state, risky conversions, invalid borrows, and ignored errors. Keep any necessary suppression local and justified. |
| Sanitizer runs where supported | Use AddressSanitizer for memory access and lifetime defects, UndefinedBehaviorSanitizer for supported undefined-behavior checks, and ThreadSanitizer for data races. Include representative error and shutdown paths. |

Tools detect classes of defects in the code and paths they analyze. Review the invariants and test the behavior the interface promises as well. See the documentation for [AddressSanitizer](https://clang.llvm.org/docs/AddressSanitizer.html), [UndefinedBehaviorSanitizer](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html), and [ThreadSanitizer](https://clang.llvm.org/docs/ThreadSanitizer.html).

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Establishing invariants and prioritizing correctness |
| [3. Documentation](documentation.md) | Describing preconditions, failures, postconditions, and partial effects |
| [4. Variables, initialization, and type conversions](variables_initialization_and_type_conversions.md) | Preventing uninitialized reads, unsafe narrowing, and arithmetic overflow |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Designing typed boundaries and failure contracts |
| [7. Classes, types, and enumerations](classes_types_and_enumerations.md) | Enforcing class invariants and validating encoded enum values |
| [8. Resource management](resource_management.md) | Choosing owners, borrowing safely, and cleaning up resources |
| [9. Concurrency and multithreading](concurrency_and_multithreading.md) | Synchronizing access and preserving invariants during shutdown |
