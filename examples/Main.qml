import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import QHRExamples


ApplicationWindow {
    id: root
    visible: true
    width: 600
    height: 400
    title: "QHRExamples"

    component RequestPanel : ColumnLayout {
        id: reqPanel
        signal clicked()
        readonly property alias logBox: ta

        TextArea {
            id: ta
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        Button {
            Layout.fillWidth: true
            text: "Send"
            onClicked: reqPanel.clicked()
        }
    }


    RowLayout {
        anchors.fill: parent

        RequestPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            onClicked: PostExample.testPost(logBox)
        }
    }
}
