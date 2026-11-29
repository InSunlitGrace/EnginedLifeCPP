#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include "core/cells.hpp"

namespace le{

// one sample of the history shown in the graphs (reference/src/Stats/FossilRecord.js)
struct StatsPoint{
    uint64_t tick=0;
    int population=0;
    int species=0;
    double mutability=0; // average
    double cells=0; // average per organism
    std::array<double,kCellTypes> cell_counts{}; // average per organism, by type index
};

struct History{
    int min_discard=10; // smaller species are left out of cell averages when there are many
    int limit=500;
    std::deque<StatsPoint> points;
    uint64_t version=0; // changes whenever add does

    void add(const StatsPoint& point){
        version++;
        points.push_back(point);
        while(static_cast<int>(points.size())>limit&&!points.empty())
            points.pop_front();
    }
};

}
