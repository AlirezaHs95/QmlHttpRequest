#pragma once

#include "http_response.hpp"
#include "qml_http_request_global.hpp"

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <chrono>
#include <functional>
#include <optional>


namespace qhr {

/*!
 * \brief Tracks a dispatched HTTP transfer and retains its final result.
 *
 * \invariant
 * - The result is published at most once and remains readable after Qt releases the reply.
 * - Subscribers are always called even if the reply is already finished
 *
 * \note Use this object and its completion receivers on the network reply's thread.
 */
class QHR_EXPORT HttpReply final : public QObject
{
    Q_OBJECT

public:
    enum class Outcome {
        Completed,
        Aborted,
        TimedOut,
        TransportError,
    };

    /*! \brief The latest byte counts reported by Qt, with an empty total while it is unknown. */
    struct Progress
    {
        qint64 transferredBytes { 0 };
        std::optional<qint64> totalBytes;
    };

    struct Completion
    {
        Outcome outcome;
        std::optional<HttpResponse> response;
    };

    /*!
     * \brief Takes responsibility for aborting and scheduling deletion of the native reply.
     * The network manager keeps its Qt ownership. Destroying this handle cancels the transfer
     * and suppresses pending completion callbacks.
     * \pre Attach once on the reply's owning thread, with auto-deletion disabled and its body
     * unread. Control the transfer through this handle after attachment.
     */
    explicit HttpReply(QNetworkReply& reply, QObject* parent = nullptr);
    ~HttpReply() override;

    HttpReply(const HttpReply&) = delete;
    HttpReply& operator=(const HttpReply&) = delete;
    HttpReply(HttpReply&&) = delete;
    HttpReply& operator=(HttpReply&&) = delete;

    /*!
     * \brief Requests cancellation. Repeated calls and calls after completion have no effect.
     */
    void abort();

    [[nodiscard]] Progress uploadProgress() const noexcept;
    [[nodiscard]] Progress downloadProgress() const noexcept;

    /*!
     * \brief Returns the monotonic time since attachment, frozen at completion.
     */
    [[nodiscard]] std::chrono::milliseconds elapsed() const noexcept;

    [[nodiscard]] std::optional<int> statusCode() const noexcept;
    [[nodiscard]] QList<QNetworkReply::RawHeaderPair> headers() const;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    [[nodiscard]] QHttpHeaders httpHeaders() const;
#endif

    /*!
     * \brief Returns the stored result immediately, or std::nullopt during the transfer.
     * A finished native reply provides a snapshot even if no HTTP status was received.
     */
    [[nodiscard]] std::optional<Completion> result() const;

    /*!
     * \brief Queues one delivery to \a receiver, including for a result already available.
     * Empty callbacks are ignored. Delivery requires both this handle and the receiver to survive.
     * \pre The receiver stays on this handle's thread, which must process queued events.
     */
    void onFinished(QPointer<QObject> receiver, std::function<void(Completion)> callback);

signals:
    void uploadProgressChanged();
    void downloadProgressChanged();
    void elapsedChanged();
    void metadataChanged();

private:
    Q_SIGNAL void completionReady();

    void updateMetadata();
    void finish();
    void complete(Completion completion, std::chrono::milliseconds duration);
    [[nodiscard]] QPointer<QNetworkReply> detachReply();

private:
    QPointer<QNetworkReply> m_reply;
    bool m_abortRequested { false };
    bool m_legacyTimeoutEnabled { false };
    std::chrono::steady_clock::time_point m_startedAt { std::chrono::steady_clock::now() };
    std::chrono::milliseconds m_finishedElapsed { 0 };
    Progress m_uploadProgress;
    Progress m_downloadProgress;
    std::optional<int> m_statusCode;
    QList<QNetworkReply::RawHeaderPair> m_headers;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QHttpHeaders m_httpHeaders;
#endif
    std::optional<Completion> m_completion;
};

} // namespace qhr
