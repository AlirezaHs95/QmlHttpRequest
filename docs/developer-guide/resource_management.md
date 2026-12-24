# C++ Resource Management

Give each resource an owner and tie cleanup to that owner's lifetime. Make it clear when an operation owns a resource, borrows it, or transfers responsibility for releasing it.

## Minimum acceptable standard

- **Use RAII.** Put acquired resources under automatic cleanup immediately, including resources obtained from C and platform APIs.
- **Express ownership in the type.** Use values or owning handles for ownership and pointers, references, or views for borrowing. Never transfer ownership through a raw pointer or reference in a C++ interface.
- **Check borrowed lifetimes.** Keep borrowed objects and storage valid for the duration of their use, including later use by callbacks.

See the [Core C++ Guidelines](core_guidelines.md) and the [resource rules in the C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-resource).

## RAII

Resource Acquisition Is Initialization (RAII) binds a resource to a C++ object. Resource is acquired when owner object is initialized (eg in ctor), then owner releases it during destruction, including on an early return or when an exception unwinds the scope.

- **Acquire or adopt during initialization.** A factory can acquire a resource and return its owner. Establish ownership before doing anything else that can fail.
- **Reuse existing owners.** Prefer standard containers and strings for storage, standard file streams for file I/O, and scoped locking types such as `std::lock_guard` and `std::scoped_lock` for mutexes. Build a custom owner when the resource requires its own release operation.
- **Keep cleanup non-throwing.** Destructors and deleters must complete without throwing. Provide a checked operation for work whose success matters to the caller, such as flushing output or committing a transaction. Keep destruction responsible for fallback cleanup.
- **Define copy and move behavior.** An exclusive owner must prevent copying. Allow moves when transferring the resource leaves the source safe to destroy. **Prefer the rule of zero when existing RAII members already implement the intended semantics.** See [copying, moving, and destruction](classes_types_and_enumerations.md#copying-moving-and-destruction).

## Ownership and borrowing

| Intent | Type | Lifetime implication |
| --- | --- | --- |
| Own a value directly | A local value or data member | The value is destroyed with its scope or enclosing object. |
| Own a resource exclusively | `std::unique_ptr<T>` or a dedicated RAII handle | One owner releases it. Move the owner to transfer responsibility. |
| Share responsibility for lifetime | `std::shared_ptr<T>` | The last strong owner releases it. Use shared ownership only when multiple parties must keep the same resource alive. |
| Observe a shared resource that may expire | `std::weak_ptr<T>` | Use `lock()` to acquire a temporary strong owner. Handle expiration. |
| Borrow an object | `T&` for a required object, `T*` when absence is allowed | The owner must keep the object alive. An existing observer wrapper such as `ObserverPtr<T>` can make borrowing explicit and has the same lifetime requirement unless it documents tracking. |
| Borrow a range or text | `std::span<T>` or `std::string_view` | Keep the underlying storage alive and avoid operations that invalidate it. |

- **Use an owning factory.** Prefer `std::make_unique` and `std::make_shared` when constructing ordinary heap objects. Keep explicit `new`, `delete`, and raw ownership inside the boundary that requires them.
- **Keep one ownership mechanism per resource.** Copy or move an existing owner according to its semantics. Constructing a second owning smart pointer from another owner's `.get()` creates independent cleanup responsibility for the same object.
- **Break shared ownership cycles.** Make links that observe an object, such as a back-reference to its parent, weak where appropriate. Shared ownership keeps the object alive. Access to shared mutable state still needs synchronization.
- **Pass ownership only when intended.** Take an owning handle by value when an operation acquires ownership. Pass a reference, pointer, or view when the operation only borrows. See the [public API guide on ownership and arrays](interfaces_and_public_api_design.md#ownership-and-arrays).

### Observe a shared object

- **Expired owner.** An empty result from `lock()` means the object is unavailable.
- **Live owner.** Keep the returned strong reference for the entire access. This example returns a string copy that remains usable after the strong reference is destroyed.

```cpp
#include <optional>
#include <string>
#include <memory>

std::optional<std::string> readLabel(const std::weak_ptr<const std::string>& label)
{
    const auto liveLabel = label.lock();
    if (!liveLabel) {
        return std::nullopt;
    }

    return *liveLabel;
}
```

## C and platform resources

- **Match acquisition and release.** Wrap a pointer-like resource in `std::unique_ptr<Resource, Deleter>` when its release function differs from `delete`. For a non-pointer handle, use a dedicated RAII type that understands its invalid value and how to release it.
- **Check acquisition before use.** Map the API's null or invalid result to the C++ interface's error policy. Put successfully acquired handles under RAII immediately.
- **Borrow through `.get()`.** Pass the raw handle to APIs that borrow it. Use `.release()` only for an intentional handoff to an API that takes ownership. Verify who must clean up if the handoff fails.

See the [C++ rules for the unique pointer destructor](https://eel.is/c++draft/unique.ptr.single.dtor).

### Own and borrow a C file handle

- **Input.** Both functions take a pointer to a null-terminated path string.
- **Acquisition and transfer.** The factory adopts the result of `std::fopen` immediately and returns an exclusive owner.
- **Access and cleanup.** The read functions borrow the handle through `.get()`. The custom deleter closes the file when the owner leaves scope, including on end of file or an exception.

```cpp
#include <stdexcept>
#include <optional>
#include <cstdio>
#include <memory>

struct CloseFile
{
    void operator()(std::FILE* file) const noexcept
    {
        (void)std::fclose(file);
    }
};

using InputFile = std::unique_ptr<std::FILE, CloseFile>;

InputFile openInputFile(const char* path)
{
    InputFile file { std::fopen(path, "rb") };
    if (!file) {
        throw std::runtime_error("Unable to open input file");
    }

    return file;
}

std::optional<unsigned char> readFirstByte(const char* path)
{
    const InputFile file = openInputFile(path);
    const int firstByte { std::fgetc(file.get()) };
    if (firstByte != EOF) {
        return static_cast<unsigned char>(firstByte);
    }

    if (std::ferror(file.get()) != 0) {
        throw std::runtime_error("Unable to read input file");
    }

    return std::nullopt;
}
```

## Framework-managed objects

When a framework owns an object, follow its lifetime and destruction rules. In Qt code, choose the handle based on how the object is already managed.

| Situation | Approach |
| --- | --- |
| A parent owns a `QObject`. | Let the parent manage its destruction. Avoid putting the child under an independent smart-pointer owner. |
| A borrower needs to detect that a `QObject` was destroyed. | Use `QPointer<T>` and check for null before use. It clears on destruction and does not keep the object alive. |
| A Qt API uses reference-counted ownership. | Use the API's `QSharedPointer<T>` and `QWeakPointer<T>` types. Copy an existing owning pointer or promote its weak observer to share ownership. |

See the Qt documentation for [parent ownership](https://doc.qt.io/qt-6/objecttrees.html), [guarded pointers](https://doc.qt.io/qt-6/qpointer.html), and [shared pointers](https://doc.qt.io/qt-6/qsharedpointer.html).

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Establishing clear ownership and lifetime guarantees |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Expressing ownership transfer and borrowing in signatures |
| [6. Functions and lambdas](functions_and_lambdas.md) | Capturing owned and borrowed resources in callbacks |
| [7. Classes, types, and enumerations](classes_types_and_enumerations.md) | Defining copy, move, and destruction behavior for owners |
| [9. Concurrency and multithreading](concurrency_and_multithreading.md) | Coordinating shared access and shutdown |
| [10. Safety and defensive programming](safety_and_defensive_programming.md) | Handling acquisition failures and invalidated borrows |
