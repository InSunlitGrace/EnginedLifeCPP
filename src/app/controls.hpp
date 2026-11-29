#pragma once
#include "core/brush.hpp"
#include "sim/runner.hpp"

namespace le::app{

// what a click on the world does
enum class WorldAction{brush,pick,drop};

// what the controls and the main window share
struct Controls{
    WorldAction action=WorldAction::brush;
    Tool tool=Tool::food; // for the brush action
    Brush brush;
    Overlay overlay=Overlay::none;
    int speed=60; // ticks per second, 0 for unlimited
    int limited_speed=60; // where unlimited returns to
    bool draw_world=true;
    bool show_panel=true;
    bool fit_view=false; // asks the window to show the whole grid
};

}
