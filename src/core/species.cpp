#include "core/species.hpp"
#include <algorithm>
#include <cmath>

namespace le{

// the same text as value.toString(36).substr(2,10) in V8: digits stop once they
// identify the number, and the last one is then rounded
std::string speciesName(uint32_t value){
    static constexpr char kDigits[]="0123456789abcdefghijklmnopqrstuvwxyz";
    std::string name;
    double fraction=value/4294967296.0;
    double delta=0.5*(std::nextafter(fraction,2.0)-fraction);
    if(value==0)
        return name;
    while(fraction>=delta){
        fraction*=36;
        delta*=36;
        const int digit=static_cast<int>(fraction);
        name+=kDigits[digit];
        fraction-=digit;
        if((fraction>0.5||(fraction==0.5&&(digit&1)))&&fraction+delta>1){
            while(!name.empty()){
                const char last=name.back();
                name.pop_back();
                const int up=(last>'9'?last-'a'+10:last-'0')+1;
                if(up<36){
                    name+=kDigits[up];
                    break;
                }
            }
            break;
        }
    }
    return name.substr(0,10);
}

uint32_t SpeciesRegistry::allocate(){
    uint32_t id;
    if(free_.empty()){
        id=static_cast<uint32_t>(slots_.size());
        slots_.emplace_back();
        used_.push_back(true);
    }
    else{
        id=free_.back();
        free_.pop_back();
        used_[id]=true;
    }
    return id;
}

void SpeciesRegistry::countCells(Species& species,const Anatomy& anatomy){
    species.cell_counts.fill(0);
    for(const auto& cell:anatomy.cells())
        species.cell_counts[typeIndex(cell.type)-kFirstLiving]++;
}

uint32_t SpeciesRegistry::create(const Anatomy& anatomy,uint64_t tick,Rng& rng){
    const uint32_t id=allocate();
    Species& species=slots_[id];
    species.name=speciesName(rng.nextU32());
    species.serial=next_serial_++;
    species.start_tick=tick;
    species.end_tick=-1;
    species.population=1;
    species.cumulative_population=1;
    countCells(species,anatomy);
    return id;
}

int64_t SpeciesRegistry::find(const std::string& name) const{
    for(size_t id=0;id<slots_.size();id++){
        if(used_[id]&&slots_[id].name==name)
            return static_cast<int64_t>(id);
    }
    return -1;
}

uint32_t SpeciesRegistry::join(const std::string& name,const Anatomy& anatomy,uint64_t tick){
    const int64_t there=find(name);
    if(there>=0){
        addMember(static_cast<uint32_t>(there));
        return static_cast<uint32_t>(there);
    }
    Species species;
    species.name=name;
    species.start_tick=tick;
    species.population=1;
    species.cumulative_population=1;
    countCells(species,anatomy);
    return restore(std::move(species));
}

bool SpeciesRegistry::rename(const std::string& from,const std::string& to){
    const int64_t id=find(from);
    if(id<0||to.empty()||find(to)>=0)
        return false;
    slots_[id].name=to;
    return true;
}

const Species* SpeciesRegistry::mostPopulous() const{
    const Species* best=nullptr;
    for(size_t id=0;id<slots_.size();id++){
        if(!used_[id])
            continue;
        const Species& species=slots_[id];
        if(species.population>0&&(best==nullptr||species.population>best->population||
                (species.population==best->population&&species.serial<best->serial)))
            best=&species;
    }
    return best;
}

uint32_t SpeciesRegistry::restore(Species species){
    const uint32_t id=allocate();
    species.serial=next_serial_++;
    slots_[id]=std::move(species);
    return id;
}

void SpeciesRegistry::removeMember(uint32_t id){
    if(--slots_[id].population<=0){
        free_.push_back(id);
        used_[id]=false;
    }
}

void SpeciesRegistry::ordered(std::vector<uint32_t>& ids) const{
    ids.clear();
    for(uint32_t id=0;id<slots_.size();id++){
        if(used_[id])
            ids.push_back(id);
    }
    std::sort(ids.begin(),ids.end(),[this](uint32_t a,uint32_t b){return slots_[a].serial<slots_[b].serial;});
}

void SpeciesRegistry::clear(){
    slots_.clear();
    free_.clear();
    used_.clear();
    next_serial_=0;
}

}
