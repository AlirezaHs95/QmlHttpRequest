#pragma once

#include "qml_http_request_global.hpp"
#include "http_request.hpp"
#include "http_reply.hpp"

#include <QVariantList>
#include <QVariantMap>
#include <QQmlEngine>
#include <QJSValue>
#include <QObject>
#include <QTimer>

#include <optional>
#include <memory>


namespace qhr {

/*!
 * \brief JavaScript-owned facade for configuring, sending and observing one HTTP transfer.
 * The constructor configures the draft. Only an explicit send() starts a transfer.
 * A finished request retains its response until the facade is destroyed.
 */
class QHR_EXPORT QMLHttpRequest final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QUrl url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(Method method READ method WRITE setMethod NOTIFY methodChanged)
    Q_PROPERTY(int timeoutMs READ timeoutMs WRITE setTimeoutMs NOTIFY timeoutMsChanged)
    Q_PROPERTY(QVariantMap requestHeaders READ requestHeaders WRITE setRequestHeaders NOTIFY
                   requestHeadersChanged)
    Q_PROPERTY(QVariant body READ body WRITE setBody NOTIFY bodyChanged)
    Q_PROPERTY(QVariantList files READ files WRITE setFiles NOTIFY filesChanged)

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
    enum Method : int {
        Get = static_cast<int>(qhr::Method::Get),
        Post = static_cast<int>(qhr::Method::Post),
        Put = static_cast<int>(qhr::Method::Put),
        Patch = static_cast<int>(qhr::Method::Patch),
        Delete = static_cast<int>(qhr::Method::Delete),
    };
    Q_ENUM(Method)

    enum State {
        Idle,
        Running,
        Completed,
        Aborted,
        TimedOut,
        TransportError,
    };
    Q_ENUM(State)

    Q_INVOKABLE explicit QMLHttpRequest(const QVariant& options = {});

    static void registerQMLHttpRequest();

    /*! \brief Applies the supplied options atomically while idle. */
    Q_INVOKABLE bool configure(const QJSValue& options);

    Q_INVOKABLE bool setRequestHeader(const QString& name, const QString& value);
    Q_INVOKABLE bool addFile(const QString& fieldName, const QUrl& url);

    /*!
     * \brief Starts the configured transfer asynchronously.
     * \return True once dispatched. A dispatch failure leaves the request idle for retry.
     */
    Q_INVOKABLE bool send();

    Q_INVOKABLE void abort();

    /*! \brief Parses the stored response, returning undefined when it contains no valid JSON. */
    Q_INVOKABLE QJSValue json() const;

    [[nodiscard]] QUrl url() const;
    void setUrl(const QUrl& url);
    [[nodiscard]] Method method() const;
    void setMethod(Method method);
    [[nodiscard]] int timeoutMs() const;
    void setTimeoutMs(int timeoutMs);
    [[nodiscard]] QVariantMap requestHeaders() const;
    void setRequestHeaders(const QVariantMap& headers);
    [[nodiscard]] QVariant body() const;
    void setBody(const QVariant& body);
    [[nodiscard]] QVariantList files() const;
    void setFiles(const QVariantList& files);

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
    void urlChanged();
    void methodChanged();
    void timeoutMsChanged();
    void requestHeadersChanged();
    void bodyChanged();
    void filesChanged();
    void stateChanged();
    void errorStringChanged();
    void uploadProgressChanged();
    void downloadProgressChanged();
    void elapsedMsChanged();
    void metadataChanged();
    void responseChanged();
    void finished();

private:
    struct Configuration
    {
        QUrl url;
        Method method { Get };
        int timeoutMs { HttpRequest {}.toNetworkRequest().transferTimeout() };
        QVariantMap headers;
        QVariant body;
        QVariantList files;
    };

    [[nodiscard]] static std::optional<HttpRequest>
        buildRequest(const Configuration& configuration);
    [[nodiscard]] bool isConfigurable() const;
    bool applyConfiguration(Configuration configuration);
    void complete(HttpReply::Completion completion);
    void setError(QString error);

    Configuration m_configuration;
    State m_state { Idle };
    bool m_dispatching { false };
    QString m_errorString;
    std::optional<HttpResponse> m_response;
    std::unique_ptr<HttpReply> m_reply;
    QTimer m_elapsedUpdates;
};

} // namespace qhr
