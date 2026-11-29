#pragma once
#include <functional>
#include <string>
#include "app/file_dialog.hpp"
#include "core/brush.hpp"
#include "sim/session.hpp"

namespace le::app{

// what the controls and the main window share
struct Controls{
    Tool tool=Tool::food;
    Brush brush;
    Overlay overlay=Overlay::none;
    int speed=60; // ticks per second, 0 for unlimited
    int limited_speed=60; // where unlimited returns to
    bool draw_world=true;
    bool show_panel=true;
    bool fit_view=false; // asks the window to show the whole grid
};

// the panel of controls on the right, with its dialogs
class Sidebar{
public:
    static constexpr float kWidth=370;

    Sidebar(Session& session,Controls& controls);

    // call between rlImGuiBegin and rlImGuiEnd
    void draw(const FrameInfo& info,float width,float height);
    // true while a dialog has the user's attention
    bool busy() const;

    void setSpeed(int speed);
    void setOverlay(Overlay overlay);
    void selectTool(Tool tool);
    // actions that lose the current world ask first
    void askReset();
    void clearWalls(){session_.clearWalls();}

private:
    enum class Pending{none,load_world,save_world,load_controls,save_controls};

    void ask(std::string question,std::function<void()> action);
    // runs an action and shows what went wrong, if anything
    void attempt(const std::function<void()>& action);
    void choose(Pending purpose,const char* title,bool saving,const char* name);

    void simulation(const FrameInfo& info);
    void brushes();
    void world(const FrameInfo& info);
    void evolution(const FrameInfo& info);
    void noise(const char* name,NoiseSettings& settings,bool walls);
    void about(const FrameInfo& info);
    void dialogs();

    // widgets for one setting. true when the user finished changing it
    bool number(const char* label,int& value,int min,int max,const char* hint=nullptr);
    bool number(const char* label,double& value,double min,double max,const char* hint=nullptr);
    bool number(const char* label,int64_t& value,int64_t min,int64_t max,const char* hint=nullptr);
    bool toggle(const char* label,bool& value,const char* hint=nullptr);

    Session& session_;
    Controls& controls_;
    FileDialog files_;
    Pending pending_=Pending::none;
    std::string question_;
    std::function<void()> action_;
    std::string message_; // an error or a report to show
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
