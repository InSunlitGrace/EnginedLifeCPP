#include <doctest/doctest.h>
#include <filesystem>
#include <stdexcept>
#include "io/save.hpp"

using le::CellType;
using le::Json;

namespace{
le::World busyWorld(){
    le::Hyperparams params;
    params.fertilityEnabled=true;
    params.foodDropProb=3;
    le::World world(60,40,5,params);
    le::NoiseSettings noise;
    noise.seed=2;
    world.randomizeZone(le::Zone::fertility,noise);
    world.setCell(1,1,CellType::wall);
    world.spawnRandom(40);
    for(int n=0;n<300;n++)
        world.tick();
    return world;
}
}

TEST_CASE("a saved world loads and saves the same again"){
    const le::World world=busyWorld();
    const Json first=le::saveWorld(world);
    le::LoadReport report;
    const auto loaded=le::loadWorld(first,le::Hyperparams{},1,true,report);
    CHECK(report.notes().empty());
    CHECK(loaded->grid().hash()==world.grid().hash());
    CHECK(loaded->ticks()==world.ticks());
    CHECK(loaded->params().foodDropProb==3);
    // dead organisms are not saved, so compare from the second save on.
    // every save adds a sample of that moment to the records
    const Json second=le::saveWorld(*loaded);
    le::LoadReport again;
    Json third=le::saveWorld(*le::loadWorld(second,le::Hyperparams{},1,true,again));
    third["fossil_record"]["records"]=second["fossil_record"]["records"];
    CHECK(third==second);
}

TEST_CASE("a world goes through a file"){
    const auto path=(std::filesystem::temp_directory_path()/"le_data_test.json").string();
    const Json saved=le::saveWorld(busyWorld());
    le::writeJson(path,saved);
    CHECK(le::readJson(path)==saved);
    std::filesystem::remove(path);
    CHECK_THROWS_AS(le::readJson(path),std::runtime_error);
    CHECK_THROWS_AS(le::writeJson("/no/such/folder/x.json",saved),std::runtime_error);
}

TEST_CASE("current controls can be kept when loading"){
    const Json saved=le::saveWorld(busyWorld());
    le::Hyperparams mine;
    mine.foodDropProb=9;
    le::LoadReport report;
    CHECK(le::loadWorld(saved,mine,1,false,report)->params().foodDropProb==9);
}

TEST_CASE("sticky cells are dropped and reported"){
    const Json file=Json::parse(R"({"anatomy":{"cells":[
        {"loc_col":0,"loc_row":0,"state":{"name":"sticky"}},
        {"loc_col":1,"loc_row":0,"state":{"name":"mouth"}}]}})");
    le::LoadReport report;
    CHECK(le::loadOrganism(file,report).anatomy.size()==1);
    CHECK(report.sticky_cells==1);
    CHECK_FALSE(report.notes().empty());
}

TEST_CASE("controls accept text and huge numbers, and change nothing on error"){
    le::Hyperparams params;
    le::loadControls(Json::parse(R"({"lookRange":"7","extraMoverFoodCost":-999999999999,"maxOrganisms":1e30,"glueTimeout":5})"),params);
    CHECK(params.lookRange==7);
    CHECK(params.extraMoverFoodCost==-999999999999);
    CHECK(params.maxOrganisms==1000000000);
    CHECK_THROWS(le::loadControls(Json::parse(R"({"foodDropProb":4,"lookRange":"far"})"),params));
    CHECK(params.foodDropProb==0);
}

TEST_CASE("unusable files are rejected"){
    le::LoadReport report;
    CHECK_THROWS(le::loadOrganism(Json::parse("{}"),report));
    CHECK_THROWS(le::loadWorld(Json::parse("[]"),{},1,true,report));
    CHECK_THROWS(le::loadWorld(Json::parse(R"({"grid":{"cols":100000,"rows":100000}})"),{},1,true,report));
    CHECK_THROWS(le::loadWorld(Json::parse(R"({"grid":{"cols":1,"rows":1,"food":[],"walls":[]},"organisms":[]})"),{},1,true,report));
}

TEST_CASE("community creations load"){
    const std::filesystem::path folder=LE_REFERENCE_ASSETS "/organisms";
    int loaded=0;
    for(const auto& entry:std::filesystem::directory_iterator(folder)){
        if(entry.path().filename()=="_list.json")
            continue;
        CAPTURE(entry.path().string());
        le::LoadReport report;
        const le::Organism org=le::loadOrganism(le::readJson(entry.path().string()),report);
        CHECK(org.anatomy.size()>0);
        le::LoadReport again;
        const Json saved=le::saveOrganism(org);
        CHECK(le::saveOrganism(le::loadOrganism(saved,again))==saved);
        loaded++;
    }
    CHECK(loaded>10);
}
