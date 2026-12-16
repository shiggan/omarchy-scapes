.pragma library

function bounds(panels) {
    let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity
    for (const p of panels) {
        left = Math.min(left, p.x)
        top = Math.min(top, p.y)
        right = Math.max(right, p.x + p.width)
        bottom = Math.max(bottom, p.y + p.height)
    }
    return panels.length ? Qt.rect(left, top, right-left, bottom-top) : Qt.rect(0,0,1,1)
}

function viewport(panel, canvas) {
    return Qt.vector4d((panel.x-canvas.x)/canvas.width, (panel.y-canvas.y)/canvas.height,
                       panel.width/canvas.width, panel.height/canvas.height)
}
