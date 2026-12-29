# QMLHttpRequest Architecture

This document records the agreed design for the next QMLHttpRequest API. The [project overview](project_overview.md) describes the current implementation.

## Public QML API

`QMLHttpRequest` is a creatable QML type. Each instance represents one logical HTTP request from configuration through completion. Applications use separate instances for concurrent requests.

Callers configure the instance step by step or initialize it from a JavaScript options object. Both forms populate the same request configuration. An explicit `send()` starts the asynchronous operation and captures the effective configuration. The same instance then exposes progress, elapsed time, received headers, cancellation, and the final response.

QML clients choose where to create and keep the instance based on how long the request should live. Instance ownership defines the request lifetime, so `send()` needs no separate context object.

## Component Responsibilities

| Component | Scope | Responsibility |
| --- | --- | --- |
| `HttpRequest` | Internal | Holds the method, URL, headers, body, and transfer timeout. It describes the operation before dispatch. |
| `HttpClient` | Internal | Dispatches an `HttpRequest` through `QNetworkAccessManager` and returns an `HttpReply`. This responsibility can be implemented with namespaced functions. |
| `HttpReply` | Internal | Manages the running transfer. It tracks upload and download progress, elapsed time, and response metadata as it arrives, handles `abort()`, and produces the terminal outcome and any final response. |
| `HttpResponse` | Internal | Stores the final HTTP status, headers, body, and URL. The facade can expose these values after the underlying network reply is released. |
| `QMLHttpRequest` | Public, QML only | Owns the request workflow and exposes configuration, `send()`, `abort()`, observable state, completion callbacks, and response access to QML. |

## Lifecycle and Completion

- **Configure the timeout before sending.** The transfer timeout measures inactivity in milliseconds. Elapsed time is available separately for observation. [Qt transfer timeout](https://doc.qt.io/qt-6/qnetworkrequest.html#setTransferTimeout)
- **Expose live measurements as observable properties.** QML bindings can read the latest upload and download progress and observe changes. Response headers become available as they are received.
- **Publish final state before calling QML.** Each operation reaches one terminal outcome. If the facade is still alive and a completion callback is set, the callback runs once with the final state and any available response already readable.
- **Keep HTTP status separate from execution outcome.** A completed `404` or `500` response retains its status, headers, and body. Timeout, explicit abort, and transport failure are distinct execution outcomes. The facade exposes the actual status code and can offer broad checks such as `isClientError` and `isServerError`.
- **Tie cleanup to the facade's lifetime.** Destroying the facade cancels any active transfer and suppresses callbacks during teardown. A completed response stays readable for the life of the facade.

## Compatibility

Replacing the singleton is an intentional breaking change. Existing callers migrate from `QmlHttpRequest.newRequest()` to creating a `QMLHttpRequest` instance, configuring it, and calling `send()` on that instance.
