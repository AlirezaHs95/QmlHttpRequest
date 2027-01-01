# QMLHttpRequest

[![License](https://img.shields.io/github/license/AlirezaHs95/QMLHttpRequest?label=License)](https://opensource.org/licenses/MIT)

***QMLHttpRequest*** is a [XMLHttpRequest](https://doc.qt.io/qt-6/qtqml-javascript-qmlglobalobject.html#xmlhttprequest) module for ***Qml*** providing more capabilities than the [default](https://doc.qt.io/qt-6/qtqml-javascript-qmlglobalobject.html#xmlhttprequest) provided to ***Qml***, including the ability to set time out, upload files in [multipart/form-data](https://www.ietf.org/rfc/rfc2388.txt) format, get download or upload progress information.

## How To Use QMLHttpRequest
To include [QMLHttpRequest](https://github.com/AlirezaHs95/QMLHttpRequest), clone it into your project or add it as a *Git submodule* using the following command:

    git submodule add https://github.com/AlirezaHs95/QMLHttpRequest

Add it to **CMake** as a subdirectory:

    add_subdirectory("QMLHttpRequest")

For ***Qt 5.x*** use `qhr::QMLHttpRequest::registerQMLHttpRequest()` to register the module before importing it in QML.


## Create a request

Import `QMLHttpRequest` in your QML file. Use either setup style in JavaScript.

### Step-by-step setup

```javascript
const request = new QMLHttpRequest();

if (request.open("POST", "https://example.org")
        && request.setRequestHeader("Accept", "application/json")
        && request.setTimeout(20000)) {
    request.onFinished = function()
    {
        console.log(request.statusCode, request.responseText, request.errorString);
        request.onFinished = null;
    };
    request.send({ value: 42 });
}
```

### Constructor options

```javascript
const request = new QMLHttpRequest({
    method: "POST",
    url: "https://example.org",
    headers: { "Accept": "application/json" },
    timeout: 20000,
    body: { value: 42 }
});

request.onFinished = function()
{
    console.log(request.statusCode, request.responseText, request.errorString);
    request.onFinished = null;
};
request.send();
```

Keep a reference to the request until it reaches a terminal state, for example in a QML property. Each instance handles one asynchronous transfer. The request's response, state, and progress properties are read-only.

- Supported methods are `GET`, `POST`, `PUT`, `PATCH`, and `DELETE`, case-insensitively. The constructor defaults to `GET`. The URL must be absolute and use HTTP or HTTPS.
- The timeout measures inactivity in whole milliseconds. It defaults to 30,000. Use `0` to clear the request-specific timeout.
- `open()` starts a fresh configuration and keeps the timeout. `setRequestHeader()` replaces a header case-insensitively once a URL is configured.
- `send(body)` overrides any constructor body. Objects and arrays are serialized as JSON, and strings are sent as UTF-8. Pass `null` to send an empty body.
- The setup methods and `send()` return a boolean. Invalid options leave the request idle and set `errorString`. A failed dispatch leaves the request idle for retry.
- Assign a function to `onFinished` before sending. It runs once when a dispatched transfer completes, fails, times out, or is aborted. The final state and any response are available on `this` in a regular JavaScript function. Assign `null` to clear the callback.
- The read-only `downloading` property is `true` once the request reports receiving response bytes. It returns to `false` when the transfer ends. A response with no body leaves it `false`.

### Multipart uploads

Pass a multipart body in the constructor or to `send(body)`. Qt supplies the boundary. Use local file URLs, such as the value selected by a QML file dialog.

```javascript
const body = {
    type: "multipart/form-data",
    files: [{ fieldName: "file", url: "file:///path/to/local-file.txt" }]
};
```

For migration from earlier versions, see the [compatibility notes](docs/architecture.md#compatibility).

## To do
- [ ] Add a separate class to handle creating form data
- [ ] Support more content types

