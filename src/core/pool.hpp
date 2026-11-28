#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include "core/organism.hpp"

namespace le{

// organism storage in fixed blocks: adding never moves an existing organism, and
// finding one takes a shift and a mask
class OrganismPool{
public:
    Organism& operator[](uint32_t id){return blocks_[id>>kShift][id&kMask];}
    const Organism& operator[](uint32_t id) const{return blocks_[id>>kShift][id&kMask];}
    uint32_t size() const{return size_;}
    // adds a new organism and returns its id
    uint32_t add(){
        if((size_&kMask)==0&&(size_>>kShift)==blocks_.size())
            blocks_.push_back(std::make_unique<Organism[]>(kBlock));
        return size_++;
    }
    void clear(){
        blocks_.clear();
        size_=0;
    }

private:
    static constexpr uint32_t kShift=9;
    static constexpr uint32_t kBlock=1u<<kShift;
    static constexpr uint32_t kMask=kBlock-1;

    std::vector<std::unique_ptr<Organism[]>> blocks_;
    uint32_t size_=0;
};

}
