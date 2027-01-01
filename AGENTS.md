# Agent guide for QMLHttpRequest

## Project overview

QMLHttpRequest gives Qt applications a familiar `XMLHttpRequest`-style API with capabilities missing from QML's built-in implementation. The `QMLHttpRequest` JavaScript constructor creates requests that support asynchronous HTTP transfers, configurable timeouts, multipart file uploads, upload and download progress, and cancellation.

## Where to start

- Start with the architecture, terminology, and recorded platform coverage in the [project overview](docs/project_overview.md). See the [README](README.md) for integration and usage examples. Confirm exact QML names and behavior against the code when updating an example.
- For QML registration, request creation, and the public request API, read [qml_http_request.hpp](src/qml_integration/qml_http_request.hpp) and [qml_http_request.cpp](src/qml_integration/qml_http_request.cpp). QML code imports `QMLHttpRequest` and creates a request with `new QMLHttpRequest(options)`.
- For internal request and response data, read [http_request.hpp](src/http/http_request.hpp) and [http_response.hpp](src/http/http_response.hpp). Trace transfer state and completion in [http_reply.cpp](src/http/http_reply.cpp).
- Check the root [CMakeLists.txt](CMakeLists.txt) for build requirements and options. Read the [test configuration](tests/CMakeLists.txt), [request tests](tests/tst_http_request.cpp), and [QML facade tests](tests/tst_qml_http_request.cpp) for existing coverage.

## Developer guidelines

Read and follow the [Core C++ Guidelines](docs/developer-guide/core_guidelines.md) and the applicable topic guides linked from its guide map when writing or reviewing changes. In particular, consult the guides on [public API design](docs/developer-guide/interfaces_and_public_api_design.md), [resource management](docs/developer-guide/resource_management.md), and [concurrency and callbacks](docs/developer-guide/concurrency_and_multithreading.md) when changing request behavior. Use the repository's [clang-format](.clang-format) and [clang-tidy](.clang-tidy) configurations for changed C++ code. Document changes to public contracts as described in the [documentation guide](docs/developer-guide/documentation.md).

## Criteria and Constraints

- Keep changes within the task scope. Preserve existing user edits and avoid unrelated refactors, formatting churn, dependency updates, and generated files.
- Preserve the QML import URI, singleton name, properties, invokable methods, callback signatures, and observable request behavior unless the task calls for a contract change. Update affected examples and tests when the contract changes.
- Keep HTTP operations asynchronous. When changing reply or callback handling, check Qt object ownership, thread affinity, and whether a QML callback can re-enter the request. Verify cleanup and final state on success, error, timeout, and abort for the paths you touch.
- Use C++23 with the project's CMake and Qt dependencies. Check version-specific registration when touching shared Qt code, and report only compatibility that you verified or that the project documents as verified.

## Git commit messages

The commit message should be descriptive and explanatory enough with covering all major change categories, yet not specifying small, minute details. 

- Start the commit subject with one of these prefixes.
  - `feat:` for new features or functionality
  - `refac:` for refactoring existing functionality
  - `fix:` for bug fixes
  - `tests:` for test changes
  - `build:` for changes to build scripts or systems
  - `doc:` for changes to documentation files, excluding source code documentation
  - `depend:` for updating a dependency module
  - If multiple prefixes apply, use the one that describes the majority of the changes.
- Write the subject as an action that names the affected feature or component and summarizes the main outcome. Keep it under 73 characters, including the prefix.
- Review the full staged diff before writing the message. 
- Use a body when the commit makes several distinct changes or when the outcome needs context. Give each substantive change its own `-` bullet. 
- Name what was added, removed, or replaced, and explain why an implementation choice was needed or how behavior changes for callers when that matters. 
- Keep each body line under 73 characters, including the bullet marker and indentation.

## Build and verification

Use CMake 3.30 or later, a C++23 compiler, and a Qt kit with Core, Network, and QML. Tests also require Qt Test and the [GoogleTest submodule](.gitmodules). Initialize it with `git submodule update --init tests/googletest` if needed. Add `-DCMAKE_PREFIX_PATH=<qt-kit-prefix>` if CMake needs help finding Qt.

```sh
cmake -S . -B build/agent-check -DQHR_ENABLE_TESTING=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build/agent-check --config Debug
ctest --test-dir build/agent-check/tests -C Debug --output-on-failure
```

Run CTest from the build's `tests` directory because that is where the project enables testing. For a build without the test dependencies, configure with `-DQHR_ENABLE_TESTING=OFF`. CMake enables clang-tidy and sanitizers by default. If the local toolchain requires a fallback, use `-DENABLE_CLANG_TIDY=OFF` or `-DENABLE_SANITIZERS=OFF` for that build. Report which checks ran and any that were blocked.
