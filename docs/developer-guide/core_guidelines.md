# Core C++ Guidelines

This series defines shared conventions for designing and reviewing modern C++ code.
Its aim is to make correct behavior easy to express, resource lifetimes easy to follow, and performance decisions easy to justify.
Use these principles when designing a change or reviewing one. The topic guides cover the corresponding coding conventions.

## Minimum acceptable standard

- **Language standard.** Use C++20 or later. A project may require a later standard, and third-party dependencies retain their own language requirements.
- **Feature availability.** Use a feature only when the selected language mode and every supported compiler and standard library provide it.
- **Correctness.** Preserve documented contracts and maintain valid state on success, failure, and cancellation.
- **Reviewability.** Make resource ownership, accepted inputs, and failure behavior clear.
- **Legacy integration.** Keep unavoidable C or legacy conventions at the integration boundary and document the constraint that requires them.

## Core principles

1. **Express intent through types and contracts.** Make units, optional values, ownership transfers, and permitted state changes visible in interfaces. State a precondition explicitly when the type system cannot express it.
2. **Establish invariants at construction.** Initialize objects into valid states and preserve those states across public operations. Validate external data where it enters the system, before the rest of the code relies on it.
3. **Give every resource an owner.** Prefer value semantics and use RAII (Resource Acquisition Is Initialization) to tie cleanup to an owner's lifetime. When a library owns a resource, follow its lifetime contract. A borrowed object must remain alive through its last use, including use from a callback.
4. **Keep mutation and concurrency local.** Prefer `const` for values that stay fixed. Minimize shared writable state. When work crosses a thread boundary, make responsibility for synchronization, cancellation, and shutdown explicit.
5. **Choose the simplest design that meets the contract.** Prefer an existing facility from the standard library or an established dependency when its semantics fit. Introduce a new abstraction when it expresses a domain rule, protects an invariant, or removes meaningful duplication.
6. **Justify performance trade-offs with evidence.** Consider algorithmic cost, copying, allocation, and blocking when choosing a design. When an optimization adds complexity, measure its effect on a representative workload and preserve the behavior callers rely on.

Correctness, lifetime safety, and public contracts take precedence when a style or performance preference conflicts with them.

## Project-specific guidance

- **Placement.** Put project rules and exceptions in a **Project-specific rules** section at the end of the relevant guide or in a separate project supplement.
- **Scope.** State where the rule applies and which shared convention it changes, if any.
- **Rationale.** Explain why the rule is needed. When a framework or compatibility constraint requires an exception, record the reason where a maintainer will encounter the decision.

## Guide map

Published guides are linked below. The final column points to the relevant sections of the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines).

| Guide | When to consult it | Upstream sections |
| --- | --- | --- |
| [2. Syntax, code conventions, and naming](syntax_conventions_and_naming.md) | Choosing identifiers, arranging includes, or formatting control flow | NL, SF, ES |
| [3. Documentation](documentation.md) | Deciding which contracts belong in public Doxygen comments and which rationale belongs beside the implementation | I, NL |
| [4. Variables, initialization, and type conversions](variables_initialization_and_type_conversions.md) | Choosing an initializer, an explicit type or `auto`, constness, or a conversion | ES, Con |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Defining caller obligations, return values, units, ownership, or compatibility guarantees | I |
| [6. Functions and lambdas](functions_and_lambdas.md) | Choosing parameters, return semantics, captures, or callback lifetimes | F |
| [7. Classes, types, and enumerations](classes_types_and_enumerations.md) | Modeling invariants, value semantics, special member functions, or scoped enums | C, Enum |
| [8. Resource management](resource_management.md) | Deciding who owns, borrows, transfers, or releases a resource | R |
| [9. Concurrency and multithreading](concurrency_and_multithreading.md) | Coordinating shared state, worker lifetimes, cancellation, or shutdown | CP |
| [10. Safety and defensive programming](safety_and_defensive_programming.md) | Validating external input, checking bounds, and preserving invariants on failure | ES, E, Pro, CP |
