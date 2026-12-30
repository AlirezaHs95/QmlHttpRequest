#pragma once

#include "qml_http_request_global.hpp"

#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonValue>
#include <QByteArray>
#include <QString>
#include <QList>
#include <QUrl>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QHttpHeaders>
#endif

#include <optional>


namespace qhr {

/*!
 * \brief Owns the final HTTP metadata, network error and payload captured from one reply.
 * Body conversions read the stored bytes and remain available after the reply is destroyed.
 */
class QHR_EXPORT HttpResponse
{
public:
    /*!
     * \brief Copies the metadata and consumes the remaining readable bytes, including error bodies.
     * \pre Call on the reply's owning thread. Leave the body unread to capture the entire payload.
     * A running reply produces an invalid, empty snapshot and its body remains unread.
     */
    explicit HttpResponse(QNetworkReply& reply);

    /*! \brief Returns true if a finished reply was captured, including a failed transfer. */
    [[nodiscard]] bool isValid() const noexcept;
    [[nodiscard]] QUrl url() const;

    /*! \brief Returns the received status when it is a valid HTTP code (100 through 599). */
    [[nodiscard]] std::optional<int> statusCode() const;

    /*! \brief Returns the HTTP status code, or zero when no HTTP status was received. */
    [[nodiscard]] int status() const;

    /*! \brief Returns true for a 2xx response received without a Qt network error. */
    [[nodiscard]] bool successful() const;
    [[nodiscard]] QNetworkReply::NetworkError error() const;
    [[nodiscard]] QString errorString() const;
    [[nodiscard]] QString reasonPhrase() const;
    [[nodiscard]] QList<QNetworkReply::RawHeaderPair> headers() const;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)

    /*! \brief Returns Qt's header snapshot with individual values for repeated fields. */
    [[nodiscard]] QHttpHeaders httpHeaders() const;
#endif
    [[nodiscard]] QByteArray body() const;

    /*! \brief Decodes the payload as UTF-8, replacing invalid sequences. */
    [[nodiscard]] QString text() const;

    /*! \brief Parses an object or array. Returns std::nullopt for any other payload. */
    [[nodiscard]] std::optional<QJsonDocument> json() const;

    /*! \brief Parses any JSON value, including null. Returns Undefined for malformed input. */
    [[nodiscard]] QJsonValue jsonValue() const;

    [[nodiscard]] bool ok() const;
    [[nodiscard]] bool created() const;
    [[nodiscard]] bool noContent() const;
    [[nodiscard]] bool badRequest() const;
    [[nodiscard]] bool unauthorized() const;
    [[nodiscard]] bool paymentRequired() const;
    [[nodiscard]] bool forbidden() const;
    [[nodiscard]] bool notFound() const;
    [[nodiscard]] bool methodNotAllowed() const;
    [[nodiscard]] bool requestTimeout() const;
    [[nodiscard]] bool serverError() const;
    [[nodiscard]] bool transportError() const;
    [[nodiscard]] bool canceled() const;

private:
    bool m_isValid { false };
    QUrl m_url;
    std::optional<int> m_statusCode;
    QNetworkReply::NetworkError m_error { QNetworkReply::NoError };
    QString m_errorString;
    QString m_reasonPhrase;
    QList<QNetworkReply::RawHeaderPair> m_headers;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QHttpHeaders m_httpHeaders;
#endif
    QByteArray m_body;
};

inline bool HttpResponse::isValid() const noexcept
{
    return m_isValid;
}

inline QUrl HttpResponse::url() const
{
    return m_url;
}

inline std::optional<int> HttpResponse::statusCode() const
{
    return m_statusCode;
}

inline int HttpResponse::status() const
{
    return m_statusCode.value_or(0);
}

inline bool HttpResponse::successful() const
{
    return status() >= 200 && status() < 300 && m_error == QNetworkReply::NoError;
}

inline QNetworkReply::NetworkError HttpResponse::error() const
{
    return m_error;
}

inline QString HttpResponse::errorString() const
{
    return m_errorString;
}

inline QString HttpResponse::reasonPhrase() const
{
    return m_reasonPhrase;
}

inline QList<QNetworkReply::RawHeaderPair> HttpResponse::headers() const
{
    return m_headers;
}

inline QByteArray HttpResponse::body() const
{
    return m_body;
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
inline QHttpHeaders HttpResponse::httpHeaders() const
{
    return m_httpHeaders;
}
#endif

inline bool HttpResponse::ok() const
{
    return status() == 200;
}

inline bool HttpResponse::created() const
{
    return status() == 201;
}

inline bool HttpResponse::noContent() const
{
    return status() == 204;
}

inline bool HttpResponse::badRequest() const
{
    return status() == 400;
}

inline bool HttpResponse::unauthorized() const
{
    return status() == 401;
}

inline bool HttpResponse::paymentRequired() const
{
    return status() == 402;
}

inline bool HttpResponse::forbidden() const
{
    return status() == 403;
}

inline bool HttpResponse::notFound() const
{
    return status() == 404;
}

inline bool HttpResponse::methodNotAllowed() const
{
    return status() == 405;
}

inline bool HttpResponse::requestTimeout() const
{
    return status() == 408;
}

inline bool HttpResponse::serverError() const
{
    return status() >= 500 && status() < 600;
}

inline bool HttpResponse::transportError() const
{
    return isValid() && status() == 0;
}

inline bool HttpResponse::canceled() const
{
    return m_error == QNetworkReply::OperationCanceledError;
}

} // namespace qhr
