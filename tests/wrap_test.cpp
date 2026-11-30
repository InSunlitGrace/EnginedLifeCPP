#include <doctest/doctest.h>
#include <map>
#include <memory>
#include "core/brush.hpp"
#include "core/world.hpp"
#include "io/save.hpp"

using le::CellType;
using le::Direction;

namespace{
le::Hyperparams wrapping(bool x,bool y){
    le::Hyperparams params;
    params.wrapX=x;
    params.wrapY=y;
    params.foodProdProb=0;
    return params;
}
le::Organism body(int c,int r,CellType side,le::Offset at){
    le::Organism org;
    org.c=c;
    org.r=r;
    org.anatomy.add(CellType::mouth,{0,0});
    org.anatomy.add(side,at);
    return org;
}
CellType typeAt(const le::World& world,int c,int r){
    return world.grid().type(world.grid().index(c,r));
}
// every living cell is on the grid where its organism says, and nothing else is owned
void checkGrid(const le::World& world){
    const le::Grid& grid=world.grid();
    size_t cells=0;
    for(size_t n=0;n<world.population();n++){
        const le::Organism& org=world.organism(n);
        if(!org.living)
            continue;
        for(const auto& cell:org.anatomy.cells()){
            const le::Offset at=le::rotate(cell.local(),org.rotation);
            int c=org.c+at.c,r=org.r+at.r;
            REQUIRE(grid.locate(c,r));
            const size_t i=grid.index(c,r);
            REQUIRE(grid.type(i)==cell.type);
            REQUIRE(grid.owner(i)!=le::kNoOwner);
            REQUIRE(&world.organismById(grid.owner(i))==&org);
            cells++;
        }
    }
    size_t owned=0;
    for(int r=0;r<grid.rows();r++){
        for(int c=0;c<grid.cols();c++)
            owned+=grid.owner(grid.index(c,r))!=le::kNoOwner;
    }
    REQUIRE(owned==cells);
}
}

TEST_CASE("positions wrap only along the chosen axes"){
    le::Grid grid(10,6);
    int c=-1,r=6;
    CHECK_FALSE(grid.locate(c,r));
    CHECK(c==-1);
    grid.setWrap(true,false);
    CHECK_FALSE(grid.locate(c,r));
    CHECK(c==9);
    CHECK(r==6);
    grid.setWrap(true,true);
    CHECK(grid.locate(c,r));
    CHECK(r==0);
    c=-23;
    r=17;
    CHECK(grid.locate(c,r));
    CHECK(c==7);
    CHECK(r==5);
    CHECK(le::Grid::reach(0,2,10,true)==std::pair{-2,2});
    CHECK(le::Grid::reach(0,50,10,true)==std::pair{-5,4});
    CHECK(le::Grid::reach(0,3,7,true)==std::pair{-3,3});
    CHECK(le::Grid::reach(0,50,10,false)==std::pair{-50,50});
}

TEST_CASE("bodies and cells reach across wrapped edges"){
    le::World closed(20,10,1,wrapping(false,false));
    CHECK_FALSE(closed.spawn(body(0,5,CellType::armor,{-1,0})));

    le::World world(20,10,1,wrapping(true,true));
    REQUIRE(world.spawn(body(0,0,CellType::armor,{-1,-1})));
    CHECK(typeAt(world,19,9)==CellType::armor);
    world.setCell(-1,0,CellType::food);
    CHECK(typeAt(world,19,0)==CellType::food);
    world.tick();
    CHECK(typeAt(world,19,0)==CellType::empty);
    CHECK(world.organism(0).food_collected==1);
    checkGrid(world);
}

TEST_CASE("eyes and movement cross wrapped edges"){
    le::Hyperparams params=wrapping(true,false);
    params.rotationEnabled=false;
    le::World world(20,10,1,params);
    le::Organism org;
    org.c=1;
    org.r=5;
    org.anatomy.add(CellType::mover,{0,0});
    org.anatomy.add(CellType::eye,{-1,0},Direction::left);
    org.brain.decisions[le::typeIndex(CellType::food)]=le::Decision::chase;
    world.setCell(15,5,CellType::food);
    REQUIRE(world.spawn(org));
    for(int n=0;n<3;n++)
        world.tick();
    // seen to the left, so it walks off the left side
    CHECK(world.organism(0).c==18);
    checkGrid(world);
}

TEST_CASE("a body as wide as the world does not fit"){
    le::World world(5,10,1,wrapping(true,false));
    le::Organism org;
    for(int c=0;c<6;c++)
        org.anatomy.add(CellType::armor,{c,0});
    org.c=0;
    org.r=5;
    CHECK_FALSE(world.spawn(org));
}

TEST_CASE("closing an edge kills only the organisms across it"){
    le::World world(20,10,1,wrapping(true,true));
    REQUIRE(world.spawn(body(0,5,CellType::armor,{-1,0})));
    REQUIRE(world.spawn(body(8,0,CellType::armor,{0,-1})));
    REQUIRE(world.spawn(body(10,5,CellType::armor,{1,0})));
    world.params().wrapX=false;
    world.applyWrap();
    CHECK_FALSE(world.organism(0).living);
    CHECK(world.organism(1).living);
    CHECK(world.organism(2).living);
    CHECK(typeAt(world,19,5)==CellType::food);
    checkGrid(world);
    world.params().wrapY=false;
    world.tick();
    CHECK(world.population()==1);
    checkGrid(world);
}

TEST_CASE("long runs with every cell type stay consistent on wrapped grids"){
    for(const auto& [cols,rows]:{std::pair{3,3},std::pair{7,25},std::pair{30,24},std::pair{60,50}}){
        le::Hyperparams params;
        params.wrapX=params.wrapY=true;
        params.foodProdProb=20;
        params.foodDropProb=5;
        params.foodRotEnabled=true;
        params.meteorEnabled=true;
        params.meteorInterval=200;
        params.fertilityEnabled=true;
        params.mutationZonesEnabled=true;
        params.kamikazeRange=20;
        params.lookRange=70;
        params.armorDurability=2;
        params.drillBreakDamage=4;
        le::World world(cols,rows,uint32_t(cols),params);
        world.originOfLife();
        le::Rng hits(4);
        le::Brush brush;
        brush.size=3;
        for(int n=0;n<6000;n++){
            if(n%200==0)
                world.spawnRandom(10);
            if(n%700==350){
                world.params().wrapX=n%1400<700;
                world.params().wrapY=n%2100<1400;
            }
            if(n%97==0)
                le::paint(world,n%2?le::Tool::wall:le::Tool::food,n%3==0,0,0,brush,hits);
            if(n%20==0&&world.population()<10){
                le::Organism org=body(0,0,CellType::kamikaze,{-1,0});
                world.spawn(org);
            }
            world.tick();
            if(n%50==0)
                checkGrid(world);
        }
        checkGrid(world);
    }
}

TEST_CASE("wrap settings and bodies across edges survive saving"){
    le::World world(20,10,1,wrapping(true,true));
    REQUIRE(world.spawn(body(0,0,CellType::armor,{-1,-1})));
    le::LoadReport report;
    const auto loaded=le::loadWorld(le::saveWorld(world),le::Hyperparams{},1,true,report);
    CHECK(loaded->params().wrapX);
    CHECK(loaded->params().wrapY);
    CHECK(report.skipped_organisms==0);
    CHECK(loaded->grid().hash()==world.grid().hash());
    checkGrid(*loaded);
}
