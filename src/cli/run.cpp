// same options and output as tools/jsref/run.js
#include <bit>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include "cli/commands.hpp"
#include "core/world.hpp"
#include "io/save.hpp"

namespace le::cli{
namespace{

// a setting as name=value, with the value in JSON
Json setting(std::string_view pair){
    const size_t equals=pair.find('=');
    if(equals==std::string_view::npos)
        throw std::invalid_argument("expected name=value: "+std::string(pair));
    const std::string name(pair.substr(0,equals));
    if(!saveControls(Hyperparams{}).contains(name))
        throw std::invalid_argument("unknown setting: "+name);
    return {{name,Json::parse(pair.substr(equals+1))}};
}

std::vector<CellType> parseTypes(std::string_view list){
    std::vector<CellType> types;
    while(true){
        const size_t comma=list.find(',');
        const auto name=list.substr(0,comma);
        const auto type=cellFromName(name);
        if(!type||!isLiving(*type))
            throw std::invalid_argument("unknown cell type: "+std::string(name));
        types.push_back(*type);
        if(comma==std::string_view::npos)
            return types;
        list.remove_prefix(comma+1);
    }
}

void report(const World& world){
    std::printf("tick %llu orgs %zu grid %08x life %08x species %d draws %llu\n",
        static_cast<unsigned long long>(world.ticks()),world.population(),world.grid().hash(),
        world.lifeHash(),world.species().living(),static_cast<unsigned long long>(world.rng().draws()));
}

// numbers as their exact bits, so they can be compared with the JavaScript
void printHistory(const World& world){
    const auto bits=[](double value){
        std::printf(" %016llx",static_cast<unsigned long long>(std::bit_cast<uint64_t>(value)));
    };
    for(const auto& point:world.history().points){
        std::printf("stat %llu %d %d",static_cast<unsigned long long>(point.tick),point.population,point.species);
        bits(point.mutability);
        bits(point.cells);
        for(int i=0;i<world.types().livingCount();i++)
            bits(point.cell_counts[typeIndex(world.types().living(i))]);
        std::printf("\n");
    }
}

}

int run(const Args& args){
    uint32_t seed=1;
    int cols=200,rows=200,ticks=1000,every=100,random_orgs=0,octaves=1;
    bool bench=false,stats=false,zones=false,walls=false;
    uint32_t zone_seed=0,wall_seed=0;
    std::string load_path,save_path;
    std::vector<Json> settings;
    TypeLists types;

    for(size_t n=0;n<args.size();n++){
        const auto arg=args[n];
        const auto value=[&]{
            if(++n>=args.size())
                throw std::invalid_argument("missing value for "+std::string(arg));
            return args[n];
        };
        if(arg=="--seed")seed=number<uint32_t>(value());
        else if(arg=="--cols")cols=number<int>(value());
        else if(arg=="--rows")rows=number<int>(value());
        else if(arg=="--ticks")ticks=number<int>(value());
        else if(arg=="--every")every=number<int>(value());
        else if(arg=="--no-mutation"){
            settings.push_back(setting("useGlobalMutability=true"));
            settings.push_back(setting("globalMutability=0"));
        }
        else if(arg=="--types")types.restrictTo(parseTypes(value()));
        else if(arg=="--set")settings.push_back(setting(value()));
        else if(arg=="--random-orgs")random_orgs=number<int>(value());
        else if(arg=="--zones"){zones=true;zone_seed=number<uint32_t>(value());}
        else if(arg=="--walls"){walls=true;wall_seed=number<uint32_t>(value());}
        else if(arg=="--octaves")octaves=number<int>(value());
        else if(arg=="--load")load_path=value();
        else if(arg=="--save")save_path=value();
        else if(arg=="--stats")stats=true;
        else if(arg=="--bench")bench=true;
        else throw std::invalid_argument("unknown option "+std::string(arg));
    }
    if(ticks<0||every<1||octaves<1)
        throw std::invalid_argument("--ticks must be at least 0, --every and --octaves at least 1");

    std::unique_ptr<World> world;
    if(load_path.empty()){
        Hyperparams params;
        for(const auto& item:settings)
            loadControls(item,params);
        world=std::make_unique<World>(cols,rows,seed,params,types);
    }
    else{
        LoadReport loaded;
        world=loadWorld(readJson(load_path),Hyperparams{},seed,true,loaded,types);
        for(const auto& note:loaded.notes())
            std::fprintf(stderr,"%s\n",note.c_str());
        // settings on the command line win over the file's
        for(const auto& item:settings)
            loadControls(item,world->params());
        world->applyWrap();
    }
    if(zones){
        NoiseSettings noise;
        noise.octaves=octaves;
        noise.seed=zone_seed;
        world->randomizeZone(Zone::fertility,noise);
        noise.seed=zone_seed+1;
        world->randomizeZone(Zone::mutation,noise);
    }
    if(walls){
        NoiseSettings noise=NoiseSettings::walls();
        noise.octaves=octaves;
        noise.seed=wall_seed;
        world->randomizeWalls(noise);
    }
    if(load_path.empty()){
        if(random_orgs>0)
            world->spawnRandom(random_orgs);
        else
            world->originOfLife();
    }

    if(!bench)
        report(*world);
    uint64_t organism_ticks=0;
    const auto start=std::chrono::steady_clock::now();
    for(int n=1;n<=ticks;n++){
        world->tick();
        organism_ticks+=world->population();
        if(!bench&&n%every==0)
            report(*world);
    }
    const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    if(bench){
        std::printf("%dx%d seed %u ticks %d: %.2f s, %.0f ticks/s, %.2f M organism-updates/s, %zu organisms at end, %d resets\n",
            world->grid().cols(),world->grid().rows(),world->rng().seed(),ticks,seconds,ticks/seconds,
            organism_ticks/seconds/1e6,world->population(),world->resets());
    }
    if(stats)
        printHistory(*world);
    if(!save_path.empty())
        writeJson(save_path,saveWorld(*world));
    return 0;
}

}
