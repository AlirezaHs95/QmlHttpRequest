#include "qml_http_request.hpp"
#include "http_client.hpp"
#include "config.hpp"

#include <QNetworkAccessManager>
#include <QQmlEngine>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QJSEngine>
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

    using Notification = void (QmlHttpRequest::*)();

    // A QML handler can destroy the facade or re-enter it during a notification.
    void notify(QmlHttpRequest* request, std::initializer_list<Notification> signalsToEmit)
    {
        const QPointer<QmlHttpRequest> receiver { request };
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

    QString headerName(const QString& name)
    {
        return name == QStringLiteral("ContentType") ? QStringLiteral("Content-Type") : name;
    }

    bool applyHeaders(HttpRequest& request, const QVariantMap& headers)
    {
        for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
            if (it.value().userType() != QMetaType::QString) {
                return false;
            }
            const auto name = headerName(it.key()).toUtf8();
            const auto value = it.value().toString().toUtf8();
            request.withHeader(name, value);
            const auto nativeRequest = request.toNetworkRequest();
            if (!nativeRequest.hasRawHeader(name) || nativeRequest.rawHeader(name) != value) {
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
        case QMetaType::QVariantMap:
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

} // namespace

QmlHttpRequest::QmlHttpRequest(const QJSValue& options)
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
    if (!options.isUndefined() && !configure(options)) {
        m_errorString = tr("Invalid request options.");
    }
}

void QmlHttpRequest::registerQmlHttpRequest()
{
    // A trick to make QMLHttpRequest uncreatable inside QML declaratively yet it is creatable from
    // js script.
    // Each new expression creates its own request, so it's not single-instance
    qmlRegisterSingletonType(
        PROJECT_NAME,
        PROJECT_VERSION_MAJOR,
        PROJECT_VERSION_MINOR,
        "QMLHttpRequest",
        [](QQmlEngine*, QJSEngine* engine) { return engine->newQMetaObject<QmlHttpRequest>(); });
}

std::optional<HttpRequest> QmlHttpRequest::buildRequest(const Configuration& configuration)
{
    if (configuration.method < Get
        || configuration.method > Delete
        || configuration.timeoutMs < 0
        || (configuration.body.isValid() && !configuration.files.isEmpty())) {
        return std::nullopt;
    }

    HttpRequest request;
    if (!configuration.url.isEmpty()) {
        request.withUrl(configuration.url);
        if (!request.isValid()) {
            return std::nullopt;
        }
    }
    request.withMethod(static_cast<qhr::Method>(configuration.method))
        .withTimeout(std::chrono::milliseconds { configuration.timeoutMs });
    if (!applyHeaders(request, configuration.headers)
        || !applyBody(request, configuration.body)
        || !applyFiles(request, configuration.files)) {
        return std::nullopt;
    }
    return request;
}

bool QmlHttpRequest::isConfigurable() const
{
    return m_state == Idle && !m_dispatching;
}

bool QmlHttpRequest::applyConfiguration(Configuration configuration)
{
    if (!isConfigurable() || !buildRequest(configuration)) {
        return false;
    }

    const bool bodyChanged = m_configuration.body.userType() != configuration.body.userType()
                          || m_configuration.body != configuration.body;
    const auto changes = {
        m_configuration.url != configuration.url ? &QmlHttpRequest::urlChanged : nullptr,
        m_configuration.method != configuration.method ? &QmlHttpRequest::methodChanged : nullptr,
        m_configuration.timeoutMs != configuration.timeoutMs ? &QmlHttpRequest::timeoutMsChanged
                                                             : nullptr,
        m_configuration.headers != configuration.headers ? &QmlHttpRequest::requestHeadersChanged
                                                         : nullptr,
        bodyChanged ? &QmlHttpRequest::bodyChanged : nullptr,
        m_configuration.files != configuration.files ? &QmlHttpRequest::filesChanged : nullptr,
    };
    m_configuration = std::move(configuration);
    notify(this, changes);
    return true;
}

bool QmlHttpRequest::configure(const QJSValue& options)
{
    if (!isConfigurable() || !options.isObject() || options.isArray() || options.isCallable()) {
        return false;
    }
    const QPointer<QmlHttpRequest> self { this };
    const auto converted = options.toVariant();
    if (!self || !isConfigurable() || converted.userType() != QMetaType::QVariantMap) {
        return false;
    }
    const auto properties = converted.toMap();
    if (properties.contains(QStringLiteral("body"))
        && properties.contains(QStringLiteral("files"))) {
        return false;
    }

    auto updated = m_configuration;
    for (auto it = properties.cbegin(); it != properties.cend(); ++it) {
        const auto& key = it.key();
        const auto& value = it.value();
        if (key == QStringLiteral("url")) {
            const auto url = optionUrl(value);
            if (!url) {
                return false;
            }
            updated.url = *url;
        } else if (key == QStringLiteral("method")) {
            const auto method = optionInteger(value);
            if (!method || *method < Get || *method > Delete) {
                return false;
            }
            updated.method = static_cast<Method>(*method);
        } else if (key == QStringLiteral("timeoutMs")) {
            const auto timeout = optionInteger(value);
            if (!timeout) {
                return false;
            }
            updated.timeoutMs = *timeout;
        } else if (key == QStringLiteral("requestHeaders")
                   && value.userType() == QMetaType::QVariantMap) {
            updated.headers = value.toMap();
        } else if (key == QStringLiteral("body")) {
            updated.body = value;
            updated.files.clear();
        } else if (key == QStringLiteral("files") && value.userType() == QMetaType::QVariantList) {
            updated.files = value.toList();
            updated.body.clear();
        } else {
            return false;
        }
    }
    return applyConfiguration(std::move(updated));
}

bool QmlHttpRequest::setRequestHeader(const QString& name, const QString& value)
{
    auto updated = m_configuration;
    const auto normalizedName = headerName(name);
    for (auto it = updated.headers.begin(); it != updated.headers.end();) {
        if (headerName(it.key()).compare(normalizedName, Qt::CaseInsensitive) == 0) {
            it = updated.headers.erase(it);
        } else {
            ++it;
        }
    }
    updated.headers.insert(normalizedName, value);
    return applyConfiguration(std::move(updated));
}

bool QmlHttpRequest::addFile(const QString& fieldName, const QUrl& url)
{
    auto updated = m_configuration;
    updated.files.append(QVariantMap {
        { QStringLiteral("fieldName"), fieldName },
        { QStringLiteral("url"),       url       }
    });
    updated.body.clear();
    return applyConfiguration(std::move(updated));
}

bool QmlHttpRequest::send()
{
    if (!isConfigurable()) {
        return false;
    }

    const auto request = buildRequest(m_configuration);
    if (!request || !request->isValid()) {
        setError(tr("An absolute HTTP or HTTPS URL is required."));
        return false;
    }
    auto* const engine = qobject_cast<QQmlEngine*>(qjsEngine(this));
    if (engine == nullptr) {
        setError(tr("The request has no QML engine."));
        return false;
    }

    const QPointer<QmlHttpRequest> self { this };
    m_dispatching = true;
    auto resetDispatching = qScopeGuard([self] {
        if (self) {
            self->m_dispatching = false;
        }
    });
    auto reply = httpClient::send(*engine->networkAccessManager(), *request);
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
            &QmlHttpRequest::uploadProgressChanged);
    connect(m_reply.get(),
            &HttpReply::downloadProgressChanged,
            this,
            &QmlHttpRequest::downloadProgressChanged);
    connect(m_reply.get(), &HttpReply::metadataChanged, this, &QmlHttpRequest::metadataChanged);
    m_reply->onFinished(this,
                        [this](HttpReply::Completion result) { complete(std::move(result)); });
    m_elapsedUpdates.start(elapsedUpdateInterval);
    notify(this,
           { clearError ? &QmlHttpRequest::errorStringChanged : nullptr,
             &QmlHttpRequest::stateChanged });
    return true;
}

void QmlHttpRequest::abort()
{
    if (m_state == Running) {
        m_reply->abort();
    }
}

void QmlHttpRequest::complete(HttpReply::Completion completion)
{
    m_elapsedUpdates.stop();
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
    notify(this,
           { &QmlHttpRequest::stateChanged,
             &QmlHttpRequest::responseChanged,
             &QmlHttpRequest::elapsedMsChanged,
             errorChanged ? &QmlHttpRequest::errorStringChanged : nullptr,
             &QmlHttpRequest::finished });
}

void QmlHttpRequest::setError(QString error)
{
    if (m_errorString != error) {
        m_errorString = std::move(error);
        emit errorStringChanged();
    }
}

QJSValue QmlHttpRequest::json() const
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

QUrl QmlHttpRequest::url() const
{
    return m_configuration.url;
}

void QmlHttpRequest::setUrl(const QUrl& url)
{
    auto updated = m_configuration;
    updated.url = url;
    applyConfiguration(std::move(updated));
}

QmlHttpRequest::Method QmlHttpRequest::method() const
{
    return m_configuration.method;
}

void QmlHttpRequest::setMethod(Method method)
{
    auto updated = m_configuration;
    updated.method = method;
    applyConfiguration(std::move(updated));
}

int QmlHttpRequest::timeoutMs() const
{
    return m_configuration.timeoutMs;
}

void QmlHttpRequest::setTimeoutMs(int timeoutMs)
{
    auto updated = m_configuration;
    updated.timeoutMs = timeoutMs;
    applyConfiguration(std::move(updated));
}

QVariantMap QmlHttpRequest::requestHeaders() const
{
    return m_configuration.headers;
}

void QmlHttpRequest::setRequestHeaders(const QVariantMap& headers)
{
    auto updated = m_configuration;
    updated.headers = headers;
    applyConfiguration(std::move(updated));
}

QVariant QmlHttpRequest::body() const
{
    return m_configuration.body;
}

void QmlHttpRequest::setBody(const QVariant& body)
{
    const QPointer<QmlHttpRequest> self { this };
    auto converted = fromScript(body);
    if (!self) {
        return;
    }
    auto updated = m_configuration;
    updated.body = std::move(converted);
    updated.files.clear();
    applyConfiguration(std::move(updated));
}

QVariantList QmlHttpRequest::files() const
{
    return m_configuration.files;
}

void QmlHttpRequest::setFiles(const QVariantList& files)
{
    auto updated = m_configuration;
    updated.files = files;
    updated.body.clear();
    applyConfiguration(std::move(updated));
}

QmlHttpRequest::State QmlHttpRequest::state() const
{
    return m_state;
}

QString QmlHttpRequest::errorString() const
{
    return m_errorString;
}

double QmlHttpRequest::bytesSent() const
{
    return m_reply ? static_cast<double>(m_reply->uploadProgress().transferredBytes) : 0;
}

double QmlHttpRequest::bytesTotalToSend() const
{
    return m_reply ? static_cast<double>(m_reply->uploadProgress().totalBytes.value_or(-1)) : -1;
}

double QmlHttpRequest::bytesReceived() const
{
    return m_reply ? static_cast<double>(m_reply->downloadProgress().transferredBytes) : 0;
}

double QmlHttpRequest::bytesTotalToReceive() const
{
    return m_reply ? static_cast<double>(m_reply->downloadProgress().totalBytes.value_or(-1)) : -1;
}

double QmlHttpRequest::elapsedMs() const
{
    return m_reply ? static_cast<double>(m_reply->elapsed().count()) : 0;
}

int QmlHttpRequest::statusCode() const
{
    return m_reply ? m_reply->statusCode().value_or(0) : 0;
}

QVariantList QmlHttpRequest::responseHeaders() const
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

bool QmlHttpRequest::isClientError() const
{
    const int status = statusCode();
    return status >= firstClientError && status < firstServerError;
}

bool QmlHttpRequest::isServerError() const
{
    const int status = statusCode();
    return status >= firstServerError && status < pastLastHttpStatus;
}

QUrl QmlHttpRequest::responseUrl() const
{
    return m_response ? m_response->url() : QUrl {};
}

QString QmlHttpRequest::responseText() const
{
    return m_response ? m_response->text() : QString {};
}

QByteArray QmlHttpRequest::responseBody() const
{
    return m_response ? m_response->body() : QByteArray {};
}

} // namespace qhr
