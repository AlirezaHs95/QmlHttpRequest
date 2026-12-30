#pragma once

#include "qml_http_request_global.hpp"
#include "http_reply.hpp"

#include <memory>


class QNetworkAccessManager;

namespace qhr {

class HttpRequest;

namespace httpClient {

    /*!
     * \brief Dispatches a snapshot of \a request asynchronously using \a manager.
     * \pre Call on the manager's thread. Use and destroy the returned handle on that thread.
     * \return An owning handle, or nullptr if the request could not be dispatched. Invalid
     * requests and requests with files that cannot be opened are rejected before network I/O.
     * Transfer failures are reported through the handle.
     */
    [[nodiscard]] QHR_EXPORT std::unique_ptr<HttpReply> send(QNetworkAccessManager& manager,
                                                             const HttpRequest& request);

} // namespace httpClient
} // namespace qhr
