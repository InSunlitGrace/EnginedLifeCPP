#include "core/world.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <utility>
#include "core/generator.hpp"
#include "core/hash.hpp"

namespace le{

World::World(int cols,int rows,uint32_t seed,Hyperparams params,TypeLists types):
    grid_(cols,rows),params_(std::move(params)),types_(types),rng_(seed){
    if(cols<kMinSize||rows<kMinSize)
        throw std::invalid_argument("the world needs at least 3 columns and 3 rows");
    grid_.setWrap(params_.wrapX,params_.wrapY);
    food_born_.assign(grid_.size(),0);
    history_.add(sample());
}

StatsPoint World::sample() const{
    StatsPoint point;
    point.tick=ticks_;
    point.population=static_cast<int>(order_.size());
    point.species=species_.living();
    point.mutability=averageMutability();
    species_.ordered(species_order_);
    int64_t counts[kCellTypes]={};
    int64_t organisms=0;
    bool first=true;
    for(const uint32_t id:species_order_){
        const Species& species=species_.get(id);
        if(!first&&point.species>10&&species.cumulative_population<history_.min_discard)
            continue;
        for(int i=0;i<kLivingTypes;i++)
            counts[kFirstLiving+i]+=static_cast<int64_t>(species.cell_counts[i])*species.population;
        organisms+=species.population;
        first=false;
    }
    if(organisms==0)
        return point;
    int64_t total=0;
    for(int i=0;i<types_.livingCount();i++){
        const int type=typeIndex(types_.living(i));
        total+=counts[type];
        point.cell_counts[type]=static_cast<double>(counts[type])/static_cast<double>(organisms);
    }
    point.cells=static_cast<double>(total)/static_cast<double>(organisms);
    return point;
}

void World::originOfLife(){
    const Offset center=grid_.center();
    child_.reset(params_.rotationEnabled);
    child_.c=center.c;
    child_.r=center.r;
    child_.anatomy.add(CellType::mouth,{0,0});
    child_.anatomy.add(CellType::producer,{1,1});
    child_.anatomy.add(CellType::producer,{-1,-1});
    const uint32_t id=addChild();
    pool_[id].species=species_.create(pool_[id].anatomy,ticks_,rng_);
}

void World::applyWrap(){
    const bool x=params_.wrapX,y=params_.wrapY;
    if(x==grid_.wrapX()&&y==grid_.wrapY())
        return;
    const bool ending_x=grid_.wrapX()&&!x;
    const bool ending_y=grid_.wrapY()&&!y;
    if(ending_x||ending_y){
        // deaths happen while the old edges still apply, so food lands where the bodies were
        for(const uint32_t id:order_){
            Organism& org=pool_[id];
            if(!org.living)
                continue;
            bool across=false;
            // along one axis: moves the centre if the whole body is past one edge
            const auto check=[&](int& middle,int size,bool column){
                int low=size,high=-size;
                bool first=true;
                for(const auto& cell:org.anatomy.cells()){
                    const Offset at=rotate(cell.local(),org.rotation);
                    const int value=middle+(column?at.c:at.r);
                    low=first?value:std::min(low,value);
                    high=first?value:std::max(high,value);
                    first=false;
                }
                if(low>=size){
                    middle-=size;
                    low-=size;
                    high-=size;
                }
                else if(high<0){
                    middle+=size;
                    low+=size;
                    high+=size;
                }
                across=across||low<0||high>=size;
            };
            int c=org.c,r=org.r;
            if(ending_x)
                check(c,grid_.cols(),true);
            if(ending_y)
                check(r,grid_.rows(),false);
            if(across)
                die(id);
            else{
                org.c=c;
                org.r=r;
            }
        }
    }
    grid_.setWrap(x,y);
}

bool World::spawn(const Organism& prototype){
    applyWrap();
    if(prototype.anatomy.size()==0||
       !isClear(prototype,kUnplaced,prototype.c,prototype.r,Direction::up))
        return false;
    const uint32_t id=place(prototype);
    pool_[id].species=species_.create(pool_[id].anatomy,ticks_,rng_);
    return true;
}

bool World::drop(const Organism& prototype,const std::string& name){
    applyWrap();
    // lost cells come back, so they need room too
    Organism complete;
    complete.inherit(prototype);
    if(complete.anatomy.size()==0||
       !isClear(complete,kUnplaced,prototype.c,prototype.r,Direction::up))
        return false;
    const uint32_t id=place(prototype);
    pool_[id].species=species_.join(name,pool_[id].anatomy,ticks_);
    return true;
}

uint32_t World::place(const Organism& prototype){
    child_.reset(params_.rotationEnabled);
    child_.inherit(prototype);
    child_.c=prototype.c;
    child_.r=prototype.r;
    return addChild();
}

uint32_t World::organismNear(Offset at,const std::vector<Offset>& offsets) const{
    uint32_t nearest=kNoOwner;
    int best=0;
    for(const Offset offset:offsets){
        int c=at.c+offset.c;
        int r=at.r+offset.r;
        if(!grid_.locate(c,r))
            continue;
        const uint32_t owner=grid_.owner(grid_.index(c,r));
        const int distance=std::abs(offset.c)+std::abs(offset.r);
        if(owner!=kNoOwner&&pool_[owner].living&&(nearest==kNoOwner||distance<best)){
            nearest=owner;
            best=distance;
        }
    }
    return nearest;
}

void World::spawnRandom(int count){
    constexpr int kMargin=8;
    for(int n=0;n<count;n++){
        Organism org=randomOrganism(rng_,types_);
        org.c=static_cast<int>(std::floor(kMargin+rng_.next()*(grid_.cols()-kMargin*2)));
        org.r=static_cast<int>(std::floor(kMargin+rng_.next()*(grid_.rows()-kMargin*2)));
        spawn(org);
    }
}

uint32_t World::addChild(){
    uint32_t id;
    if(free_.empty()){
        id=pool_.add();
    }
    else{
        id=free_.back();
        free_.pop_back();
    }
    grid_.locate(child_.c,child_.r);
    // swapping keeps both bodies' memory in use
    std::swap(pool_[id],child_);
    const Organism& org=pool_[id];
    draw(id);
    total_mutability_+=org.mutability;
    order_.push_back(id);
    largest_=std::max(largest_,org.anatomy.size());
    return id;
}

bool World::canAddOrganism() const{
    return params_.maxOrganisms<0||order_.size()<static_cast<size_t>(params_.maxOrganisms);
}

void World::tick(){
    applyWrap();
    // newborns are appended behind this count, so they wait for the next tick
    const size_t count=order_.size();
    dead_.clear();
    food_probability_=foodProbability();
    for(size_t n=0;n<count;n++){
        const uint32_t id=order_[n];
        if(n+4<count)
            __builtin_prefetch(&pool_[order_[n+4]],1);
        if(!pool_[id].living||!update(id))
            dead_.push_back(static_cast<uint32_t>(n));
    }

    if(!dead_.empty()){
        // one pass that closes the gaps and keeps the order
        size_t next_dead=0;
        size_t write=dead_[0];
        for(size_t read=write;read<order_.size();read++){
            const uint32_t id=order_[read];
            if(next_dead<dead_.size()&&dead_[next_dead]==read){
                next_dead++;
                total_mutability_-=pool_[id].mutability;
                free_.push_back(id);
            }
            else
                order_[write++]=id;
        }
        order_.resize(write);
        if(order_.empty()&&auto_reset&&!auto_pause){
            resets_++;
            reset(true,clear_walls_on_reset);
        }
    }
    if(params_.foodDropProb>0)
        dropFood();
    maybeMeteor();
    rotFood();
    ticks_++;
    if(ticks_%kStatsInterval==0)
        history_.add(sample());
}

void World::reset(bool reset_life,bool clear_walls){
    order_.clear();
    free_.clear();
    pool_.clear();
    species_.clear();
    grid_.fill(CellType::empty,!clear_walls);
    total_mutability_=0;
    ticks_=0;
    // walls and the empty map hold no food, so there are no ages to keep
    rot_queue_.clear();
    rot_tracking_=false;
    history_.points.clear();
    history_.add(sample());
    if(reset_life)
        originOfLife();
}

void World::setCell(int c,int r,CellType type){
    changeCell(c,r,type);
}

double World::averageMutability() const{
    if(order_.empty())
        return 0;
    if(params_.useGlobalMutability)
        return params_.globalMutability;
    return static_cast<double>(total_mutability_)/static_cast<double>(order_.size());
}

uint32_t World::lifeHash() const{
    Hash hash;
    hash.add(static_cast<uint32_t>(ticks_));
    hash.add(static_cast<uint32_t>(order_.size()));
    for(const uint32_t id:order_){
        const Organism& org=pool_[id];
        // large food counts are cut to their low 32 bits, as in the JavaScript
        for(const int64_t value:std::initializer_list<int64_t>{org.c,org.r,org.lifetime,org.food_collected,org.damage,
                static_cast<int>(org.rotation),static_cast<int>(org.direction),
                org.move_count,org.move_range,org.mutability,org.ignore_brain_for,
                static_cast<int>(org.brain.observations.size()),org.anatomy.size()})
            hash.add(static_cast<uint32_t>(value));
        const auto shape=[&](const BodyCell& cell){
            hash.add(typeIndex(cell.type));
            hash.add(static_cast<int>(cell.c));
            hash.add(static_cast<int>(cell.r));
            hash.add(static_cast<int>(cell.direction));
        };
        for(const auto& cell:org.anatomy.cells()){
            shape(cell);
            hash.add(cell.type==CellType::armor?cell.wear:0);
            hash.add(cell.type==CellType::drill?cell.wear:0);
            hash.add(cell.cooldown);
        }
        hash.add(static_cast<uint32_t>(org.lost.size()));
        for(const auto& cell:org.lost)
            shape(cell);
        for(int i=0;i<types_.allCount();i++)
            hash.add(static_cast<int>(org.brain.decision(types_.all(i))));
    }
    return hash.value();
}

}
