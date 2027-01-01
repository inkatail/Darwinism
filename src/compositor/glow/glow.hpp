#pragma once

// An elliptical glow between two colours, as a theme's `radial` gradient.

#include <memory>
#include <string>

#include <wayfire/geometry.hpp>
#include <wayfire/plugins/common/cairo-util.hpp>

namespace glow
{
/** Its colours, its middle and how far it reaches, both in parts of the area. */
struct look_t
{
    double inner[4] = {0, 0, 0, 1};
    double outer[4] = {0, 0, 0, 1};
    double middle[2] = {0.5, 0.5};
    double reach[2] = {0.5, 0.5};

    /** Reads twelve numbers: inner and outer colour, middle, reach. False if they are not that. */
    bool read(const std::string& text);
};

std::unique_ptr<wf::owned_texture_t> draw(const look_t& look, wf::dimensions_t size);
}
