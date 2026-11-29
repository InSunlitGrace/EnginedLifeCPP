#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include "sim/session.hpp"

using le::CellType;
using le::Tool;
using le::Zone;

namespace{
le::World blank(){
    le::World world(30,30,1);
    return world;
}
int count(const le::World& world,CellType type){
    int found=0;
    for(int c=0;c<world.grid().cols();c++){
        for(int r=0;r<world.grid().rows();r++)
            found+=world.grid().type(world.grid().index(c,r))==type;
    }
    return found;
}
std::unique_ptr<le::World> started(){
    auto world=std::make_unique<le::World>(40,30,11);
    world->originOfLife();
    return world;
}
// runs a function against the session's world after everything asked for so far
template<class F>
void look(le::Session& session,F&& check){
    session.runner().post([&](le::World& world){check(world);});
    session.runner().wait();
}
}

TEST_CASE("brush shapes"){
    le::Brush brush;
    CHECK(brush.offsets().size()==25);
    brush.shape=le::BrushShape::circle;
    CHECK(brush.offsets().size()==21);
    brush.size=0;
    CHECK(brush.offsets().size()==1);
    brush.size=1000;
    brush.shape=le::BrushShape::square;
    CHECK(brush.offsets().size()==81*81);
}

TEST_CASE("food and wall brushes respect each other"){
    le::World world=blank();
    le::Rng hits(1);
    le::Brush brush;
    le::paint(world,Tool::wall,false,5,5,brush,hits);
    CHECK(count(world,CellType::wall)==25);
    le::paint(world,Tool::food,false,5,5,brush,hits); // food leaves walls alone
    CHECK(count(world,CellType::food)==0);
    le::paint(world,Tool::food,true,5,5,brush,hits);
    CHECK(count(world,CellType::wall)==25);
    le::paint(world,Tool::food,false,20,20,brush,hits);
    le::paint(world,Tool::wall,true,20,20,brush,hits); // erasing walls leaves food
    CHECK(count(world,CellType::food)==25);
    le::paint(world,Tool::wall,true,5,5,brush,hits);
    CHECK(count(world,CellType::wall)==0);
    le::paint(world,Tool::food,false,0,0,brush,hits); // partly off the grid
    CHECK(count(world,CellType::food)==34);
}

TEST_CASE("brushes and organisms"){
    le::World world=blank();
    world.originOfLife();
    le::Rng hits(1);
    le::Brush brush;
    le::paint(world,Tool::food,false,15,15,brush,hits);
    CHECK(count(world,CellType::mouth)==1); // food does not paint over life
    le::paint(world,Tool::kill,false,15,15,brush,hits);
    CHECK(count(world,CellType::mouth)==0);
    le::paint(world,Tool::kill,false,15,15,brush,hits); // again, on the remains
    world.reset();
    le::paint(world,Tool::wall,false,15,15,brush,hits);
    CHECK(count(world,CellType::wall)==25);
    CHECK(count(world,CellType::producer)==0);
}

TEST_CASE("intensity thins strokes and weakens zones, without using the world's stream"){
    le::World world=blank();
    le::Rng hits(1);
    le::Brush brush;
    brush.size=10;
    brush.intensity=30;
    const auto draws=world.rng().draws();
    le::paint(world,Tool::food,false,15,15,brush,hits);
    CHECK(count(world,CellType::food)>60);
    CHECK(count(world,CellType::food)<220);
    brush.intensity=50;
    le::paint(world,Tool::fertility_up,false,15,15,brush,hits);
    le::paint(world,Tool::mutation_down,false,15,15,brush,hits);
    const size_t i=world.grid().index(15,15);
    CHECK(world.grid().fertility(i)==doctest::Approx(1.05));
    CHECK(world.grid().mutation(i)==doctest::Approx(0.9));
    CHECK(world.rng().draws()==draws);
}

TEST_CASE("zone bytes"){
    CHECK(le::packZone(1,3)==128);
    CHECK(le::packZone(3,3)==255);
    CHECK(le::packZone(0,3)==0);
    CHECK(le::packZone(1.01,5)>128);
    CHECK(le::packZone(0.99,5)<128);
}

TEST_CASE("frames carry the chosen zone map"){
    le::Session session(started(),true);
    session.runner().post([](le::World& world){world.adjustZone(Zone::fertility,3,2,2);});
    le::Frame frame;
    const auto take=[&]{
        session.runner().requestFrame();
        session.runner().wait();
        REQUIRE(session.runner().takeFrame(frame));
    };
    take();
    CHECK(frame.zones.empty());
    session.runner().setOverlay(le::Overlay::fertility);
    take();
    REQUIRE(frame.zones.size()==frame.cells.size());
    CHECK(frame.zones[2*40+3]==255);
    CHECK(frame.zones[0]==128);
    frame.dirty.assign(frame.rows,0);
    session.runner().post([](le::World& world){world.adjustZone(Zone::fertility,0,7,-1);});
    take();
    CHECK(frame.dirty[7]==1);
    CHECK(frame.zones[7*40]==0);
    session.runner().setOverlay(le::Overlay::mutation);
    take();
    CHECK(frame.zones[2*40+3]==128);
    session.runner().setOverlay(le::Overlay::none);
    take();
    CHECK(frame.zones.empty());
}

TEST_CASE("reset restarts the stream, so a run repeats"){
    le::Session session(started(),true);
    uint32_t first=0,second=0;
    session.runner().step(200);
    look(session,[&](le::World& world){first=world.lifeHash();});
    session.reset();
    session.runner().step(200);
    look(session,[&](le::World& world){second=world.lifeHash();});
    CHECK(first==second);
    session.useSeed(99);
    CHECK(session.seed()==99);
    look(session,[&](le::World& world){CHECK(world.rng().seed()==99);CHECK(world.ticks()==0);});
}

TEST_CASE("clear, random organisms and resize"){
    le::Session session(started(),true);
    session.clear();
    look(session,[](le::World& world){CHECK(world.population()==0);});
    session.resetRandom(20);
    look(session,[](le::World& world){CHECK(world.population()>3);});
    session.params.lookRange=7;
    session.auto_pause=true;
    session.resize(50,20);
    look(session,[](le::World& world){
        CHECK(world.grid().cols()==50);
        CHECK(world.population()==1);
        CHECK(world.params().lookRange==7);
        CHECK(world.auto_pause);
    });
    CHECK_THROWS_AS(session.resize(2,20),std::invalid_argument);
    CHECK_THROWS_AS(session.resize(20,100000),std::invalid_argument);
    CHECK(session.cols()==50);
}

TEST_CASE("pause on extinction"){
    auto world=started();
    world->params().foodProdProb=0;
    le::Session session(std::move(world),true);
    session.auto_pause=true;
    session.apply();
    session.runner().setPaused(false);
    le::Frame frame;
    for(int n=0;n<2000&&!(frame.info.paused&&frame.info.population==0);n++){
        session.runner().requestFrame();
        session.runner().wait();
        session.runner().takeFrame(frame);
    }
    CHECK(frame.info.paused);
    CHECK(frame.info.population==0);
    CHECK(frame.info.resets==0);
}

TEST_CASE("session files"){
    const auto folder=std::filesystem::temp_directory_path()/"le_session_test";
    std::filesystem::create_directories(folder);
    const std::string world_file=(folder/"world.json").string();
    const std::string controls_file=(folder/"controls.json").string();
    le::Session session(started(),true);
    session.params.lookRange=9;
    session.apply();
    session.runner().step(100);
    session.saveWorld(world_file);
    session.saveControls(controls_file);
    session.resize(20,20);
    session.params.lookRange=3;
    session.loadControls(controls_file);
    CHECK(session.params.lookRange==9);
    session.params.lookRange=3;
    CHECK(session.loadWorld(world_file,false).notes().empty());
    CHECK(session.params.lookRange==3);
    session.loadWorld(world_file,true);
    CHECK(session.params.lookRange==9);
    CHECK(session.cols()==40);
    look(session,[](le::World& world){CHECK(world.ticks()==100);});

    CHECK_THROWS(session.loadWorld((folder/"missing.json").string(),true));
    CHECK_THROWS(session.saveWorld((folder/"no"/"such.json").string()));
    look(session,[](le::World& world){CHECK(world.ticks()==100);});
    std::filesystem::remove_all(folder);
}
