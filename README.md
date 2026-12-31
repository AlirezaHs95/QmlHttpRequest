# QMLHttpRequest

[![License](https://img.shields.io/github/license/AlirezaHs95/QMLHttpRequest?label=License)](https://opensource.org/licenses/MIT)

***QMLHttpRequest*** is a [XMLHttpRequest](https://doc.qt.io/qt-6/qtqml-javascript-qmlglobalobject.html#xmlhttprequest) module for ***Qml*** providing more capabilities than the [default](https://doc.qt.io/qt-6/qtqml-javascript-qmlglobalobject.html#xmlhttprequest) provided to ***Qml***, including the ability to set time out, upload files in [multipart/form-data](https://www.ietf.org/rfc/rfc2388.txt) format, get download or upload progress information.

## How To Use QMLHttpRequest
To include [QMLHttpRequest](https://github.com/AlirezaHs95/QMLHttpRequest), clone it into your project or add it as a *Git submodule* using the following command:

    git submodule add https://github.com/AlirezaHs95/QMLHttpRequest

Add it to **CMake** as a subdirectory:

    add_subdirectory("QMLHttpRequest")

For ***Qt 5.x*** use `qhr::QMLHttpRequest::registerQMLHttpRequest()` to register the module before importing it in QML.


## Example
- Sending a **POST** request with a JSON body
    ```qml
    import QtQuick
    import QtQuick.Controls

    import QMLHttpRequest

    Window {
        id: idRoot

        property var activeRequest: null

        width: 600
        height: 500
        visible: true

        Button {
            text: "Send Request"
            enabled: idRoot.activeRequest === null

            onClicked: {
                const request = new QMLHttpRequest({
                    url: "https://example.org",
                    method: QMLHttpRequest.Post,
                    timeoutMs: 20000,
                    body: { first: "Value", second: 2, third: true }
                })

                request.finished.connect(function() {
                    if (request.state === QMLHttpRequest.Completed) {
                        print(`HTTP ${request.statusCode}: ${request.responseText}`)
                    } else {
                        print(request.errorString)
                    }
                    idRoot.activeRequest = null
                })

                if (request.send()) {
                    idRoot.activeRequest = request
                } else {
                    print(request.errorString)
                }
            }
        }
    }
    ```
- Sending a **POST** request as **multipart/form-data** to upload a file:
    ```qml
    import QtQuick
    import QtQuick.Controls

    import QMLHttpRequest

    Window {
        id: idRoot

        property var activeRequest: null

        width: 600
        height: 500
        visible: true

        Button {
            text: "Upload File"
            enabled: idRoot.activeRequest === null

            onClicked: {
                const request = new QMLHttpRequest({
                    url: "https://example.org",
                    method: QMLHttpRequest.Post,
                    timeoutMs: 20000,
                    files: [{ fieldName: "file", url: "file:///path/to/local-file.txt" }]
                })

                request.uploadProgressChanged.connect(function() {
                    print(`Uploaded ${request.bytesSent} of ${request.bytesTotalToSend} bytes`)
                })

                request.finished.connect(function() {
                    if (request.state === QMLHttpRequest.Completed) {
                        print(`HTTP ${request.statusCode}: ${request.responseText}`)
                    } else {
                        print(request.errorString)
                    }
                    idRoot.activeRequest = null
                })

                if (request.send()) {
                    idRoot.activeRequest = request
                } else {
                    print(request.errorString)
                }
            }
        }
    }
    ```


## Port from XMLHttpRequest to QMLHttpRequest
Import `QMLHttpRequest` and create a request with `new QMLHttpRequest(options)`.
Set the method, URL, and body before calling `send()`, and connect to `finished` to read the response.
See the [architecture guide](docs/architecture.md#compatibility) for migration from the previous singleton.

## To do
- [ ] Add a separate class to handle creating form data
- [ ] Support more content types

