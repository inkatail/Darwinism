#pragma once

// What lies behind a full-screen window on its own desktop, in place of the
// wallpaper: an elliptical glow between two colours.

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <wayfire/output.hpp>
#include <wayfire/render.hpp>
#include <wayfire/scene-render.hpp>
#include <wayfire/scene.hpp>

#include "../glow/glow.hpp"

namespace fullscreen_spaces
{
class space_backdrop_t : public wf::scene::node_t
{
  public:
    /** `columns` tells which desktops have it. */
    space_backdrop_t(wf::output_t *output, glow::look_t look, std::function<std::vector<int>()> columns);

    void gen_render_instances(std::vector<wf::scene::render_instance_uptr>& instances,
        wf::scene::damage_callback push_damage, wf::output_t *shown_on) override;
    wf::geometry_t get_bounding_box() override;
    std::string stringify() const override;

    std::vector<wf::geometry_t> places() const;
    /** Drawn anew when the screen's size has changed. */
    std::shared_ptr<wf::texture_t> picture();

  private:
    wf::output_t *output;
    glow::look_t look;
    std::function<std::vector<int>()> columns;
    std::unique_ptr<wf::owned_texture_t> drawn;
    wf::dimensions_t drawn_size{0, 0};
};
}
