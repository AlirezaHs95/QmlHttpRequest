# Project Overview

QMLHttpRequest is a QML module for making asynchronous HTTP requests from Qt applications using an `XMLHttpRequest`-style API, with

- Configurable transfer timeouts,
- File uploading in multipart requests,
- Observable upload and download progress,
- Abort capability

## Request Workflow

1. Create a request with `new QMLHttpRequest(options)` or call `open(method, url)` on a new `QMLHttpRequest()` and configure it with `setRequestHeader()` and `setTimeout()`.
2. Assign a function to `onFinished` and keep a reference to the request for the lifetime of the transfer.
3. Call `send()` to start the request. Read the state, progress, and response through read-only properties.

## Supported Platforms

| Target or Qt version | Status |
| --- | --- |
| Windows x64 | Verified build target. The build includes Windows shared-library support. |
| Qt 6 | Builds as a QML module with `qt_add_qml_module()`. |
| Qt 5 | The source contains a separate registration path. Compatibility is unverified in the current checkout. |

The repository does not publish an operating-system support matrix. See the [build configuration](../CMakeLists.txt) and [QML registration code](../src/qml_integration/qml_http_request.cpp).

## Tested Platforms

| Operating system | Architecture | Qt | Toolchain | Result |
| --- | --- | --- | --- | --- |
| Windows 11 | x64 | 6.11.1 | LLVM-MinGW | The local Debug unit test suite passed. |

The [unit tests](../tests/CMakeLists.txt) cover module import, JavaScript construction, request configuration, and header handling.

## Use Cases

- Fetch data from REST endpoints with `GET` or submit a JSON payload with `POST`.
- Upload local files using `multipart/form-data`.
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
| `QMLHttpRequest` | The project name, QML import URI, and JavaScript constructor. |
| `HttpRequest` | The internal C++ request configuration. |
| `HttpReply` | The internal C++ handle for an active transfer and its completion. |
| `HttpResponse` | The internal snapshot of the response body, URL, headers, and HTTP status. |
| `state` | The facade's lifecycle property. The `onFinished` callback runs once the terminal state and any response are available. |
| `multipart/form-data` | An HTTP body format that sends form fields and file contents as separate parts of one request. |
