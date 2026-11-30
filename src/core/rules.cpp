// world rules: food, seasons, meteors, zones and walls
// (reference/src/Environments/WorldRules.js and Grid/ZoneMaps.js)
#include <algorithm>
#include <cmath>
#include "core/world.hpp"

namespace le{

namespace{
uint16_t zoneMax(Zone zone){return zone==Zone::fertility?kMaxFertility:kMaxMutation;}
// a multiplier as clamped hundredths, rounded like the JavaScript
uint16_t zoneValue(Zone zone,double value){
    const double clamped=std::min(zoneMax(zone)/100.0,std::max(0.0,value));
    return static_cast<uint16_t>(std::floor(clamped*100+0.5));
}
}

SeasonState World::season() const{
    if(!params_.seasonsEnabled)
        return {};
    int64_t total=0;
    for(const auto& season:params_.seasons)
        total+=season.ticks;
    if(total<=0)
        return {};
    int64_t t=static_cast<int64_t>(ticks_%static_cast<uint64_t>(total));
    for(int i=0;i<static_cast<int>(params_.seasons.size());i++){
        const int ticks=params_.seasons[i].ticks;
        if(t<ticks)
            return {i,static_cast<int>(ticks-t)};
        t-=ticks;
    }
    return {};
}

double World::foodProbability() const{
    const SeasonState now=season();
    return now.index<0?params_.foodProdProb:params_.foodProdProb*params_.seasons[now.index].multiplier;
}

void World::dropFood(){
    const double rate=params_.foodDropProb;
    const int attempts=std::max(static_cast<int>(std::floor(
        static_cast<double>(grid_.cols())*grid_.rows()*rate/50000)),1);
    for(int n=0;n<attempts;n++){
        if(rng_.next()<=rate){
            const int c=rng_.below(grid_.cols());
            const int r=rng_.below(grid_.rows());
            const size_t i=grid_.index(c,r);
            if(grid_.type(i)==CellType::empty)
                setFood(i);
        }
    }
}

// ages are stamped on every new food. the queue of oldest food only exists while rot is on
void World::rotFood(){
    if(!params_.foodRotEnabled){
        rot_queue_.clear();
        rot_tracking_=false;
        return;
    }
    if(!rot_tracking_)
        trackFood();
    while(!rot_queue_.empty()){
        const auto [born,i]=rot_queue_.front();
        if(static_cast<int64_t>(ticks_)-born<params_.foodRotTicks)
            break;
        rot_queue_.pop_front();
        if(grid_.type(i)==CellType::food&&food_born_[i]==born)
            grid_.set(i,CellType::empty);
    }
}

// fills the queue from the food already on the map, oldest first
void World::trackFood(){
    rot_queue_.clear();
    for(size_t i=0;i<grid_.size();i++){
        if(grid_.type(i)==CellType::food)
            rot_queue_.emplace_back(food_born_[i],i);
    }
    std::stable_sort(rot_queue_.begin(),rot_queue_.end(),
        [](const auto& a,const auto& b){return a.first<b.first;});
    rot_tracking_=true;
}

void World::maybeMeteor(){
    if(params_.meteorEnabled&&rng_.next()<1.0/params_.meteorInterval){
        const int c=rng_.below(grid_.cols());
        const int r=rng_.below(grid_.rows());
        strikeMeteor(c,r);
    }
}

// kills organisms and destroys food in a circle. walls survive
void World::strikeMeteor(int c,int r){
    const int radius=params_.meteorRadius;
    const auto each=[&](auto&& visit){
        for(int dc=-radius;dc<=radius;dc++){
            for(int dr=-radius;dr<=radius;dr++){
                int col=c+dc,row=r+dr;
                if(dc*dc+dr*dr<=radius*radius&&grid_.locate(col,row))
                    visit(grid_.index(col,row));
            }
        }
    };
    // dead organisms are removed from the list on the next tick
    each([&](size_t i){
        const uint32_t owner=grid_.owner(i);
        if(owner!=kNoOwner&&pool_[owner].living)
            die(owner);
    });
    each([&](size_t i){
        if(grid_.type(i)==CellType::food)
            grid_.set(i,CellType::empty);
    });
}

void World::randomizeZone(Zone zone,const NoiseSettings& settings){
    Noise noise(settings);
    for(int c=0;c<grid_.cols();c++){
        for(int r=0;r<grid_.rows();r++){
            setZone(zone,grid_.index(c,r),
                zoneValue(zone,1+settings.offset+noise.at(c,r)*settings.amplitude));
        }
    }
}

void World::flattenZone(Zone zone){
    for(int c=0;c<grid_.cols();c++){
        for(int r=0;r<grid_.rows();r++)
            setZone(zone,grid_.index(c,r),kNeutralZone);
    }
}

void World::adjustZone(Zone zone,int c,int r,double delta){
    if(!grid_.locate(c,r))
        return;
    const size_t i=grid_.index(c,r);
    const double value=zone==Zone::fertility?grid_.fertility(i):grid_.mutation(i);
    setZone(zone,i,zoneValue(zone,value+delta));
}

void World::randomizeWalls(const NoiseSettings& settings){
    clearWalls();
    Noise noise(settings);
    for(int c=0;c<grid_.cols();c++){
        for(int r=0;r<grid_.rows();r++){
            const double value=noise.at(c,r);
            if(value>settings.threshold&&value<settings.threshold+settings.thickness){
                const uint32_t owner=grid_.owner(grid_.index(c,r));
                if(owner!=kNoOwner)
                    die(owner);
                changeCell(c,r,CellType::wall);
            }
        }
    }
}

void World::clearWalls(){
    for(int r=0;r<grid_.rows();r++){
        for(int c=0;c<grid_.cols();c++){
            if(grid_.type(grid_.index(c,r))==CellType::wall)
                changeCell(c,r,CellType::empty);
        }
    }
}

}
