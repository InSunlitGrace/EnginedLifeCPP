#pragma once
#include <array>
#include <memory>
#include <vector>
#include "app/plot.hpp"
#include "core/stats.hpp"
#include "sim/runner.hpp"

namespace le::app{

// the numbers, graphs and cell contribution table (reference/src/Stats)
class StatsView{
public:
    // the contents of the panel's tab
    void draw(const FrameInfo& info);
    // the larger graph in its own window, if open
    void drawWindow(const FrameInfo& info,float width,float height);

private:
    enum Chart{population,species,structure,mutation,kCharts};

    void chartChoice();
    void graph(float height);
    void table();
    void rebuild();

    Chart chart_=population;
    bool window_=false;
    std::shared_ptr<const std::vector<StatsPoint>> history_;
    std::vector<double> ticks_;
    std::vector<Series> series_;
    Chart built_=kCharts; // what series_ holds
    std::array<bool,kCellTypes+1> hidden_{}; // lines switched off in the structure graph
    PlotView view_;
};

}
