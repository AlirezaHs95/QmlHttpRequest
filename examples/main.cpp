#include <QQmlApplicationEngine>
#include <QGuiApplication>
#include <QString>


int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral(QHR_EXAMPLE_IMPORT_PATH));
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule("QHRExamples", "Main");
    return app.exec();
}
