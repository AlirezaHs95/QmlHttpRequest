# QMLHttpRequest Architecture

This document records the QMLHttpRequest design. The [project overview](project_overview.md) describes the module and its verified platforms.

## Public QML API

The `QMLHttpRequest` module exports a JavaScript constructor. `new QMLHttpRequest(options)` creates one logical HTTP request from configuration through completion. Applications use separate instances for concurrent requests.

Callers initialize the instance with `new QMLHttpRequest({ method, url, headers, timeout, body })` or start with `new QMLHttpRequest()` and call `open(method, url)`, `setRequestHeader()`, and `setTimeout()`. An explicit `send()` starts the asynchronous operation and captures the effective configuration. `send(body)` supplies a body at dispatch. The instance exposes read-only state, progress, elapsed time, and response properties, and provides `abort()` for cancellation.

JavaScript owns the instance. QML clients retain a reference for as long as they need the transfer or its response. Use `abort()` when cancellation must occur at a specific point, such as when a page closes.

## Component Responsibilities

| Component | Scope | Responsibility |
| --- | --- | --- |
| `HttpRequest` | Internal | Holds the method, URL, headers, transfer timeout, and either a raw body or multipart file attachments. |
| `HttpClient` | Internal | Opens any attached files for multipart transfer, dispatches the `HttpRequest` through `QNetworkAccessManager`, and returns an `HttpReply`. |
| `HttpReply` | Internal | Manages the running transfer. It tracks upload and download progress, elapsed time, and response metadata as it arrives, handles `abort()`, and produces the terminal outcome and any final response. |
| `HttpResponse` | Internal | Stores the final HTTP status, headers, body, and URL. The facade can expose these values after the underlying network reply is released. |
| `QMLHttpRequest` | Public, QML only | Owns the request workflow and exposes configuration, `send()`, `abort()`, observable state, completion callbacks, and response access to QML. |

## Lifecycle and Completion

- **Configure the timeout before sending.** The transfer timeout measures inactivity in milliseconds. Elapsed time is available separately for observation. [Qt transfer timeout](https://doc.qt.io/qt-6/qnetworkrequest.html#setTransferTimeout)
- **Expose live measurements as observable properties.** QML bindings can read the latest upload and download progress and observe changes. `downloading` is true from the first reported response bytes until the terminal state. Response headers become available as they are received.
- **Publish final state before calling QML.** Each dispatched operation reaches one terminal outcome. The facade invokes the assigned `onFinished` callback once after publishing the final state and any available response. A regular JavaScript callback receives the request as `this`. Dispatch failures leave the instance idle for retry.
- **Keep HTTP status separate from execution outcome.** A completed `404` or `500` response retains its status, headers, and body. Timeout, explicit abort, and transport failure are distinct execution outcomes. The facade exposes the actual status code and can offer broad checks such as `isClientError` and `isServerError`.
- **Tie cleanup to the facade's lifetime.** Destroying the facade cancels any active transfer and suppresses callbacks during teardown. A completed response stays readable for the life of the facade.

## Compatibility

Migrate `QmlHttpRequest.newRequest()` to `new QMLHttpRequest()`. Replace `configure()` and assignments to request properties with constructor options or the step-by-step methods. Use HTTP method strings such as `"POST"`, `timeout` in milliseconds, and `headers` as an object. Place multipart attachments inside `body`. Assign `onFinished` before calling `send()`.
