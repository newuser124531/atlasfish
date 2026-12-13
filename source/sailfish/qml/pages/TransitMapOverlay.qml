import QtQuick 2.6

Canvas {
    id: canvas
    property QtObject mapItem
    property int selected: 0
    property bool showAlternatives: true
    property bool activeOnMap: true
    property var segments: []
    property int unchangedFrames: 0
    property bool guiding: false
    readonly property real lineScale: Math.max(1, Math.min(2, Math.min(width, height) / 540))
    enabled: false // all gestures go to the original map item
    clip: true
    onSelectedChanged: { unchangedFrames = 0; requestPaint() }
    onShowAlternativesChanged: requestPaint()
    onVisibleChanged: if (visible) { unchangedFrames = 0; requestPaint() }
    onActiveOnMapChanged: if (activeOnMap) unchangedFrames = 0
    onGuidingChanged: unchangedFrames = 0
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    function clear() { segments = []; requestPaint() }
    Timer {
        interval: canvas.unchangedFrames >= 10 ? (canvas.guiding ? 180 : 300) : 55
        repeat: true
        running: canvas.visible && canvas.activeOnMap && Qt.application.active
        triggeredOnStart: true
        onTriggered: {
            var update = canvas.mapItem.projectTransitRoutes()
            if (update.segments !== undefined) {
                canvas.unchangedFrames = 0
                canvas.segments = update.segments
                canvas.requestPaint()
            } else if (canvas.unchangedFrames < 10) canvas.unchangedFrames++
        }
    }
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        ctx.lineCap = "round"
        ctx.lineJoin = "round"
        function path(s) {
            ctx.beginPath()
            ctx.moveTo(s.points[0].x, s.points[0].y)
            for (var j = 1; j < s.points.length; ++j)
                ctx.lineTo(s.points[j].x, s.points[j].y)
        }
        for (var pass = 0; pass < 2; ++pass) {
            for (var i = 0; i < segments.length; ++i) {
                var s = segments[i]
                var active = s.route === selected
                if (active !== (pass === 1) || (!active && !showAlternatives) || s.points.length < 2)
                    continue
                path(s)
                ctx.globalAlpha = active ? 1 : 0.7
                ctx.strokeStyle = active ? "#ffffff" : "#eef1f4"
                ctx.lineWidth = (active ? 14.4 : 9.36) * lineScale
                if (s.approximate && typeof ctx.setLineDash === "function") ctx.setLineDash([9 * lineScale, 7 * lineScale])
                ctx.stroke()
                ctx.strokeStyle = active ? (s.walk ? "#284f76" : s.color || "#2377cf") : "#818b96"
                ctx.lineWidth = (active ? (s.walk ? 7.2 : 10.8) : 5.76) * lineScale
                if ((s.walk || s.approximate) && typeof ctx.setLineDash === "function") ctx.setLineDash([9 * lineScale, 7 * lineScale])
                ctx.stroke()
                if (typeof ctx.setLineDash === "function") ctx.setLineDash([])
                ctx.globalAlpha = 1
            }
        }
    }
}
