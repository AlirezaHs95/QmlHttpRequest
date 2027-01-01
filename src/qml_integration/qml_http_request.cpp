#include "qml_http_request.hpp"
#include "http/http_client.hpp"
#include "config.hpp"

#include <QNetworkAccessManager>
#include <QQmlEngine>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QJSEngine>
#include <QQmlInfo>
#include <QPointer>

#include <initializer_list>
#include <limits>
#include <utility>
#include <cmath>


namespace qhr {
namespace {

    using namespace std::chrono_literals;

    constexpr auto elapsedUpdateInterval = 100ms;
    constexpr int firstClientError = 400;
    constexpr int firstServerError = 500;
    constexpr int pastLastHttpStatus = 600;

    using Notification = void (QMLHttpRequest::*)();

    // A QML handler can destroy the facade or re-enter it during a notification.
    void notify(QMLHttpRequest* request, std::initializer_list<Notification> signalsToEmit)
    {
        const QPointer<QMLHttpRequest> receiver { request };
        for (const auto signal : signalsToEmit) {
            if (!receiver) {
                return;
            }
            if (signal != nullptr) {
                (receiver.data()->*signal)();
            }
        }
    }

    QVariant fromScript(const QVariant& value)
    {
        return value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant()
                                                           : value;
    }

    std::optional<QUrl> optionUrl(const QVariant& value)
    {
        switch (value.userType()) {
        case QMetaType::QUrl:
            return value.toUrl();
        case QMetaType::QString:
            return QUrl(value.toString(), QUrl::StrictMode);
        default:
            return std::nullopt;
        }
    }

    std::optional<Method> optionMethod(const QString& value)
    {
        constexpr std::pair<QLatin1String, Method> methods[] {
            { QLatin1String("GET"),    Method::Get    },
            { QLatin1String("POST"),   Method::Post   },
            { QLatin1String("PUT"),    Method::Put    },
            { QLatin1String("PATCH"),  Method::Patch  },
            { QLatin1String("DELETE"), Method::Delete },
        };
        for (const auto& [name, method] : methods) {
            if (value.compare(name, Qt::CaseInsensitive) == 0) {
                return method;
            }
        }
        return std::nullopt;
    }

    std::optional<int> optionInteger(const QVariant& value)
    {
        switch (value.userType()) {
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::Double:
            break;
        default:
            return std::nullopt;
        }

        const auto number = value.toDouble();
        if (number >= 0
            && number <= std::numeric_limits<int>::max()
            && number == std::trunc(number)) {
            return static_cast<int>(number);
        }
        return std::nullopt;
    }

    bool applyHeader(HttpRequest& request, const QString& name, const QString& value)
    {
        const auto header = name == QStringLiteral("ContentType")
                              ? QByteArrayLiteral("Content-Type")
                              : name.toUtf8();
        const auto bytes = value.toUtf8();
        request.withHeader(header, bytes);
        const auto nativeRequest = request.toNetworkRequest();
        return nativeRequest.hasRawHeader(header) && nativeRequest.rawHeader(header) == bytes;
    }

    bool applyHeaders(HttpRequest& request, const QVariantMap& headers)
    {
        for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
            if (it.value().userType() != QMetaType::QString
                || !applyHeader(request, it.key(), it.value().toString())) {
                return false;
            }
        }
        return true;
    }

    bool applyFiles(HttpRequest& request, const QVariantList& files)
    {
        qsizetype count = 0;
        for (const auto& entry : files) {
            if (entry.userType() != QMetaType::QVariantMap) {
                return false;
            }
            const auto file = entry.toMap();
            const auto name = file.value(QStringLiteral("fieldName"));
            const auto url = optionUrl(file.value(QStringLiteral("url")));
            if (name.userType() != QMetaType::QString || !url || !url->isLocalFile()) {
                return false;
            }
            request.withFile(name.toString(), url->toLocalFile());
            ++count;
            if (request.files().size() != count) {
                return false;
            }
        }
        return true;
    }

    bool applyBody(HttpRequest& request, const QVariant& body)
    {
        switch (body.userType()) {
        case QMetaType::UnknownType:
        case QMetaType::Nullptr:
            return true;
        case QMetaType::QString:
            request.withBody(body.toString().toUtf8());
            return true;
        case QMetaType::QByteArray:
            request.withBody(body.toByteArray());
            return true;
        case QMetaType::QVariantMap: {
            const auto object = body.toMap();
            const auto files = object.constFind(QStringLiteral("files"));
            if (object.size() == 2
                && files != object.cend()
                && object.value(QStringLiteral("type")).toString()
                       == QStringLiteral("multipart/form-data")) {
                const auto attachments = files.value().toList();
                return !attachments.isEmpty() && applyFiles(request, attachments);
            }
            [[fallthrough]];
        }
        case QMetaType::QVariantList:
            if (!request.toNetworkRequest().hasRawHeader(QByteArrayLiteral("Content-Type"))) {
                request.asJson();
            }
            request.withBody(QJsonDocument::fromVariant(body).toJson(QJsonDocument::Compact));
            return true;
        default:
            return false;
        }
    }

} // namespace

QMLHttpRequest::QMLHttpRequest(const QVariant& options)
{
    connect(
        &m_elapsedUpdates,
        &QTimer::timeout,
        this,
        [this] {
            if (m_state == Running) {
                emit elapsedMsChanged();
            }
        },
        Qt::QueuedConnection);

    const auto converted = fromScript(options);
    if (converted.isValid()
        && (converted.userType() != QMetaType::QVariantMap
            || !configureFromOptions(converted.toMap()))) {
        m_errorString = tr("Invalid request options.");
    }
}

void QMLHttpRequest::registerQMLHttpRequest()
{
    // A trick to make QMLHttpRequest uncreatable inside QML declaratively yet it is creatable from
    // js script.
    // Each new expression creates its own request, so it's not single-instance
    qmlRegisterSingletonType(
        PROJECT_NAME,
        PROJECT_VERSION_MAJOR,
        PROJECT_VERSION_MINOR,
        "QMLHttpRequest",
        [](QQmlEngine*, QJSEngine* engine) { return engine->newQMetaObject<QMLHttpRequest>(); });
}

bool QMLHttpRequest::isConfigurable() const
{
    return m_state == Idle && !m_dispatching;
}

bool QMLHttpRequest::configureFromOptions(const QVariantMap& options)
{
    HttpRequest request;
    QVariant body;
    for (auto it = options.cbegin(); it != options.cend(); ++it) {
        const auto& key = it.key();
        const auto& value = it.value();
        if (key == QStringLiteral("url")) {
            const auto url = optionUrl(value);
            if (!url) {
                return false;
            }
            request.withUrl(*url);
            if (!request.isValid()) {
                return false;
            }
        } else if (key == QStringLiteral("method")) {
            if (value.userType() != QMetaType::QString) {
                return false;
            }
            const auto method = optionMethod(value.toString());
            if (!method) {
                return false;
            }
            request.withMethod(*method);
        } else if (key == QStringLiteral("timeout")) {
            const auto timeout = optionInteger(value);
            if (!timeout) {
                return false;
            }
            request.withTimeout(std::chrono::milliseconds { *timeout });
        } else if (key == QStringLiteral("headers")) {
            if (value.userType() != QMetaType::QVariantMap
                || !applyHeaders(request, value.toMap())) {
                return false;
            }
        } else if (key == QStringLiteral("body")) {
            body = value;
        } else {
            return false;
        }
    }
    auto requestWithBody = request;
    if (!applyBody(requestWithBody, body)) {
        return false;
    }
    m_request = std::move(request);
    m_body = std::move(body);
    return true;
}

bool QMLHttpRequest::open(const QString& method, const QUrl& url)
{
    const auto parsedMethod = optionMethod(method);
    if (!isConfigurable() || !parsedMethod) {
        return false;
    }

    HttpRequest request;
    request.withMethod(*parsedMethod)
        .withUrl(url)
        .withTimeout(std::chrono::milliseconds { m_request.toNetworkRequest().transferTimeout() });
    if (!request.isValid()) {
        return false;
    }
    m_request = std::move(request);
    m_body.clear();
    setError({});
    return true;
}

bool QMLHttpRequest::setRequestHeader(const QString& name, const QString& value)
{
    if (!isConfigurable() || !m_request.isValid()) {
        return false;
    }
    auto request = m_request;
    if (!applyHeader(request, name, value)) {
        return false;
    }
    m_request = std::move(request);
    return true;
}

bool QMLHttpRequest::setTimeout(const QVariant& timeout)
{
    const auto milliseconds = optionInteger(timeout);
    if (!isConfigurable() || !milliseconds) {
        return false;
    }
    m_request.withTimeout(std::chrono::milliseconds { *milliseconds });
    return true;
}

bool QMLHttpRequest::send(const QVariant& body)
{
    if (!isConfigurable()) {
        return false;
    }

    if (!m_request.isValid()) {
        if (m_errorString.isEmpty()) {
            setError(tr("An absolute HTTP or HTTPS URL is required."));
        }
        return false;
    }
    auto* const engine = qobject_cast<QQmlEngine*>(qjsEngine(this));
    if (engine == nullptr) {
        setError(tr("The request has no QML engine."));
        return false;
    }

    const QPointer<QMLHttpRequest> self { this };
    m_dispatching = true;
    auto resetDispatching = qScopeGuard([self] {
        if (self) {
            self->m_dispatching = false;
        }
    });
    auto request = m_request;
    const auto bodyOverride = fromScript(body);
    if (!self) {
        return false;
    }
    if (!applyBody(request, bodyOverride.isValid() ? bodyOverride : m_body)) {
        setError(tr("Invalid request body."));
        return false;
    }

    auto reply = httpClient::send(*engine->networkAccessManager(), request);
    if (!self) {
        return false;
    }
    m_dispatching = false;
    resetDispatching.dismiss();
    if (!reply) {
        setError(
            tr("The request could not be dispatched. Check that the attached files are readable."));
        return false;
    }

    m_reply = std::move(reply);
    m_state = Running;
    const bool clearError = !m_errorString.isEmpty();
    m_errorString.clear();
    connect(m_reply.get(),
            &HttpReply::uploadProgressChanged,
            this,
            &QMLHttpRequest::uploadProgressChanged);
    connect(m_reply.get(), &HttpReply::downloadProgressChanged, this, [this] {
        const bool started = m_state == Running && !m_downloading && bytesReceived() > 0;
        m_downloading = m_downloading || started;
        notify(this,
               { started ? &QMLHttpRequest::downloadingChanged : nullptr,
                 &QMLHttpRequest::downloadProgressChanged });
    });
    connect(m_reply.get(), &HttpReply::metadataChanged, this, &QMLHttpRequest::metadataChanged);
    m_reply->onFinished(this,
                        [this](HttpReply::Completion result) { complete(std::move(result)); });
    m_elapsedUpdates.start(elapsedUpdateInterval);
    notify(this,
           { clearError ? &QMLHttpRequest::errorStringChanged : nullptr,
             &QMLHttpRequest::stateChanged });
    return true;
}

void QMLHttpRequest::abort()
{
    if (m_state == Running) {
        m_reply->abort();
    }
}

void QMLHttpRequest::complete(HttpReply::Completion completion)
{
    m_elapsedUpdates.stop();
    const bool wasDownloading = std::exchange(m_downloading, false);
    m_response = std::move(completion.response);
    QString error;
    switch (completion.outcome) {
    case HttpReply::Outcome::Completed:
        m_state = Completed;
        break;
    case HttpReply::Outcome::Aborted:
        m_state = Aborted;
        error = tr("The request was aborted.");
        break;
    case HttpReply::Outcome::TimedOut:
        m_state = TimedOut;
        error = tr("The request timed out.");
        break;
    case HttpReply::Outcome::TransportError:
        m_state = TransportError;
        error = m_response ? m_response->errorString() : QString {};
        if (error.isEmpty()) {
            error = tr("The HTTP transfer failed.");
        }
        break;
    }

    const bool errorChanged = m_errorString != error;
    m_errorString = std::move(error);
    const QPointer<QMLHttpRequest> self { this };
    notify(this,
           { &QMLHttpRequest::stateChanged,
             wasDownloading ? &QMLHttpRequest::downloadingChanged : nullptr,
             &QMLHttpRequest::responseChanged,
             &QMLHttpRequest::elapsedMsChanged,
             errorChanged ? &QMLHttpRequest::errorStringChanged : nullptr });

    if (!self || !m_onFinished.isCallable()) {
        return;
    }
    if (auto* const engine = qjsEngine(this)) {
        // Keep the function alive if it clears or replaces itself during the call.
        const auto callback = m_onFinished;
        const auto result = callback.callWithInstance(engine->newQObject(this));
        if (self && result.isError()) {
            qmlWarning(self.data()) << result.toString();
        }
    }
}

QJSValue QMLHttpRequest::onFinished() const
{
    return m_onFinished;
}

void QMLHttpRequest::setOnFinished(const QJSValue& callback)
{
    const auto value = callback.isCallable() ? callback : QJSValue { QJSValue::NullValue };
    if (!m_onFinished.strictlyEquals(value)) {
        m_onFinished = value;
        emit onFinishedChanged();
    }
}

void QMLHttpRequest::setError(QString error)
{
    if (m_errorString != error) {
        m_errorString = std::move(error);
        emit errorStringChanged();
    }
}

QJSValue QMLHttpRequest::json() const
{
    auto* const engine = qjsEngine(this);
    if (engine == nullptr || !m_response) {
        return QJSValue::UndefinedValue;
    }
    const auto value = m_response->jsonValue();
    if (value.isUndefined()) {
        return QJSValue::UndefinedValue;
    }
    if (value.isNull()) {
        return QJSValue::NullValue;
    }
    return engine->toScriptValue(value.toVariant());
}

QMLHttpRequest::State QMLHttpRequest::state() const
{
    return m_state;
}

QString QMLHttpRequest::errorString() const
{
    return m_errorString;
}

double QMLHttpRequest::bytesSent() const
{
    return m_reply ? static_cast<double>(m_reply->uploadProgress().transferredBytes) : 0;
}

double QMLHttpRequest::bytesTotalToSend() const
{
    return m_reply ? static_cast<double>(m_reply->uploadProgress().totalBytes.value_or(-1)) : -1;
}

double QMLHttpRequest::bytesReceived() const
{
    return m_reply ? static_cast<double>(m_reply->downloadProgress().transferredBytes) : 0;
}

double QMLHttpRequest::bytesTotalToReceive() const
{
    return m_reply ? static_cast<double>(m_reply->downloadProgress().totalBytes.value_or(-1)) : -1;
}

bool QMLHttpRequest::downloading() const
{
    return m_downloading;
}

double QMLHttpRequest::elapsedMs() const
{
    return m_reply ? static_cast<double>(m_reply->elapsed().count()) : 0;
}

int QMLHttpRequest::statusCode() const
{
    return m_reply ? m_reply->statusCode().value_or(0) : 0;
}

QVariantList QMLHttpRequest::responseHeaders() const
{
    QVariantList result;
    if (!m_reply) {
        return result;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    const auto headers = m_reply->httpHeaders().toListOfPairs();
#else
    const auto headers = m_reply->headers();
#endif
    result.reserve(headers.size());
    for (const auto& [name, value] : headers) {
        result.append(QVariantMap {
            { QStringLiteral("name"),  QString::fromLatin1(name)  },
            { QStringLiteral("value"), QString::fromLatin1(value) }
        });
    }
    return result;
}

bool QMLHttpRequest::isClientError() const
{
    const int status = statusCode();
    return status >= firstClientError && status < firstServerError;
}

bool QMLHttpRequest::isServerError() const
{
    const int status = statusCode();
    return status >= firstServerError && status < pastLastHttpStatus;
}

QUrl QMLHttpRequest::responseUrl() const
{
    return m_response ? m_response->url() : QUrl {};
}

QString QMLHttpRequest::responseText() const
{
    return m_response ? m_response->text() : QString {};
}

QByteArray QMLHttpRequest::responseBody() const
{
    return m_response ? m_response->body() : QByteArray {};
}

} // namespace qhr
