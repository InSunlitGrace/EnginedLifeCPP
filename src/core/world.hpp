#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>
#include "core/grid.hpp"
#include "core/hyperparams.hpp"
#include "core/noise.hpp"
#include "core/organism.hpp"
#include "core/pool.hpp"
#include "core/species.hpp"
#include "core/stats.hpp"

namespace le{

enum class Zone:uint8_t{fertility,mutation};

struct SeasonState{
    int index=-1; // -1 while seasons have no effect
    int ticks_left=0;
};

// reading and writing save files (src/io)
class SaveAccess;

// one simulation. not thread safe: a single thread owns it
class World{
public:
    static constexpr int kMinSize=3;
    static constexpr int kStatsInterval=100;

    // starts empty. call originOfLife, or add organisms
    World(int cols,int rows,uint32_t seed,Hyperparams params={},TypeLists types={});

    void tick();
    // removes all life and food and starts the tick count again. walls stay unless asked
    void reset(bool reset_life=true,bool clear_walls=false);
    void originOfLife();

    // puts a copy of a prototype's body into the world at its position, facing up, as a new species.
    // false if it does not fit
    bool spawn(const Organism& prototype);
    // like spawn, but joining the living species of this name if there is one
    bool drop(const Organism& prototype,const std::string& name);
    // the owner id of the organism closest to this position among the offsets, or kNoOwner
    uint32_t organismNear(Offset at,const std::vector<Offset>& offsets) const;
    bool renameSpecies(const std::string& from,const std::string& to){return species_.rename(from,to);}
    // up to count random creatures at random places, replacing nothing
    void spawnRandom(int count);

    // makes the grid follow the wrap settings. when an axis stops wrapping, organisms lying
    // across its edge die. tick, spawn and drop do this themselves
    void applyWrap();

    const Grid& grid() const{return grid_;}
    Hyperparams& params(){return params_;}
    const Hyperparams& params() const{return params_;}
    const SpeciesRegistry& species() const{return species_;}
    const Rng& rng() const{return rng_;}
    const TypeLists& types() const{return types_;}

    // in update order, including any that died since their last turn
    size_t population() const{return order_.size();}
    const Organism& organism(size_t n) const{return pool_[order_[n]];}
    // for an owner id read from the grid
    const Organism& organismById(uint32_t id) const{return pool_[id];}

    uint64_t ticks() const{return ticks_;}
    int resets() const{return resets_;}
    int largestOrganism() const{return largest_;}
    double averageMutability() const;

    // matches the "life" hash printed by tools/jsref
    uint32_t lifeHash() const;

    // kills the organism with this owner id, leaving food, as if it had died by itself
    void kill(uint32_t owner){
        if(pool_[owner].living)
            die(owner);
    }
    // starts the random stream again, from a new seed if one is given
    void restartRandom(){rng_.restart();}
    void reseed(uint32_t seed){rng_.setSeed(seed);}

    // for editing the map. does not touch organisms, so only use it on cells without an owner
    void setCell(int c,int r,CellType type);

    SeasonState season() const;
    // the producers' chance to make food, with the current season applied
    double foodProbability() const;
    void strikeMeteor(int c,int r);
    void randomizeZone(Zone zone,const NoiseSettings& settings);
    void flattenZone(Zone zone);
    void adjustZone(Zone zone,int c,int r,double delta);
    // replaces all walls. organisms in the way die
    void randomizeWalls(const NoiseSettings& settings);
    void clearWalls();

    const History& history() const{return history_;}
    // the sample for the present moment, without storing it
    StatsPoint sample() const;

    int cellSize() const{return cell_size_;} // screen pixels, kept for save files

    bool auto_reset=true; // start again after extinction
    bool auto_pause=false; // stay empty instead, so a viewer can stop there
    bool clear_walls_on_reset=false;

private:
    friend class SaveAccess;

    // owner id of an organism that is not in the world yet
    static constexpr uint32_t kUnplaced=kNoOwner-1;

    void changeCell(int c,int r,CellType type,uint32_t owner=kNoOwner,uint16_t cell_idx=0){
        if(!grid_.locate(c,r))
            return;
        const size_t i=grid_.index(c,r);
        if(type==CellType::food)
            setFood(i);
        else
            grid_.set(i,type,owner,cell_idx);
    }
    // all new food goes through here, so its age is known
    void setFood(size_t i){
        grid_.set(i,CellType::food);
        food_born_[i]=static_cast<int64_t>(ticks_);
        if(rot_tracking_)
            rot_queue_.emplace_back(food_born_[i],i);
    }
    void setZone(Zone zone,size_t i,uint16_t value){
        if(zone==Zone::fertility)
            grid_.setFertilityRaw(i,value);
        else
            grid_.setMutationRaw(i,value);
    }

    // rules.cpp
    void dropFood();
    void rotFood();
    void trackFood();
    void maybeMeteor();
    // puts a copy of the prototype into child_ and onto the grid, without a species
    uint32_t place(const Organism& prototype);
    // moves the organism in child_ into a slot and onto the grid
    uint32_t addChild();
    bool canAddOrganism() const;

    // life.cpp
    bool update(uint32_t id);
    void reproduce(uint32_t id);
    bool mutate(Organism& org);
    bool chance(double percent){return rng_.next()*100<percent;}
    void die(uint32_t id);
    void draw(uint32_t id);
    void erase(const Organism& org);
    // grid index of an organism's centre. its cells are found with grid_.step
    size_t centre(const Organism& org) const{return grid_.index(org.c,org.r);}
    // grid index of one of an organism's cells, given its turned offset
    size_t square(const Organism& org,Offset at) const{
        return grid_.wraps()?grid_.near(org.c+at.c,org.r+at.r):centre(org)+grid_.step(at);
    }
    // true if the body would overlap itself by going all the way round a wrapped axis
    bool tooWide(const Organism& org,Direction rotation) const;
    bool isClear(const Organism& org,uint32_t id,int c,int r,Direction rotation) const;
    bool isStraightPath(int c1,int r1,int c2,int r2,uint32_t child,uint32_t parent) const;
    bool attemptMove(uint32_t id);
    bool attemptRotate(uint32_t id);
    int64_t foodNeeded(const Organism& org) const;

    void harm(uint32_t id);
    void loseCell(uint32_t id,int index);
    bool regrowCell(uint32_t id);
    // writes body indices to the grid again after the body changed
    void reindex(uint32_t id);

    // behaviours.cpp. act returns true if the cell broke off its own body
    bool act(uint32_t id,int index);
    void eat(Organism& org,Offset at);
    void produce(const Organism& org,Offset at);
    void look(uint32_t id,Offset at,Direction facing);
    bool decide(uint32_t id);
    void kill(uint32_t id,Offset at);
    void scavenge(Organism& org,Offset at);
    bool steal(uint32_t id,Offset at);
    void transport(uint32_t id,Offset at);
    bool share(uint32_t id,uint32_t other);
    bool drill(uint32_t id,int index,Offset at);
    void explode(uint32_t id,Offset at);
    void destroyFood(Offset at);
    // a living organism other than id occupying this square, or kNoOwner
    uint32_t otherAt(size_t i,uint32_t id) const{
        const uint32_t owner=grid_.owner(i);
        return owner!=id&&owner!=kNoOwner&&pool_[owner].living?owner:kNoOwner;
    }
    bool kin(uint32_t a,uint32_t b) const{
        return params_.kinRecognition&&pool_[a].species==pool_[b].species;
    }

    Grid grid_;
    Hyperparams params_;
    TypeLists types_;
    Rng rng_;
    SpeciesRegistry species_;

    OrganismPool pool_;
    std::vector<uint32_t> free_;
    std::vector<uint32_t> order_;
    std::vector<uint32_t> dead_; // positions in order_, reused every tick
    Organism child_;

    std::vector<int64_t> food_born_; // by grid index, only meaningful where there is food
    std::deque<std::pair<int64_t,size_t>> rot_queue_; // born and grid index
    bool rot_tracking_=false;
    double food_probability_=0; // fixed for the length of a tick

    History history_;
    mutable std::vector<uint32_t> species_order_; // scratch for sample()
    int cell_size_=5;

    uint64_t ticks_=0;
    int64_t total_mutability_=0;
    int largest_=0;
    int resets_=0;
};

}
