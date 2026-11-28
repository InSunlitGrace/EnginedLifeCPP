#include <doctest/doctest.h>
#include "core/world.hpp"

using le::CellType;

namespace{
int countCells(const le::World& world,CellType type){
    int count=0;
    for(int c=0;c<world.grid().cols();c++){
        for(int r=0;r<world.grid().rows();r++)
            count+=world.grid().type(world.grid().index(c,r))==type;
    }
    return count;
}
// an empty world that stays empty unless a rule adds something
le::World still(le::Hyperparams params){
    params.foodProdProb=0;
    le::World world(40,40,1,params);
    world.auto_reset=false;
    return world;
}
}

TEST_CASE("food drops from the sky"){
    le::Hyperparams params;
    params.foodDropProb=1;
    le::World world=still(params);
    for(int n=0;n<100;n++)
        world.tick();
    CHECK(countCells(world,CellType::food)>0);
}

TEST_CASE("food rots after its time"){
    le::Hyperparams params;
    params.foodRotEnabled=true;
    params.foodRotTicks=10;
    le::World world=still(params);
    world.setCell(3,3,CellType::food);
    for(int n=0;n<8;n++)
        world.tick();
    CHECK(countCells(world,CellType::food)==1);
    for(int n=0;n<5;n++)
        world.tick();
    CHECK(countCells(world,CellType::food)==0);
}

TEST_CASE("seasons multiply food production in turn"){
    le::Hyperparams params;
    params.seasonsEnabled=true;
    params.seasons={{10,2},{5,0.5}};
    params.foodProdProb=4;
    le::World world(20,20,1,params);
    world.auto_reset=false;
    CHECK(world.season().index==0);
    CHECK(world.foodProbability()==8);
    for(int n=0;n<10;n++)
        world.tick();
    CHECK(world.season().index==1);
    CHECK(world.season().ticks_left==5);
    CHECK(world.foodProbability()==2);
}

TEST_CASE("a meteor clears its circle but not walls"){
    le::World world=still({});
    world.params().meteorRadius=5;
    world.setCell(20,20,CellType::food);
    world.setCell(21,20,CellType::wall);
    world.setCell(30,30,CellType::food);
    world.strikeMeteor(20,20);
    CHECK(countCells(world,CellType::wall)==1);
    CHECK(world.grid().type(world.grid().index(30,30))==CellType::food);
}

TEST_CASE("statistics are sampled every hundred ticks"){
    le::World world(30,30,1);
    world.originOfLife();
    for(int n=0;n<250;n++)
        world.tick();
    REQUIRE(world.history().points.size()==3);
    CHECK(world.history().points.back().tick==200);
}
