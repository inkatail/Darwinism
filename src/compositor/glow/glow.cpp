#include "glow.hpp"

#include <sstream>
#include <utility>

#include <cairo.h>

namespace glow
{
bool look_t::read(const std::string& text)
{
    std::istringstream stream(text);
    for (auto part : {std::pair{inner, 4}, std::pair{outer, 4}, std::pair{middle, 2}, std::pair{reach, 2}})
    {
        for (int index = 0; index < part.second; index++)
        {
            if (!(stream >> part.first[index]))
            {
                return false;
            }
        }
    }
    return (reach[0] > 0) && (reach[1] > 0);
}

std::unique_ptr<wf::owned_texture_t> draw(const look_t& look, wf::dimensions_t size)
{
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size.width, size.height);
    cairo_t *cr = cairo_create(surface);
    cairo_scale(cr, size.width, size.height);
    cairo_translate(cr, look.middle[0], look.middle[1]);
    cairo_scale(cr, look.reach[0], look.reach[1]);
    cairo_pattern_t *pattern = cairo_pattern_create_radial(0, 0, 0, 0, 0, 1);
    cairo_pattern_add_color_stop_rgba(pattern, 0, look.inner[0], look.inner[1], look.inner[2], look.inner[3]);
    cairo_pattern_add_color_stop_rgba(pattern, 1, look.outer[0], look.outer[1], look.outer[2], look.outer[3]);
    cairo_set_source(cr, pattern);
    cairo_paint(cr);
    cairo_pattern_destroy(pattern);
    cairo_destroy(cr);
    auto drawn = std::make_unique<wf::owned_texture_t>(surface);
    cairo_surface_destroy(surface);
    return drawn;
}
}
