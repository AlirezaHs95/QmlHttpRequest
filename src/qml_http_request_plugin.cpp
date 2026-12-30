#include "qml_http_request.hpp"

#include <QQmlExtensionPlugin>


class QMLHttpRequestPlugin final : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)

public:
    void registerTypes(const char* uri) override;
};

void QMLHttpRequestPlugin::registerTypes(const char* /*uri*/)
{
    qhr::QmlHttpRequest::registerQmlHttpRequest();
}

#include "qml_http_request_plugin.moc"
