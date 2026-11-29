#pragma once
#include <vector>
#include "core/world.hpp"

namespace le{

// painting on a world by hand (reference/src/Controllers/EnvironmentController.js)

enum class BrushShape{square,circle};
enum class Tool{drag,food,wall,kill,fertility_up,fertility_down,mutation_up,mutation_down};

struct Brush{
    static constexpr int kMaxSize=40;

    BrushShape shape=BrushShape::square;
    int size=2; // squares reached each way from the middle
    int intensity=100; // percent

    // the squares covered, relative to the middle
    std::vector<Offset> offsets() const;
};

// one stroke at a grid position. food and wall tools erase when asked to.
// intensity is the chance each square is affected, or for zones the strength.
// hits is a generator of its own, so painting does not change the simulation's stream
void paint(World& world,Tool tool,bool erase,int c,int r,const Brush& brush,Rng& hits);

}
