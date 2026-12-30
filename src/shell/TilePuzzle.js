// The fifteen tiles of a 4 by 4 board: board[place] is the tile there, 15 the gap.
.pragma library

function solved() {
    return Array.from({ length: 16 }, (_, place) => place)
}

function isSolved(board) {
    return board.every((tile, place) => tile === place)
}

function neighbours(place) {
    const column = place % 4
    return [column > 0 ? place - 1 : -1, column < 3 ? place + 1 : -1, place - 4, place + 4]
        .filter(other => other >= 0 && other < 16)
}

// The board after pushing the tile at `place` towards the gap, with those
// between; unchanged if the gap is in neither its row nor its column.
function pushed(board, place) {
    const gap = board.indexOf(15)
    const sameRow = Math.floor(gap / 4) === Math.floor(place / 4)
    if (place === gap || (!sameRow && gap % 4 !== place % 4)) {
        return board
    }
    const step = (sameRow ? 1 : 4) * Math.sign(place - gap)
    const next = board.slice()
    for (let to = gap; to !== place; to += step) {
        next[to] = board[to + step]
    }
    next[place] = 15
    return next
}
