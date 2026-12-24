# Project Overview

QMLHttpRequest is a QML module for making asynchronous HTTP requests from Qt applications using an `XMLHttpRequest`-style API, with

- Configurable transfer timeouts,
- File uploading in multipart requests,
- Tracking upload and download progress through callbacks,
- Abort capability

## Request Workflow

1. Create a request with `QmlHttpRequest.newRequest()`.
2. Configure it with `open()` and `setRequestHeader()`.
3. Call `send()` to start the request.

## Supported Platforms

| Target or Qt version | Status |
| --- | --- |
| Windows x64 | Verified build target. The build includes Windows shared-library support. |
| Qt 6 | Builds as a QML module with `qt_add_qml_module()`. |
| Qt 5 | The source contains a separate registration path. Compatibility is unverified in the current checkout. |

The repository does not publish an operating-system support matrix. See the [build configuration](../CMakeLists.txt) and [QML registration code](../src/qmlhttprequest.cpp).

## Tested Platforms

| Operating system | Architecture | Qt | Toolchain | Result |
| --- | --- | --- | --- | --- |
| Windows 11 | x64 | 6.11.1 | LLVM-MinGW | Both local Debug test executables passed all five unit tests. |

The [unit tests](../tests/CMakeLists.txt) cover request creation, opening a request, setting headers, and the default timeout. The repository has no recorded test results for other platforms.

## Use Cases

- Fetch data from REST endpoints with `GET` or submit a JSON payload with `POST`.
- Upload a local file alongside form fields using `multipart/form-data`.
- Update a QML progress bar during an upload or download.
- Set a transfer timeout, let the user cancel a request, and handle completion or errors in QML.

## Tech Stack

| Technology | Role |
| --- | --- |
| C++23 | Implements the library and its QML-facing types. |
| Qt Core and Qt QML | Expose the C++ types and callbacks to QML. |
| Qt Network | Sends requests with `QNetworkAccessManager`, processes replies, and constructs multipart bodies. |
| CMake 3.30 or later | Configures and builds the library and its optional tests. |
| GoogleTest, GoogleMock, and Qt Test | Provide the unit test dependencies. |

## Terminology

| Term | Meaning |
| --- | --- |
| `QMLHttpRequest` | The project name and the QML import URI. |
| `QmlHttpRequest` | The QML singleton that creates `Request` objects and sets shared defaults such as the transfer timeout. |
| `Request` | The object that configures and sends an HTTP request and exposes the response and callbacks to QML. |
| `Response` | The internal C++ object that stores response data such as the body, URL, and HTTP status. QML reads those values from `Request`. |
| `readyState` | The request lifecycle state. QML can use `onreadystatechange` to observe changes and check for `Done`. |
| `multipart/form-data` | An HTTP body format that sends form fields and file contents as separate parts of one request. |
