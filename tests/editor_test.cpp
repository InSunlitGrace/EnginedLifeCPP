#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include "io/save.hpp"
#include "sim/session.hpp"

using le::CellType;
using le::Design;
using le::Direction;

namespace{
// runs a function against the session's world after everything asked for so far
template<class F>
void look(le::Session& session,F&& check){
    session.runner().post([&](le::World& world){check(world);});
    session.runner().wait();
}
std::unique_ptr<le::World> blank(){
    return std::make_unique<le::World>(40,30,5);
}
}

TEST_CASE("editing a design"){
    le::Rng names(1);
    Design design=Design::basic(names);
    CHECK(design.body.anatomy.size()==1);
    CHECK(design.natural());
    CHECK(design.reach()==0);
    const std::string first=design.name;
    CHECK(design.place({3,-1},CellType::eye,names));
    CHECK(design.name!=first);
    CHECK(design.reach()==3);
    const std::string second=design.name;
    CHECK_FALSE(design.place({3,-1},CellType::eye,names));
    CHECK(design.name==second);
    CHECK(design.rotateEye({3,-1}));
    CHECK(design.body.anatomy.cells()[1].direction==Direction::right);
    for(int n=0;n<3;n++)
        design.rotateEye({3,-1});
    CHECK(design.body.anatomy.cells()[1].direction==Direction::up);
    CHECK(design.name==second); // turning an eye keeps the species
    CHECK_FALSE(design.rotateEye({0,0}));
    CHECK(design.place({3,-1},CellType::mover,names));
    CHECK(design.body.anatomy.isMover());
    CHECK_FALSE(design.body.anatomy.hasEyes());
    CHECK_FALSE(design.erase({0,0},names));
    CHECK_FALSE(design.erase({9,9},names));
    CHECK(design.erase({3,-1},names));
    CHECK_FALSE(design.body.anatomy.isMover());
    CHECK(design.place({0,0},CellType::killer,names)); // the centre can be replaced
    CHECK(design.natural());
}

TEST_CASE("a copy is a whole upright organism"){
    le::Organism org;
    org.anatomy.add(CellType::mouth,{0,0});
    org.anatomy.add(CellType::armor,{1,0});
    org.anatomy.cell(1).wear=4;
    org.lost.push_back({CellType::producer,Direction::up,-1,0});
    org.rotation=Direction::left;
    org.mutability=17;
    org.food_collected=9;
    const Design design=Design::copyOf(org,"name");
    CHECK(design.body.anatomy.size()==3);
    CHECK(design.body.lost.empty());
    CHECK(design.body.anatomy.cells()[1].wear==0);
    CHECK(design.body.rotation==Direction::up);
    CHECK(design.body.mutability==17);
    CHECK(design.body.food_collected==0);
}

TEST_CASE("dropping designs shares a species by name"){
    le::Session session(blank(),true);
    le::Rng names(2);
    Design design=Design::basic(names);
    design.place({1,0},CellType::producer,names);
    design.body.mutability=33;
    session.drop(design,{{5,5},{6,5},{20,20},{-4,2}}); // the second overlaps, the last is outside
    look(session,[&](le::World& world){
        CHECK(world.population()==2);
        CHECK(world.species().living()==1);
        const le::Species* top=world.species().mostPopulous();
        REQUIRE(top!=nullptr);
        CHECK(top->name==design.name);
        CHECK(top->population==2);
        CHECK(world.organism(0).mutability==33);
    });
    CHECK(session.renameSpecies(design.name,"renamed"));
    CHECK(session.renameSpecies("nobody","other"));
    const Design other=Design::basic(names);
    session.drop(other,{{30,5}});
    CHECK_FALSE(session.renameSpecies("renamed",other.name)); // taken
    look(session,[&](le::World& world){
        CHECK(world.species().mostPopulous()->name=="renamed");
    });
    le::Brush brush;
    const auto picked=session.pick({7,6},brush);
    REQUIRE(picked);
    CHECK(picked->name=="renamed");
    CHECK(picked->body.anatomy.size()==2);
    CHECK_FALSE(session.pick({35,3},brush));
    Design wide=design;
    wide.place({25,0},CellType::armor,names);
    CHECK_FALSE(session.resetWith(wide));
    look(session,[&](le::World& world){CHECK(world.population()==3);});
    CHECK(session.resetWith(design));
    look(session,[&](le::World& world){
        CHECK(world.population()==1);
        CHECK(world.organism(0).c==20);
        CHECK(world.organism(0).r==15);
        CHECK(world.ticks()==0);
    });
}

TEST_CASE("picking takes the closest organism"){
    le::Session session(blank(),true);
    le::Rng names(2);
    const Design near=Design::basic(names);
    const Design far=Design::basic(names);
    session.drop(far,{{8,10}});
    session.drop(near,{{11,10}});
    le::Brush brush;
    brush.size=3;
    const auto picked=session.pick({10,10},brush);
    REQUIRE(picked);
    CHECK(picked->name==near.name);
}

TEST_CASE("design files"){
    const auto path=(std::filesystem::temp_directory_path()/"le_design_test.json").string();
    le::Session session(blank(),true);
    Design design=session.basicDesign();
    design.place({1,0},CellType::eye,session.names());
    design.place({-1,0},CellType::mover,session.names());
    design.rotateEye({1,0});
    design.body.move_range=11;
    design.body.brain.decisions[le::typeIndex(CellType::mouth)]=le::Decision::retreat;
    le::Session::saveDesign(path,design);
    le::LoadReport report;
    const Design loaded=session.loadDesign(path,report);
    CHECK(loaded.name==design.name);
    CHECK(loaded.body.move_range==11);
    CHECK(loaded.body.anatomy.size()==3);
    CHECK(loaded.body.anatomy.cells()[1].direction==Direction::right);
    CHECK(loaded.body.brain.decision(CellType::mouth)==le::Decision::retreat);
    le::writeJson(path,le::Json{{"anatomy",{{"cells",le::Json::array()}}}});
    CHECK_THROWS_AS(session.loadDesign(path,report),std::runtime_error);
    std::filesystem::remove(path);
}

TEST_CASE("random designs can be dropped"){
    le::Session session(blank(),true);
    for(int n=0;n<50;n++){
        const Design design=session.randomDesign();
        CHECK(design.natural());
        CHECK_FALSE(design.name.empty());
    }
}

TEST_CASE("frames carry the history and the largest species"){
    auto world=std::make_unique<le::World>(40,30,11);
    world->originOfLife();
    le::Session session(std::move(world),true);
    le::Frame frame;
    session.runner().requestFrame();
    session.runner().wait();
    REQUIRE(session.runner().takeFrame(frame));
    REQUIRE(frame.info.history);
    const size_t first=frame.info.history->size();
    CHECK(first>0);
    CHECK(frame.info.top_population==1);
    CHECK_FALSE(frame.info.top_species.empty());
    const auto kept=frame.info.history;
    session.runner().step(le::World::kStatsInterval*3);
    session.runner().wait();
    REQUIRE(session.runner().takeFrame(frame));
    CHECK(frame.info.history->size()>first);
    CHECK(kept->size()==first); // earlier copies never change
    CHECK(frame.info.history->back().tick>0);
    session.clear();
    session.runner().wait();
    REQUIRE(session.runner().takeFrame(frame));
    CHECK(frame.info.history->size()==1);
    CHECK(frame.info.top_population==0);
    CHECK(frame.info.top_species.empty());
    session.resize(20,20);
    session.runner().wait();
    REQUIRE(session.runner().takeFrame(frame));
    CHECK(frame.info.history->size()==1);
    CHECK(frame.info.history->back().tick==0);
}
