#include "http_request.hpp"

#include <QStringList>
#include <QUrlQuery>
#include <QFileInfo>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QMetaEnum>
#endif

#include <string_view>
#include <print>


namespace qhr {
namespace {

    bool isHttpUrl(const QUrl& url)
    {
        return url.isValid()
            && !url.host().isEmpty()
            && (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https"));
    }

    bool isHttpToken(const QByteArray& value)
    {
        return !value.isEmpty() && std::ranges::all_of(value, [](char ch) {
            constexpr std::string_view punctuation { "!#$%&'*+-.^_`|~" };
            return (ch >= 'A' && ch <= 'Z')
                || (ch >= 'a' && ch <= 'z')
                || (ch >= '0' && ch <= '9')
                || punctuation.find(ch) != std::string_view::npos;
        });
    }

    bool isValidHeader(const QByteArray& name, const QByteArray& value)
    {
        return isHttpToken(name)
            && std::ranges::none_of(value, [](unsigned char ch) {
                   return (ch < ' ' && ch != '\t') || ch == 0x7f;
               });
    }

    void setHeader(QNetworkRequest& request, const QByteArray& header, const QByteArray& value)
    {
        const QByteArray name = header == "ContentType" ? QByteArray("Content-Type") : header;
        request.setRawHeader(name, value.isNull() ? QByteArray("") : value);
    }

    const char* methodName(Method method) noexcept
    {
        switch (method) {
        case Method::Get:
            return "GET";
        case Method::Post:
            return "POST";
        case Method::Put:
            return "PUT";
        case Method::Patch:
            return "PATCH";
        case Method::Delete:
            return "DELETE";
        }
        return nullptr;
    }

    QString shellQuote(QString argument)
    {
        argument.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
        return QLatin1Char('\'') + argument + QLatin1Char('\'');
    }

} // namespace

HttpRequest::HttpRequest()
{
    withTimeout(std::chrono::seconds { 30 });
}

bool HttpRequest::isValid() const
{
    return isHttpUrl(m_request.url());
}

HttpRequest& HttpRequest::withUrl(const QUrl& url)
{
    if (isHttpUrl(url)) {
        m_request.setUrl(url);
    }
    return *this;
}

HttpRequest& HttpRequest::withMethod(Method method) noexcept
{
    if (methodName(method) != nullptr) {
        m_method = method;
    }
    return *this;
}

HttpRequest& HttpRequest::withToken(const QString& token, TokenType type)
{
    if (token.isEmpty()) {
        return *this;
    }
    switch (type) {
    case TokenType::Bearer:
        return withHeader("Authorization", "Bearer " + token.toUtf8());
    case TokenType::JWT:
        return withHeader("Authorization", "JWT " + token.toUtf8());
    }
    return *this;
}

HttpRequest& HttpRequest::withHeader(const QByteArray& header, const QByteArray& value)
{
    if (isValidHeader(header, value)) {
        setHeader(m_request, header, value);
    }
    return *this;
}

HttpRequest& HttpRequest::withHeaders(const QMap<QByteArray, QByteArray>& headers)
{
    QNetworkRequest updated = m_request;
    for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
        if (!isValidHeader(it.key(), it.value())) {
            continue; // Skip this header
        }
        setHeader(updated, it.key(), it.value());
    }
    m_request.swap(updated);
    return *this;
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
HttpRequest& HttpRequest::withHeader(QHttpHeaders::WellKnownHeader header, QAnyStringView value)
{
    const auto names = QMetaEnum::fromType<QHttpHeaders::WellKnownHeader>();
    if (!names.valueToKey(std::to_underlying(header))) {
        return *this;
    }
    auto updated = m_request.headers();
    if (updated.replaceOrAppend(header, value)) {
        m_request.setHeaders(std::move(updated));
    }
    return *this;
}

HttpRequest& HttpRequest::withHeaders(const QHttpHeaders& headers)
{
    if (headers.isEmpty()) {
        return *this;
    }
    auto updated = m_request.headers();
    for (qsizetype i = 0; i < headers.size(); ++i) {
        updated.removeAll(headers.nameAt(i));
    }
    for (qsizetype i = 0; i < headers.size(); ++i) {
        if (!updated.append(headers.nameAt(i), QLatin1StringView(headers.valueAt(i)))) {
            continue; // Add next header
        }
    }
    m_request.setHeaders(std::move(updated));
    return *this;
}
#endif

HttpRequest& HttpRequest::asJson()
{
    return withHeader("Content-Type", "application/json");
}

HttpRequest& HttpRequest::acceptJson()
{
    return withHeader("Accept", "application/json");
}

HttpRequest& HttpRequest::withQuery(const QMap<QString, QString>& queries)
{
    QUrl url = m_request.url();
    QUrlQuery query(url);
    for (auto it = queries.cbegin(); it != queries.cend(); ++it) {
        query.addQueryItem(it.key(), it.value());
    }
    url.setQuery(query);
    m_request.setUrl(url);
    return *this;
}

HttpRequest& HttpRequest::withBody(const QByteArray& body)
{
    m_body = body;
    m_files.clear();
    return *this;
}

HttpRequest& HttpRequest::withFile(const QString& fieldName, const QString& filePath)
{
    if (fieldName.isEmpty() || filePath.isEmpty() || filePath.contains(QChar::Null)) {
        return *this;
    }

    const QFileInfo fileInfo { filePath };
    const auto fileName = fileInfo.fileName();
    const auto disposition = QByteArrayLiteral("Content-Disposition");
    if (fileName.isEmpty()
        || !isValidHeader(disposition, fieldName.toUtf8())
        || !isValidHeader(disposition, fileName.toUtf8())) {
        return *this;
    }

    m_files.append(FilePart { .fieldName = fieldName, .filePath = fileInfo.absoluteFilePath() });
    m_body.clear();
    return *this;
}

QList<HttpRequest::FilePart> HttpRequest::files() const
{
    return m_files;
}

QString HttpRequest::toCurl() const
{
    QStringList arguments { QStringLiteral("curl"),
                            QStringLiteral("-X"),
                            QString::fromLatin1(methodName(m_method)),
                            shellQuote(m_request.url().toString(QUrl::FullyEncoded)) };
    const auto appendHeader = [&](const QByteArray& name, const QByteArray& value) {
        // curl uses "Name;" to send an explicitly empty field.
        const QByteArray field = name + (value.isEmpty() ? QByteArray(";") : ": " + value);
        arguments << QStringLiteral("-H") << shellQuote(QString::fromUtf8(field));
    };
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    const auto fields = httpHeaders().toListOfPairs();
    for (const auto& [name, value] : fields) {
        appendHeader(name, value);
    }
#else
    const auto names = m_request.rawHeaderList();
    for (const auto& name : names) {
        appendHeader(name, m_request.rawHeader(name));
    }
#endif
    return arguments.join(QLatin1Char(' '));
}

} // namespace qhr
