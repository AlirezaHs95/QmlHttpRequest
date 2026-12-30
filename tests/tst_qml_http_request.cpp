#include "qml_http_request.hpp"

#include <QQmlComponent>
#include <QQmlEngine>

#include <memory>

#include <gtest/gtest.h>


namespace {

class TestQmlHttpRequest : public ::testing::Test
{
protected:
    void SetUp() override;

    QQmlEngine engine;
};

void TestQmlHttpRequest::SetUp()
{
#if QT_VERSION_MAJOR == 5
    static const bool registered = [] {
        qhr::QmlHttpRequest::registerQmlHttpRequest();
        return true;
    }();
    Q_UNUSED(registered);
#else
    engine.addImportPath(QStringLiteral(QHR_TEST_IMPORT_PATH));
#endif
}

TEST_F(TestQmlHttpRequest, ConstructsFromJavaScriptWithoutSending)
{
    QQmlComponent component(&engine);
    component.setData(R"qml(
            import QtQml 2.15
            import QMLHttpRequest 1.1

            QtObject {
                property var request: new QMLHttpRequest({
                    url: "http://127.0.0.1:1/",
                    method: QMLHttpRequest.Post,
                    timeoutMs: 3000
                })
                property bool initialized: request.state === QMLHttpRequest.Idle
                    && request.method === QMLHttpRequest.Post && request.timeoutMs === 3000
                property bool invalidOptionsIgnored: !request.configure({ timeoutMs: -1 })
                    && request.timeoutMs === 3000
                property bool requiresNew: {
                    try {
                        QMLHttpRequest();
                    } catch (error) {
                        return true;
                    }
                    return false;
                }
            }
        )qml",
                      QUrl(QStringLiteral("qrc:/ConstructorTest.qml")));
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
    const std::unique_ptr<QObject> object(component.create());
    ASSERT_TRUE(object);
    EXPECT_TRUE(object->property("initialized").toBool());
    EXPECT_TRUE(object->property("invalidOptionsIgnored").toBool());
    EXPECT_TRUE(object->property("requiresNew").toBool());
}

TEST_F(TestQmlHttpRequest, RejectsDeclarativeCreation)
{
    QQmlComponent component(&engine);
    component.setData("import QMLHttpRequest 1.1\nQMLHttpRequest {}",
                      QUrl(QStringLiteral("qrc:/DeclarativeTest.qml")));
    ASSERT_TRUE(component.isError());
    ASSERT_FALSE(component.errors().isEmpty());
    EXPECT_EQ(component.errors().constFirst().line(), 2) << component.errorString().toStdString();
}

} // namespace
