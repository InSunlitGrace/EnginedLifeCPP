#include <doctest/doctest.h>
#include <initializer_list>
#include <utility>
#include "core/generator.hpp"
#include "core/world.hpp"

using le::CellType;

namespace{
le::Hyperparams quiet(){
    le::Hyperparams params;
    params.foodProdProb=0;
    params.useGlobalMutability=true;
    params.globalMutability=0;
    return params;
}
le::Organism body(int c,int r,std::initializer_list<std::pair<CellType,le::Offset>> cells){
    le::Organism org;
    org.c=c;
    org.r=r;
    for(const auto& [type,at]:cells)
        org.anatomy.add(type,at);
    return org;
}
CellType at(const le::World& world,int c,int r){
    return world.grid().type(world.grid().index(c,r));
}
}

TEST_CASE("killer harms neighbours but not armor"){
    le::World world(20,20,1,quiet());
    REQUIRE(world.spawn(body(5,5,{{CellType::killer,{0,0}}})));
    REQUIRE(world.spawn(body(6,5,{{CellType::mouth,{0,0}},{CellType::mouth,{1,0}}})));
    REQUIRE(world.spawn(body(5,6,{{CellType::armor,{0,0}},{CellType::mouth,{0,1}}})));
    world.tick();
    CHECK(world.organism(1).damage==1);
    CHECK(world.organism(2).damage==0);
}

TEST_CASE("drill removes the last armor cell and kills"){
    auto params=quiet();
    params.armorDurability=2;
    le::World world(20,20,1,params);
    REQUIRE(world.spawn(body(5,5,{{CellType::drill,{0,0}}})));
    REQUIRE(world.spawn(body(6,5,{{CellType::armor,{0,0}}})));
    world.tick();
    CHECK(world.population()==1);
    CHECK(at(world,6,5)==CellType::empty);
}

TEST_CASE("a worn out drill breaks off, and a regrower rebuilds armor"){
    auto params=quiet();
    params.armorDurability=2;
    params.drillBreakDamage=2;
    params.regrowCost=0;
    le::World world(20,20,1,params);
    REQUIRE(world.spawn(body(5,5,{{CellType::mouth,{0,0}},{CellType::drill,{1,0}}})));
    REQUIRE(world.spawn(body(7,6,{{CellType::regrower,{0,0}},{CellType::armor,{0,-1}}})));
    world.tick();
    CHECK(world.organism(0).anatomy.size()==1);
    CHECK(world.organism(0).bodySize()==2);
    CHECK(at(world,6,5)==CellType::empty);
    // the victim had its turn after losing the armor
    CHECK(world.organism(1).lost.empty());
    CHECK(at(world,7,5)==CellType::armor);
    CHECK(world.organism(1).anatomy.cells()[1].wear==0);
}

TEST_CASE("a dying kamikaze takes its killer with it and clears the food"){
    le::World world(20,20,1,quiet());
    world.auto_reset=false;
    REQUIRE(world.spawn(body(5,5,{{CellType::killer,{0,0}}})));
    REQUIRE(world.spawn(body(6,5,{{CellType::kamikaze,{0,0}}})));
    world.tick();
    CHECK(at(world,5,5)==CellType::empty);
    CHECK(at(world,6,5)==CellType::empty);
}

TEST_CASE("a sighted mover chases food"){
    le::World world(20,20,1,quiet());
    REQUIRE(world.spawn(body(5,10,{{CellType::mover,{0,0}},{CellType::eye,{1,0}}})));
    world.setCell(6,7,CellType::food);
    world.tick();
    CHECK(world.organism(0).direction==le::Direction::up);
    CHECK(world.organism(0).r==9);
}

TEST_CASE("a parasite steals food rounded up"){
    le::World world(20,20,1,quiet());
    REQUIRE(world.spawn(body(5,5,{{CellType::mouth,{0,0}},{CellType::mouth,{0,1}}})));
    REQUIRE(world.spawn(body(6,5,{{CellType::parasite,{0,0}},{CellType::armor,{1,0}}})));
    world.setCell(4,5,CellType::food);
    world.tick();
    CHECK(world.organism(0).food_collected==0);
    CHECK(world.organism(1).food_collected==1);
}

TEST_CASE("random organisms are connected around a mouth"){
    le::Rng rng(3);
    const le::TypeLists types;
    for(int n=0;n<200;n++){
        const le::Organism org=le::randomOrganism(rng,types);
        CHECK(org.anatomy.cells()[0].type==CellType::mouth);
        CHECK(org.anatomy.find({0,0})==0);
        for(const auto& cell:org.anatomy.cells())
            CHECK((cell.c>=-3&&cell.c<=3&&cell.r>=-3&&cell.r<=3));
    }
}
