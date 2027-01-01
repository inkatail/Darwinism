// Where the icons of a page stand when the theme lets the page fill the
// screen ([app_grid.filling]): the screen, less the dock, is shared out among
// the columns and rows, and the icon follows from what a place leaves.

.pragma library

// `looks` is [app_grid.filling]; `dock` is how much the dock takes at the
// left, right and bottom. `x` and `y` are the first place's corner.
function filling(looks, width, height, dock, columns, rows) {
    const room = height - dock.bottom - looks.top_space
    const wide = width - dock.left - dock.right
    const column = wide / (2 * columns + 1)
    const spare = room - (column + looks.row_allowance) * rows
    const top = Math.max(Math.floor(spare * looks.top_share), looks.least_top_margin)
    const foot = Math.max(0, spare * looks.bottom_share)

    const pitchX = Math.floor((wide - column) / columns)
    const pitchY = Math.floor((room - looks.top_space - top - foot) / rows)
    const below = Math.min(Math.ceil(pitchY * looks.name_foot_share), looks.most_name_foot)
    const free = Math.min(pitchX, pitchY) - looks.name_height - looks.icon_room
    const icon = Math.max(looks.icon_sizes[0],
        Math.min(looks.icon_sizes[1], Math.floor(free / looks.icon_step) * looks.icon_step))
    return {
        x: Math.floor(dock.left + column / 2),
        y: looks.top_space + top,
        pitchX: pitchX,
        pitchY: pitchY,
        icon: icon,
        // From the top of a place to the top of its icon.
        iconTop: pitchY - below - looks.name_height - icon,
        // Where the page ends, a little below its last row.
        foot: room - foot,
        // The page dots' middle, from the bottom of the screen.
        dotsAbove: dock.bottom + looks.top_space + foot / 2
    }
}

// How far a selected program's box reaches beyond its icon and name: at each
// side, above and below. Around a name a little wider than the icon it is
// as wide as around the icon alone.
function selectionReach(selection, iconWidth, nameWidth) {
    const [wide, narrow] = selection.side_reach
    if (iconWidth >= nameWidth) {
        return wide
    }
    const over = (nameWidth - iconWidth) / 2
    return over * 2 >= wide ? narrow : narrow + Math.max(0, wide - narrow - Math.floor(over))
}

// The place of `index` in its row: a page that is one short row only is
// centred, if `centered`.
function shiftOfShortRow(count, columns, pitch, centered) {
    return centered && count > 0 && count < columns ? Math.round((columns - count) * pitch / 2) : 0
}

// Where an arrow key takes the selection among a page's `count` items; -1 is
// none. With none yet, it starts at the end the arrow comes from.
function stepped(index, direction, columns, count) {
    if (count === 0) {
        return -1
    }
    if (index < 0) {
        return direction === "left" || direction === "up" ? count - 1 : 0
    }
    const step = { left: -1, right: 1, up: -columns, down: columns }[direction]
    const next = index + step
    return next >= 0 && next < count ? next : index
}
