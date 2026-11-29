#include "core/design.hpp"
#include <algorithm>
#include <cstdlib>
#include <utility>
#include "core/generator.hpp"
#include "core/species.hpp"

namespace le{

Design Design::basic(Rng& names){
    Design design;
    design.body.anatomy.add(CellType::mouth,{0,0});
    design.name=speciesName(names.nextU32());
    return design;
}

Design Design::random(Rng& rng,const TypeLists& types){
    Design design=copyOf(randomOrganism(rng,types),{});
    design.name=speciesName(rng.nextU32());
    return design;
}

Design Design::copyOf(const Organism& org,std::string name){
    Design design;
    design.body.inherit(org);
    design.body.species=0;
    design.name=std::move(name);
    return design;
}

bool Design::place(Offset at,CellType type,Rng& names){
    const int there=body.anatomy.find(at);
    if(there>=0){
        if(body.anatomy.cells()[there].type==type)
            return false;
        body.anatomy.removeIndex(there);
    }
    body.anatomy.add(type,at);
    name=speciesName(names.nextU32());
    return true;
}

bool Design::rotateEye(Offset at){
    const int there=body.anatomy.find(at);
    if(there<0||body.anatomy.cells()[there].type!=CellType::eye)
        return false;
    BodyCell& eye=body.anatomy.cell(there);
    eye.direction=combine(eye.direction,Direction::right);
    return true;
}

bool Design::erase(Offset at,Rng& names){
    if((at.c==0&&at.r==0)||body.anatomy.find(at)<0)
        return false;
    body.anatomy.remove(at);
    name=speciesName(names.nextU32());
    return true;
}

bool Design::natural() const{
    const auto& cells=body.anatomy.cells();
    for(size_t i=0;i<cells.size();i++){
        for(size_t j=i+1;j<cells.size();j++){
            if(cells[i].c==cells[j].c&&cells[i].r==cells[j].r)
                return false;
        }
    }
    return body.anatomy.find({0,0})>=0;
}

int Design::reach() const{
    int reach=0;
    for(const auto& cell:body.anatomy.cells())
        reach=std::max({reach,std::abs(cell.c),std::abs(cell.r)});
    return reach;
}

}
