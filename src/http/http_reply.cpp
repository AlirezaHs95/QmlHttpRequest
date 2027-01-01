#include "http_reply.hpp"

#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QThread>
#include <QVariant>

#include <utility>


namespace qhr {
namespace {

    using namespace std::chrono_literals;

    constexpr int firstHttpStatus = 100;
    constexpr int firstHttpErrorStatus = 400;
    constexpr int pastLastHttpStatus = 600;

    std::optional<int> readStatusCode(const QNetworkReply& reply)
    {
        bool hasStatus = false;
        const int status =
            reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(&hasStatus);
        if (hasStatus && status >= firstHttpStatus && status < pastLastHttpStatus) {
            return status;
        }
        return std::nullopt;
    }

    bool updateProgress(HttpReply::Progress& progress, qint64 transferredBytes, qint64 totalBytes)
    {
        const auto total = totalBytes < 0 ? std::nullopt : std::optional { totalBytes };
        if (progress.transferredBytes == transferredBytes && progress.totalBytes == total) {
            return false;
        }
        progress = { .transferredBytes = transferredBytes, .totalBytes = total };
        return true;
    }

    bool hasLegacyTransferTimeout(const QNetworkReply& reply)
    {
        // Older Qt HTTP backends use abort() for their inactivity timer. An attached reply is
        // controlled exclusively through HttpReply, so an unrequested cancellation with an enabled
        // timeout comes from that timer. Qt 6.11 reports TimeoutError for the native timer.
        if constexpr (QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)) {
            return false;
        }
        const auto* const manager = reply.manager();
        return reply.request().transferTimeout() > 0
            || (manager != nullptr && manager->transferTimeout() > 0);
    }

    bool isHttpStatusError(QNetworkReply::NetworkError error, int status)
    {
        if (status < firstHttpErrorStatus) {
            return false;
        }

        // Qt reports received HTTP error statuses through the same enum as transport failures.
        using enum QNetworkReply::NetworkError;
        switch (error) {
        case ContentAccessDenied:
        case ContentOperationNotPermittedError:
        case ContentNotFoundError:
        case AuthenticationRequiredError:
        case ContentConflictError:
        case ContentGoneError:
        case UnknownContentError:
        case InternalServerError:
        case OperationNotImplementedError:
        case ServiceUnavailableError:
        case UnknownServerError:
            return true;
        case ProtocolInvalidOperationError:
            return status == 400 || status == 418;
        case ProxyAuthenticationRequiredError:
            return status == 407;
        default:
            return false;
        }
    }

} // namespace

HttpReply::HttpReply(QNetworkReply& reply, QObject* parent)
    : QObject { parent }
    , m_reply { &reply }
{
    Q_ASSERT(thread() == QThread::currentThread());
    Q_ASSERT(reply.thread() == thread());
    m_legacyTimeoutEnabled = hasLegacyTransferTimeout(reply);

    connect(&reply, &QNetworkReply::finished, this, &HttpReply::finish);
    connect(&reply, &QObject::destroyed, this, [this] {
        complete(
            Completion {
                .outcome = m_abortRequested ? Outcome::Aborted : Outcome::TransportError,
                .response = std::nullopt,
            },
            elapsed());
    });
    connect(&reply, &QNetworkReply::metaDataChanged, this, &HttpReply::updateMetadata);
    connect(&reply, &QNetworkReply::uploadProgress, this, [this](qint64 bytes, qint64 total) {
        if (updateProgress(m_uploadProgress, bytes, total)) {
            QMetaObject::invokeMethod(this,
                                      &HttpReply::uploadProgressChanged,
                                      Qt::QueuedConnection);
        }
    });
    connect(&reply, &QNetworkReply::downloadProgress, this, [this](qint64 bytes, qint64 total) {
        if (updateProgress(m_downloadProgress, bytes, total)) {
            QMetaObject::invokeMethod(this,
                                      &HttpReply::downloadProgressChanged,
                                      Qt::QueuedConnection);
        }
    });

    if (reply.isFinished()) {
        finish();
        return;
    }
}

HttpReply::~HttpReply()
{
    m_finishedElapsed = 0ms;
    const auto reply = detachReply();
    if (reply && !reply->isFinished()) {
        reply->abort();
    }
    if (reply) {
        reply->deleteLater();
    }
}

void HttpReply::abort()
{
    if (!m_reply || m_reply->isFinished() || m_abortRequested) {
        return;
    }

    m_abortRequested = true;
    m_reply->abort();
}

HttpReply::Progress HttpReply::uploadProgress() const noexcept
{
    return m_uploadProgress;
}

HttpReply::Progress HttpReply::downloadProgress() const noexcept
{
    return m_downloadProgress;
}

std::chrono::milliseconds HttpReply::elapsed() const noexcept
{
    if (m_completion) {
        return m_finishedElapsed;
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()
                                                                 - m_startedAt);
}

std::optional<int> HttpReply::statusCode() const noexcept
{
    return m_statusCode;
}

QList<QNetworkReply::RawHeaderPair> HttpReply::headers() const
{
    return m_headers;
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
QHttpHeaders HttpReply::httpHeaders() const
{
    return m_httpHeaders;
}
#endif

std::optional<HttpReply::Completion> HttpReply::result() const
{
    return m_completion;
}

void HttpReply::onFinished(QPointer<QObject> receiver, std::function<void(Completion)> callback)
{
    Q_ASSERT(thread() == QThread::currentThread());
    Q_ASSERT(receiver && receiver->thread() == thread());

    if (!receiver || !callback) {
        return;
    }

    auto deliver = [reply = QPointer { this }, callback = std::move(callback)] {
        if (reply && reply->m_completion) {
            callback(*reply->m_completion);
        }
    };
    if (m_completion) {
        QMetaObject::invokeMethod(receiver, std::move(deliver), Qt::QueuedConnection);
        return;
    }

    connect(this,
            &HttpReply::completionReady,
            receiver,
            [receiver, deliver = std::move(deliver)]() mutable {
                QMetaObject::invokeMethod(receiver, std::move(deliver), Qt::QueuedConnection);
            });
}

void HttpReply::updateMetadata()
{
    const auto status = readStatusCode(*m_reply);
    const auto& headers = m_reply->rawHeaderPairs();
    const bool rawMetadataChanged = m_statusCode != status || m_headers != headers;
    m_statusCode = status;
    m_headers = headers;

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    auto httpHeaders = m_reply->headers();
    const bool typedHeadersChanged = m_httpHeaders.toListOfPairs() != httpHeaders.toListOfPairs();
    m_httpHeaders = std::move(httpHeaders);
#else
    constexpr bool typedHeadersChanged = false;
#endif
    if (rawMetadataChanged || typedHeadersChanged) {
        QMetaObject::invokeMethod(this, &HttpReply::metadataChanged, Qt::QueuedConnection);
    }
}

void HttpReply::finish()
{
    const auto duration = elapsed();
    updateMetadata();
    HttpResponse response { *m_reply };
    const auto error = response.error();

    auto outcome = Outcome::TransportError;
    if (m_abortRequested) {
        outcome = Outcome::Aborted;
    } else if (error == QNetworkReply::TimeoutError
               || error == QNetworkReply::ProxyTimeoutError
               || (m_legacyTimeoutEnabled && error == QNetworkReply::OperationCanceledError)) {
        outcome = Outcome::TimedOut;
    } else if (response.statusCode()
               && (error == QNetworkReply::NoError
                   || isHttpStatusError(error, response.status()))) {
        outcome = Outcome::Completed;
    }

    complete({ .outcome = outcome, .response = std::move(response) }, duration);
}

void HttpReply::complete(Completion completion, std::chrono::milliseconds duration)
{
    if (m_completion) {
        return;
    }

    m_finishedElapsed = duration;
    m_completion.emplace(std::move(completion));
    if (const auto reply = detachReply()) {
        reply->deleteLater();
    }

    QMetaObject::invokeMethod(this, &HttpReply::elapsedChanged, Qt::QueuedConnection);
    emit completionReady();
    disconnect(this, &HttpReply::completionReady, nullptr, nullptr);
}

QPointer<QNetworkReply> HttpReply::detachReply()
{
    auto reply = std::exchange(m_reply, {});
    if (reply) {
        disconnect(reply.data(), nullptr, this, nullptr);
    }
    return reply;
}

} // namespace qhr
