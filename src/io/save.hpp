#pragma once
#include <memory>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "core/world.hpp"

namespace le{

// keeps keys in the order written, like the JavaScript files
using Json=nlohmann::ordered_json;

// what could not be loaded, to show to the user
struct LoadReport{
    int sticky_cells=0;
    int skipped_organisms=0;
    std::vector<std::string> notes() const;
};

// every function throws std::runtime_error (or a JSON error) on a file it cannot use

Json saveWorld(const World& world);
// override_controls also applies the evolution controls stored in the file.
// the stream restarts from the file's seed if it has one
std::unique_ptr<World> loadWorld(const Json& file,const Hyperparams& current,uint32_t seed,
    bool override_controls,LoadReport& report,const TypeLists& types={});

Json saveOrganism(const Organism& org);
// position and state as saved. place it with World::spawn
Organism loadOrganism(const Json& file,LoadReport& report);

Json saveControls(const Hyperparams& params);
// changes only the settings present in the file
void loadControls(const Json& file,Hyperparams& params);

Json readJson(const std::string& path);
// writes through a temporary file, so a failure cannot destroy an existing save
void writeJson(const std::string& path,const Json& json);

}
