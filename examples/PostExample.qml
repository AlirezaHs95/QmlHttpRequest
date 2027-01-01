pragma Singleton

import QtQuick
import QtQuick.Controls

import QMLHttpRequest


QtObject {
    id: root

    /*!
     * Creates a simple POST request to https://httpbingo.org/
     */
    function testPost(logBox: TextArea) : void
    {
        if (!logBox) {
            return;
        }

        const request = new QMLHttpRequest(
                          {
                              "method": "POST",
                              "url": "https://httpbingo.org/post",
                              "headers": {
                                  "Content-Type": "*/*",
                                  "Accept": "*/*",
                              }
                          });
        _sendRequest(request, logBox);
    }

    function _sendRequest(qhr: QMLHttpRequest, logBox: TextArea) : void
    {
        qhr.stateChanged.connect(root, () => {
                                     switch(qhr.state) {
                                         case QMLHttpRequest.Running:
                                            logBox.append("POST request started");
                                     }
                                 });
        qhr.onFinished = () => {
            logBox.append("POST request ");
        };
    }
}
