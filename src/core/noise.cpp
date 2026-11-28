#include "core/noise.hpp"
#include <cmath>
#include <numbers>

namespace le{

namespace{
double smootherstep(double x){
    return 6*std::pow(x,5)-15*std::pow(x,4)+10*std::pow(x,3);
}
double interpolate(double x,double a,double b){
    return a+smootherstep(x)*(b-a);
}
}

double Noise::corner(double x,double y,int vx,int vy){
    const uint64_t key=(static_cast<uint64_t>(static_cast<uint32_t>(vx))<<32)|static_cast<uint32_t>(vy);
    auto [entry,made]=gradients_.try_emplace(key);
    if(made){
        const double angle=rng_.next()*2*std::numbers::pi;
        entry->second={std::cos(angle),std::sin(angle)};
    }
    return (x-vx)*entry->second.x+(y-vy)*entry->second.y;
}

double Noise::perlin(double x,double y){
    const int xf=static_cast<int>(std::floor(x));
    const int yf=static_cast<int>(std::floor(y));
    // this order decides which gradients are made first
    const double tl=corner(x,y,xf,yf);
    const double tr=corner(x,y,xf+1,yf);
    const double bl=corner(x,y,xf,yf+1);
    const double br=corner(x,y,xf+1,yf+1);
    const double top=interpolate(x-xf,tl,tr);
    const double bottom=interpolate(x-xf,bl,br);
    return interpolate(y-yf,top,bottom);
}

double Noise::at(int c,int r){
    double sum=0,norm=0,amplitude=1,frequency=1/settings_.scale;
    for(int i=0;i<settings_.octaves;i++){
        sum+=amplitude*perlin(c*frequency+i*17.3,r*frequency+i*17.3);
        norm+=amplitude;
        amplitude*=settings_.persistence;
        frequency*=settings_.lacunarity;
    }
    return sum/norm;
}

}
