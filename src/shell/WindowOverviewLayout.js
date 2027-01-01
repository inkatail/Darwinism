// Where windows go in the window overview. Each program's windows group
// together near their average desktop position (macOS Mission Control 2D
// spatial layout, independent of focus order). Groups stay in their screen
// regions and repel minimally to avoid overlap while sharing one scale.

.pragma library

function clamp(value, low, high) {
    return Math.max(low, Math.min(high, value))
}

function boundsOf(windows) {
    let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity
    for (const window of windows) {
        left = Math.min(left, window.x)
        top = Math.min(top, window.y)
        right = Math.max(right, window.x + window.width)
        bottom = Math.max(bottom, window.y + window.height)
    }
    return { x: left, y: top, width: right - left, height: bottom - top }
}

// Separate nearly-identical stacked windows of the same app so none is completely
// hidden behind another, while keeping already-separated windows at their true offsets.
function spreadStacked(windows) {
    if (windows.length <= 1) {
        return windows.map(w => ({ x: w.x, y: w.y, width: w.width, height: w.height, id: w.id }))
    }
    const items = windows.map(w => ({ x: w.x, y: w.y, width: w.width, height: w.height, id: w.id }))
    const used = new Array(items.length).fill(false)
    for (let i = 0; i < items.length; i++) {
        if (used[i]) {
            continue
        }
        const cluster = [i]
        used[i] = true
        for (let j = i + 1; j < items.length; j++) {
            if (used[j]) {
                continue
            }
            if (Math.abs(items[j].x - items[i].x) < 36
                && Math.abs(items[j].y - items[i].y) < 36
                && Math.abs(items[j].width - items[i].width) < 72
                && Math.abs(items[j].height - items[i].height) < 72) {
                cluster.push(j)
                used[j] = true
            }
        }
        if (cluster.length > 1) {
            const stepX = 56
            const stepY = 36
            const mid = (cluster.length - 1) / 2
            for (let k = 0; k < cluster.length; k++) {
                const idx = cluster[k]
                items[idx].x += (k - mid) * stepX
                items[idx].y += (k - mid) * stepY
            }
        }
    }
    return items
}

// One group per program, ordered canonically so layout is independent of focus order.
function grouped(windows, screen) {
    const byApp = {}
    const groups = []
    for (const window of windows) {
        let group = byApp[window.appId]
        if (group === undefined) {
            group = { appId: window.appId, rawWindows: [] }
            byApp[window.appId] = group
            groups.push(group)
        }
        group.rawWindows.push(window)
    }

    const fallbackBounds = boundsOf(windows)
    const refX = (screen && screen.width > 0) ? screen.x : fallbackBounds.x
    const refY = (screen && screen.height > 0) ? screen.y : fallbackBounds.y
    const refW = (screen && screen.width > 0) ? screen.width : Math.max(1, fallbackBounds.width)
    const refH = (screen && screen.height > 0) ? screen.height : Math.max(1, fallbackBounds.height)

    for (const group of groups) {
        group.windows = spreadStacked(group.rawWindows)
        group.bounds = boundsOf(group.windows)
        // Average center of the program's windows on the desktop.
        let sumCx = 0, sumCy = 0
        for (const w of group.rawWindows) {
            sumCx += w.x + w.width / 2
            sumCy += w.y + w.height / 2
        }
        group.cx = sumCx / group.rawWindows.length
        group.cy = sumCy / group.rawWindows.length
        group.nx = clamp((group.cx - refX) / refW, 0, 1)
        group.ny = clamp((group.cy - refY) / refH, 0, 1)
    }

    groups.sort((a, b) =>
        (a.ny - b.ny) || (a.nx - b.nx) || (a.appId < b.appId ? -1 : a.appId > b.appId ? 1 : 0))
    return { groups: groups, refW: refW, refH: refH }
}

function buildAnchors(groups) {
    const N = groups.length
    const anchors = groups.map(g => ({ nx: g.nx, ny: g.ny }))
    const used = new Array(N).fill(false)
    for (let i = 0; i < N; i++) {
        if (used[i]) {
            continue
        }
        const cluster = [i]
        used[i] = true
        for (let j = i + 1; j < N; j++) {
            if (!used[j] && Math.hypot(anchors[j].nx - anchors[i].nx, anchors[j].ny - anchors[i].ny) < 0.04) {
                cluster.push(j)
                used[j] = true
            }
        }
        if (cluster.length > 1) {
            const cols = Math.ceil(Math.sqrt(cluster.length))
            const rows = Math.ceil(cluster.length / cols)
            for (let k = 0; k < cluster.length; k++) {
                const r = Math.floor(k / cols)
                const c = k % cols
                const rowCols = (r === rows - 1) ? (cluster.length - r * cols) : cols
                anchors[cluster[k]].nx = clamp(anchors[cluster[k]].nx + (c - (rowCols - 1) / 2) * 0.16, 0.05, 0.95)
                anchors[cluster[k]].ny = clamp(anchors[cluster[k]].ny + (r - (rows - 1) / 2) * 0.16, 0.05, 0.95)
            }
        }
    }
    return anchors
}

function runSpatialSolver(groups, anchors, area, gap, refW, refH, scale, strictAxis) {
    const N = groups.length
    const boxes = []
    for (let i = 0; i < N; i++) {
        const w = groups[i].bounds.width * scale
        const h = groups[i].bounds.height * scale
        if (w > area.width + 0.5 || h > area.height + 0.5) {
            return null
        }
        const ax = clamp(area.x + anchors[i].nx * area.width, area.x + w / 2, area.x + area.width - w / 2)
        const ay = clamp(area.y + anchors[i].ny * area.height, area.y + h / 2, area.y + area.height - h / 2)
        boxes.push({ w: w, h: h, ax: ax, ay: ay, cx: ax, cy: ay })
    }

    const pairPref = []
    for (let i = 0; i < N; i++) {
        for (let j = i + 1; j < N; j++) {
            const minDx = (boxes[i].w + boxes[j].w) / 2 + gap
            const minDy = (boxes[i].h + boxes[j].h) / 2 + gap
            const sdx = (anchors[i].nx - anchors[j].nx) * refW
            const sdy = (anchors[i].ny - anchors[j].ny) * refH
            const halfSumW = Math.max(1, (groups[i].bounds.width + groups[j].bounds.width) / 2)
            const halfSumH = Math.max(1, (groups[i].bounds.height + groups[j].bounds.height) / 2)
            pairPref.push({
                i: i,
                j: j,
                minDx: minDx,
                minDy: minDy,
                preferY: (Math.abs(sdy) / halfSumH) > (Math.abs(sdx) / halfSumW),
                signX: sdx >= 0 ? 1 : -1,
                signY: sdy >= 0 ? 1 : -1
            })
        }
    }

    const fx = new Array(N)
    const fy = new Array(N)
    for (let iter = 0; iter < 72; iter++) {
        const spring = iter < 30 ? 0.14 : 0.0
        for (let i = 0; i < N; i++) {
            fx[i] = spring > 0 ? (boxes[i].ax - boxes[i].cx) * spring : 0
            fy[i] = spring > 0 ? (boxes[i].ay - boxes[i].cy) * spring : 0
        }
        for (const p of pairPref) {
            const a = boxes[p.i]
            const b = boxes[p.j]
            const dx = a.cx - b.cx
            const dy = a.cy - b.cy
            const ox = p.minDx - Math.abs(dx)
            const oy = p.minDy - Math.abs(dy)
            if (ox > 0 && oy > 0) {
                const useY = strictAxis ? p.preferY : (iter < 35 ? p.preferY : (oy < ox))
                if (useY) {
                    const dir = Math.abs(dy) > 0.5 ? (dy > 0 ? 1 : -1) : p.signY
                    const push = oy * 0.45
                    fy[p.i] += dir * push
                    fy[p.j] -= dir * push
                } else {
                    const dir = Math.abs(dx) > 0.5 ? (dx > 0 ? 1 : -1) : p.signX
                    const push = ox * 0.45
                    fx[p.i] += dir * push
                    fx[p.j] -= dir * push
                }
            }
        }
        for (let i = 0; i < N; i++) {
            const b = boxes[i]
            b.cx = clamp(b.cx + fx[i], area.x + b.w / 2, area.x + area.width - b.w / 2)
            b.cy = clamp(b.cy + fy[i], area.y + b.h / 2, area.y + area.height - b.h / 2)
        }
    }

    for (const p of pairPref) {
        const a = boxes[p.i]
        const b = boxes[p.j]
        const ox = p.minDx - Math.abs(a.cx - b.cx)
        const oy = p.minDy - Math.abs(a.cy - b.cy)
        if (ox > 1.0 && oy > 1.0) {
            return null
        }
    }
    return boxes
}

// `windows` are { id, appId, x, y, width, height } in screen points.
// Optional `screenRect` is { x, y, width, height } of the screen in points.
// Returns { scale, places, groups }: `places[id]` is a window's rectangle in
// the overview, `groups` each group's [{ appId, x, y, width, height }].
function place(windows, area, mostScale, gap, screenRect) {
    if (!windows || windows.length === 0) {
        return { scale: mostScale, places: {}, groups: [] }
    }

    const info = grouped(windows, screenRect)
    const groups = info.groups
    const anchors = buildAnchors(groups)

    function search(strictAxis) {
        let lo = 0.02, hi = mostScale, bestS = 0, bestBoxes = null
        for (let step = 0; step < 22; step++) {
            const mid = (lo + hi) / 2
            const res = runSpatialSolver(groups, anchors, area, gap, info.refW, info.refH, mid, strictAxis)
            if (res !== null) {
                bestS = mid
                bestBoxes = res
                lo = mid
            } else {
                hi = mid
            }
        }
        return { scale: bestS, boxes: bestBoxes }
    }

    const strict = search(true)
    const flex = search(false)
    const chosen = (strict.boxes && (flex.scale <= strict.scale * 1.45)) ? strict : (flex.boxes ? flex : strict)
    if (!chosen.boxes) {
        return { scale: mostScale, places: {}, groups: [] }
    }

    const places = {}
    const placedGroups = []
    for (let i = 0; i < groups.length; i++) {
        const group = groups[i]
        const box = chosen.boxes[i]
        const gx = box.cx - box.w / 2
        const gy = box.cy - box.h / 2
        for (const window of group.windows) {
            places[window.id] = {
                x: gx + (window.x - group.bounds.x) * chosen.scale,
                y: gy + (window.y - group.bounds.y) * chosen.scale,
                width: window.width * chosen.scale,
                height: window.height * chosen.scale
            }
        }
        placedGroups.push({ appId: group.appId, x: gx, y: gy, width: box.w, height: box.h })
    }

    return { scale: chosen.scale, places: places, groups: placedGroups }
}

// A window's size in a cell with `side` around it and `below` for its name:
// its own if it fits, else shrunk.
function sizeInCell(window, cellWidth, cellHeight, side, below) {
    const most = { width: Math.max(1, cellWidth - 2 * side), height: Math.max(1, cellHeight - 2 * side - below) }
    const scale = Math.min(1, most.width / Math.max(1, window.width), most.height / Math.max(1, window.height))
    return { width: Math.max(1, window.width) * scale, height: Math.max(1, window.height) * scale }
}

// How many columns and rows show the windows largest: a square, then fewer
// rows as long as that doesn't make them smaller.
function gridFor(windows, area, below) {
    const count = windows.length
    function shown(columns, rows) {
        const cellWidth = Math.floor(area.width / columns)
        const cellHeight = Math.floor(area.height / rows)
        return windows.reduce((sum, window) => {
            const size = sizeInCell(window, cellWidth, cellHeight, 0, below)
            return Math.floor(sum + size.width * size.height)
        }, 0)
    }
    let columns = Math.max(1, Math.ceil(Math.sqrt(count)))
    let rows = Math.max(1, Math.ceil(count / columns))
    if (count < 2) {
        return { columns: 1, rows: 1 }
    }
    if (rows === 1) {
        return shown(1, count) > shown(count, 1) ? { columns: 1, rows: count } : { columns: columns, rows: 1 }
    }
    let best = shown(columns, rows)
    while (rows > 1) {
        const wider = Math.ceil(count / (rows - 1))
        const now = shown(wider, rows - 1)
        if (now < best) {
            break
        }
        columns = wider
        rows -= 1
        best = now
    }
    return { columns: columns, rows: rows }
}

// One program's windows in cells of the same size, each with its name under
// it: rows from the top by where the windows are, each row from the left.
// `stage` is the part of the screen to fill; the cells take the screen's
// shape in it, less `looks.inset_share` on every side.
// Returns { places, groups } as place() does, a place with its cell's
// `cellX`, `cellWidth` and `nameY`.
function placeInCells(windows, stage, screen, looks) {
    const places = {}
    if (!windows || windows.length === 0 || stage.height <= 0) {
        return { scale: 1, places: places, groups: [] }
    }
    const inset = looks.inset_share ?? 0.055
    const side = looks.cell_padding ?? 8
    const nameHeight = looks.name_height ?? 23
    // The name lies `side` above the cell's foot; a window's foot is a little
    // over the name.
    const below = nameHeight + 2 * side
    const windowFoot = nameHeight + (looks.name_gap ?? 12)

    const height = stage.height * (1 - 2 * inset)
    const width = screen.width * stage.height / screen.height * (1 - 2 * inset)
    const area = Qt.rect(screen.width / 2 - width / 2, stage.y + stage.height / 2 - height / 2, width, height)

    const grid = gridFor(windows, area, nameHeight + side)
    const cellWidth = Math.floor(area.width / grid.columns)
    let cellHeight = Math.floor(area.height / grid.rows)
    let top = area.y
    if (grid.rows === 1) {
        // No taller than its tallest window needs.
        const tallest = Math.max(...windows.map(window =>
            sizeInCell(window, cellWidth, cellHeight, 0, nameHeight + side / 2).height))
        const needed = Math.floor(tallest) + 2 * side + below
        if (cellHeight > needed) {
            cellHeight = needed
            top = Math.floor(area.y + area.height / 2 - needed / 2)
        }
    }

    const order = (first, second, place, size) =>
        (first[place] - second[place]) || (first[size] - second[size]) || (windows.indexOf(first) - windows.indexOf(second))
    const byHeight = windows.slice().sort((first, second) => order(first, second, "y", "height"))
    for (let row = 0; row < grid.rows; row++) {
        const inRow = byHeight.slice(row * grid.columns, (row + 1) * grid.columns)
            .sort((first, second) => order(first, second, "x", "width"))
        const left = Math.floor(inRow.length < grid.columns
            ? area.x + area.width / 2 - inRow.length * cellWidth / 2 : area.x)
        inRow.forEach((window, column) => {
            const size = sizeInCell(window, cellWidth, cellHeight, side, below)
            const cellX = left + column * cellWidth
            const foot = Math.floor(top) + (row + 1) * cellHeight
            places[window.id] = {
                x: cellX + Math.floor(cellWidth / 2 - size.width / 2),
                y: foot - windowFoot - size.height,
                width: size.width,
                height: size.height,
                cellX: cellX,
                cellWidth: cellWidth,
                nameY: foot - side - nameHeight
            }
        })
    }
    return { scale: 1, places: places, groups: [] }
}
