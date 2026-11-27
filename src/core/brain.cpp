#include "core/brain.hpp"

namespace le{

namespace{
Decision randomDecision(Rng& rng){return static_cast<Decision>(rng.below(3));}
}

void Brain::randomize(Rng& rng,bool all){
    if(all){
        decisions[typeIndex(CellType::food)]=randomDecision(rng);
        decisions[typeIndex(CellType::killer)]=randomDecision(rng);
    }
    // killer is skipped here, as in the JavaScript
    for(const CellType type:{CellType::mouth,CellType::producer,CellType::mover,CellType::armor,
            CellType::eye,CellType::healer,CellType::scavenger,CellType::parasite,CellType::kamikaze,
            CellType::transporter,CellType::drill,CellType::regrower})
        decisions[typeIndex(type)]=randomDecision(rng);
}

void Brain::mutate(Rng& rng,const TypeLists& types){
    const CellType type=types.randomAny(rng);
    decisions[typeIndex(type)]=randomDecision(rng);
    decisions[typeIndex(CellType::empty)]=Decision::neutral;
}

}
