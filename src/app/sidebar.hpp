#pragma once
#include <string>
#include "app/controls.hpp"
#include "app/dialogs.hpp"
#include "app/editor.hpp"
#include "app/stats_view.hpp"
#include "sim/session.hpp"

namespace le::app{

// the panel of controls on the right
class Sidebar{
public:
    static constexpr float kWidth=370;

    Sidebar(Session& session,Controls& controls,Dialogs& dialogs,Editor& editor);

    // call between rlImGuiBegin and rlImGuiEnd
    void draw(const FrameInfo& info,float width,float height);
    void setSpeed(int speed);
    void setOverlay(Overlay overlay);
    void selectTool(Tool tool);
    // actions that lose the current world ask first
    void askReset();
    void clearWalls(){session_.clearWalls();}

private:
    void simulation(const FrameInfo& info);
    void brushes();
    void world(const FrameInfo& info);
    void evolution(const FrameInfo& info);
    void noise(const char* name,NoiseSettings& settings,bool walls);
    void about();

    // widgets for one setting. true when the user finished changing it
    bool number(const char* label,int& value,int min,int max,const char* hint=nullptr);
    bool number(const char* label,double& value,double min,double max,const char* hint=nullptr);
    bool number(const char* label,int64_t& value,int64_t min,int64_t max,const char* hint=nullptr);
    bool toggle(const char* label,bool& value,const char* hint=nullptr);

    Session& session_;
    Controls& controls_;
    Dialogs& dialogs_;
    Editor& editor_;
    StatsView stats_;
    bool load_controls_too_=true;
    int grid_size_[2];
    int random_organisms_=100;
    uint32_t seed_entry_;
    // the evolution controls as being edited. the simulation gets them once an edit is finished
    Hyperparams draft_;
    bool draft_changed_=false;
    bool was_editing_=false;
};

}
