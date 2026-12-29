#include "http_response.hpp"

#include <QNetworkRequest>
#include <QVariant>

#if QT_VERSION < QT_VERSION_CHECK(6, 9, 0)
#include <QJsonArray>
#endif


namespace qhr {

HttpResponse::HttpResponse(QNetworkReply& reply)
{
    if (!reply.isFinished()) {
        return;
    }

    m_url = reply.url();
    m_error = reply.error();
    if (m_error != QNetworkReply::NoError) {
        m_errorString = reply.errorString();
    }
    bool hasStatus = false;
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(&hasStatus);
    if (hasStatus && status >= 100 && status < 600) {
        m_statusCode = status;
    }
    m_reasonPhrase = reply.attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
    m_headers = reply.rawHeaderPairs();
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    m_httpHeaders = reply.headers();
#endif
    if (reply.isReadable()) {
        m_body = reply.readAll();
    }
    m_isValid = true;
}

QString HttpResponse::text() const
{
    return QString::fromUtf8(m_body.constData(), m_body.size());
}

std::optional<QJsonDocument> HttpResponse::json() const
{
    const auto document = QJsonDocument::fromJson(m_body);
    return document.isNull() ? std::nullopt : std::optional { document };
}

QJsonValue HttpResponse::jsonValue() const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    return QJsonValue::fromJson(m_body);
#else
    // Older Qt parses only documents. A single-element array also admits scalar roots.
    const auto payload = m_body.startsWith("\xef\xbb\xbf") ? m_body.mid(3) : m_body;
    const auto values = QJsonDocument::fromJson('[' + payload + ']').array();
    return values.size() == 1 ? values.first() : QJsonValue(QJsonValue::Undefined);
#endif
}

} // namespace qhr
