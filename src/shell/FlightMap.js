// The flight map's Mercator projection, in points of its 1136 by 763 picture,
// and the arc a flight takes on it.
.pragma library

const mapWidth = 1136
const mapHeight = 763
const viewWidth = 271
const viewHeight = 200
const perRadian = mapWidth / (2 * Math.PI)
const meridian = 533.5
const equator = 522.25

function place(longitude, latitude, from) {
    let x = meridian + perRadian * longitude * Math.PI / 180
    if (from !== undefined && Math.abs(from.x - x) > mapWidth / 2) {
        // The short way round the world.
        x += x < from.x ? mapWidth : -mapWidth
    }
    return { x: x, y: equator - perRadian * Math.log(Math.tan(Math.PI / 4 + latitude * Math.PI / 360)) }
}

// The part of the map that holds both ends, with a third around them.
function frame(one, other) {
    const left = Math.min(one.x, other.x)
    const top = Math.min(one.y, other.y)
    const wide = Math.max(1, Math.abs(one.x - other.x))
    const high = Math.max(1, Math.abs(one.y - other.y))
    if (wide / high > mapWidth / mapHeight) {
        const height = wide * mapHeight / mapWidth * 1.33
        return { x: left - wide * 0.26, y: top - (height - high * 1.33) / 2, width: wide * 1.33, height: height }
    }
    const width = high * mapWidth / mapHeight * 1.33
    return { x: left - (width - wide * 1.33) / 2, y: top - high * 0.26, width: width, height: high * 1.33 }
}

function onView(point, view) {
    return { x: (point.x - view.x) * viewWidth / view.width, y: (point.y - view.y) * viewHeight / view.height }
}

// The arc's control point, between two points of the view.
function bend(one, other) {
    return { x: (one.x + other.x) / 2, y: (one.y + other.y) / 2 - 0.4 * Math.abs(other.x - one.x) }
}

// The arc's point nearest to `target` and the arc's direction there.
function nearest(one, other, target) {
    const middle = bend(one, other)
    let best = null
    for (let step = 0; step <= 40; step++) {
        const t = step / 40
        const x = (1 - t) * (1 - t) * one.x + 2 * (1 - t) * t * middle.x + t * t * other.x
        const y = (1 - t) * (1 - t) * one.y + 2 * (1 - t) * t * middle.y + t * t * other.y
        const away = (x - target.x) ** 2 + (y - target.y) ** 2
        if (best === null || away < best.away) {
            best = { x: x, y: y, away: away, part: t,
                     angle: Math.atan2((1 - t) * (middle.y - one.y) + t * (other.y - middle.y),
                                       (1 - t) * (middle.x - one.x) + t * (other.x - middle.x)) }
        }
    }
    return best
}

// Great-circle distance in kilometres.
function distance(one, other) {
    const rad = Math.PI / 180
    const a = Math.sin((other.latitude - one.latitude) * rad / 2) ** 2
        + Math.cos(one.latitude * rad) * Math.cos(other.latitude * rad)
        * Math.sin((other.longitude - one.longitude) * rad / 2) ** 2
    return 12742 * Math.asin(Math.min(1, Math.sqrt(a)))
}
