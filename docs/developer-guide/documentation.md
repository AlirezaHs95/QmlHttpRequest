# C++ Documentation

Document what callers need to use an interface correctly and what maintainers need to understand a non-obvious decision. Keep comments close to the declarations or code they explain.

## Minimum acceptable standard

- **Add useful information.** Write a comment only when the name, type, and implementation leave something the reader needs to know.
- **Document what needs clarification.** Public interfaces, methods, classes, structs or internal code that need further clarification and may have ambiguities need comments
- **Document exceptional accessors.** Getters and setters usually need no comment. Document them when there is a precondition, special behavior, or a failure callers need to handle.
- **Keep contracts current.** Update the documentation when the contract changes.

See the [Core C++ Guidelines](core_guidelines.md).

## Doxygen format and placement

- **Scope.** Use Doxygen for interfaces, classes, and methods that need documentation, especially those exposed to callers.
- **Block format.** Start with `/*!`, include a concise `\brief`, and end with `*/`.
- **Method spacing.** When a method's Doxygen comment follows another method declaration, leave one blank line between that declaration and the comment. Keep the comment directly above the method it documents.
- **Multiline blocks.** Put `/*!` on its own line with no text after it. Start `\brief` on the next line, prefix each content line with `*`, and put `*/` on its own line.

| Declaration | Where to put the comment |
| --- | --- |
| Public declaration | Directly above the declaration in the header. |
| Private method | Directly above its definition in the `.cpp` file. If it is defined in a header, keep the comment with the definition. |
| Private data member | On a single line directly above the member when its name and type leave a detail that needs explaining. |

See the Doxygen manual for [comment blocks](https://www.doxygen.nl/manual/docblocks.html) and [documentation commands](https://www.doxygen.nl/manual/commands.html).

## Class and method contracts

- **Classes.** When documenting a class, describe: 
  - **Class's responsibility**: A brief explanation followed by *details* if further clarification required
  - **Class's invariants**: Describe the invariants and promises of the class if any. Describe in `\invariant` tag in the class documentation
- **Methods.** Document the parts of the contract that callers need and the signature does not convey.

| Contract detail | What to document |
| --- | --- |
| Preconditions | Use `\pre` for what the caller must establish before calling, including valid object state, allowed inputs, or lifetime requirements. |
| Success | Use `\return` for a return value whose meaning needs explanation and `\post` for state guarantees after the call. State when a guarantee applies only on success. |
| Failure | State what causes failure, how the caller detects it, and what state or side effects to expect afterward. Use `\throws` for exceptions that may reach the caller, with the conditions that trigger each one. |
| Execution constraints | Describe thread affinity, concurrent use, or reentrancy when they affect how the caller can use the method. |
| Template requirements | Use concepts for requirements the compiler can check. Document semantic requirements that the constraints cannot express. |

```cpp
#include <cstddef>


/*!
 * \brief Tracks the next byte in a bounded view.
 * \invariant The position is at or before the end of the view.
 */
class ByteCursor
{
public:
    explicit ByteCursor(std::size_t viewSize);

    std::size_t position() const;

    /*!
     * \brief Skips bytes without reading them.
     * \return True if the requested bytes fit in the remaining view, false otherwise.
     * \post On failure, the position is unchanged.
     */
    bool advance(std::size_t byteCount);

private:
    std::size_t m_position { 0 };

    /*! \brief One-past-the-end offset relative to the start of the view. */
    std::size_t m_endOffset;
};

inline std::size_t ByteCursor::position() const
{
    return m_position;
}
```

## Implementation comments

- **Format.** Use ordinary `//` comments inside functions. Use `/* ... */` for a longer explanation that reads as one block.
- **Purpose and placement.** Explain the reason for a non-obvious operation or the assumption that makes it valid. Put the comment beside the code that depends on it.
- **Legacy boundaries.** Record why the dependency is needed and how the code satisfies its constraints.

```cpp
bool ByteCursor::advance(std::size_t byteCount)
{
    // Compare against the remaining size so the sum cannot overflow before the check.
    if (byteCount > m_endOffset - m_position) {
        return false;
    }

    m_position += byteCount;
    return true;
}
```

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Identifying invariants and contracts that the code must preserve |
| [2. Syntax, code conventions, and naming](syntax_conventions_and_naming.md) | Using names and layout that reduce the need for comments |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Designing preconditions, guarantees, and failure behavior |
| [9. Concurrency and multithreading](concurrency_and_multithreading.md) | Defining thread-safety and reentrancy guarantees |
