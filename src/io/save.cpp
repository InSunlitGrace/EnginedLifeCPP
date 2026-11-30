// the formats of Organism.serialize, GridMap.serialize, FossilRecord.serialize and Hyperparams
#include "io/save.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace le{

namespace{

// the browser UI stores some numbers as text, so both are accepted
double toNumber(const Json& value){
    if(value.is_number())
        return value.get<double>();
    if(value.is_boolean())
        return value.get<bool>();
    if(value.is_string()){
        const auto& text=value.get_ref<const std::string&>();
        size_t used=0;
        const double result=std::stod(text,&used);
        if(used==text.size())
            return result;
    }
    throw std::runtime_error("expected a number, found "+value.dump());
}
template<class T>
T toInteger(const Json& value){
    const double number=toNumber(value);
    if(!(number>=static_cast<double>(std::numeric_limits<T>::min())&&
         number<=static_cast<double>(std::numeric_limits<T>::max())))
        throw std::runtime_error("number out of range: "+value.dump());
    return static_cast<T>(number);
}
// reads key into target if the object has it
template<class T>
void read(const Json& object,const char* key,T& target){
    const auto found=object.find(key);
    // like the JavaScript, a list or object where a value belongs is ignored
    if(found==object.end()||found->is_null()||found->is_structured())
        return;
    if constexpr(std::is_same_v<T,bool>)
        target=toNumber(*found)!=0;
    else if constexpr(std::is_floating_point_v<T>)
        target=toNumber(*found);
    else{
        // community saves use huge values such as -999999999999 to mean "no limit".
        // the cap leaves room to add a body size without overflowing
        constexpr double limit=std::min(sizeof(T)>4?1e15:1e9,static_cast<double>(std::numeric_limits<T>::max()));
        const double number=toNumber(*found);
        if(std::isnan(number))
            throw std::runtime_error(std::string("not a number: ")+key);
        target=static_cast<T>(std::clamp(number,std::is_signed_v<T>?-limit:0.0,limit));
    }
}

Json neighborJson(NeighborSet set){
    Json list=Json::array();
    for(const Offset o:neighbors(set))
        list.push_back({o.c,o.r});
    return list;
}
void readNeighbors(const Json& object,const char* key,NeighborSet& target){
    if(!object.contains(key))
        return;
    for(const NeighborSet set:{NeighborSet::all,NeighborSet::adjacent,NeighborSet::corners,NeighborSet::allSelf}){
        if(object.at(key)==neighborJson(set)){
            target=set;
            return;
        }
    }
    throw std::runtime_error(std::string("unsupported neighbour list in ")+key);
}

// calls f(name,member) for every setting that is a plain number or switch
template<class P,class F>
void eachSetting(P& p,F&& f){
#define LE_SETTING(name) f(#name,p.name)
    LE_SETTING(lifespanMultiplier);LE_SETTING(foodProdProb);LE_SETTING(healProb);LE_SETTING(scavengeProb);
    LE_SETTING(parasiteStealPercent);LE_SETTING(parasiteCooldown);LE_SETTING(kamikazeRange);
    LE_SETTING(armorDurability);LE_SETTING(drillDamage);LE_SETTING(drillInterval);LE_SETTING(drillBreakDamage);
    LE_SETTING(regrowCost);LE_SETTING(regrowInterval);LE_SETTING(transportAgeGap);LE_SETTING(transportAmount);
    LE_SETTING(kinRecognition);LE_SETTING(foodRotEnabled);LE_SETTING(foodRotTicks);LE_SETTING(seasonsEnabled);
    LE_SETTING(meteorEnabled);LE_SETTING(meteorInterval);LE_SETTING(meteorRadius);LE_SETTING(fertilityEnabled);
    LE_SETTING(mutationZonesEnabled);LE_SETTING(useGlobalMutability);LE_SETTING(globalMutability);
    LE_SETTING(addProb);LE_SETTING(changeProb);LE_SETTING(removeProb);LE_SETTING(rotationEnabled);LE_SETTING(wrapX);LE_SETTING(wrapY);
    LE_SETTING(foodBlocksReproduction);LE_SETTING(moversCanProduce);LE_SETTING(instaKill);LE_SETTING(lookRange);
    LE_SETTING(seeThroughSelf);LE_SETTING(foodDropProb);LE_SETTING(extraMoverFoodCost);LE_SETTING(maxOrganisms);
#undef LE_SETTING
}

Json cellJson(const BodyCell& cell,bool lost){
    Json json={{"loc_col",cell.c},{"loc_row",cell.r}};
    if(cell.type==CellType::eye)
        json["direction"]=static_cast<int>(cell.direction);
    if(!lost){
        if(cell.type==CellType::armor)
            json["wear"]=cell.wear;
        if(cell.type==CellType::drill)
            json["dealt"]=cell.wear;
        if(cell.type==CellType::drill||cell.type==CellType::parasite||cell.type==CellType::regrower)
            json["cooldown"]=cell.cooldown;
    }
    json["state"]={{"name",cellName(cell.type)}};
    return json;
}

// false for a sticky cell, which this version does not have
bool readCell(const Json& json,BodyCell& cell,LoadReport& report){
    const auto name=json.at("state").at("name").get<std::string>();
    if(name=="sticky"){
        report.sticky_cells++;
        return false;
    }
    const auto type=cellFromName(name);
    if(!type||!isLiving(*type))
        throw std::runtime_error("unknown cell type: "+name);
    cell={};
    cell.type=*type;
    cell.c=toInteger<int16_t>(json.at("loc_col"));
    cell.r=toInteger<int16_t>(json.at("loc_row"));
    if(*type==CellType::eye){
        int direction=0;
        read(json,"direction",direction);
        cell.direction=static_cast<Direction>(direction&3);
    }
    if(*type==CellType::armor)
        read(json,"wear",cell.wear);
    if(*type==CellType::drill)
        read(json,"dealt",cell.wear);
    return true;
}

Direction readDirection(const Json& json,const char* key,Direction fallback){
    int value=static_cast<int>(fallback);
    read(json,key,value);
    return static_cast<Direction>(value&3);
}

Json historyJson(const std::deque<StatsPoint>& points,const StatsPoint& now,int limit,const TypeLists& types){
    Json records={{"tick_record",Json::array()},{"pop_counts",Json::array()},{"species_counts",Json::array()},
        {"av_mut_rates",Json::array()},{"av_cells",Json::array()},{"av_cell_counts",Json::array()}};
    const auto add=[&](const StatsPoint& point){
        records["tick_record"].push_back(point.tick);
        records["pop_counts"].push_back(point.population);
        records["species_counts"].push_back(point.species);
        records["av_mut_rates"].push_back(point.mutability);
        records["av_cells"].push_back(point.cells);
        Json counts=Json::object();
        for(int i=0;i<types.livingCount();i++)
            counts[std::string(cellName(types.living(i)))]=point.cell_counts[typeIndex(types.living(i))];
        records["av_cell_counts"].push_back(std::move(counts));
    };
    // as in the JavaScript, saving includes a sample of the present moment
    const size_t first=points.size()+1>static_cast<size_t>(limit)?points.size()+1-limit:0;
    for(size_t i=first;i<points.size();i++)
        add(points[i]);
    add(now);
    return records;
}

void readHistory(const Json& record,History& history){
    read(record,"min_discard",history.min_discard);
    read(record,"record_size_limit",history.limit);
    if(!record.contains("records"))
        return;
    const Json& records=record.at("records");
    history.points.clear();
    const size_t count=records.at("tick_record").size();
    // older files may lack some lists
    const auto value=[&](const char* key,size_t i,auto& target){
        const auto found=records.find(key);
        if(found!=records.end()&&i<found->size()&&!(*found)[i].is_null())
            target=static_cast<std::remove_reference_t<decltype(target)>>(toNumber((*found)[i]));
    };
    for(size_t i=0;i<count;i++){
        StatsPoint point;
        value("tick_record",i,point.tick);
        value("pop_counts",i,point.population);
        value("species_counts",i,point.species);
        value("av_mut_rates",i,point.mutability);
        value("av_cells",i,point.cells);
        const auto counts=records.find("av_cell_counts");
        if(counts!=records.end()&&i<counts->size()){
            for(const auto& [name,number]:(*counts)[i].items()){
                if(const auto type=cellFromName(name))
                    point.cell_counts[typeIndex(*type)]=toNumber(number);
            }
        }
        history.add(point);
    }
}

}

std::vector<std::string> LoadReport::notes() const{
    std::vector<std::string> notes;
    if(sticky_cells>0)
        notes.push_back("Dropped "+std::to_string(sticky_cells)+" sticky cells.");
    if(skipped_organisms>0)
        notes.push_back("Skipped "+std::to_string(skipped_organisms)+
            " organisms that had no cells left or did not fit the grid.");
    return notes;
}

Json saveControls(const Hyperparams& params){
    Json json=Json::object();
    eachSetting(params,[&](const char* name,const auto& value){json[name]=value;});
    json["seasons"]=Json::array();
    for(const auto& season:params.seasons)
        json["seasons"].push_back({{"ticks",season.ticks},{"multiplier",season.multiplier}});
    json["killableNeighbors"]=neighborJson(params.killableNeighbors);
    json["edibleNeighbors"]=neighborJson(params.edibleNeighbors);
    json["growableNeighbors"]=neighborJson(params.growableNeighbors);
    return json;
}

void loadControls(const Json& file,Hyperparams& params){
    if(!file.is_object())
        throw std::runtime_error("controls must be a JSON object");
    Hyperparams result=params; // all or nothing
    eachSetting(result,[&](const char* name,auto& value){read(file,name,value);});
    if(file.contains("seasons")){
        result.seasons.clear();
        for(const Json& item:file.at("seasons")){
            Season season{0,1};
            read(item,"ticks",season.ticks);
            read(item,"multiplier",season.multiplier);
            result.seasons.push_back(season);
        }
    }
    readNeighbors(file,"killableNeighbors",result.killableNeighbors);
    readNeighbors(file,"edibleNeighbors",result.edibleNeighbors);
    readNeighbors(file,"growableNeighbors",result.growableNeighbors);
    params=std::move(result);
}

Json saveOrganism(const Organism& org){
    Json json={{"c",org.c},{"r",org.r},{"lifetime",org.lifetime},{"food_collected",org.food_collected},
        {"living",org.living},{"direction",static_cast<int>(org.direction)},
        {"rotation",static_cast<int>(org.rotation)},{"can_rotate",org.can_rotate},
        {"move_count",org.move_count},{"move_range",org.move_range},
        {"ignore_brain_for",org.ignore_brain_for},{"mutability",org.mutability},{"damage",org.damage}};
    const Anatomy& body=org.anatomy;
    Json cells=Json::array();
    for(const auto& cell:body.cells())
        cells.push_back(cellJson(cell,false));
    json["anatomy"]={{"birth_distance",body.birthDistance()},{"is_producer",body.isProducer()},
        {"is_mover",body.isMover()},{"has_eyes",body.hasEyes()},{"cells",std::move(cells)}};
    if(body.isMover()&&body.hasEyes()){
        Json decisions=Json::object();
        for(int i=0;i<kCellTypes;i++)
            decisions[std::string(cellName(static_cast<CellType>(i)))]=static_cast<int>(org.brain.decisions[i]);
        json["brain"]={{"decisions",std::move(decisions)}};
    }
    json["lost_cells"]=Json::array();
    for(const auto& cell:org.lost)
        json["lost_cells"].push_back(cellJson(cell,true));
    return json;
}

Organism loadOrganism(const Json& file,LoadReport& report){
    Organism org;
    read(file,"c",org.c);
    read(file,"r",org.r);
    read(file,"lifetime",org.lifetime);
    read(file,"food_collected",org.food_collected);
    read(file,"living",org.living);
    read(file,"can_rotate",org.can_rotate);
    read(file,"move_count",org.move_count);
    read(file,"move_range",org.move_range);
    read(file,"ignore_brain_for",org.ignore_brain_for);
    read(file,"mutability",org.mutability);
    read(file,"damage",org.damage);
    org.direction=readDirection(file,"direction",org.direction);
    org.rotation=readDirection(file,"rotation",org.rotation);
    BodyCell cell;
    for(const Json& item:file.at("anatomy").at("cells")){
        if(readCell(item,cell,report))
            org.anatomy.add(cell);
    }
    if(file.contains("lost_cells")){
        for(const Json& item:file.at("lost_cells")){
            if(readCell(item,cell,report))
                org.lost.push_back(cell);
        }
    }
    if(file.contains("brain")){
        for(const auto& [name,value]:file.at("brain").at("decisions").items()){
            const auto type=cellFromName(name);
            if(type){
                const int decision=toInteger<int>(value);
                if(decision<0||decision>2)
                    throw std::runtime_error("unknown brain decision");
                org.brain.decisions[typeIndex(*type)]=static_cast<Decision>(decision);
            }
        }
    }
    return org;
}

// the part of saving and loading that needs the world's internals
class SaveAccess{
public:
    static Json save(const World& world){
        const Grid& grid=world.grid_;
        Json file={{"num_rows",grid.rows()},{"num_cols",grid.cols()},
            {"total_mutability",0},{"largest_cell_count",world.largest_},
            {"reset_count",world.resets_},{"total_ticks",world.ticks_},
            {"data_update_rate",World::kStatsInterval}};

        Json food=Json::array(),walls=Json::array(),zones=Json::array();
        for(int c=0;c<grid.cols();c++){
            for(int r=0;r<grid.rows();r++){
                const size_t i=grid.index(c,r);
                if(grid.fertilityRaw(i)!=kNeutralZone||grid.mutationRaw(i)!=kNeutralZone)
                    zones.push_back({c,r,grid.fertility(i),grid.mutation(i)});
                if(grid.type(i)==CellType::food)
                    food.push_back({{"c",c},{"r",r}});
                else if(grid.type(i)==CellType::wall)
                    walls.push_back({{"c",c},{"r",r}});
            }
        }
        file["grid"]={{"cell_size",world.cell_size_},{"cols",grid.cols()},{"rows",grid.rows()},
            {"food",std::move(food)},{"walls",std::move(walls)},{"zones",std::move(zones)}};

        // organisms that died since their last turn are left out
        int64_t mutability=0;
        file["organisms"]=Json::array();
        int population=0;
        for(const uint32_t id:world.order_){
            const Organism& org=world.pool_[id];
            if(!org.living)
                continue;
            Json json=saveOrganism(org);
            json["species_name"]=world.species_.get(org.species).name;
            file["organisms"].push_back(std::move(json));
            mutability+=org.mutability;
            population++;
        }
        file["total_mutability"]=mutability;

        StatsPoint now=world.sample();
        now.population=population;
        if(!world.params_.useGlobalMutability)
            now.mutability=population?static_cast<double>(mutability)/population:0;
        Json species=Json::object();
        std::vector<uint32_t> ids;
        world.species_.ordered(ids);
        for(const uint32_t id:ids){
            const Species& s=world.species_.get(id);
            species[s.name]={{"population",s.population},{"cumulative_pop",s.cumulative_population},
                {"start_tick",s.start_tick},{"end_tick",s.end_tick},{"extinct",false}};
        }
        file["fossil_record"]={{"min_discard",world.history_.min_discard},
            {"record_size_limit",world.history_.limit},
            {"records",historyJson(world.history_.points,now,world.history_.limit,world.types_)},
            {"species",std::move(species)}};
        file["controls"]=saveControls(world.params_);
        file["seed"]=world.rng_.seed();
        return file;
    }

    static std::unique_ptr<World> load(const Json& file,const Hyperparams& current,uint32_t seed,
            bool override_controls,LoadReport& report,const TypeLists& types){
        constexpr int kMaxSide=20000;
        constexpr int64_t kMaxCells=100'000'000;
        const Json& grid=file.at("grid");
        const int cols=toInteger<int>(grid.at("cols"));
        const int rows=toInteger<int>(grid.at("rows"));
        if(cols>kMaxSide||rows>kMaxSide||static_cast<int64_t>(cols)*rows>kMaxCells)
            throw std::runtime_error("the grid in this file is too large");
        Hyperparams params=current;
        if(override_controls&&file.contains("controls"))
            loadControls(file.at("controls"),params);
        read(file,"seed",seed);
        auto world=std::make_unique<World>(cols,rows,seed,std::move(params),types);
        World& w=*world;
        read(grid,"cell_size",w.cell_size_);
        read(file,"total_ticks",w.ticks_);

        Grid& map=w.grid_;
        if(grid.contains("zones")){
            for(const Json& zone:grid.at("zones")){
                const int c=toInteger<int>(zone.at(0));
                const int r=toInteger<int>(zone.at(1));
                if(!map.inBounds(c,r))
                    continue;
                const auto hundredths=[](const Json& value){
                    return static_cast<uint16_t>(std::clamp(std::floor(toNumber(value)*100+0.5),0.0,65535.0));
                };
                map.setFertilityRaw(map.index(c,r),hundredths(zone.at(2)));
                map.setMutationRaw(map.index(c,r),hundredths(zone.at(3)));
            }
        }
        for(const auto& [key,type]:{std::pair{"food",CellType::food},std::pair{"walls",CellType::wall}}){
            for(const Json& at:grid.at(key))
                w.changeCell(toInteger<int>(at.at("c")),toInteger<int>(at.at("r")),type);
        }

        static const Json kNone=Json::object();
        const Json& record=file.contains("fossil_record")?file.at("fossil_record"):kNone;
        std::unordered_map<std::string,uint32_t> by_name;
        std::vector<int> members;
        std::vector<bool> counted;
        const auto remember=[&](uint32_t id){
            if(id>=members.size()){
                members.resize(id+1,0);
                counted.resize(id+1,false);
            }
        };
        if(record.contains("species")){
            for(const auto& [name,item]:record.at("species").items()){
                Species species;
                species.name=name;
                read(item,"population",species.population);
                read(item,"cumulative_pop",species.cumulative_population);
                read(item,"start_tick",species.start_tick);
                read(item,"end_tick",species.end_tick);
                const uint32_t id=w.species_.restore(std::move(species));
                by_name[name]=id;
                remember(id);
            }
        }

        for(const Json& item:file.at("organisms")){
            Organism org=loadOrganism(item,report);
            // a living body must be inside the grid
            bool fits=org.living&&org.anatomy.size()>0&&!w.tooWide(org,org.rotation);
            for(const auto& cell:org.anatomy.cells()){
                const Offset at=rotate(cell.local(),org.rotation);
                int c=org.c+at.c,r=org.r+at.r;
                fits=fits&&map.locate(c,r);
            }
            if(!fits){
                report.skipped_organisms++;
                continue;
            }
            const std::string name=item.value("species_name",std::string());
            auto found=by_name.find(name);
            if(found==by_name.end()){
                // some files miss a species
                Species species;
                species.name=name;
                species.start_tick=w.ticks_;
                species.cumulative_population=1;
                const uint32_t id=w.species_.restore(std::move(species));
                found=by_name.emplace(name,id).first;
                remember(id);
            }
            const uint32_t id=found->second;
            if(!counted[id]){
                SpeciesRegistry::countCells(w.species_.at(id),org.anatomy);
                counted[id]=true;
            }
            members[id]++;
            org.species=id;
            w.child_=std::move(org);
            w.addChild();
        }
        // a species must count at least its members, or it would be freed too early
        for(const auto& [name,id]:by_name){
            Species& species=w.species_.at(id);
            species.population=std::max(species.population,members[id]);
        }

        read(file,"total_mutability",w.total_mutability_);
        read(file,"largest_cell_count",w.largest_);
        read(file,"reset_count",w.resets_);
        // any food is as old as the moment of loading
        for(size_t i=0;i<map.size();i++)
            w.food_born_[i]=static_cast<int64_t>(w.ticks_);
        readHistory(record,w.history_);
        return world;
    }
};

Json saveWorld(const World& world){return SaveAccess::save(world);}

std::unique_ptr<World> loadWorld(const Json& file,const Hyperparams& current,uint32_t seed,
        bool override_controls,LoadReport& report,const TypeLists& types){
    return SaveAccess::load(file,current,seed,override_controls,report,types);
}

Json readJson(const std::string& path){
    std::ifstream in(path,std::ios::binary);
    if(!in)
        throw std::runtime_error("cannot open "+path);
    return Json::parse(in);
}

void writeJson(const std::string& path,const Json& json){
    const std::string temporary=path+".tmp";
    {
        std::ofstream out(temporary,std::ios::binary);
        out<<json.dump();
        out.flush();
        if(!out){
            std::remove(temporary.c_str());
            throw std::runtime_error("cannot write "+path);
        }
    }
    if(std::rename(temporary.c_str(),path.c_str())!=0){
        std::remove(temporary.c_str());
        throw std::runtime_error("cannot write "+path);
    }
}

}
