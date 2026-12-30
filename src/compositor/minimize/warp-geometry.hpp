// The shapes a window takes on its way into (or out of) its icon: genie
// (through a funnel) and scale (straight). Pure arithmetic; a shape is a list
// of rows from the window's top to its bottom, drawn by warp-transformer.

#pragma once

#include <vector>

namespace warp
{
/** Logical pixels, y downwards. */
struct box_t
{
    double x, y, width, height;
};

/** One horizontal cut through the warped window. */
struct row_t
{
    double y;
    double left_x;
    double right_x;
    // Which part of the picture it shows: 0 top edge, 1 bottom edge.
    double picture_height;
};

/** Where the icon is from the window: the side of the screen the dock is at. */
enum class side_t
{
    BELOW,
    LEFT,
    RIGHT,
};

/** One end of a cut: its place, and the part of the picture it shows (0..1, y down). */
struct point_t
{
    double x, y;
    double picture_x, picture_y;
};

/** One cut through the warped window, across the way to the icon. */
struct cut_t
{
    point_t from, to;
};

/** The side of `screen` (0, 0, width, height) an icon is at. */
side_t side_of(const box_t& icon, const box_t& screen);

/** Slow, fast, slow; 0..1 in and out. */
double ease(double share);

/**
 * The genie shape at `progress` (0: the window as it is, 1: inside the icon)
 * for an icon below the window. An empty list means nothing is visible.
 */
std::vector<row_t> genie_rows(const box_t& window, const box_t& icon, double progress,
    double row_step);

/** The genie shape for an icon at any side: the one above, turned. */
std::vector<cut_t> genie_cuts(const box_t& window, const box_t& icon, side_t side,
    double progress, double step);

std::vector<cut_t> scale_cuts(const box_t& window, const box_t& icon, double progress);

/** The scale shape at `progress`: two rows, top and bottom. */
std::vector<row_t> scale_rows(const box_t& window, const box_t& icon, double progress);
}
