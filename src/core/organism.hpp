#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "core/brain.hpp"
#include "core/cells.hpp"
#include "core/directions.hpp"

namespace le{

// one cell of a body, positioned relative to the organism's centre
struct BodyCell{
    CellType type=CellType::empty;
    Direction direction=Direction::up; // only eyes use it
    int16_t c=0;
    int16_t r=0;
    int wear=0; // armor: damage taken. drill: damage dealt
    int cooldown=0; // parasite, drill and regrower

    Offset local() const{return {c,r};}
    // the same cell as new, for offspring and regrowth
    BodyCell fresh() const{return {type,direction,c,r};}
};

// the body plan (reference/src/Organism/Anatomy.js). cell order matters: it is the update order
class Anatomy{
public:
    void clear();

    const std::vector<BodyCell>& cells() const{return cells_;}
    // for changing a cell's counters. do not change its type or position
    BodyCell& cell(int i){return cells_[i];}
    int size() const{return static_cast<int>(cells_.size());}
    bool isProducer() const{return is_producer_;}
    bool isMover() const{return is_mover_;}
    bool hasEyes() const{return has_eyes_;}
    // how far away offspring are placed. grows with the body and never shrinks
    int birthDistance() const{return birth_distance_;}

    bool canAddCellAt(Offset at) const{return find(at)<0;}
    // index of the cell at this offset, or -1
    int find(Offset at) const;

    // appends a cell. also used for inherited cells
    void add(const BodyCell& cell);
    void add(CellType type,Offset at,Direction direction=Direction::up){
        add({type,direction,static_cast<int16_t>(at.c),static_cast<int16_t>(at.r)});
    }
    // false only when refusing to remove the centre cell
    bool remove(Offset at,bool allow_center=false);
    void removeIndex(int i);
    const BodyCell& randomCell(Rng& rng) const{return cells_[rng.below(size())];}

private:
    void noteType(CellType type);
    void checkTypes();

    std::vector<BodyCell> cells_;
    int birth_distance_=4;
    bool is_producer_=false;
    bool is_mover_=false;
    bool has_eyes_=false;
};

struct Organism{
    int c=0;
    int r=0;
    int lifetime=0;
    int64_t food_collected=0;
    int damage=0;
    int move_count=0;
    int move_range=4;
    int ignore_brain_for=0;
    int mutability=5;
    Direction direction=Direction::down; // of movement
    Direction rotation=Direction::up;
    bool can_rotate=true;
    bool living=true;
    uint32_t species=0;
    Anatomy anatomy;
    std::vector<BodyCell> lost; // cells that broke off and can be regrown
    Brain brain;

    // back to a newly made organism, keeping the body's memory for reuse
    void reset(bool rotation_enabled);
    // body, traits and (for sighted movers) brain copied from the parent
    void inherit(const Organism& parent);
    // adds a cell with random values. the first eye also randomizes the brain
    void addRandomized(CellType type,Offset at,Rng& rng);

    // size of the complete body, so losing cells does not change lifespan or cost
    int bodySize() const{return anatomy.size()+static_cast<int>(lost.size());}
};

}
