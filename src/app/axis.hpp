#pragma once
#include <cmath>

namespace le::app{

// evenly spaced round numbers from 0 for a graph's side
struct Axis{
    double step=1;
    double top=1; // the first multiple of step at or above the largest value

    // about this many steps to cover 0 to largest
    static Axis fit(double largest,int steps){
        Axis axis;
        if(!(largest>0)||!std::isfinite(largest))
            largest=1;
        const double rough=largest/(steps>0?steps:1);
        const double power=std::pow(10.0,std::floor(std::log10(rough)));
        const double part=rough/power;
        axis.step=(part<=1?1:part<=2?2:part<=5?5:10)*power;
        // rounding errors must not add an empty step
        axis.top=std::ceil(largest/axis.step-1e-9)*axis.step;
        return axis;
    }
};

}
