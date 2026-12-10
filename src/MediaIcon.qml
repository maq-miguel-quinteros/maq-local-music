import QtQuick

// Small vector icons drawn with Canvas so they look the same on every system,
// without depending on an emoji or symbol font being installed.
Item {
    id: icon

    // play, pause, prev, next, shuffle, repeat, repeatOne, clear
    property string kind: "play"
    property color color: "#ffffff"
    property real strokeWidth: 2

    implicitWidth: 20
    implicitHeight: 20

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

        function arrowHead(ctx, x, y, angle) {
            ctx.save()
            ctx.translate(x, y)
            ctx.rotate(angle)
            ctx.beginPath()
            ctx.moveTo(0, 0)
            ctx.lineTo(-4.5, -3)
            ctx.lineTo(-4.5, 3)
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
            ctx.scale(size / 24, size / 24)
            ctx.strokeStyle = iconColor
            ctx.fillStyle = iconColor
            ctx.lineWidth = iconStrokeWidth
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            if (iconKind === "play") {
                ctx.beginPath()
                ctx.moveTo(-5, -8)
                ctx.lineTo(8, 0)
                ctx.lineTo(-5, 8)
                ctx.closePath()
                ctx.fill()
            } else if (iconKind === "pause") {
                ctx.fillRect(-7, -8, 4.5, 16)
                ctx.fillRect(2.5, -8, 4.5, 16)
            } else if (iconKind === "prev") {
                ctx.beginPath()
                ctx.moveTo(7, -8)
                ctx.lineTo(-5, 0)
                ctx.lineTo(7, 8)
                ctx.closePath()
                ctx.fill()
                ctx.fillRect(-8, -8, 2.5, 16)
            } else if (iconKind === "next") {
                ctx.beginPath()
                ctx.moveTo(-7, -8)
                ctx.lineTo(5, 0)
                ctx.lineTo(-7, 8)
                ctx.closePath()
                ctx.fill()
                ctx.fillRect(5.5, -8, 2.5, 16)
            } else if (iconKind === "shuffle") {
                ctx.beginPath()
                ctx.moveTo(-9, -5)
                ctx.bezierCurveTo(-2, -5, 2, 5, 9, 5)
                ctx.stroke()
                arrowHead(ctx, 9, 5, Math.atan2(10, 7))

                ctx.beginPath()
                ctx.moveTo(-9, 5)
                ctx.bezierCurveTo(-2, 5, 2, -5, 9, -5)
                ctx.stroke()
                arrowHead(ctx, 9, -5, Math.atan2(-10, 7))
            } else if (iconKind === "repeat" || iconKind === "repeatOne") {
                const radius = 8
                ctx.beginPath()
                ctx.arc(0, 0, radius, Math.PI * 0.1, Math.PI * 0.9)
                ctx.stroke()
                arrowHead(ctx,
                          radius * Math.cos(Math.PI * 0.9),
                          radius * Math.sin(Math.PI * 0.9),
                          Math.PI * 0.9 + Math.PI / 2)

                ctx.beginPath()
                ctx.arc(0, 0, radius, Math.PI * 1.1, Math.PI * 1.9)
                ctx.stroke()
                arrowHead(ctx,
                          radius * Math.cos(Math.PI * 1.9),
                          radius * Math.sin(Math.PI * 1.9),
                          Math.PI * 1.9 + Math.PI / 2)

                if (iconKind === "repeatOne") {
                    ctx.font = "bold 9px sans-serif"
                    ctx.textAlign = "center"
                    ctx.textBaseline = "middle"
                    ctx.fillText("1", 0, 0.5)
                }
            } else if (iconKind === "clear") {
                ctx.beginPath()
                ctx.moveTo(-8, -6)
                ctx.lineTo(8, -6)
                ctx.stroke()

                ctx.beginPath()
                ctx.moveTo(-3, -6)
                ctx.lineTo(-3, -8.5)
                ctx.lineTo(3, -8.5)
                ctx.lineTo(3, -6)
                ctx.stroke()

                ctx.beginPath()
                ctx.moveTo(-6, -4.5)
                ctx.lineTo(-5, 7.5)
                ctx.quadraticCurveTo(-5, 9, -3, 9)
                ctx.lineTo(3, 9)
                ctx.quadraticCurveTo(5, 9, 5, 7.5)
                ctx.lineTo(6, -4.5)
                ctx.stroke()

                ctx.beginPath()
                ctx.moveTo(-2, -1.5)
                ctx.lineTo(-1.5, 6)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(2, -1.5)
                ctx.lineTo(1.5, 6)
                ctx.stroke()
            }

            ctx.restore()
        }
    }
}
