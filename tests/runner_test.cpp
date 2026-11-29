#include <doctest/doctest.h>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>
#include "sim/runner.hpp"

using le::CellType;

namespace{
std::unique_ptr<le::World> seeded(int cols=60,int rows=40){
    auto world=std::make_unique<le::World>(cols,rows,7);
    world->originOfLife();
    return world;
}
// the newest frame, after everything asked for so far
le::Frame settled(le::Runner& runner){
    runner.requestFrame();
    runner.wait();
    le::Frame frame;
    REQUIRE(runner.takeFrame(frame));
    return frame;
}
bool matches(const le::Frame& frame,const le::World& world){
    if(frame.cols!=world.grid().cols()||frame.rows!=world.grid().rows())
        return false;
    for(int r=0;r<frame.rows;r++){
        for(int c=0;c<frame.cols;c++){
            if(le::packedType(frame.cells[r*frame.cols+c])!=world.grid().type(world.grid().index(c,r)))
                return false;
        }
    }
    return true;
}
}

TEST_CASE("cells keep their type and an eye's direction in one byte"){
    for(int i=0;i<le::kCellTypes;i++){
        for(int d=0;d<4;d++){
            const auto cell=le::packCell(static_cast<CellType>(i),static_cast<le::Direction>(d));
            CHECK(le::packedType(cell)==static_cast<CellType>(i));
            CHECK(le::packedDirection(cell)==static_cast<le::Direction>(d));
        }
    }
}

TEST_CASE("stepping on the thread matches ticking directly"){
    auto direct=seeded();
    le::Runner runner(seeded(),true);
    runner.step(500);
    for(int n=0;n<500;n++)
        direct->tick();
    const le::Frame frame=settled(runner);
    CHECK(frame.info.paused);
    CHECK(frame.info.ticks==500);
    CHECK(frame.info.population==direct->population());
    CHECK(matches(frame,*direct));
    uint32_t hash=0;
    runner.post([&](le::World& world){hash=world.lifeHash();});
    runner.wait();
    CHECK(hash==direct->lifeHash());
}

TEST_CASE("only changed rows are marked"){
    le::Runner runner(seeded(),true);
    runner.requestFrame();
    runner.wait();
    le::Frame frame;
    REQUIRE(runner.takeFrame(frame));
    for(const auto dirty:frame.dirty)
        CHECK(dirty==1);
    CHECK_FALSE(runner.takeFrame(frame)); // nothing new
    frame.dirty.assign(frame.rows,0);

    runner.post([](le::World& world){world.setCell(2,5,CellType::wall);});
    runner.requestFrame();
    runner.wait();
    REQUIRE(runner.takeFrame(frame));
    for(int r=0;r<frame.rows;r++)
        CHECK(frame.dirty[r]==(r==5));
    CHECK(le::packedType(frame.cells[5*frame.cols+2])==CellType::wall);
}

TEST_CASE("changes in a frame nobody took are not lost"){
    le::Runner runner(seeded(),true);
    le::Frame frame=settled(runner);
    frame.dirty.assign(frame.rows,0);
    for(const int row:{1,2}){
        runner.post([row](le::World& world){world.setCell(0,row,CellType::wall);});
        runner.requestFrame();
        runner.wait();
    }
    REQUIRE(runner.takeFrame(frame));
    CHECK(frame.dirty[1]==1);
    CHECK(frame.dirty[2]==1);
}

TEST_CASE("eyes carry the direction they face"){
    auto world=std::make_unique<le::World>(20,20,1);
    le::Organism org;
    org.c=10;
    org.r=10;
    org.anatomy.add(CellType::eye,{0,0},le::Direction::left);
    REQUIRE(world->spawn(org));
    le::Runner runner(std::move(world),true);
    const le::Frame frame=settled(runner);
    CHECK(le::packedDirection(frame.cells[10*20+10])==le::Direction::left);
}

TEST_CASE("an eye's direction includes its body's rotation"){
    auto world=std::make_unique<le::World>(40,40,3);
    world->spawnRandom(60);
    for(int n=0;n<300;n++)
        world->tick();
    int turned=0,eyes=0;
    std::vector<uint8_t> expected(40*40,255);
    for(size_t n=0;n<world->population();n++){
        const le::Organism& org=world->organism(n);
        if(!org.living)
            continue;
        for(const auto& cell:org.anatomy.cells()){
            if(cell.type!=CellType::eye)
                continue;
            const le::Offset at=le::rotate(cell.local(),org.rotation);
            expected[(org.r+at.r)*40+org.c+at.c]=le::packCell(CellType::eye,le::combine(org.rotation,cell.direction));
            eyes++;
            turned+=org.rotation!=le::Direction::up;
        }
    }
    REQUIRE(eyes>0);
    REQUIRE(turned>0);
    le::Runner runner(std::move(world),true);
    const le::Frame frame=settled(runner);
    for(size_t i=0;i<expected.size();i++){
        if(expected[i]!=255)
            CHECK(frame.cells[i]==expected[i]);
    }
}

TEST_CASE("a request made after a step sees its result"){
    le::Runner runner(seeded(),true);
    uint64_t seen=0;
    runner.step(300);
    runner.post([&](le::World& world){seen=world.ticks();});
    runner.step(5);
    runner.wait();
    CHECK(seen==300);
    CHECK(settled(runner).info.ticks==305);
}

TEST_CASE("replacing the world changes the frame size"){
    le::Runner runner(seeded(),true);
    le::Frame frame=settled(runner);
    runner.replace(seeded(30,25));
    runner.requestFrame();
    runner.wait();
    REQUIRE(runner.takeFrame(frame));
    CHECK(frame.cols==30);
    CHECK(frame.rows==25);
    CHECK(frame.cells.size()==30*25);
}

TEST_CASE("pause, speed and frames while running"){
    using namespace std::chrono_literals;
    le::Runner runner(seeded());
    le::Frame frame;
    // requests are answered while ticking flat out
    for(int n=0;n<200;n++){
        runner.requestFrame();
        runner.takeFrame(frame);
    }
    std::this_thread::sleep_for(50ms);
    CHECK(settled(runner).info.ticks>0);
    runner.setPaused(true);
    const auto paused_at=settled(runner).info.ticks;
    std::this_thread::sleep_for(20ms);
    CHECK(settled(runner).info.ticks==paused_at);

    runner.setRate(100);
    runner.togglePause();
    std::this_thread::sleep_for(300ms);
    const le::Frame limited=settled(runner);
    CHECK(limited.info.rate==100);
    CHECK_FALSE(limited.info.paused);
    // about 30 ticks. the bounds are loose, for busy machines
    CHECK(limited.info.ticks-paused_at>5);
    CHECK(limited.info.ticks-paused_at<60);
}

TEST_CASE("a failing command pauses the simulation and reports why"){
    le::Runner runner(seeded());
    runner.post([](le::World&){throw std::runtime_error("broken");});
    const le::Frame frame=settled(runner);
    CHECK(frame.info.paused);
    CHECK(frame.info.error=="broken");
}

TEST_CASE("closing a running or slow simulation does not hang"){
    { le::Runner runner(seeded()); }
    { le::Runner runner(seeded(),false,0.001); }
    { le::Runner runner(seeded(),true); runner.step(1000000); }
}
