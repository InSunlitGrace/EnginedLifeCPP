#pragma once
#include <memory>
#include <string>
#include <vector>
#include "core/brush.hpp"
#include "core/noise.hpp"
#include "io/save.hpp"
#include "sim/runner.hpp"

namespace le{

// everything the controls do to a running world. it keeps its own copy of the
// settings, so showing them never needs the simulation thread. use from one thread
class Session{
public:
    static constexpr int kMaxSide=16384; // larger grids cannot be drawn

    explicit Session(std::unique_ptr<World> world,bool paused=false,double rate=0);

    // edit these, then call apply()
    Hyperparams params;
    bool auto_reset=true;
    bool auto_pause=false; // on extinction, instead of resetting
    bool clear_walls_on_reset=false;
    NoiseSettings wall_noise=NoiseSettings::walls();
    NoiseSettings fertility_noise;
    NoiseSettings mutation_noise;
    void apply();

    Runner& runner(){return runner_;}
    int cols() const{return cols_;}
    int rows() const{return rows_;}
    uint32_t seed() const{return seed_;}

    // reset, clear and resetRandom restart the random stream from the seed
    void reset();
    void clear(); // no life
    void resetRandom(int organisms);
    void useSeed(uint32_t seed);
    // a new world of this size. throws std::invalid_argument for a size out of range
    void resize(int cols,int rows);

    // one stroke at each of these grid positions
    void paint(Tool tool,bool erase,std::vector<Offset> at,const Brush& brush);
    void randomizeZone(Zone zone);
    void flattenZone(Zone zone);
    void randomizeWalls();
    void clearWalls();
    void strikeMeteor(); // somewhere random

    // files. these throw on failure and then change nothing
    void saveWorld(const std::string& path);
    LoadReport loadWorld(const std::string& path,bool override_controls);
    void saveControls(const std::string& path) const;
    void loadControls(const std::string& path);

private:
    void options(World& world) const;

    int cols_;
    int rows_;
    uint32_t seed_;
    Rng hand_; // for things done by hand, apart from the simulation's stream
    std::shared_ptr<Rng> brush_hits_; // used on the simulation thread
    Runner runner_;
};

}
