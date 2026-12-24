# C++ Functions and Lambdas

Give each callable a clear responsibility. Make its inputs, outputs, and side effects visible. For lambdas, choose captures according to when the callable runs and how long its dependencies stay alive.

## Minimum acceptable standard

- **Ownership and mutation.** Make ownership and mutation clear in the signature.
- **Const correctness.** Declare a function `const` by default. Remove constness only if mutating is necessary 
- **Avoid = and & for Lambda.** Use explicit lambda captures and verify that any borrowed objects remain valid whenever the callable uses them.
- **Lifetime.** Document relevant lifetime and invocation guarantees.

See the [Core C++ Guidelines](core_guidelines.md) and the [function rules in the C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-functions).

## Function design

- **Give each function one responsibility.** Use a named function for reusable behavior and a lambda for a short operation that belongs at the call site.
- **Free functions.** Use a free function when an operation can work through a type's public interface and needs no access to its representation.
- **Make accessors predictable.** Use explicit return types and mark read-only getters `const`. For a trivial getter defined outside the class body in a header, mark the definition `inline`.
- **Treat `noexcept` as a contract.** Use it when the operation guarantees that no exception will escape. If one escapes a `noexcept` function, the program terminates. Follow the [public API guide](interfaces_and_public_api_design.md) for reporting failures.

## Parameters and return values

| Intent | Preferred form |
| --- | --- |
| Read a cheap-to-copy input | Pass it by value, such as `int` or `std::string_view`. A view still borrows its underlying data. |
| Observe an existing object that is costly to copy | Pass it by `const T&`. |
| Modify an existing caller-owned object | Pass it by `T&`. Make the mutation clear in the function's name or contract. |
| Take ownership of an object | Pass an owning value, such as `std::unique_ptr<T>` by value for exclusive ownership. |
| Produce a result | Return it by value. Use a named result type when multiple values belong together. |
| Return access to an existing object | Use a reference, pointer, or view as appropriate. Make the owner and any invalidation conditions clear. |

- **Borrowed results.** Never return a pointer, reference, or view to a local object or temporary whose lifetime ends before the caller can use it.
- **Named local results.** Write `return result;` when returning a named local by value so the compiler can elide the copy or move where permitted.

## Lambda captures

**Capture explicitly what is needed**
- Use an explicit capture list.
- Start with `[]` and add only what the body needs.
- Spell out the variables instead of using `[&]` or `[=]`.

See the [C++ rules for lambda captures](https://eel.is/c++draft/expr.prim.lambda.capture).

| Capture | When to use it |
| --- | --- |
| `[&value]` | Borrow an existing object whose lifetime covers every use. A synchronous algorithm that calls the lambda before returning is a common case. |
| `[value]` | Store a copy when the callable needs a snapshot. Copying a raw pointer, iterator, or view still leaves the underlying data borrowed. |
| `[value = std::move(value)]` | Transfer a value into the closure, including a move-only resource such as a `std::unique_ptr`. Any caller or wrapper that stores the lambda must support move-only callables when the capture makes it move-only. |
| `[this]` | Access the current instance when its lifetime covers every invocation that uses it. Capturing `this` stores a pointer and does not keep the instance alive. |

- **Change closure state.** Use `mutable` only when the lambda needs to change or move from a value it stores.
- **Change a borrowed object.** A reference capture can modify the original object if the reference permits mutation.

### Borrow during a synchronous call

`std::erase_if` uses the predicate before returning, so it can borrow the caller's set for the duration of the call.

```cpp
#include <unordered_set>
#include <vector>

void keepAllowedIds(std::vector<int>& ids, const std::unordered_set<int>& allowedIds)
{
    std::erase_if(ids, [&allowedIds](int id) {
        return !allowedIds.contains(id);
    });
}
```

### Store owned data for later use

For a lambda that will be returned, queued, or stored, capture the values it needs to keep. This formatter copies the characters into an owning string so the original view's storage can expire after the factory returns.

```cpp
#include <string_view>
#include <string>

auto makeLabelFormatter(std::string_view prefix)
{
    return [prefix = std::string { prefix }](std::string_view label) {
        std::string result { prefix };
        result += label;
        return result;
    };
}
```

### Move a payload into a deferred callback

| If deferred work should... | Capture |
| --- | --- |
| Keep the target alive | A `std::shared_ptr` by value. Shared ownership alone does not synchronize access to the object. |
| Skip work if a shared target is gone | A `std::weak_ptr`. Call `lock()` and keep the resulting strong reference alive for the entire use. |

See the [rules for weak pointer observers](https://eel.is/c++draft/util.smartptr.weak.obs).

- **First invocation.** The callback takes the payload from the closure and passes it to the inbox if it still exists.
- **Later invocations.** The callback has nothing to deliver.
- **Execution.** Invoke the callback serially.

```cpp
#include <utility>
#include <string>
#include <memory>

struct Message
{
    std::string text;
};

class Inbox
{
public:
    void push(std::unique_ptr<Message> message);
};

auto makeDelivery(std::weak_ptr<Inbox> recipient, std::unique_ptr<Message> message)
{
    return [recipient = std::move(recipient), message = std::move(message)]() mutable {
        auto pending = std::move(message);
        if (const auto inbox = recipient.lock(); inbox && pending) {
            inbox->push(std::move(pending));
        }
    };
}
```

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Balancing clarity, ownership, and lifetime safety |
| [3. Documentation](documentation.md) | Documenting failure, callback lifetime, or invocation requirements |
| [4. Variables, initialization, and type conversions](variables_initialization_and_type_conversions.md) | Choosing value or reference types and recognizing borrowed views |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Designing typed parameters, return contracts, and error handling |
| [8. Resource management](resource_management.md) | Choosing exclusive ownership, shared ownership, or borrowing |
| [9. Concurrency and multithreading](concurrency_and_multithreading.md) | Coordinating callback execution, synchronization, and shutdown |
