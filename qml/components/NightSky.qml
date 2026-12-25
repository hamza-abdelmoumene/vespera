// The night sky: every song you have listened to, as a star. Artists are
// constellations, the brightest stars are the songs you play most, and each one
// keeps the colour its album had. Hover to see which song it is; scroll to zoom,
// drag to move. The song playing now pulses.
//
// The sky is painted once onto a Canvas and only repainted when the journal, the
// view or the theme changes, so leaving it open costs next to nothing.
import QtQuick
import Vespera

Item {
    id: root
    property bool open: false
    property bool animate: true
    signal requestClose()

    visible: fade.opacity > 0.01
    enabled: open

    property var stars: open || visible ? Journal.stars : []
    property int hovered: -1
    property bool confirmClear: false

    // the sky's extent, in layout units, decides the scale that shows all of it
    readonly property real reach: {
        let r = 0.6;
        for (let i = 0; i < stars.length; i++)
            r = Math.max(r, Math.hypot(stars[i].x, stars[i].y));
        return r + 0.35;
    }
    property real zoom: 1
    property real panX: 0
    property real panY: 0
    readonly property real unit: Math.min(area.width, area.height) / 2 / reach * zoom
    function sx(s) { return area.width / 2 + panX + s.x * unit; }
    function sy(s) { return area.height / 2 + panY + s.y * unit; }
    function size(s) { return 1.5 + Math.min(5.5, Math.sqrt(s.plays) * 1.15); }

    function resetView() { zoom = 1; panX = 0; panY = 0; }
    onOpenChanged: {
        hovered = -1;
        confirmClear = false;
        if (open) resetView();
    }
    onVisibleChanged: if (visible) canvas.requestPaint()
    onStarsChanged: { hovered = -1; canvas.requestPaint(); }
    onUnitChanged: canvas.requestPaint()
    onPanXChanged: canvas.requestPaint()
    onPanYChanged: canvas.requestPaint()

    Item {
        id: fade
        anchors.fill: parent
        opacity: root.open ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.durSlow; easing.type: Easing.InOutQuad } }

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: Theme.mix("#03040a", Style.base, 0.35) }
                GradientStop { position: 1.0; color: Theme.mix(Style.base, Style.accent, 0.07) }
            }
        }

        Item {
            id: area
            anchors { fill: parent; topMargin: 96; bottomMargin: 56 }

            Canvas {
                id: canvas
                // over the whole window, so zoomed-in stars run under the header
                x: 0; y: -area.y
                width: root.width; height: root.height
                renderStrategy: Canvas.Cooperative

                function ink(c, a) { return Qt.rgba(c.r, c.g, c.b, a); }
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    const top = area.y;

                    // far dust: a fixed scatter that gives the emptiness depth
                    let seed = 9;
                    const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
                    for (let i = 0; i < 260; i++) {
                        ctx.fillStyle = ink(Style.text, 0.05 + rnd() * 0.17);
                        const d = rnd() < 0.85 ? 1 : 1.7;
                        ctx.fillRect(rnd() * width, rnd() * height, d, d);
                    }

                    const s = root.stars;
                    // constellation lines, song to song in order of discovery
                    const last = {};
                    ctx.lineWidth = 1;
                    for (let i = 0; i < s.length; i++) {
                        const p = last[s[i].group];
                        if (p !== undefined) {
                            ctx.strokeStyle = ink(s[i].color, 0.4);
                            ctx.beginPath();
                            ctx.moveTo(root.sx(s[p]), top + root.sy(s[p]));
                            ctx.lineTo(root.sx(s[i]), top + root.sy(s[i]));
                            ctx.stroke();
                        }
                        last[s[i].group] = i;
                    }
                    for (let i = 0; i < s.length; i++) {
                        const x = root.sx(s[i]), y = top + root.sy(s[i]), r = root.size(s[i]);
                        if (x < -40 || y < -40 || x > width + 40 || y > height + 40) continue;
                        const c = s[i].color;
                        // glow as two soft discs: cheaper than a gradient per star
                        ctx.fillStyle = ink(c, 0.07);
                        ctx.beginPath(); ctx.arc(x, y, r * 3.6, 0, Math.PI * 2); ctx.fill();
                        ctx.fillStyle = ink(c, 0.17);
                        ctx.beginPath(); ctx.arc(x, y, r * 2, 0, Math.PI * 2); ctx.fill();
                        ctx.fillStyle = Theme.mix(c, "#ffffff", 0.45);
                        ctx.beginPath(); ctx.arc(x, y, r, 0, Math.PI * 2); ctx.fill();
                        // the ones on heavy rotation get the four-pointed glint
                        if (s[i].plays >= 8) {
                            ctx.strokeStyle = ink(c, 0.55);
                            ctx.beginPath();
                            ctx.moveTo(x - r * 3.4, y); ctx.lineTo(x + r * 3.4, y);
                            ctx.moveTo(x, y - r * 3.4); ctx.lineTo(x, y + r * 3.4);
                            ctx.stroke();
                        }
                    }
                }
                Connections { target: Style; function onSceneChanged() { canvas.requestPaint(); } }
            }

            // the song playing now
            Rectangle {
                id: pulse
                readonly property var star: Journal.currentStar >= 0 && Journal.currentStar < root.stars.length
                                            ? root.stars[Journal.currentStar] : null
                visible: star !== null
                width: star ? root.size(star) * 2 + 14 : 0
                height: width; radius: width / 2
                x: star ? root.sx(star) - width / 2 : 0
                y: star ? root.sy(star) - height / 2 : 0
                color: "transparent"
                border.width: 1.5
                border.color: Style.accent
                SequentialAnimation on scale {
                    running: root.open && root.animate && pulse.visible && !Style.reduceMotion
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.85; to: 1.25; duration: 1500; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 1.25; to: 0.85; duration: 1500; easing.type: Easing.InOutSine }
                }
            }

            MouseArea {
                id: ma
                anchors { fill: parent; topMargin: -40; bottomMargin: -area.anchors.bottomMargin }
                hoverEnabled: true
                property real px: 0
                property real py: 0
                cursorShape: pressed ? Qt.ClosedHandCursor : root.hovered >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                onPressed: (m) => { px = m.x - root.panX; py = m.y - root.panY; }
                onPositionChanged: (m) => {
                    if (pressed) { root.panX = m.x - px; root.panY = m.y - py; return; }
                    const mx = m.x, my = m.y + y;
                    let best = -1, bd = 20 * 20;
                    for (let i = 0; i < root.stars.length; i++) {
                        const dx = root.sx(root.stars[i]) - mx, dy = root.sy(root.stars[i]) - my;
                        const d = dx * dx + dy * dy;
                        if (d < bd) { bd = d; best = i; }
                    }
                    root.hovered = best;
                }
                onExited: root.hovered = -1
                onDoubleClicked: root.resetView()
                onWheel: (w) => {
                    const z = Math.max(1, Math.min(14, root.zoom * Math.pow(1.0015, w.angleDelta.y)));
                    // keep whatever is under the pointer where it is
                    const k = z / root.zoom, cx = w.x - area.width / 2, cy = w.y + y - area.height / 2;
                    root.panX = z === 1 ? 0 : cx - (cx - root.panX) * k;
                    root.panY = z === 1 ? 0 : cy - (cy - root.panY) * k;
                    root.zoom = z;
                }
            }

            // what the pointer is on
            Rectangle {
                id: tip
                readonly property var star: root.hovered >= 0 && root.hovered < root.stars.length
                                            ? root.stars[root.hovered] : null
                visible: star !== null
                width: tipCol.width + Theme.s4 * 2
                height: tipCol.height + Theme.s3 * 2
                x: star ? Math.max(8, Math.min(area.width - width - 8, root.sx(star) + 16)) : 0
                y: star ? Math.max(-32, Math.min(area.height - height, root.sy(star) - height - 10)) : 0
                radius: Theme.rSm
                color: Theme.mix(Style.base, "#000000", 0.35)
                border.width: 1
                border.color: star ? Theme.alpha(star.color, 0.6) : "transparent"
                Column {
                    id: tipCol
                    anchors.centerIn: parent
                    spacing: 3
                    Text {
                        width: Math.min(implicitWidth, 300)
                        text: tip.star ? tip.star.title : ""
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Style.text
                        font.family: Style.displayFamily
                        font.pixelSize: Theme.fBody
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: Math.min(implicitWidth, 300)
                        text: tip.star ? tip.star.artist : ""
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Theme.alpha(Style.text, 0.75)
                        font.pixelSize: Theme.fLabel
                    }
                    Text {
                        text: tip.star ? (tip.star.plays === 1 ? "played once" : tip.star.plays + " plays")
                                         + " · last " + tip.star.last : ""
                        color: Theme.alpha(Style.text, 0.55)
                        font.family: Style.monoFamily
                        font.pixelSize: Theme.fCaption
                    }
                }
            }

            // before there is anything to show
            Column {
                anchors.centerIn: parent
                visible: root.stars.length === 0
                spacing: Theme.s2
                width: Math.min(360, area.width - Theme.s6 * 2)
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: Journal.enabled ? "Your sky is still dark" : "The journal is off"
                    color: Style.text
                    font.family: Style.displayFamily
                    font.pixelSize: Theme.fDisplay
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: Journal.enabled
                        ? "Play some music. Each song you listen to for half a minute becomes a star here."
                        : "Turn on the listening journal in Settings to start collecting stars."
                    color: Theme.alpha(Style.text, 0.65)
                    font.pixelSize: Theme.fLabel
                    lineHeight: 1.3
                }
            }
        }

        // header — drags the window like the main one does
        Item {
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 56
            MouseArea {
                anchors.fill: parent
                onPressed: root.Window.window.startSystemMove()
            }
            Column {
                anchors { left: parent.left; leftMargin: Theme.s5; top: parent.top; topMargin: Theme.s4 }
                width: parent.width - close.width - Theme.s5 * 3
                spacing: 2
                Text {
                    text: "Your night sky"
                    color: Style.text
                    font.family: Style.displayFamily
                    font.pixelSize: Theme.fDisplay
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    text: Journal.summary
                    textFormat: Text.PlainText
                    color: Theme.alpha(Style.text, 0.65)
                    font.family: Style.monoFamily
                    font.pixelSize: Theme.fCaption
                }
            }
            TextButton {
                id: close
                anchors { right: parent.right; rightMargin: Theme.s5; top: parent.top; topMargin: Theme.s4 }
                text: "Close"
                onTapped: root.requestClose()
            }
        }

        // footer
        Item {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.s5 }
            height: 24
            visible: root.stars.length > 0
            Text {
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                width: parent.width - clear.width - Theme.s4
                elide: Text.ElideRight
                text: "Kept only on this computer"
                color: Theme.alpha(Style.text, 0.5)
                font.pixelSize: Theme.fCaption
            }
            TextButton {
                id: clear
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                text: root.confirmClear ? "Delete every star?" : "Clear journal"
                strong: root.confirmClear
                onTapped: {
                    if (root.confirmClear) { Journal.clear(); root.confirmClear = false; }
                    else { root.confirmClear = true; calm.restart(); }
                }
                Timer { id: calm; interval: 3500; onTriggered: root.confirmClear = false }
            }
        }
    }

    component TextButton: Rectangle {
        id: tb
        property string text: ""
        property bool strong: false
        signal tapped()
        width: tbText.implicitWidth + Theme.s4 * 2
        height: 28
        radius: 14
        color: strong ? Theme.alpha(Style.accent, 0.9)
                      : Theme.alpha(Style.text, tbMa.containsMouse ? 0.16 : 0.07)
        Text {
            id: tbText
            anchors.centerIn: parent
            text: tb.text
            color: tb.strong ? Style.base : Theme.alpha(Style.text, 0.85)
            font.pixelSize: Theme.fCaption
            font.weight: Font.DemiBold
        }
        MouseArea {
            id: tbMa
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: tb.tapped()
        }
    }
}
