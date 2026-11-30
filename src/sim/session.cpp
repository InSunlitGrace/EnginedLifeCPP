#include "sim/session.hpp"
#include <exception>
#include <stdexcept>
#include <utility>

namespace le{

namespace{
bool usableSize(int cols,int rows){
    return cols>=World::kMinSize&&rows>=World::kMinSize&&
        cols<=Session::kMaxSide&&rows<=Session::kMaxSide;
}
std::string sizeLimits(){
    return "the grid needs "+std::to_string(World::kMinSize)+" to "+
        std::to_string(Session::kMaxSide)+" columns and rows";
}
}

// the members are filled from the world before it moves to the runner
Session::Session(std::unique_ptr<World> world,bool paused,double rate)
    :params(world->params()),cols_(world->grid().cols()),rows_(world->grid().rows()),
    seed_(world->rng().seed()),hand_(Rng::newSeed()),
    brush_hits_(std::make_shared<Rng>(Rng::newSeed())),
    runner_(std::move(world),paused,rate){
    wall_noise.seed=Rng::newSeed();
    fertility_noise.seed=Rng::newSeed();
    mutation_noise.seed=Rng::newSeed();
}

void Session::options(World& world) const{
    world.auto_reset=auto_reset;
    world.auto_pause=auto_pause;
    world.clear_walls_on_reset=clear_walls_on_reset;
}

void Session::apply(){
    runner_.post([params=params,reset=auto_reset,pause=auto_pause,walls=clear_walls_on_reset](World& world){
        world.params()=params;
        world.applyWrap();
        world.auto_reset=reset;
        world.auto_pause=pause;
        world.clear_walls_on_reset=walls;
    });
}

void Session::reset(){
    runner_.post([](World& world){
        world.restartRandom();
        world.reset(true,world.clear_walls_on_reset);
    });
}

void Session::clear(){
    runner_.post([](World& world){
        world.restartRandom();
        world.reset(false,world.clear_walls_on_reset);
    });
}

void Session::resetRandom(int organisms){
    runner_.post([organisms](World& world){
        world.restartRandom();
        world.reset(false,world.clear_walls_on_reset);
        world.spawnRandom(organisms);
    });
}

void Session::useSeed(uint32_t seed){
    seed_=seed;
    runner_.post([seed](World& world){
        world.reseed(seed);
        world.reset(true,world.clear_walls_on_reset);
    });
}

void Session::resize(int cols,int rows){
    if(!usableSize(cols,rows))
        throw std::invalid_argument(sizeLimits());
    auto world=std::make_unique<World>(cols,rows,seed_,params);
    options(*world);
    world->originOfLife();
    runner_.replace(std::move(world));
    cols_=cols;
    rows_=rows;
}

void Session::paint(Tool tool,bool erase,std::vector<Offset> at,const Brush& brush){
    runner_.post([tool,erase,at=std::move(at),brush,hits=brush_hits_](World& world){
        for(const Offset& point:at)
            le::paint(world,tool,erase,point.c,point.r,brush,*hits);
    });
}

void Session::randomizeZone(Zone zone){
    const NoiseSettings& noise=zone==Zone::fertility?fertility_noise:mutation_noise;
    runner_.post([zone,noise](World& world){world.randomizeZone(zone,noise);});
}

void Session::flattenZone(Zone zone){
    runner_.post([zone](World& world){world.flattenZone(zone);});
}

void Session::randomizeWalls(){
    runner_.post([noise=wall_noise](World& world){world.randomizeWalls(noise);});
}

void Session::clearWalls(){
    runner_.post([](World& world){world.clearWalls();});
}

void Session::strikeMeteor(){
    const int c=hand_.below(cols_);
    const int r=hand_.below(rows_);
    runner_.post([c,r](World& world){world.strikeMeteor(c,r);});
}

std::optional<Design> Session::pick(Offset at,const Brush& brush){
    std::optional<Design> found;
    runner_.post([&](World& world){
        const uint32_t id=world.organismNear(at,brush.offsets());
        if(id==kNoOwner)
            return;
        const Organism& org=world.organismById(id);
        found=Design::copyOf(org,world.species().get(org.species).name);
    });
    runner_.wait();
    return found;
}

void Session::drop(const Design& design,std::vector<Offset> at){
    runner_.post([design,at=std::move(at)](World& world){
        Organism org=design.body;
        for(const Offset& point:at){
            org.c=point.c;
            org.r=point.r;
            world.drop(org,design.name);
        }
    });
}

bool Session::resetWith(const Design& design){
    const int c=cols_/2;
    const int r=rows_/2;
    for(const auto& cell:design.body.anatomy.cells()){
        if(c+cell.c<0||r+cell.r<0||c+cell.c>=cols_||r+cell.r>=rows_)
            return false;
    }
    bool placed=false;
    runner_.post([&](World& world){
        world.restartRandom();
        world.reset(false,world.clear_walls_on_reset);
        Organism org=design.body;
        org.c=c;
        org.r=r;
        placed=world.drop(org,design.name);
    });
    runner_.wait();
    return placed;
}

bool Session::renameSpecies(const std::string& from,const std::string& to){
    bool allowed=true;
    runner_.post([&](World& world){
        allowed=from==to||!world.species().has(to);
        world.renameSpecies(from,to);
    });
    runner_.wait();
    return allowed;
}

void Session::saveDesign(const std::string& path,const Design& design){
    Json json=saveOrganism(design.body);
    json["species_name"]=design.name;
    writeJson(path,json);
}

Design Session::loadDesign(const std::string& path,LoadReport& report){
    const Json json=readJson(path);
    const Organism org=loadOrganism(json,report);
    if(org.anatomy.size()==0&&org.lost.empty())
        throw std::runtime_error("this organism has no cells");
    std::string name;
    if(json.contains("species_name")&&json.at("species_name").is_string())
        name=json.at("species_name").get<std::string>();
    if(name.empty())
        name=speciesName(hand_.nextU32());
    return Design::copyOf(org,std::move(name));
}

void Session::saveWorld(const std::string& path){
    Json json;
    std::exception_ptr failure;
    // an error here is the save's problem, not a reason to stop the simulation
    runner_.post([&](World& world){
        try{
            json=le::saveWorld(world);
        }
        catch(...){
            failure=std::current_exception();
        }
    });
    runner_.wait();
    if(failure)
        std::rethrow_exception(failure);
    writeJson(path,json);
}

LoadReport Session::loadWorld(const std::string& path,bool override_controls){
    LoadReport report;
    auto world=le::loadWorld(readJson(path),params,Rng::newSeed(),override_controls,report);
    const int cols=world->grid().cols();
    const int rows=world->grid().rows();
    if(!usableSize(cols,rows))
        throw std::runtime_error(sizeLimits());
    options(*world);
    params=world->params();
    seed_=world->rng().seed();
    cols_=cols;
    rows_=rows;
    runner_.replace(std::move(world));
    return report;
}

void Session::saveControls(const std::string& path) const{
    writeJson(path,le::saveControls(params));
}

void Session::loadControls(const std::string& path){
    le::loadControls(readJson(path),params);
    apply();
}

}
