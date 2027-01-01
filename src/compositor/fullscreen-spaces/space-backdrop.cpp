#include "space-backdrop.hpp"

#include <algorithm>

#include <wayfire/workspace-set.hpp>

namespace fullscreen_spaces
{
class backdrop_instance_t : public wf::scene::simple_render_instance_t<space_backdrop_t>
{
  public:
    using simple_render_instance_t::simple_render_instance_t;

    void render(const wf::scene::render_instruction_t& data) override
    {
        const auto picture = self->picture();
        for (const auto& place : self->places())
        {
            data.pass->add_texture(picture, data.target, place, data.damage);
        }
    }
};

space_backdrop_t::space_backdrop_t(wf::output_t *output, glow::look_t look,
    std::function<std::vector<int>()> columns) :
    node_t(false), output(output), look(look), columns(std::move(columns))
{}

void space_backdrop_t::gen_render_instances(std::vector<wf::scene::render_instance_uptr>& instances,
    wf::scene::damage_callback push_damage, wf::output_t *shown_on)
{
    if (!shown_on || (shown_on == output))
    {
        instances.push_back(std::make_unique<backdrop_instance_t>(this, push_damage, shown_on));
    }
}

std::vector<wf::geometry_t> space_backdrop_t::places() const
{
    // Windows on other desktops are placed relative to the one shown; so is this.
    const auto screen = output->get_relative_geometry();
    const int shown = output->wset()->get_current_workspace().x;
    std::vector<wf::geometry_t> all;
    for (const int column : columns())
    {
        all.push_back({screen.x + (column - shown) * screen.width, screen.y, screen.width, screen.height});
    }
    return all;
}

// All desktops, not only those that have it: which do changes without the
// scene hearing of it.
wf::geometry_t space_backdrop_t::get_bounding_box()
{
    const auto screen = output->get_relative_geometry();
    const int shown = output->wset()->get_current_workspace().x;
    const int count = std::max(1, output->wset()->get_workspace_grid_size().width);
    return {screen.x - shown * screen.width, screen.y, screen.width * count, screen.height};
}

std::string space_backdrop_t::stringify() const
{
    return "full-screen backdrop";
}

std::shared_ptr<wf::texture_t> space_backdrop_t::picture()
{
    const auto screen = output->get_relative_geometry();
    const wf::dimensions_t size{int(screen.width), int(screen.height)};
    if (!drawn || (drawn_size != size))
    {
        drawn = glow::draw(look, size);
        drawn_size = size;
    }
    return drawn->get_texture();
}
}
