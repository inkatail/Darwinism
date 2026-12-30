// The genie at the three sides a dock can be at: the same shape, turned.

#include <cmath>
#include <cstdio>

#include "../src/compositor/minimize/warp-geometry.hpp"

static int failures = 0;

static void check(bool holds, const char *what)
{
    if (!holds)
    {
        std::printf("FAILED: %s\n", what);
        failures++;
    }
}

static bool near(double one, double other)
{
    return std::abs(one - other) < 0.001;
}

int main()
{
    using namespace warp;
    const box_t screen{0, 0, 1280, 800};
    const box_t window{400, 200, 500, 300};
    const box_t below{620, 740, 48, 48};
    const box_t left{10, 380, 48, 48};
    const box_t right{1222, 380, 48, 48};

    check(side_of(below, screen) == side_t::BELOW, "an icon at the bottom");
    check(side_of(left, screen) == side_t::LEFT, "an icon at the left");
    check(side_of(right, screen) == side_t::RIGHT, "an icon at the right");

    // At the start the whole window shows, uncut and unturned.
    for (side_t side : {side_t::BELOW, side_t::LEFT, side_t::RIGHT})
    {
        const box_t icon = side == side_t::BELOW ? below : side == side_t::LEFT ? left : right;
        const auto cuts  = genie_cuts(window, icon, side, 0.0, 4.0);
        check(cuts.size() > 2, "there is a shape at the start");
        for (const cut_t& cut : cuts)
        {
            for (const point_t& point : {cut.from, cut.to})
            {
                check(near(point.x, window.x + point.picture_x * window.width) &&
                    near(point.y, window.y + point.picture_y * window.height),
                    "every point starts where the window has it");
            }
        }
    }

    // On the way nothing goes past the icon's far side, and the shape is
    // narrowest at the icon.
    for (double progress = 0.1; progress < 1.0; progress += 0.1)
    {
        for (const cut_t& cut : genie_cuts(window, left, side_t::LEFT, progress, 4.0))
        {
            check(cut.from.x >= left.x - 0.001, "nothing left of an icon at the left");
            check(near(cut.from.x, cut.to.x), "cuts are upright at the left");
        }

        for (const cut_t& cut : genie_cuts(window, right, side_t::RIGHT, progress, 4.0))
        {
            check(cut.from.x <= right.x + right.width + 0.001, "nothing right of an icon at the right");
        }
    }

    const auto late = genie_cuts(window, right, side_t::RIGHT, 0.9, 4.0);
    check(!late.empty() && std::abs(late.back().to.y - late.back().from.y) < window.height / 2,
        "the window is squeezed at the icon");

    return failures == 0 ? 0 : 1;
}
