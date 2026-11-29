#pragma once
#include <string>
#include "core/organism.hpp"

namespace le{

// an organism on the editor's drawing board (reference/src/Environments/OrganismEditor.js).
// its body is upright and complete, and its centre is the offset 0,0
struct Design{
    Organism body;
    std::string name; // of the species it will join when dropped

    // a single mouth
    static Design basic(Rng& names);
    static Design random(Rng& rng,const TypeLists& types);
    // body, traits and brain as an offspring would get them, lost cells included
    static Design copyOf(const Organism& org,std::string name);

    // puts a new cell there, replacing any other kind. a changed body is a new species,
    // so it gets a new name. false if the cell was already there
    bool place(Offset at,CellType type,Rng& names);
    // turns the eye there a quarter clockwise. false if there is no eye
    bool rotateEye(Offset at);
    // removes the cell there. the centre cell stays. false if nothing was removed
    bool erase(Offset at,Rng& names);

    // has a centre cell and no two cells in one place, as evolution would make it
    bool natural() const;
    // how far the body reaches from the centre, in either direction
    int reach() const;
};

}
