// A short confirmation at the foot of the window: it slides in, stays long enough
// to read, and leaves on its own.
import QtQuick
import Vespera

Rectangle {
    id: root
    function show(message) {
        label.text = message;
        root.shown = true;
        hide.interval = 2200 + message.length * 30;
        hide.restart();
    }
    property bool shown: false

    anchors.horizontalCenter: parent.horizontalCenter
    y: parent.height - height - Theme.s5 + (shown ? 0 : 16)
    width: Math.min(label.implicitWidth + Theme.s5 * 2, parent.width - Theme.s5 * 2)
    height: label.implicitHeight + Theme.s3 * 2
    radius: Theme.rMd
    color: Theme.mix(Style.base, "#000000", 0.25)
    border.width: 1
    border.color: Theme.alpha(Style.accent, 0.45)
    opacity: shown ? 1 : 0
    visible: opacity > 0.01
    Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
    Behavior on y { NumberAnimation { duration: Theme.durMed; easing.type: Easing.OutCubic } }

    Text {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, root.parent.width - Theme.s5 * 4)
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        color: Style.text
        font.family: Style.monoFamily
        font.pixelSize: Theme.fLabel
    }
    Timer { id: hide; onTriggered: root.shown = false }
}
