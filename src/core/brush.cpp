#include "core/brush.hpp"
#include <algorithm>

namespace le{

std::vector<Offset> Brush::offsets() const{
    const int radius=std::clamp(size,0,kMaxSize);
    std::vector<Offset> covered;
    covered.reserve(static_cast<size_t>(2*radius+1)*(2*radius+1));
    for(int c=-radius;c<=radius;c++){
        for(int r=-radius;r<=radius;r++){
            if(shape==BrushShape::square||c*c+r*r<=radius*(radius+1))
                covered.push_back({c,r});
        }
    }
    return covered;
}

void paint(World& world,Tool tool,bool erase,int c,int r,const Brush& brush,Rng& hits){
    if(tool==Tool::drag)
        return;
    const double strength=brush.intensity/100.0;
    const bool zone=tool>=Tool::fertility_up;
    if(zone&&erase)
        return;
    for(const Offset at:brush.offsets()){
        int col=c+at.c;
        int row=r+at.r;
        // a brush centred on the grid carries on across wrapped edges
        if(world.grid().inBounds(c,r)?!world.grid().locate(col,row):!world.grid().inBounds(col,row))
            continue;
        switch(tool){
            case Tool::fertility_up:world.adjustZone(Zone::fertility,col,row,0.1*strength);continue;
            case Tool::fertility_down:world.adjustZone(Zone::fertility,col,row,-0.1*strength);continue;
            case Tool::mutation_up:world.adjustZone(Zone::mutation,col,row,0.2*strength);continue;
            case Tool::mutation_down:world.adjustZone(Zone::mutation,col,row,-0.2*strength);continue;
            default:break;
        }
        if(hits.next()*100>=brush.intensity)
            continue;
        const size_t i=world.grid().index(col,row);
        const uint32_t owner=world.grid().owner(i);
        if(tool==Tool::kill){
            if(owner!=kNoOwner)
                world.kill(owner);
            continue;
        }
        // only the wall tool goes through organisms
        if(owner!=kNoOwner){
            if(tool!=Tool::wall||erase)
                continue;
            world.kill(owner);
        }
        const CellType there=world.grid().type(i);
        if(tool==Tool::food){
            if(there!=CellType::wall)
                world.setCell(col,row,erase?CellType::empty:CellType::food);
        }
        else if(!erase)
            world.setCell(col,row,CellType::wall);
        else if(there!=CellType::food)
            world.setCell(col,row,CellType::empty);
    }
}

}
