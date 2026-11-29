#pragma once
#include <optional>
#include "app/controls.hpp"
#include "app/dialogs.hpp"
#include "sim/session.hpp"

namespace le::app{

// the creature editor, a floating window
class Editor{
public:
    static constexpr int kMinGrid=5;
    static constexpr int kMaxGrid=201;

    Editor(Session& session,Controls& controls,Dialogs& dialogs);

    void show(); // opens the window, unfolded
    bool isOpen() const{return open_;}
    // call between rlImGuiBegin and rlImGuiEnd
    void draw(float width,float height);

    const Design& design() const{return design_;}
    // copies the organism at this grid position into the editor
    void pick(Offset at);
    // puts the design into the world at these positions
    void drop(std::vector<Offset> at);

private:
    // replaces the design, making the grid larger if it does not fit
    void set(Design design);
    int gridSize() const;
    void buttons();
    void canvas();
    void paintAt(Offset at,bool erase,bool first);
    void details();
    void brain();

    Session& session_;
    Controls& controls_;
    Dialogs& dialogs_;
    Design design_;
    bool open_=false;
    bool unfold_=false;
    bool in_world_=false; // the design's species may be living, so renaming it renames that one
    CellType cell_=CellType::mouth; // what the left button paints
    int grid_=15;
    int zoom_=13; // pixels per cell
    int centring_=2; // frames left in which to scroll the organism's centre into view
    std::optional<Offset> stroke_;
    bool erasing_=false;
    const char* problem_=nullptr;
    char name_[64]={};
    bool naming_=false; // the name box is being typed in
};

}
