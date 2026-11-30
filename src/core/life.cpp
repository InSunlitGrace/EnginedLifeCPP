// the life of an organism (reference/src/Organism/Organism.js)
// random numbers are drawn in the same order as the JavaScript, so keep statements in order
#include <algorithm>
#include "core/world.hpp"

namespace le{

int64_t World::foodNeeded(const Organism& org) const{
    return org.bodySize()+(org.anatomy.isMover()?params_.extraMoverFoodCost:0);
}

bool World::update(uint32_t id){
    Organism& org=pool_[id];
    org.lifetime++;
    if(org.lifetime>org.bodySize()*params_.lifespanMultiplier){
        die(id);
        return false;
    }
    if(org.food_collected>=foodNeeded(org))
        reproduce(id);
    // only the cells present now take a turn. a cell can break itself off (drill) or
    // append one (regrower), and nothing else changes this body during its own turn
    for(int i=0,count=org.anatomy.size();i<count;){
        const bool broke=act(id,i);
        if(!org.living)
            return false;
        if(broke)
            count--;
        else
            i++;
    }

    if(!org.anatomy.isMover())
        org.brain.observations.clear();
    else{
        org.move_count++;
        bool changed_direction=false;
        if(org.ignore_brain_for==0)
            changed_direction=decide(id);
        else
            org.ignore_brain_for--;
        const bool moved=attemptMove(id);
        if((org.move_count>org.move_range&&!changed_direction)||!moved){
            if(!attemptRotate(id)){
                org.direction=randomDirection(rng_);
                org.move_count=0;
                if(changed_direction)
                    org.ignore_brain_for=org.move_range+1;
            }
        }
    }
    return org.living;
}

void World::reproduce(uint32_t id){
    Organism& parent=pool_[id]; // stays valid: the pool never moves organisms
    Organism& child=child_;
    child.reset(params_.rotationEnabled);
    child.inherit(parent);
    if(params_.rotationEnabled)
        child.rotation=randomDirection(rng_);

    double mutation_chance=parent.mutability;
    if(params_.useGlobalMutability)
        mutation_chance=params_.globalMutability;
    else if(rng_.next()<=0.5)
        child.mutability++;
    else
        child.mutability=std::max(child.mutability-1,1);
    // the centre can only be outside the grid if that cell broke off
    if(params_.mutationZonesEnabled&&grid_.inBounds(parent.c,parent.r))
        mutation_chance*=grid_.mutation(grid_.index(parent.c,parent.r));

    bool mutated=false;
    if(rng_.next()*100<=mutation_chance){
        if(child.anatomy.isMover()&&rng_.next()*100<=10){
            if(child.anatomy.hasEyes())
                child.brain.mutate(rng_,types_);
            child.move_range=std::max(child.move_range+rng_.below(4)-2,1);
        }
        else
            mutated=mutate(child);
    }

    const Offset step=randomScalar(rng_);
    const int offset=rng_.below(3);
    const int distance=parent.anatomy.birthDistance()+offset;
    const int c=parent.c+step.c*distance;
    const int r=parent.r+step.r*distance;

    const int64_t cost=foodNeeded(parent);
    if(isClear(child,kUnplaced,c,r,child.rotation)&&
       isStraightPath(c,r,parent.c,parent.r,kUnplaced,id)&&
       canAddOrganism()){
        child.c=c;
        child.r=r;
        const uint32_t born=addChild();
        if(mutated)
            pool_[born].species=species_.create(pool_[born].anatomy,ticks_,rng_);
        else
            species_.addMember(parent.species);
    }
    parent.food_collected-=cost;
}

bool World::mutate(Organism& org){
    Anatomy& body=org.anatomy;
    bool added=false;
    bool changed=false;
    bool removed=false;
    if(chance(params_.addProb)){
        const Offset branch=body.randomCell(rng_).local();
        const CellType type=types_.randomLiving(rng_);
        const Offset growth=kAllNeighbors[rng_.below(static_cast<int>(kAllNeighbors.size()))];
        const Offset at{branch.c+growth.c,branch.r+growth.r};
        if(body.canAddCellAt(at)){
            added=true;
            org.addRandomized(type,at,rng_);
        }
    }
    if(chance(params_.changeProb)){
        const Offset at=body.randomCell(rng_).local();
        const CellType type=types_.randomLiving(rng_);
        body.remove(at,true);
        org.addRandomized(type,at,rng_);
        changed=true;
    }
    if(chance(params_.removeProb)){
        if(body.size()>1){
            const Offset at=body.randomCell(rng_).local();
            removed=body.remove(at);
        }
    }
    return added||changed||removed;
}

void World::die(uint32_t id){
    Organism& org=pool_[id];
    if(!org.living)
        return;
    org.living=false; // first, so chain explosions cannot kill it twice
    int others=0;
    for(const auto& cell:org.anatomy.cells())
        others+=cell.type!=CellType::kamikaze;
    const bool can_explode=org.food_collected>=others;
    for(const auto& cell:org.anatomy.cells()){
        const Offset at=rotate(cell.local(),org.rotation);
        changeCell(org.c+at.c,org.r+at.r,CellType::food);
    }
    species_.removeMember(org.species);
    if(!can_explode)
        return;
    // every blast does its damage before any food is destroyed
    for(const bool damage:{true,false}){
        for(const auto& cell:org.anatomy.cells()){
            if(cell.type!=CellType::kamikaze)
                continue;
            const Offset turned=rotate(cell.local(),org.rotation);
            const Offset at{org.c+turned.c,org.r+turned.r};
            if(damage)
                explode(id,at);
            else
                destroyFood(at);
        }
    }
}

void World::harm(uint32_t id){
    Organism& org=pool_[id];
    org.damage++;
    if(org.damage>=org.bodySize()||params_.instaKill)
        die(id);
}

void World::loseCell(uint32_t id,int index){
    Organism& org=pool_[id];
    const BodyCell cell=org.anatomy.cells()[index];
    const Offset at=rotate(cell.local(),org.rotation);
    int c=org.c+at.c;
    int r=org.r+at.r;
    org.anatomy.removeIndex(index);
    org.lost.push_back(cell);
    // a dead organism owns nothing on the grid
    if(grid_.locate(c,r)&&grid_.owner(grid_.index(c,r))==id){
        changeCell(c,r,CellType::empty);
        reindex(id);
    }
    if(org.anatomy.size()==0)
        die(id);
}

// rebuilds the first lost cell whose square is free
bool World::regrowCell(uint32_t id){
    Organism& org=pool_[id];
    for(size_t n=0;n<org.lost.size();n++){
        const BodyCell cell=org.lost[n].fresh();
        const Offset at=rotate(cell.local(),org.rotation);
        int c=org.c+at.c;
        int r=org.r+at.r;
        if(!grid_.locate(c,r))
            continue;
        const CellType there=grid_.type(grid_.index(c,r));
        if(there!=CellType::empty&&there!=CellType::food)
            continue;
        org.anatomy.add(cell);
        org.lost.erase(org.lost.begin()+n);
        changeCell(c,r,cell.type,id,static_cast<uint16_t>(org.anatomy.size()-1));
        return true;
    }
    return false;
}

void World::reindex(uint32_t id){
    const Organism& org=pool_[id];
    const auto& cells=org.anatomy.cells();
    for(size_t i=0;i<cells.size();i++){
        const Offset at=rotate(cells[i].local(),org.rotation);
        int c=org.c+at.c,r=org.r+at.r;
        if(!grid_.locate(c,r))
            continue;
        const size_t found=grid_.index(c,r);
        if(grid_.owner(found)==id)
            grid_.set(found,cells[i].type,id,static_cast<uint16_t>(i));
    }
}

void World::draw(uint32_t id){
    const Organism& org=pool_[id];
    const auto& cells=org.anatomy.cells();
    const auto each=[&](auto&& index){
        for(size_t i=0;i<cells.size();i++){
            const Offset at=rotate(cells[i].local(),org.rotation);
            grid_.set(index(at),cells[i].type,id,static_cast<uint16_t>(i));
        }
    };
    if(grid_.wraps()) [[unlikely]]
        each([&](Offset at){return grid_.near(org.c+at.c,org.r+at.r);});
    else
        each([&,middle=centre(org)](Offset at){return middle+grid_.step(at);});
}

void World::erase(const Organism& org){
    const auto each=[&](auto&& index){
        for(const auto& cell:org.anatomy.cells())
            grid_.set(index(rotate(cell.local(),org.rotation)),CellType::empty);
    };
    if(grid_.wraps()) [[unlikely]]
        each([&](Offset at){return grid_.near(org.c+at.c,org.r+at.r);});
    else
        each([&,middle=centre(org)](Offset at){return middle+grid_.step(at);});
}

bool World::tooWide(const Organism& org,Direction rotation) const{
    if(!grid_.wraps())
        return false;
    int left=0,right=0,top=0,bottom=0;
    bool first=true;
    for(const auto& cell:org.anatomy.cells()){
        const Offset at=rotate(cell.local(),rotation);
        left=first?at.c:std::min(left,at.c);
        right=first?at.c:std::max(right,at.c);
        top=first?at.r:std::min(top,at.r);
        bottom=first?at.r:std::max(bottom,at.r);
        first=false;
    }
    return (grid_.wrapX()&&right-left>=grid_.cols())||(grid_.wrapY()&&bottom-top>=grid_.rows());
}

bool World::isClear(const Organism& org,uint32_t id,int c,int r,Direction rotation) const{
    const auto each=[&](auto&& locate){
        for(const auto& cell:org.anatomy.cells()){
            const Offset at=rotate(cell.local(),rotation);
            int col=c+at.c,row=r+at.r;
            if(!locate(col,row))
                return false;
            const size_t i=grid_.index(col,row);
            const CellType type=grid_.type(i);
            if(grid_.owner(i)==id||type==CellType::empty||
               (!params_.foodBlocksReproduction&&type==CellType::food))
                continue;
            return false;
        }
        return true;
    };
    if(grid_.wraps()) [[unlikely]]
        return !tooWide(org,rotation)&&each([&](int& col,int& row){return grid_.locate(col,row);});
    return each([&](int& col,int& row){return grid_.inBounds(col,row);});
}

// the squares between two points on one row or column, excluding the higher end
bool World::isStraightPath(int c1,int r1,int c2,int r2,uint32_t child,uint32_t parent) const{
    const auto passable=[&](int c,int r){
        if(!grid_.locate(c,r))
            return false;
        const size_t i=grid_.index(c,r);
        const CellType type=grid_.type(i);
        const uint32_t owner=grid_.owner(i);
        return type==CellType::empty||owner==child||owner==parent||type==CellType::food;
    };
    if(c1==c2){
        for(int r=std::min(r1,r2);r!=std::max(r1,r2);r++){
            if(!passable(c1,r))
                return false;
        }
    }
    else{
        for(int c=std::min(c1,c2);c!=std::max(c1,c2);c++){
            if(!passable(c,r1))
                return false;
        }
    }
    return true;
}

bool World::attemptMove(uint32_t id){
    Organism& org=pool_[id];
    const Offset step=scalar(org.direction);
    const int c=org.c+step.c;
    const int r=org.r+step.r;
    if(!isClear(org,id,c,r,org.rotation))
        return false;
    erase(org);
    org.c=c;
    org.r=r;
    if(grid_.wraps()) [[unlikely]]
        grid_.locate(org.c,org.r);
    draw(id);
    return true;
}

bool World::attemptRotate(uint32_t id){
    Organism& org=pool_[id];
    if(!org.can_rotate){
        org.direction=randomDirection(rng_);
        org.move_count=0;
        return true;
    }
    const Direction rotation=randomDirection(rng_);
    if(!isClear(org,id,org.c,org.r,rotation))
        return false;
    erase(org);
    org.rotation=rotation;
    org.direction=randomDirection(rng_);
    draw(id);
    org.move_count=0;
    return true;
}

}
