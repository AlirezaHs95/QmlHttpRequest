#include "qml_integration/qml_http_request.hpp"

#include <QQmlNetworkAccessManagerFactory>
#include <QNetworkAccessManager>
#include <QTemporaryFile>
#include <QQmlComponent>
#include <QNetworkReply>
#include <QMetaProperty>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QPointer>

#include <memory>

#include <gtest/gtest.h>


namespace {

class TestNetworkReply final : public QNetworkReply
{
public:
    TestNetworkReply(const QNetworkRequest& request, QObject* parent)
        : QNetworkReply(parent)
    {
        setRequest(request);
        setUrl(request.url());
        open(ReadOnly);
    }

    void finish(NetworkError error = NoError)
    {
        if (error == NoError) {
            setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
        } else {
            setError(error, QStringLiteral("Test network error"));
        }
        setFinished(true);
        emit finished();
    }

    void abort() override { finish(OperationCanceledError); }

protected:
    qint64 readData(char*, qint64) override { return -1; }
};

class TestNetworkManager final : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;

    Operation lastOperation { UnknownOperation };
    QByteArray requestBody;
    QPointer<TestNetworkReply> reply;

protected:
    QNetworkReply* createRequest(Operation operation,
                                 const QNetworkRequest& request,
                                 QIODevice* outgoingData) override
    {
        requestBody = outgoingData ? outgoingData->readAll() : QByteArray {};
        reply = new TestNetworkReply(request, this);
        lastOperation = operation;
        return reply;
    }
};

class TestNetworkFactory final : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager* create(QObject* parent) override
    {
        return new TestNetworkManager(parent);
    }
};

class TestQMLHttpRequest : public ::testing::Test
{
protected:
    void SetUp() override;
    std::unique_ptr<QObject> createObject(const QByteArray& source);

    TestNetworkFactory networkFactory;
    QQmlEngine engine;
};

void TestQMLHttpRequest::SetUp()
{
    engine.setNetworkAccessManagerFactory(&networkFactory);
#if QT_VERSION_MAJOR == 5
    static const bool registered = [] {
        qhr::QMLHttpRequest::registerQMLHttpRequest();
        return true;
    }();
    Q_UNUSED(registered);
#else
    engine.addImportPath(QStringLiteral(QHR_TEST_IMPORT_PATH));
#endif
}

std::unique_ptr<QObject> TestQMLHttpRequest::createObject(const QByteArray& source)
{
    QQmlComponent component(&engine);
    component.setData("import QtQml 2.15\nimport QMLHttpRequest 1.1\n" + source,
                      QUrl(QStringLiteral("qrc:/RequestTest.qml")));
    EXPECT_TRUE(component.isReady()) << component.errorString().toStdString();
    return std::unique_ptr<QObject>(component.create());
}

TEST_F(TestQMLHttpRequest, ConstructsFromJavaScriptWithoutSending)
{
    const auto object = createObject(R"qml(
            QtObject {
                property var request: new QMLHttpRequest({
                    url: "http://127.0.0.1:1/",
                    method: "POST",
                    timeout: 3000
                })
                property bool initialized: request.state === QMLHttpRequest.Idle
                    && request.errorString === ""
                property bool requiresNew: {
                    try {
                        QMLHttpRequest();
                    } catch (error) {
                        return true;
                    }
                    return false;
                }
            }
        )qml");
    ASSERT_TRUE(object);
    EXPECT_TRUE(object->property("initialized").toBool());
    EXPECT_TRUE(object->property("requiresNew").toBool());
    EXPECT_FALSE(static_cast<TestNetworkManager*>(engine.networkAccessManager())->reply);
}

TEST_F(TestQMLHttpRequest, SendsConstructorOptions)
{
    const auto object = createObject(R"qml(
            QtObject {
                id: root

                property var request: new QMLHttpRequest({
                    method: "POST",
                    url: "https://example.org/options",
                    headers: { "X-Source": "constructor" },
                    timeout: 3000,
                    body: { value: 42 }
                })
                property bool dispatched: false
                readonly property bool receiving: request.downloading
                property bool sawFinalResponse: false
                property int callbackCount: 0

                Component.onCompleted: {
                    const request = root.request;
                    request.onFinished = function()
                    {
                        root.sawFinalResponse = this === root.request
                            && this.state === QMLHttpRequest.Completed
                            && this.statusCode === 200 && !this.downloading && !this.send();
                        this.onFinished = null;
                        root.callbackCount += 1;
                    };
                    root.dispatched = request.send();
                }
            }
        )qml");
    ASSERT_TRUE(object);
    ASSERT_TRUE(object->property("dispatched").toBool());
    auto* const manager = static_cast<TestNetworkManager*>(engine.networkAccessManager());
    ASSERT_TRUE(manager->reply);
    const auto sent = manager->reply->request();
    EXPECT_EQ(manager->lastOperation, QNetworkAccessManager::PostOperation);
    EXPECT_EQ(sent.url(), QUrl("https://example.org/options"));
    EXPECT_EQ(sent.transferTimeout(), 3000);
    EXPECT_EQ(sent.rawHeader("X-Source"), QByteArray("constructor"));
    EXPECT_EQ(sent.rawHeader("Content-Type"), QByteArray("application/json"));
    EXPECT_EQ(manager->requestBody, QByteArray(R"({"value":42})"));

    auto* const request =
        qobject_cast<qhr::QMLHttpRequest*>(object->property("request").value<QObject*>());
    ASSERT_TRUE(request);
    EXPECT_EQ(request->state(), qhr::QMLHttpRequest::Running);
    EXPECT_EQ(object->property("callbackCount").toInt(), 0);
    EXPECT_FALSE(object->property("receiving").toBool());

    QSignalSpy downloading(request, &qhr::QMLHttpRequest::downloadingChanged);
    QSignalSpy progress(request, &qhr::QMLHttpRequest::downloadProgressChanged);
    manager->reply->downloadProgress(0, 40);
    ASSERT_TRUE(progress.wait(1000));
    EXPECT_EQ(downloading.count(), 0);
    EXPECT_FALSE(object->property("receiving").toBool());

    manager->reply->downloadProgress(10, 40);
    ASSERT_TRUE(progress.wait(1000));
    EXPECT_EQ(downloading.count(), 1);
    EXPECT_TRUE(object->property("receiving").toBool());

    manager->reply->downloadProgress(20, 40);
    ASSERT_TRUE(progress.wait(1000));
    EXPECT_EQ(downloading.count(), 1);

    QSignalSpy callback(object.get(), SIGNAL(callbackCountChanged()));
    manager->reply->finish();
    ASSERT_TRUE(callback.wait(1000));
    EXPECT_EQ(object->property("callbackCount").toInt(), 1);
    EXPECT_TRUE(object->property("sawFinalResponse").toBool());
    EXPECT_EQ(downloading.count(), 2);
    EXPECT_FALSE(object->property("receiving").toBool());
    EXPECT_TRUE(request->onFinished().isNull());
    EXPECT_EQ(request->state(), qhr::QMLHttpRequest::Completed);
    EXPECT_EQ(request->statusCode(), 200);
    EXPECT_FALSE(request->send());
}

TEST_F(TestQMLHttpRequest, SendsStepByStepRequest)
{
    const auto object = createObject(R"qml(
            QtObject {
                id: root

                property var request: new QMLHttpRequest()
                property bool dispatched: false
                property int callbackState: -1

                Component.onCompleted: {
                    const request = root.request;
                    request.onFinished = function()
                    {
                        root.callbackState = -2;
                    };
                    request.onFinished = function()
                    {
                        root.callbackState = this.state;
                    };
                    root.dispatched = !request.send()
                        && !request.setRequestHeader("X-Source", "premature")
                        && request.open("put", "https://example.org/draft")
                        && request.setRequestHeader("X-Discarded", "old")
                        && request.setTimeout(1200)
                        && request.open("put", "https://example.org/steps")
                        && !request.open("INVALID", "https://example.org/invalid")
                        && request.setRequestHeader("X-Source", "initial")
                        && request.setRequestHeader("x-source", "steps")
                        && !request.setTimeout(-1)
                        && !request.setTimeout(1.5)
                        && request.send("payload");
                }
            }
        )qml");
    ASSERT_TRUE(object);
    ASSERT_TRUE(object->property("dispatched").toBool());
    auto* const manager = static_cast<TestNetworkManager*>(engine.networkAccessManager());
    ASSERT_TRUE(manager->reply);
    const auto sent = manager->reply->request();
    EXPECT_EQ(manager->lastOperation, QNetworkAccessManager::PutOperation);
    EXPECT_EQ(sent.url(), QUrl("https://example.org/steps"));
    EXPECT_EQ(sent.transferTimeout(), 1200);
    EXPECT_FALSE(sent.hasRawHeader("X-Discarded"));
    EXPECT_EQ(sent.rawHeader("X-Source"), QByteArray("steps"));
    EXPECT_EQ(manager->requestBody, QByteArray("payload"));

    auto* const request =
        qobject_cast<qhr::QMLHttpRequest*>(object->property("request").value<QObject*>());
    ASSERT_TRUE(request);
    EXPECT_FALSE(request->setTimeout(0));
    EXPECT_EQ(object->property("callbackState").toInt(), -1);
    QSignalSpy downloading(request, &qhr::QMLHttpRequest::downloadingChanged);
    manager->reply->downloadProgress(1, 10);
    ASSERT_TRUE(downloading.wait(1000));
    EXPECT_TRUE(request->downloading());
    QSignalSpy callback(object.get(), SIGNAL(callbackStateChanged()));
    request->abort();
    ASSERT_TRUE(callback.wait(1000));
    EXPECT_EQ(object->property("callbackState").toInt(), qhr::QMLHttpRequest::Aborted);
    EXPECT_EQ(request->state(), qhr::QMLHttpRequest::Aborted);
    EXPECT_FALSE(request->downloading());
}

TEST_F(TestQMLHttpRequest, ExposesReadOnlyObservationsAndWritableOnFinished)
{
    const auto& metaObject = qhr::QMLHttpRequest::staticMetaObject;
    EXPECT_EQ(metaObject.indexOfSignal("finished()"), -1);
    const int onFinishedIndex = metaObject.indexOfProperty("onFinished");
    ASSERT_GE(onFinishedIndex, metaObject.propertyOffset());
    for (const auto* name : { "url",
                              "method",
                              "headers",
                              "requestHeaders",
                              "timeout",
                              "timeoutMs",
                              "body",
                              "files" }) {
        EXPECT_EQ(metaObject.indexOfProperty(name), -1) << name;
    }
    for (int index = metaObject.propertyOffset(); index < metaObject.propertyCount(); ++index) {
        const auto property = metaObject.property(index);
        EXPECT_EQ(property.isWritable(), index == onFinishedIndex) << property.name();
    }
}

TEST_F(TestQMLHttpRequest, SendsMultipartBodyInsteadOfConstructorBody)
{
    QTemporaryFile file;
    ASSERT_TRUE(file.open());
    ASSERT_EQ(file.write("upload contents"), 15);
    file.close();
    engine.rootContext()->setContextProperty("uploadUrl", QUrl::fromLocalFile(file.fileName()));

    const auto object = createObject(R"qml(
            QtObject {
                id: root

                property var request: new QMLHttpRequest({
                    method: "POST",
                    url: "https://example.org/upload",
                    body: { original: true }
                })
                property bool dispatched: false

                Component.onCompleted: root.dispatched = root.request.send({
                    type: "multipart/form-data",
                    files: [{ fieldName: "attachment", url: uploadUrl }]
                });
            }
        )qml");
    ASSERT_TRUE(object);
    ASSERT_TRUE(object->property("dispatched").toBool());
    auto* const manager = static_cast<TestNetworkManager*>(engine.networkAccessManager());
    ASSERT_TRUE(manager->reply);
    EXPECT_TRUE(
        manager->reply->request().rawHeader("Content-Type").startsWith("multipart/form-data;"));
    EXPECT_TRUE(manager->requestBody.contains("name=\"attachment\""));
    EXPECT_TRUE(manager->requestBody.contains("upload contents"));
    EXPECT_FALSE(manager->requestBody.contains("original"));
}

TEST_F(TestQMLHttpRequest, RejectsInvalidOptionsAndReportsTransferFailures)
{
    using Request = qhr::QMLHttpRequest;
    for (const auto error :
         { QNetworkReply::TimeoutError, QNetworkReply::ConnectionRefusedError }) {
        const auto object = createObject(R"qml(
                QtObject {
                    id: root

                    property var request: new QMLHttpRequest({
                        url: "https://example.org/invalid",
                        timeout: -1
                    })
                    property bool dispatched: false
                    property int callbackState: -1
                    property string callbackError: ""

                    Component.onCompleted: {
                        const request = root.request;
                        request.onFinished = function()
                        {
                            root.callbackError = this.errorString;
                            root.callbackState = this.state;
                        };
                        const optionsError = request.errorString;
                        root.dispatched = optionsError !== ""
                            && !request.send() && request.errorString === optionsError
                            && request.open("GET", "https://example.org/retry")
                            && request.errorString === ""
                            && request.send();
                    }
                }
            )qml");
        ASSERT_TRUE(object);
        ASSERT_TRUE(object->property("dispatched").toBool());
        auto* const manager = static_cast<TestNetworkManager*>(engine.networkAccessManager());
        ASSERT_TRUE(manager->reply);
        EXPECT_EQ(manager->reply->url(), QUrl("https://example.org/retry"));

        auto* const request = qobject_cast<Request*>(object->property("request").value<QObject*>());
        ASSERT_TRUE(request);
        EXPECT_EQ(object->property("callbackState").toInt(), -1);
        QSignalSpy downloading(request, &Request::downloadingChanged);
        manager->reply->downloadProgress(1, 10);
        ASSERT_TRUE(downloading.wait(1000));
        EXPECT_TRUE(request->downloading());
        QSignalSpy callback(object.get(), SIGNAL(callbackStateChanged()));
        manager->reply->finish(error);
        ASSERT_TRUE(callback.wait(1000));
        const auto expectedState =
            error == QNetworkReply::TimeoutError ? Request::TimedOut : Request::TransportError;
        EXPECT_EQ(object->property("callbackState").toInt(), expectedState);
        EXPECT_EQ(request->state(), expectedState);
        EXPECT_FALSE(object->property("callbackError").toString().isEmpty());
        EXPECT_FALSE(request->downloading());
    }
}

TEST_F(TestQMLHttpRequest, RejectsDeclarativeCreation)
{
    QQmlComponent component(&engine);
    component.setData("import QMLHttpRequest 1.1\nQMLHttpRequest {}",
                      QUrl(QStringLiteral("qrc:/DeclarativeTest.qml")));
    ASSERT_TRUE(component.isError());
    ASSERT_FALSE(component.errors().isEmpty());
    EXPECT_EQ(component.errors().constFirst().line(), 2) << component.errorString().toStdString();
}

} // namespace
