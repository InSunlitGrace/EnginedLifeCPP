#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "core/cells.hpp"
#include "core/directions.hpp"

namespace le{

enum class Decision:uint8_t{neutral,retreat,chase};

// something an eye saw. the cell is read again when the brain decides
struct Observation{
    size_t index; // grid index
    int distance;
    Direction direction;
};

// what a moving organism does about each cell type (reference/src/Organism/Perception/Brain.js)
struct Brain{
    std::array<Decision,kCellTypes> decisions=defaults();
    std::vector<Observation> observations; // kept until the next decision

    static constexpr std::array<Decision,kCellTypes> defaults(){
        std::array<Decision,kCellTypes> result{};
        result[typeIndex(CellType::food)]=Decision::chase;
        result[typeIndex(CellType::killer)]=Decision::retreat;
        return result;
    }
    Decision decision(CellType type) const{return decisions[typeIndex(type)];}

    // new decisions for living types. food and killer only change with all=true
    void randomize(Rng& rng,bool all=false);
    void mutate(Rng& rng,const TypeLists& types);
};

}
