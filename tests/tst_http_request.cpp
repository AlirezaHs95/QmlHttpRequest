#include <gtest/gtest.h>

#include "http/http_request.hpp"


using namespace std::chrono_literals;

TEST(HttpRequestTest, CreateHttpRequest)
{
    const QUrl url { QStringLiteral("https://example.com") };
    auto request = qhr::HttpRequest()
                       .withMethod(qhr::Method::Get)
                       .withUrl(url)
                       .withTimeout(10s)
                       .withToken("abcdeABCDE")
                       .withHeader("User-Agent", "Qt/Qml")
                       .withHeaders({
                           { "Accept",       "application/json" },
                           { "Content-Type", "application/json" },
    });

    const QByteArray also_valid { "!#$%&'*+-.^_`|~" };
    for (const auto& ch : also_valid) {
        request.withHeader(QByteArray(1, ch), "V");
    }

    EXPECT_EQ(request.method(), qhr::Method::Get);

    const QNetworkRequest net_req { request.toNetworkRequest() };

    EXPECT_EQ(net_req.url(), url);
    EXPECT_EQ(net_req.rawHeader("Authorization"), "Bearer abcdeABCDE");
    EXPECT_EQ(net_req.rawHeader("Accept"), "application/json");
    EXPECT_EQ(net_req.rawHeader("Content-Type"), "application/json");
    EXPECT_EQ(net_req.rawHeader("User-Agent"), "Qt/Qml");
    EXPECT_EQ(net_req.transferTimeout(), std::chrono::milliseconds(10s).count());
    for (const auto& ch : also_valid) {
        EXPECT_EQ(net_req.hasRawHeader(QByteArray(1, ch)), true);
    }
}

TEST(HttpRequestTest, TestAsMethods)
{
    const auto request { qhr::HttpRequest().asJson().acceptJson() };

    EXPECT_EQ(request.toNetworkRequest().rawHeader("Content-Type"), "application/json");
    EXPECT_EQ(request.toNetworkRequest().rawHeader("Accept"), "application/json");
}

TEST(HttpRequestTest, InvalidHttpHeaders)
{
    const QMap<QByteArray, QByteArray> invalid_headers {
        { "Header\n", "Value" },
        { "Header\r", "Value" },
        { "Header\t", "Value" },
    };
    const auto request { qhr::HttpRequest().withHeaders(invalid_headers) };

    const QNetworkRequest req = request.toNetworkRequest();
    for (auto&& [header, v] : invalid_headers.asKeyValueRange()) {
        EXPECT_STREQ(req.rawHeader(header).constData(), "");
    }
}

#if QT_VERSION > QT_VERSION_CHECK(6, 8, 0)
TEST(HttpRequestTest, HttpHeadersTest)
{
    QHttpHeaders headers;
    headers.append("Dummy-Header", "Dummy-Value");
    headers.append("Content", "Json");
    headers.append("Header-1", "Value-1");
    headers.append("Header-1", "Value-1.1");

    const auto request { qhr::HttpRequest()
                             .withHeader(QHttpHeaders::WellKnownHeader::Accept, "Any")
                             .withHeader(QHttpHeaders::WellKnownHeader::Accept, "bad\r\nValue")
                             .withHeaders(headers) };

    const QHttpHeaders snapshot { request.httpHeaders() };

    EXPECT_EQ(snapshot.values("Accept").size(), 1);
    EXPECT_STREQ(snapshot.value(QHttpHeaders::WellKnownHeader::Accept).toByteArray().constData(),
                 "Any");
    EXPECT_STREQ(snapshot.value("Dummy-Header").toByteArray().constData(), "Dummy-Value");
    EXPECT_STREQ(snapshot.value("Content").toByteArray().constData(), "Json");
    EXPECT_EQ(snapshot.values("Header-1"), (QList<QByteArray> { "Value-1", "Value-1.1" }));
}
#endif
