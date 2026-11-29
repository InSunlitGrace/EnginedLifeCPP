#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
#include <string>
#include <vector>
#include "core/organism.hpp"

namespace le{

struct Species{
    std::string name;
    uint64_t serial=0; // creation order
    uint64_t start_tick=0;
    int64_t end_tick=-1;
    int population=0;
    int cumulative_population=0;
    std::array<int,kLivingTypes> cell_counts{};
};

// the living species. extinct ones are dropped and their slot reused
class SpeciesRegistry{
public:
    // draws one random number for the name, like the JavaScript
    uint32_t create(const Anatomy& anatomy,uint64_t tick,Rng& rng);
    static void countCells(Species& species,const Anatomy& anatomy);
    void addMember(uint32_t id){
        slots_[id].population++;
        slots_[id].cumulative_population++;
    }
    // adds a member to the living species of this name, starting it if there is none
    uint32_t join(const std::string& name,const Anatomy& anatomy,uint64_t tick);
    // false if there is no such species or the new name is taken or empty
    bool rename(const std::string& from,const std::string& to);
    // true if a living species has this name
    bool has(const std::string& name) const{return find(name)>=0;}
    // the one with the most members, the oldest of those when tied. null if none
    const Species* mostPopulous() const;
    // frees the species when its last member goes
    void removeMember(uint32_t id);
    void clear();

    // adds a species read from a save file
    uint32_t restore(Species species);
    Species& at(uint32_t id){return slots_[id];}

    // living species ids in the order they appeared. reuses the vector given
    void ordered(std::vector<uint32_t>& ids) const;

    // only valid for living species
    const Species& get(uint32_t id) const{return slots_[id];}
    int living() const{return static_cast<int>(slots_.size()-free_.size());}

private:
    std::vector<Species> slots_;
    uint32_t allocate();
    // the living species of this name, or -1
    int64_t find(const std::string& name) const;

    std::vector<uint32_t> free_;
    std::vector<bool> used_;
    uint64_t next_serial_=0;
};

// the first ten base-36 digits of value/2^32, as Math.random().toString(36).substr(2,10)
std::string speciesName(uint32_t value);

}
