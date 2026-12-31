#pragma once

#include "qml_http_request_global.hpp"
#include "http_request.hpp"
#include "http_reply.hpp"

#include <QVariantList>
#include <QJSValue>
#include <QVariant>
#include <QObject>
#include <QTimer>

#include <optional>
#include <memory>


namespace qhr {

/*!
 * \brief JavaScript-owned facade for configuring, sending and observing one HTTP transfer.
 * Configure the request in the constructor or with open(), setRequestHeader(), and setTimeout().
 * Only an explicit send() starts a transfer.
 * A finished request retains its response until the facade is destroyed.
 */
class QHR_EXPORT QMLHttpRequest final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(double bytesSent READ bytesSent NOTIFY uploadProgressChanged)
    Q_PROPERTY(double bytesTotalToSend READ bytesTotalToSend NOTIFY uploadProgressChanged)
    Q_PROPERTY(double bytesReceived READ bytesReceived NOTIFY downloadProgressChanged)
    Q_PROPERTY(double bytesTotalToReceive READ bytesTotalToReceive NOTIFY downloadProgressChanged)
    Q_PROPERTY(double elapsedMs READ elapsedMs NOTIFY elapsedMsChanged)

    Q_PROPERTY(int statusCode READ statusCode NOTIFY metadataChanged)
    Q_PROPERTY(QVariantList responseHeaders READ responseHeaders NOTIFY metadataChanged)
    Q_PROPERTY(bool isClientError READ isClientError NOTIFY metadataChanged)
    Q_PROPERTY(bool isServerError READ isServerError NOTIFY metadataChanged)
    Q_PROPERTY(QUrl responseUrl READ responseUrl NOTIFY responseChanged)
    Q_PROPERTY(QString responseText READ responseText NOTIFY responseChanged)
    Q_PROPERTY(QByteArray responseBody READ responseBody NOTIFY responseChanged)

public:
    enum State {
        Idle,
        Running,
        Completed,
        Aborted,
        TimedOut,
        TransportError,
    };
    Q_ENUM(State)

    /*! \brief Accepts an optional object with method, url, headers, timeout, and body. */
    Q_INVOKABLE explicit QMLHttpRequest(const QVariant& options = {});

    static void registerQMLHttpRequest();

    /*!
     * \brief Sets the HTTP method and absolute HTTP(S) URL while idle.
     * A successful call clears any previous headers and body and retains the timeout.
     */
    Q_INVOKABLE bool open(const QString& method, const QUrl& url);

    /*! \brief Sets or replaces a header on an idle request with a configured URL. */
    Q_INVOKABLE bool setRequestHeader(const QString& name, const QString& value);

    /*! \brief Sets the inactivity timeout in whole milliseconds while idle. */
    Q_INVOKABLE bool setTimeout(const QVariant& timeout);

    /*!
     * \brief Starts the configured transfer asynchronously, optionally overriding its body.
     * \return True once dispatched. A dispatch failure leaves the request idle for retry.
     */
    Q_INVOKABLE bool send(const QVariant& body = {});

    Q_INVOKABLE void abort();

    /*! \brief Parses the stored response, returning undefined when it contains no valid JSON. */
    Q_INVOKABLE QJSValue json() const;

    [[nodiscard]] State state() const;
    [[nodiscard]] QString errorString() const;
    [[nodiscard]] double bytesSent() const;
    [[nodiscard]] double bytesTotalToSend() const;
    [[nodiscard]] double bytesReceived() const;
    [[nodiscard]] double bytesTotalToReceive() const;
    [[nodiscard]] double elapsedMs() const;
    [[nodiscard]] int statusCode() const;
    [[nodiscard]] QVariantList responseHeaders() const;
    [[nodiscard]] bool isClientError() const;
    [[nodiscard]] bool isServerError() const;
    [[nodiscard]] QUrl responseUrl() const;
    [[nodiscard]] QString responseText() const;
    [[nodiscard]] QByteArray responseBody() const;

signals:
    void stateChanged();
    void errorStringChanged();
    void uploadProgressChanged();
    void downloadProgressChanged();
    void elapsedMsChanged();
    void metadataChanged();
    void responseChanged();
    void finished();

private:
    bool configureFromOptions(const QVariantMap& options);
    [[nodiscard]] bool isConfigurable() const;
    void complete(HttpReply::Completion completion);
    void setError(QString error);

    HttpRequest m_request;
    QVariant m_body;
    State m_state { Idle };
    bool m_dispatching { false };
    QString m_errorString;
    std::optional<HttpResponse> m_response;
    std::unique_ptr<HttpReply> m_reply;
    QTimer m_elapsedUpdates;
};

} // namespace qhr
