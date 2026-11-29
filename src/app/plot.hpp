#pragma once
#include <string>
#include <vector>
#include <imgui.h>

namespace le::app{

struct Series{
    std::string name;
    ImU32 colour;
    std::vector<double> values; // one for each x
    bool hidden=false;
};

// what the viewer chose to look at, kept between frames
struct PlotView{
    double from=0; // the shown part of x, everything while from==to
    double to=0;
    double drag_from=0;
    bool dragging=false;
};

// a line graph with x increasing. hovering shows values, dragging across it zooms
// and a double click shows everything again
void drawPlot(const char* id,const std::vector<double>& x,const std::vector<Series>& series,
    ImVec2 size,PlotView& view);

}
