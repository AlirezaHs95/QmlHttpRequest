#pragma once

#include "qml_http_request_global.hpp"

#include <QNetworkRequest>
#include <QByteArray>
#include <QString>
#include <QList>
#include <QMap>
#include <QUrl>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAnyStringView>
#include <QHttpHeaders>

#endif

#include <chrono>
#include <limits>


namespace qhr {

enum class Method : char {
    Get,
    Post,
    Put,
    Patch,
    Delete,
};

enum class TokenType : char {
    Bearer,
    JWT,
};

/*!
 * \brief Builds an HTTP request through chainable configuration calls.
 * Defaults to GET and a 30-second inactivity timeout. Copies can be configured independently.
 * Invalid configuration arguments leave the previous setting intact and chaining can continue.
 * The body can contain raw bytes or multipart file attachments.
 */
class QHR_EXPORT HttpRequest
{
public:
    struct FilePart
    {
        QString fieldName;
        QString filePath;
    };

    HttpRequest();
    HttpRequest(const HttpRequest&) = default;
    HttpRequest& operator=(const HttpRequest&) = default;
    HttpRequest(HttpRequest&&) noexcept = default;
    HttpRequest& operator=(HttpRequest&&) noexcept = default;

    /*! \brief Accepts an absolute HTTP(S) destination with a host. */
    HttpRequest& withUrl(const QUrl& url);
    HttpRequest& withMethod(Method method) noexcept;

    /*! \brief Sets the Authorization header for a nonempty token of a recognized type. */
    HttpRequest& withToken(const QString& token, TokenType type = TokenType::Bearer);

    /*!
     * \brief Replaces a header case-insensitively. ContentType also names Content-Type.
     * Invalid field names and values containing prohibited control characters are ignored.
     */
    HttpRequest& withHeader(const QByteArray& header, const QByteArray& value);

    /*! \brief Merges a batch of headers. An invalid entry leaves the current headers intact. */
    HttpRequest& withHeaders(const QMap<QByteArray, QByteArray>& headers);

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    /*! \brief Replaces all occurrences of a recognized header. Invalid input is ignored. */
    HttpRequest& withHeader(QHttpHeaders::WellKnownHeader header, QAnyStringView value);

    /*! \brief Merges fields by name, preserving repeated entries in their supplied order. */
    HttpRequest& withHeaders(const QHttpHeaders& headers);

    [[nodiscard]] QHttpHeaders httpHeaders() const;
#endif

    HttpRequest& asJson();
    HttpRequest& acceptJson();

    /*!
     * \brief Sets the inactivity timeout after converting \a timeout to milliseconds. Zero clears
     * the request-specific timeout.
     * Accepts finite durations in [0, INT_MAX] milliseconds. Fractional milliseconds are truncated.
     */
    template <typename Rep, typename Period>
    HttpRequest& withTimeout(std::chrono::duration<Rep, Period> timeout);

    /*! \brief Appends query items to the current URL, retaining existing items and duplicate keys.
     */
    HttpRequest& withQuery(const QMap<QString, QString>& queries);

    /*! \brief Sets the raw body and clears file attachments. */
    HttpRequest& withBody(const QByteArray& body);

    /*!
     * \brief Appends a local file as a multipart form field and clears the raw body.
     * Repeating a field name adds another file under that name. Relative paths are resolved
     * when configured, and the files are opened at dispatch. Empty or malformed arguments are
     * ignored.
     */
    HttpRequest& withFile(const QString& fieldName, const QString& filePath);

    /*! \brief Returns true once an absolute HTTP(S) destination with a host is configured. */
    [[nodiscard]] bool isValid() const;
    [[nodiscard]] QNetworkRequest toNetworkRequest() const;
    [[nodiscard]] Method method() const noexcept;
    [[nodiscard]] QByteArray body() const;
    [[nodiscard]] QList<FilePart> files() const;

    /*! \brief Renders the method, URL and headers (including credentials) for a POSIX shell. */
    [[nodiscard]] QString toCurl() const;

private:
    QNetworkRequest m_request;
    Method m_method { Method::Get };
    QByteArray m_body;
    QList<FilePart> m_files;
};

template <typename Rep, typename Period>
HttpRequest& HttpRequest::withTimeout(std::chrono::duration<Rep, Period> timeout)
{
    const std::chrono::duration<long double, std::milli> milliseconds = timeout;
    if (milliseconds.count() >= 0 && milliseconds.count() <= std::numeric_limits<int>::max()) {
        m_request.setTransferTimeout(static_cast<int>(milliseconds.count()));
    }
    return *this;
}

inline QNetworkRequest HttpRequest::toNetworkRequest() const
{
    return m_request;
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
inline QHttpHeaders HttpRequest::httpHeaders() const
{
    return m_request.headers();
}
#endif

inline Method HttpRequest::method() const noexcept
{
    return m_method;
}

inline QByteArray HttpRequest::body() const
{
    return m_body;
}

} // namespace qhr
