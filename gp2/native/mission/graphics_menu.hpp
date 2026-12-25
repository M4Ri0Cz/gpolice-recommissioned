#pragma once
#include "display.hpp"
#include "presentation.hpp"
#include "../../../shared/settings_layout.h"

namespace woj::mission {

class GraphicsMenu {
public:
    enum Row { preset, window_mode, resolution, blur, blur_intensity, fov, vsync, aa, filtering, gamma, depth,
               bloom, intensity, shadows, opacity, haze, effects, traffic, hud, menus,
               detail, unlocked, fps, cancel, ok };
    static constexpr int visible_rows=GP_LIST_VISIBLE;
    struct Support {
        bool post=true, shadows=true, haze=true, msaa2=true, msaa4=true;
        float anisotropy=4;
        // HD presentation files: empty when present, otherwise the reason
        // (presentation.hpp, docs/GRAPHICS-SETUP.md#hd-presentation).
        std::string fonts, menu_art, monitor;
        presentation::State state() const {
            return {fonts,menu_art,monitor,post?"":"Recommissioned needs OpenGL 3.0"};
        }
    };
    Support support;
    display::Settings initial, candidate;
    void begin(const display::Settings&,display::ModeList);
    static const char* label(Row);
    std::string value(Row) const;
    int index(Row) const;
    int minimum(Row) const;
    int maximum(Row) const;
    bool enabled(Row) const;
    bool available(Row,int choice) const;
    // Why a HUD or Menus choice is greyed out here; empty when all can be shown.
    std::string hint(Row) const;
    bool can_step(Row,int) const;
    void step(Row,int);
    void select(Row,int);
    static bool slider(Row);
    std::vector<display::Change> changes() const;
private:
    int next(Row,int direction) const;
    std::vector<display::Mode> modes_;
};

}
