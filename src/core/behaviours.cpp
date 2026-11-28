// what each cell type does (reference/src/Organism/Cell/BodyCells and Perception/Brain.js)
// living bodies are always inside the grid, so their direct neighbours are at worst on the border.
// anything reaching further checks inBounds
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include "core/world.hpp"

namespace le{

// mover, armor and kamikaze have nothing to do on their own turn
bool World::act(uint32_t id,int index){
    Organism& org=pool_[id];
    BodyCell& cell=org.anatomy.cell(index);
    // worked out only by the cells that reach into the world
    const auto place=[&]{
        const Offset turned=rotate(cell.local(),org.rotation);
        return Offset{org.c+turned.c,org.r+turned.r};
    };
    switch(cell.type){
        case CellType::mouth:
            eat(org,place());
            break;
        case CellType::producer:
            produce(org,place());
            break;
        case CellType::killer:
            kill(id,place());
            break;
        case CellType::eye:
            look(id,place(),combine(org.rotation,cell.direction));
            break;
        case CellType::healer:
            if(org.damage>0&&chance(params_.healProb))
                org.damage--;
            break;
        case CellType::scavenger:
            scavenge(org,place());
            break;
        case CellType::parasite:
            if(cell.cooldown>0)
                cell.cooldown--;
            else if(steal(id,place()))
                cell.cooldown=params_.parasiteCooldown;
            break;
        case CellType::transporter:
            transport(id,place());
            break;
        case CellType::drill:
            if(cell.cooldown>0){
                cell.cooldown--;
                break;
            }
            return drill(id,index,place());
        case CellType::regrower:
            if(cell.cooldown>0)
                cell.cooldown--;
            else if(org.food_collected>=params_.regrowCost&&regrowCell(id)){
                org.food_collected-=params_.regrowCost;
                // regrowing may have moved the body in memory, so look the cell up again
                org.anatomy.cell(index).cooldown=params_.regrowInterval;
            }
            break;
        default:
            break;
    }
    return false;
}

void World::eat(Organism& org,Offset at){
    const size_t center=grid_.index(at.c,at.r);
    for(const Offset o:neighbors(params_.edibleNeighbors)){
        const size_t i=center+grid_.step(o);
        if(grid_.type(i)==CellType::food){
            grid_.set(i,CellType::empty);
            org.food_collected++;
        }
    }
}

void World::produce(const Organism& org,Offset at){
    if(org.anatomy.isMover()&&!params_.moversCanProduce)
        return;
    const auto around=neighbors(params_.growableNeighbors);
    const Offset o=around[rng_.below(static_cast<int>(around.size()))];
    const size_t i=grid_.index(at.c,at.r)+grid_.step(o);
    if(grid_.type(i)!=CellType::empty)
        return;
    double probability=food_probability_;
    if(params_.fertilityEnabled)
        probability*=grid_.fertility(i);
    if(chance(probability))
        setFood(i);
}

void World::look(uint32_t id,Offset at,Direction facing){
    Organism& org=pool_[id];
    const ptrdiff_t step=grid_.step(scalar(facing));
    size_t i=grid_.index(at.c,at.r);
    for(int distance=1;distance<=params_.lookRange;distance++){
        i+=step;
        if(grid_.type(i)==CellType::border)
            return; // nothing to see outside the world
        if(grid_.owner(i)==id&&params_.seeThroughSelf)
            continue;
        if(grid_.type(i)!=CellType::empty){
            org.brain.observations.push_back({i,distance,facing});
            return;
        }
    }
    // an empty sighting still counts: it wins ties at full range
    if(params_.lookRange>0)
        org.brain.observations.push_back({i,params_.lookRange,facing});
}

// acts on the nearest sighting. true if the direction changed
bool World::decide(uint32_t id){
    Organism& org=pool_[id];
    Decision decision=Decision::neutral;
    int closest=params_.lookRange+1;
    Direction towards=Direction::up;
    for(const auto& seen:org.brain.observations){
        if(grid_.owner(seen.index)==id)
            continue;
        if(seen.distance<closest){
            decision=org.brain.decision(grid_.type(seen.index));
            towards=seen.direction;
            closest=seen.distance;
        }
    }
    org.brain.observations.clear();
    if(decision==Decision::neutral)
        return false;
    org.direction=decision==Decision::chase?towards:opposite(towards);
    org.move_count=0;
    return true;
}

// carries on with the other neighbours even if the killer itself dies
void World::kill(uint32_t id,Offset at){
    const size_t center=grid_.index(at.c,at.r);
    for(const Offset o:neighbors(params_.killableNeighbors)){
        const size_t i=center+grid_.step(o);
        const uint32_t victim=otherAt(i,id);
        if(victim==kNoOwner||grid_.type(i)==CellType::armor||kin(id,victim))
            continue;
        const bool hit_killer=grid_.type(i)==CellType::killer; // read before the death
        harm(victim);
        if(params_.instaKill&&hit_killer)
            harm(id);
    }
}

// eats one food exactly two steps away
void World::scavenge(Organism& org,Offset at){
    if(rng_.next()*100>=params_.scavengeProb)
        return;
    static constexpr Offset kReach[]={{0,-2},{1,-1},{2,0},{1,1},{0,2},{-1,1},{-2,0},{-1,-1}};
    size_t food[std::size(kReach)];
    int found=0;
    for(const Offset o:kReach){
        if(!grid_.inBounds(at.c+o.c,at.r+o.r))
            continue;
        const size_t i=grid_.index(at.c+o.c,at.r+o.r);
        if(grid_.type(i)==CellType::food)
            food[found++]=i;
    }
    if(found==0)
        return;
    grid_.set(food[rng_.below(found)],CellType::empty);
    org.food_collected++;
}

bool World::steal(uint32_t id,Offset at){
    const size_t center=grid_.index(at.c,at.r);
    for(const Offset o:kAdjacent){
        const size_t i=center+grid_.step(o);
        const uint32_t victim=otherAt(i,id);
        if(victim==kNoOwner||grid_.type(i)==CellType::armor||grid_.type(i)==CellType::killer||kin(id,victim))
            continue;
        // rounded up, so a victim holding 1 food can still be robbed
        const int64_t amount=static_cast<int64_t>(std::ceil(
            static_cast<double>(pool_[victim].food_collected)*params_.parasiteStealPercent/100));
        if(amount<=0)
            continue;
        pool_[victim].food_collected-=amount;
        pool_[id].food_collected+=amount;
        return true;
    }
    return false;
}

// at most one transfer per tick
void World::transport(uint32_t id,Offset at){
    const size_t center=grid_.index(at.c,at.r);
    for(const Offset o:kAdjacent){
        const uint32_t other=otherAt(center+grid_.step(o),id);
        if(other!=kNoOwner&&share(id,other))
            return;
    }
}

bool World::share(uint32_t id,uint32_t other){
    Organism& mine=pool_[id];
    Organism& theirs=pool_[other];
    if(theirs.species!=mine.species)
        return false;
    const auto deficit=[&](const Organism& org){return foodNeeded(org)-org.food_collected;};
    // one of them can already reproduce, so leave both alone
    if(deficit(mine)<=0||deficit(theirs)<=0)
        return false;
    const auto move=[](Organism& from,Organism& to,int64_t amount){
        if(amount<=0)
            return false;
        from.food_collected-=amount;
        to.food_collected+=amount;
        return true;
    };

    // 1. complete one organism's reproduction, using the smaller transfer
    const bool can_give=mine.food_collected>=deficit(theirs);
    const bool can_take=theirs.food_collected>=deficit(mine);
    if(can_give&&(!can_take||deficit(theirs)<=deficit(mine)))
        return move(mine,theirs,deficit(theirs));
    if(can_take)
        return move(theirs,mine,deficit(mine));

    bool give;
    if(std::abs(mine.lifetime-theirs.lifetime)>=params_.transportAgeGap)
        give=mine.lifetime>theirs.lifetime; // 2. older to younger
    else if(mine.damage!=theirs.damage)
        give=mine.damage>theirs.damage; // 3. more damaged to less damaged
    else
        return false;
    Organism& from=give?mine:theirs;
    Organism& to=give?theirs:mine;
    return move(from,to,std::min({static_cast<int64_t>(params_.transportAmount),from.food_collected,deficit(to)}));
}

// wears down the first adjacent enemy armor. true if the drill broke off
bool World::drill(uint32_t id,int index,Offset at){
    const size_t center=grid_.index(at.c,at.r);
    for(const Offset o:kAdjacent){
        const size_t i=center+grid_.step(o);
        if(grid_.type(i)!=CellType::armor)
            continue;
        const uint32_t victim=otherAt(i,id);
        if(victim==kNoOwner||kin(id,victim))
            continue;
        Organism& org=pool_[id];
        const int armor=grid_.cellIndex(i);
        BodyCell& plate=pool_[victim].anatomy.cell(armor);
        BodyCell& self=org.anatomy.cell(index);
        const int amount=std::max(0,std::min({params_.drillDamage,
            params_.armorDurability-plate.wear,params_.drillBreakDamage-self.wear}));
        plate.wear+=amount;
        self.wear+=amount;
        self.cooldown=params_.drillInterval;
        const bool broken=self.wear>=params_.drillBreakDamage;
        // losing cells can kill, and a blast can kill the driller before its drill breaks
        if(plate.wear>=params_.armorDurability)
            loseCell(victim,armor);
        if(broken)
            loseCell(id,index);
        return broken;
    }
    return false;
}

void World::explode(uint32_t id,Offset at){
    const int range=params_.kamikazeRange;
    for(int c=at.c-range;c<=at.c+range;c++){
        for(int r=at.r-range;r<=at.r+range;r++){
            if(!grid_.inBounds(c,r))
                continue;
            const size_t i=grid_.index(c,r);
            const uint32_t victim=otherAt(i,id);
            if(victim!=kNoOwner&&grid_.type(i)!=CellType::armor)
                harm(victim);
        }
    }
}

void World::destroyFood(Offset at){
    const int range=params_.kamikazeRange;
    for(int c=at.c-range;c<=at.c+range;c++){
        for(int r=at.r-range;r<=at.r+range;r++){
            if(grid_.inBounds(c,r)&&grid_.type(grid_.index(c,r))==CellType::food)
                grid_.set(grid_.index(c,r),CellType::empty);
        }
    }
}

}
