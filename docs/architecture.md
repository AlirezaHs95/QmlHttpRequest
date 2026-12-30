# QMLHttpRequest Architecture

This document records the QMLHttpRequest design. The [project overview](project_overview.md) describes the module and its verified platforms.

## Public QML API

The `QMLHttpRequest` module exports a JavaScript constructor. `new QMLHttpRequest(options)` creates one logical HTTP request from configuration through completion. Applications use separate instances for concurrent requests.

Callers configure the instance step by step or initialize it from a JavaScript options object. Both forms populate the same request configuration. An explicit `send()` starts the asynchronous operation and captures the effective configuration. The same instance then exposes progress, elapsed time, received headers, cancellation, and the final response.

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
- **Expose live measurements as observable properties.** QML bindings can read the latest upload and download progress and observe changes. Response headers become available as they are received.
- **Publish final state before calling QML.** Each dispatched operation reaches one terminal outcome. The facade emits `finished` once with the final state and any available response already readable. Dispatch failures leave the instance idle for retry.
- **Keep HTTP status separate from execution outcome.** A completed `404` or `500` response retains its status, headers, and body. Timeout, explicit abort, and transport failure are distinct execution outcomes. The facade exposes the actual status code and can offer broad checks such as `isClientError` and `isServerError`.
- **Tie cleanup to the facade's lifetime.** Destroying the facade cancels any active transfer and suppresses callbacks during teardown. A completed response stays readable for the life of the facade.

## Compatibility

Replacing the singleton is an intentional breaking change. Existing callers migrate from `QmlHttpRequest.newRequest()` to `new QMLHttpRequest(options)`, connect to `finished`, and call `send()` on that instance.
