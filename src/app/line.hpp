#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
#include "core/directions.hpp"

namespace le::app{

// the grid positions from one to another, leaving out the first
inline std::vector<Offset> line(Offset from,Offset to){
    const int steps=std::max(std::abs(to.c-from.c),std::abs(to.r-from.r));
    std::vector<Offset> points;
    points.reserve(steps);
    for(int i=1;i<=steps;i++){
        points.push_back({from.c+static_cast<int>(std::lround(static_cast<double>(to.c-from.c)*i/steps)),
            from.r+static_cast<int>(std::lround(static_cast<double>(to.r-from.r)*i/steps))});
    }
    return points;
}

}
