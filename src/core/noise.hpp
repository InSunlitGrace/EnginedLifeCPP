#pragma once
#include <cstdint>
#include <unordered_map>
#include "core/rng.hpp"

namespace le{

struct NoiseSettings{
    uint32_t seed=1;
    double scale=20; // cells per feature
    int octaves=1;
    double persistence=0.5;
    double lacunarity=2;
    // zone maps: value = 1+offset+noise*amplitude
    double amplitude=2.5;
    double offset=0;
    // walls: placed where the noise is inside (threshold, threshold+thickness)
    double threshold=-0.017;
    double thickness=0.05;

    static NoiseSettings walls(){
        NoiseSettings settings;
        settings.scale=30;
        return settings;
    }
};

// layered Perlin noise (reference/src/Utils/Perlin.js and ZoneMaps.forEachNoise).
// gradients are made on first use, so sample in the same order for the same result
class Noise{
public:
    explicit Noise(const NoiseSettings& settings):settings_(settings),rng_(settings.seed){}

    // layered noise at a grid cell
    double at(int c,int r);

private:
    struct Gradient{
        double x;
        double y;
    };
    double perlin(double x,double y);
    double corner(double x,double y,int vx,int vy);

    NoiseSettings settings_;
    Rng rng_;
    std::unordered_map<uint64_t,Gradient> gradients_;
};

}
