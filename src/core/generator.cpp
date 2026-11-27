#include "core/generator.hpp"

namespace le{

namespace{
constexpr int kLayers=4;
constexpr double kSpawnChance=0.75;

bool trySpawn(Organism& org,int x,int y,double chance,Rng& rng,const TypeLists& types){
    bool touching=false;
    for(int dx=-1;dx<=1&&!touching;dx++){
        for(int dy=-1;dy<=1&&!touching;dy++)
            touching=!org.anatomy.canAddCellAt({x+dx,y+dy});
    }
    if(!touching||!(rng.next()<chance))
        return false;
    const CellType type=types.randomLiving(rng);
    org.addRandomized(type,{x,y},rng);
    return true;
}
}

Organism randomOrganism(Rng& rng,const TypeLists& types){
    Organism org;
    org.anatomy.add(CellType::mouth,{0,0});
    for(int layer=1;layer<=kLayers;layer++){
        bool spawned=false; // only the last attempt counts, as in the JavaScript
        const double chance=kSpawnChance-static_cast<double>(layer-1)/kLayers;
        for(int x=-layer;x<=layer;x++)
            spawned=trySpawn(org,x,-layer,chance,rng,types);
        for(int x=-layer;x<=layer;x++)
            spawned=trySpawn(org,x,layer,chance,rng,types);
        for(int y=-layer+1;y<=layer-1;y++)
            spawned=trySpawn(org,-layer,y,chance,rng,types);
        for(int y=-layer+1;y<layer-1;y++)
            spawned=trySpawn(org,layer,y,chance,rng,types);
        if(!spawned)
            break;
    }
    org.brain.randomize(rng,true);
    return org;
}

}
