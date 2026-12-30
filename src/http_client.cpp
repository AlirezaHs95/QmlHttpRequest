#include "http_client.hpp"
#include "http_request.hpp"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QHttpMultiPart>
#include <QNetworkReply>
#include <QMimeDatabase>
#include <QScopeGuard>
#include <QByteArray>
#include <QHttpPart>
#include <QFileInfo>
#include <QVariant>
#include <QPointer>
#include <QThread>
#include <QList>
#include <QFile>

#include <memory>


namespace qhr::httpClient {
namespace {

    QNetworkReply* dispatch(QNetworkAccessManager& manager,
                            const QNetworkRequest& request,
                            Method method,
                            const QByteArray& body)
    {
        switch (method) {
        case Method::Get:
            if (body.isEmpty()) {
                return manager.get(request);
            }
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
            return manager.get(request, body);
#else
            return manager.sendCustomRequest(request, QByteArrayLiteral("GET"), body);
#endif
        case Method::Post:
            return manager.post(request, body);
        case Method::Put:
            return manager.put(request, body);
        case Method::Patch:
            return manager.sendCustomRequest(request, QByteArrayLiteral("PATCH"), body);
        case Method::Delete:
            if (body.isEmpty()) {
                return manager.deleteResource(request);
            }
            return manager.sendCustomRequest(request, QByteArrayLiteral("DELETE"), body);
        }
        return nullptr;
    }

    QNetworkReply* dispatchMultipart(QNetworkAccessManager& manager,
                                     const QNetworkRequest& request,
                                     Method method,
                                     QHttpMultiPart& multipart)
    {
        switch (method) {
        case Method::Get:
            return manager.sendCustomRequest(request, QByteArrayLiteral("GET"), &multipart);
        case Method::Post:
            return manager.post(request, &multipart);
        case Method::Put:
            return manager.put(request, &multipart);
        case Method::Patch:
            return manager.sendCustomRequest(request, QByteArrayLiteral("PATCH"), &multipart);
        case Method::Delete:
            return manager.sendCustomRequest(request, QByteArrayLiteral("DELETE"), &multipart);
        }
        return nullptr;
    }

    QByteArray quoteDispositionParameter(const QString& value)
    {
        auto encoded = value.toUtf8();
        encoded.replace("\\", "\\\\");
        encoded.replace("\"", "\\\"");
        return '"' + encoded + '"';
    }

    std::unique_ptr<QHttpMultiPart> makeMultipart(const QList<HttpRequest::FilePart>& files)
    {
        auto multipart = std::make_unique<QHttpMultiPart>(QHttpMultiPart::FormDataType);
        const QMimeDatabase mimeDatabase;

        for (const auto& attachment : files) {
            const QFileInfo fileInfo { attachment.filePath };
            auto file = std::make_unique<QFile>(attachment.filePath);
            if (!fileInfo.isFile() || !file->open(QIODevice::ReadOnly)) {
                return nullptr;
            }

            QHttpPart part;
            const auto disposition = QByteArrayLiteral("form-data; name=")
                                   + quoteDispositionParameter(attachment.fieldName)
                                   + QByteArrayLiteral("; filename=")
                                   + quoteDispositionParameter(fileInfo.fileName());
            part.setRawHeader(QByteArrayLiteral("Content-Disposition"), disposition);
            const auto mimeType =
                mimeDatabase.mimeTypeForFile(fileInfo, QMimeDatabase::MatchExtension);
            part.setHeader(QNetworkRequest::ContentTypeHeader, mimeType.name());
            part.setBodyDevice(file.get());
            multipart->append(part);
            file->setParent(multipart.get());
            file.release();
        }
        return multipart;
    }

} // namespace

std::unique_ptr<HttpReply> send(QNetworkAccessManager& manager, const HttpRequest& request)
{
    Q_ASSERT(manager.thread() == QThread::currentThread());
    if (!request.isValid()) {
        return nullptr;
    }

    auto networkRequest = request.toNetworkRequest();
    // HttpReply reads the finished reply and schedules its deletion.
    networkRequest.setAttribute(QNetworkRequest::AutoDeleteReplyOnFinishAttribute, false);

    std::unique_ptr<QHttpMultiPart> multipart;
    if (const auto files = request.files(); !files.isEmpty()) {
        multipart = makeMultipart(files);
        if (!multipart) {
            return nullptr;
        }
        // Qt fills in the multipart boundary and framing from the upload device.
        networkRequest.setRawHeader(QByteArrayLiteral("Content-Type"), {});
        networkRequest.setRawHeader(QByteArrayLiteral("Content-Length"), {});
    }

    const QPointer<QNetworkReply> nativeReply {
        multipart ? dispatchMultipart(manager, networkRequest, request.method(), *multipart)
                  : dispatch(manager, networkRequest, request.method(), request.body())
    };
    if (!nativeReply) {
        return nullptr;
    }

    // Guard for exceptions
    auto cleanup = qScopeGuard([&nativeReply] {
        if (nativeReply && !nativeReply->isFinished()) {
            nativeReply->abort();
        }
        if (nativeReply) {
            nativeReply->deleteLater();
        }
    });
    if (multipart) {
        multipart->setParent(nativeReply.data());
        multipart.release();
    }
    auto reply = std::make_unique<HttpReply>(*nativeReply);
    cleanup.dismiss();
    return reply;
}

} // namespace qhr::httpClient
