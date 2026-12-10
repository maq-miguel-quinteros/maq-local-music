import QtQuick

// Vector icons drawn with Canvas so they look the same on every system,
// without depending on an emoji or symbol font being installed. Shapes live on
// a 32-unit grid and are scaled to the control, so they stay crisp and large.
Item {
    id: icon

    // play, pause, prev, next, shuffle, repeat, repeatOne, clear
    property string kind: "play"
    property color color: "#ffffff"
    property real strokeWidth: 2.4

    implicitWidth: 24
    implicitHeight: 24

    Canvas {
        id: canvas
        anchors.fill: parent

        property string iconKind: icon.kind
        property color iconColor: icon.color
        property real iconStrokeWidth: icon.strokeWidth

        onIconKindChanged: requestPaint()
        onIconColorChanged: requestPaint()
        onIconStrokeWidthChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        function arrowHead(ctx, x, y, angle, length) {
            ctx.save()
            ctx.translate(x, y)
            ctx.rotate(angle)
            ctx.beginPath()
            ctx.moveTo(0, 0)
            ctx.lineTo(-length, -length * 0.62)
            ctx.lineTo(-length, length * 0.62)
            ctx.closePath()
            ctx.fill()
            ctx.restore()
        }

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()

            const size = Math.min(width, height)
            if (size <= 0)
                return

            ctx.save()
            ctx.translate(width / 2, height / 2)
            ctx.scale(size / 32, size / 32)
            ctx.strokeStyle = iconColor
            ctx.fillStyle = iconColor
            ctx.lineWidth = iconStrokeWidth
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            if (iconKind === "play") {
                ctx.beginPath()
                ctx.moveTo(-9, -12)
                ctx.lineTo(13, 0)
                ctx.lineTo(-9, 12)
                ctx.closePath()
                ctx.fill()
            } else if (iconKind === "pause") {
                ctx.fillRect(-11, -12, 6, 24)
                ctx.fillRect(5, -12, 6, 24)
            } else if (iconKind === "prev") {
                ctx.beginPath()
                ctx.moveTo(10, -12)
                ctx.lineTo(-8, 0)
                ctx.lineTo(10, 12)
                ctx.closePath()
                ctx.fill()
                ctx.fillRect(-12, -12, 3.5, 24)
            } else if (iconKind === "next") {
                ctx.beginPath()
                ctx.moveTo(-10, -12)
                ctx.lineTo(8, 0)
                ctx.lineTo(-10, 12)
                ctx.closePath()
                ctx.fill()
                ctx.fillRect(8.5, -12, 3.5, 24)
            } else if (iconKind === "shuffle") {
                ctx.beginPath()
                ctx.moveTo(-13, -7)
                ctx.bezierCurveTo(-3, -7, 3, 7, 13, 7)
                ctx.stroke()
                arrowHead(ctx, 13, 7, Math.atan2(14, 10), 5)

                ctx.beginPath()
                ctx.moveTo(-13, 7)
                ctx.bezierCurveTo(-3, 7, 3, -7, 13, -7)
                ctx.stroke()
                arrowHead(ctx, 13, -7, Math.atan2(-14, 10), 5)
            } else if (iconKind === "repeat" || iconKind === "repeatOne") {
                const radius = 10
                ctx.beginPath()
                ctx.arc(0, 0, radius, Math.PI * 0.1, Math.PI * 0.9)
                ctx.stroke()
                arrowHead(ctx,
                          radius * Math.cos(Math.PI * 0.9),
                          radius * Math.sin(Math.PI * 0.9),
                          Math.PI * 0.9 + Math.PI / 2, 5)

                ctx.beginPath()
                ctx.arc(0, 0, radius, Math.PI * 1.1, Math.PI * 1.9)
                ctx.stroke()
                arrowHead(ctx,
                          radius * Math.cos(Math.PI * 1.9),
                          radius * Math.sin(Math.PI * 1.9),
                          Math.PI * 1.9 + Math.PI / 2, 5)

                if (iconKind === "repeatOne") {
                    ctx.font = "bold 12px sans-serif"
                    ctx.textAlign = "center"
                    ctx.textBaseline = "middle"
                    ctx.fillText("1", 0, 0.5)
                }
            } else if (iconKind === "clear") {
                ctx.beginPath()
                ctx.moveTo(-11, -8)
                ctx.lineTo(11, -8)
                ctx.stroke()

                ctx.beginPath()
                ctx.moveTo(-4, -8)
                ctx.lineTo(-4, -11)
                ctx.lineTo(4, -11)
                ctx.lineTo(4, -8)
                ctx.stroke()

                ctx.beginPath()
                ctx.moveTo(-8.5, -5.5)
                ctx.lineTo(-7, 10)
                ctx.quadraticCurveTo(-7, 12, -4.5, 12)
                ctx.lineTo(4.5, 12)
                ctx.quadraticCurveTo(7, 12, 7, 10)
                ctx.lineTo(8.5, -5.5)
                ctx.stroke()

                ctx.beginPath()
                ctx.moveTo(-3, -2)
                ctx.lineTo(-2.2, 8)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(3, -2)
                ctx.lineTo(2.2, 8)
                ctx.stroke()
            }

            ctx.restore()
        }
    }
}
