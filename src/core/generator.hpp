#pragma once
#include "core/organism.hpp"

namespace le{

// a random creature of up to four layers around a mouth, with a random brain
// (reference/src/Organism/RandomOrganismGenerator.js). position it before spawning
Organism randomOrganism(Rng& rng,const TypeLists& types);

}
