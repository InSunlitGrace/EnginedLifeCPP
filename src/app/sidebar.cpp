#include "app/sidebar.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <exception>
#include <utility>
#include <imgui.h>
#include "app/palette.hpp"
#include "app/scale.hpp"

namespace le::app{

namespace{

constexpr float kLabelWidth=200;

void hint(const char* text){
    if(text!=nullptr&&ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
        ImGui::SetTooltip("%s",text);
}

void note(const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s",text);
    ImGui::PopStyleColor();
}

// a label on the left and room for a widget on the right
void label(const char* text,const char* help=nullptr){
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text);
    hint(help);
    ImGui::SameLine(scaled(kLabelWidth));
    ImGui::SetNextItemWidth(-1);
}

bool section(const char* name,bool open=false){
    return ImGui::CollapsingHeader(name,open?ImGuiTreeNodeFlags_DefaultOpen:0);
}

ImVec4 colour(uint32_t rgb){
    return {((rgb>>16)&255)/255.0f,((rgb>>8)&255)/255.0f,(rgb&255)/255.0f,1};
}

}

Sidebar::Sidebar(Session& session,Controls& controls)
    :session_(session),controls_(controls),grid_size_{session.cols(),session.rows()},
    seed_entry_(session.seed()),draft_(session.params){}

bool Sidebar::busy() const{
    return files_.isOpen()||!question_.empty()||!message_.empty();
}

void Sidebar::setSpeed(int speed){
    controls_.speed=speed;
    if(speed>0)
        controls_.limited_speed=speed;
    session_.runner().setRate(speed);
}

void Sidebar::setOverlay(Overlay overlay){
    controls_.overlay=overlay;
    session_.runner().setOverlay(overlay);
}

void Sidebar::selectTool(Tool tool){
    controls_.tool=tool;
    // show the map being painted
    if(tool==Tool::fertility_up||tool==Tool::fertility_down)
        setOverlay(Overlay::fertility);
    else if(tool==Tool::mutation_up||tool==Tool::mutation_down)
        setOverlay(Overlay::mutation);
}

void Sidebar::ask(std::string question,std::function<void()> action){
    question_=std::move(question);
    action_=std::move(action);
}

void Sidebar::askReset(){
    ask("Reset the world? The current one will be lost.",[this]{session_.reset();});
}

void Sidebar::attempt(const std::function<void()>& action){
    try{
        action();
    }
    catch(const std::exception& error){
        message_=error.what();
    }
}

void Sidebar::choose(Pending purpose,const char* title,bool saving,const char* name){
    pending_=purpose;
    files_.open(title,saving,name);
}

bool Sidebar::number(const char* text,int& value,int min,int max,const char* help){
    label(text,help);
    ImGui::PushID(text);
    ImGui::InputInt("##value",&value);
    hint(help);
    const bool done=ImGui::IsItemDeactivatedAfterEdit();
    ImGui::PopID();
    if(done)
        value=std::clamp(value,min,max);
    return done;
}

bool Sidebar::number(const char* text,double& value,double min,double max,const char* help){
    label(text,help);
    ImGui::PushID(text);
    ImGui::InputDouble("##value",&value,0,0,"%g");
    hint(help);
    const bool done=ImGui::IsItemDeactivatedAfterEdit();
    ImGui::PopID();
    if(done)
        value=std::isnan(value)?min:std::clamp(value,min,max);
    return done;
}

bool Sidebar::number(const char* text,int64_t& value,int64_t min,int64_t max,const char* help){
    label(text,help);
    ImGui::PushID(text);
    ImGui::InputScalar("##value",ImGuiDataType_S64,&value);
    hint(help);
    const bool done=ImGui::IsItemDeactivatedAfterEdit();
    ImGui::PopID();
    // a loaded file may hold a value outside the range, kept until it is edited
    if(done)
        value=std::clamp(value,min,max);
    return done;
}

bool Sidebar::toggle(const char* text,bool& value,const char* help){
    const bool changed=ImGui::Checkbox(text,&value);
    hint(help);
    return changed;
}

void Sidebar::draw(const FrameInfo& info,float width,float height){
    if(controls_.show_panel){
        ImGui::SetNextWindowPos({width-scaled(kWidth),0});
        ImGui::SetNextWindowSize({scaled(kWidth),height});
        ImGui::Begin("controls",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
            ImGuiWindowFlags_NoBringToFrontOnFocus);
        simulation(info);
        if(ImGui::BeginTabBar("tabs")){
            const auto tab=[&](const char* name,auto&& contents){
                if(ImGui::BeginTabItem(name)){
                    ImGui::BeginChild("contents");
                    contents();
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }
            };
            tab("Brushes",[&]{brushes();});
            tab("World",[&]{world(info);});
            tab("Evolution",[&]{evolution(info);});
            tab("About",[&]{about(info);});
            ImGui::EndTabBar();
        }
        ImGui::End();
    }
    dialogs();
}

void Sidebar::simulation(const FrameInfo& info){
    const float third=(ImGui::GetContentRegionAvail().x-2*ImGui::GetStyle().ItemSpacing.x)/3;
    if(ImGui::Button(info.paused?"Play":"Pause",{third,0}))
        session_.runner().togglePause();
    hint("Space");
    ImGui::SameLine();
    if(ImGui::Button("Step",{third,0}))
        session_.runner().step();
    hint("One tick (.)");
    ImGui::SameLine();
    if(ImGui::Button("Hide panel",{third,0}))
        controls_.show_panel=false;
    hint("Q");

    if(ImGui::Button("Reset",{third,0}))
        askReset();
    hint("Start again from the seed (R)");
    ImGui::SameLine();
    if(ImGui::Button("Clear",{third,0}))
        ask("Remove all life? The current world will be lost.",[this]{session_.clear();});
    ImGui::SameLine();
    if(ImGui::Button("Fit view",{third,0}))
        controls_.fit_view=true;
    hint("A");

    bool unlimited=controls_.speed==0;
    int speed=unlimited?controls_.limited_speed:controls_.speed;
    ImGui::BeginDisabled(unlimited);
    ImGui::SetNextItemWidth(scaled(220));
    if(ImGui::SliderInt("##speed",&speed,1,1000,"%d ticks/s",
            ImGuiSliderFlags_Logarithmic|ImGuiSliderFlags_AlwaysClamp))
        setSpeed(speed);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(ImGui::Checkbox("Maximum",&unlimited))
        setSpeed(unlimited?0:controls_.limited_speed);
    hint("M");
    ImGui::Checkbox("Draw the world",&controls_.draw_world);
    hint("Turn off to leave more processor time to the simulation (H)");
    ImGui::Separator();
}

void Sidebar::brushes(){
    if(section("Tools",true)){
        static constexpr std::array<std::pair<const char*,Tool>,4> kTools={{
            {"Food (F)",Tool::food},{"Wall (D)",Tool::wall},{"Kill (G)",Tool::kill},{"Drag (S)",Tool::drag}}};
        const float half=(ImGui::GetContentRegionAvail().x-ImGui::GetStyle().ItemSpacing.x)/2;
        const auto button=[&](const char* name,Tool tool){
            const bool selected=controls_.tool==tool;
            if(selected)
                ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            if(ImGui::Button(name,{half,0}))
                selectTool(tool);
            if(selected)
                ImGui::PopStyleColor();
        };
        for(size_t i=0;i<kTools.size();i++){
            if(i%2)
                ImGui::SameLine();
            button(kTools[i].first,kTools[i].second);
        }
        note("Left button paints, right button erases, middle button drags the view.");

        ImGui::SeparatorText("Zone brushes");
        button("Fertility +",Tool::fertility_up);
        ImGui::SameLine();
        button("Fertility -",Tool::fertility_down);
        button("Mutation +",Tool::mutation_up);
        ImGui::SameLine();
        button("Mutation -",Tool::mutation_down);
        label("Map view");
        int view=static_cast<int>(controls_.overlay);
        if(ImGui::Combo("##view",&view,"off\0fertility\0mutation\0"))
            setOverlay(static_cast<Overlay>(view));
    }
    if(section("Brush settings",true)){
        Brush& brush=controls_.brush;
        label("Shape");
        int shape=static_cast<int>(brush.shape);
        if(ImGui::Combo("##shape",&shape,"square\0circle\0"))
            brush.shape=static_cast<BrushShape>(shape);
        label("Size");
        ImGui::SliderInt("##size",&brush.size,0,Brush::kMaxSize,"%d",ImGuiSliderFlags_AlwaysClamp);
        label("Intensity");
        ImGui::SliderInt("##intensity",&brush.intensity,1,100,"%d%%",ImGuiSliderFlags_AlwaysClamp);
        note("Intensity is the share of covered squares affected per stroke. For zone brushes it "
            "sets the strength of each stroke.");
    }
}

void Sidebar::noise(const char* name,NoiseSettings& settings,bool walls){
    if(!ImGui::TreeNode(name))
        return;
    label("Seed");
    ImGui::SetNextItemWidth(-scaled(70));
    ImGui::InputScalar("##seed",ImGuiDataType_U32,&settings.seed);
    ImGui::SameLine();
    if(ImGui::Button("New"))
        settings.seed=Rng::newSeed();
    number("Scale (cells per feature)",settings.scale,2,500);
    number("Octaves (detail layers)",settings.octaves,1,8);
    number("Persistence",settings.persistence,0,1);
    number("Lacunarity",settings.lacunarity,1,6);
    if(walls){
        number("Band start",settings.threshold,-1,1);
        number("Band thickness",settings.thickness,0,2);
    }
    else{
        number("Amplitude (contrast)",settings.amplitude,0,10);
        number("Offset (bias)",settings.offset,-1,4);
    }
    ImGui::TreePop();
}

void Sidebar::world(const FrameInfo& info){
    if(section("Grid",true)){
        ImGui::Text("Now %d columns by %d rows",session_.cols(),session_.rows());
        label("Columns");
        ImGui::InputInt("##cols",&grid_size_[0],10,100);
        label("Rows");
        ImGui::InputInt("##rows",&grid_size_[1],10,100);
        if(ImGui::Button("Resize and reset"))
            ask("Make a new grid? The current world will be lost.",[this]{
                session_.resize(grid_size_[0],grid_size_[1]);
            });
    }
    if(section("Reset options")){
        bool changed=toggle("Reset on total extinction",session_.auto_reset);
        changed|=toggle("Pause on total extinction",session_.auto_pause,"Overrides reset on extinction");
        ImGui::Text("Automatic resets: %d",info.resets);
        label("Random organisms");
        ImGui::InputInt("##random",&random_organisms_,10,100);
        random_organisms_=std::clamp(random_organisms_,1,100000);
        if(ImGui::Button("Reset with random organisms"))
            ask("Reset with random organisms? The current world will be lost.",[this]{
                session_.resetRandom(random_organisms_);
            });
        if(changed)
            session_.apply();
    }
    if(section("Random seed",true)){
        ImGui::Text("Current seed: %u",session_.seed());
        label("Seed","Whole number from 0 to 4294967295");
        ImGui::InputScalar("##seedentry",ImGuiDataType_U32,&seed_entry_);
        if(ImGui::Button("Use seed and reset"))
            ask("Reset with this seed? The current world will be lost.",[this]{
                session_.useSeed(seed_entry_);
            });
        ImGui::SameLine();
        if(ImGui::Button("New random seed"))
            seed_entry_=Rng::newSeed();
        note("The same seed, settings, grid size and starting walls and maps give the same run, "
            "as long as you don't intervene. Reset and Clear restart the sequence.");
    }
    if(section("Walls")){
        if(ImGui::Button("Generate random walls"))
            session_.randomizeWalls();
        ImGui::SameLine();
        if(ImGui::Button("Clear all walls"))
            clearWalls();
        hint("B");
        if(toggle("Clear walls on reset",session_.clear_walls_on_reset))
            session_.apply();
        noise("Wall noise",session_.wall_noise,true);
    }
    if(section("Save and load",true)){
        if(ImGui::Button("Save world"))
            choose(Pending::save_world,"Save world",true,"world.json");
        ImGui::SameLine();
        if(ImGui::Button("Load world"))
            choose(Pending::load_world,"Load world",false,"");
        toggle("Load its evolution controls too",load_controls_too_);
    }
}

void Sidebar::evolution(const FrameInfo& info){
    // a half typed number must never reach the simulation, so edits wait here
    const bool editing=ImGui::IsAnyItemActive();
    if(!editing&&!was_editing_&&!draft_changed_)
        draft_=session_.params;
    Hyperparams& p=draft_;
    bool changed=false;
    constexpr int kMany=1000000000;
    if(ImGui::Button("Reset all controls")){
        p=Hyperparams{};
        changed=true;
    }
    ImGui::SameLine();
    if(ImGui::Button("Save"))
        choose(Pending::save_controls,"Save controls",true,"controls.json");
    ImGui::SameLine();
    if(ImGui::Button("Load"))
        choose(Pending::load_controls,"Load controls",false,"");

    if(section("Cell rules")){
        const auto rules=[](const char* name){return ImGui::TreeNode(name);};
        if(rules("Interactions")){
            changed|=toggle("Kin recognition",p.kinRecognition,"Killers, parasites and drills spare their own species");
            changed|=toggle("One touch kill",p.instaKill);
            changed|=toggle("Rotation enabled",p.rotationEnabled);
            ImGui::TreePop();
        }
        if(rules("Producer")){
            changed|=number("Food probability %",p.foodProdProb,0,100);
            changed|=toggle("Movers can produce food",p.moversCanProduce);
            ImGui::TreePop();
        }
        if(rules("Mover")){
            changed|=number("Extra reproduction cost",p.extraMoverFoodCost,0,1000);
            ImGui::TreePop();
        }
        if(rules("Armor")){
            changed|=number("Durability",p.armorDurability,1,kMany,"Drill damage an armor cell survives");
            ImGui::TreePop();
        }
        if(rules("Drill")){
            changed|=number("Armor damage per hit",p.drillDamage,0,kMany);
            changed|=number("Ticks between hits",p.drillInterval,0,kMany);
            changed|=number("Damage before breaking",p.drillBreakDamage,1,kMany);
            ImGui::TreePop();
        }
        if(rules("Regrower")){
            changed|=number("Food per regrown cell",p.regrowCost,0,kMany);
            changed|=number("Ticks between regrowths",p.regrowInterval,0,kMany);
            ImGui::TreePop();
        }
        if(rules("Healer")){
            changed|=number("Heal probability %",p.healProb,0,100);
            ImGui::TreePop();
        }
        if(rules("Scavenger")){
            changed|=number("Scavenge probability %",p.scavengeProb,0,100);
            ImGui::TreePop();
        }
        if(rules("Parasite")){
            changed|=number("Steal percentage",p.parasiteStealPercent,0,100);
            changed|=number("Timeout (ticks)",p.parasiteCooldown,0,kMany);
            ImGui::TreePop();
        }
        if(rules("Kamikaze")){
            changed|=number("Blast range",p.kamikazeRange,0,20);
            ImGui::TreePop();
        }
        if(rules("Transporter")){
            changed|=number("Age gap (ticks)",p.transportAgeGap,0,kMany);
            changed|=number("Food per transfer",p.transportAmount,1,kMany);
            ImGui::TreePop();
        }
    }
    if(section("Sensing ranges")){
        changed|=number("Eye look range",p.lookRange,1,200);
        changed|=toggle("Eyes see through own cells",p.seeThroughSelf);
        note("Blast range is under Cell rules, Kamikaze.");
    }
    if(section("Life and reproduction")){
        changed|=number("Lifespan per cell (ticks)",p.lifespanMultiplier,1,10000);
        changed|=number("Maximum organisms",p.maxOrganisms,-1,kMany,"-1 for no limit");
        changed|=toggle("Food blocks reproduction",p.foodBlocksReproduction);
    }
    if(section("Food")){
        changed|=number("Auto food drop rate",p.foodDropProb,0,1000);
        changed|=toggle("Food rot",p.foodRotEnabled);
        changed|=number("Food lasts (ticks)",p.foodRotTicks,1,kMany);
    }
    if(section("Seasons")){
        changed|=toggle("Enable seasons",p.seasonsEnabled,"Each season multiplies the producer food probability");
        int remove=-1;
        for(int i=0;i<static_cast<int>(p.seasons.size());i++){
            ImGui::PushID(i);
            ImGui::SeparatorText(("Season "+std::to_string(i+1)).c_str());
            changed|=number("Ticks",p.seasons[i].ticks,1,kMany);
            changed|=number("Food multiplier",p.seasons[i].multiplier,0,1e6);
            if(ImGui::SmallButton("Remove season"))
                remove=i;
            ImGui::PopID();
        }
        if(remove>=0){
            p.seasons.erase(p.seasons.begin()+remove);
            changed=true;
        }
        if(ImGui::Button("Add season")){
            p.seasons.push_back({1000,1});
            changed=true;
        }
        if(info.season<0)
            ImGui::TextUnformatted("Seasons inactive");
        else
            ImGui::Text("Current: season %d, %d ticks left",info.season+1,info.season_ticks_left);
    }
    if(section("Mutation")){
        bool evolved=!p.useGlobalMutability;
        if(toggle("Use evolved mutation rate",evolved)){
            p.useGlobalMutability=!evolved;
            changed=true;
        }
        if(p.useGlobalMutability)
            changed|=number("Global mutation rate %",p.globalMutability,0,100);
        ImGui::SeparatorText("Mutation type probabilities");
        changed|=number("Add cell",p.addProb,0,100);
        changed|=number("Change cell",p.changeProb,0,100);
        changed|=number("Remove cell",p.removeProb,0,100);
    }
    const auto zone=[&](const char* name,Zone which,Overlay view,bool& enabled,NoiseSettings& settings,const char* text){
        if(!section(name))
            return;
        ImGui::PushID(name);
        changed|=toggle("Enable",enabled);
        note(text);
        if(ImGui::Button("Generate from noise")){
            session_.randomizeZone(which);
            setOverlay(view);
        }
        ImGui::SameLine();
        if(ImGui::Button("Flatten")){
            session_.flattenZone(which);
            setOverlay(view);
        }
        noise("Noise",settings,false);
        ImGui::PopID();
    };
    zone("Fertility map",Zone::fertility,Overlay::fertility,p.fertilityEnabled,session_.fertility_noise,
        "Multiplies producer food probability at the target square (0x to 3x). Paint with the zone brushes.");
    zone("Mutation map",Zone::mutation,Overlay::mutation,p.mutationZonesEnabled,session_.mutation_noise,
        "Multiplies mutation chance at the parent's position (0x to 5x).");
    if(section("Meteors")){
        changed|=toggle("Random meteors",p.meteorEnabled);
        changed|=number("Average ticks between",p.meteorInterval,1,kMany);
        changed|=number("Radius",p.meteorRadius,0,kMany);
        if(ImGui::Button("Strike now"))
            session_.strikeMeteor();
    }
    draft_changed_|=changed;
    was_editing_=ImGui::IsAnyItemActive();
    if(draft_changed_&&!was_editing_){
        session_.params=draft_;
        session_.apply();
        draft_changed_=false;
    }
}

void Sidebar::about(const FrameInfo& info){
    ImGui::TextWrapped("A virtual ecosystem where organisms reproduce, compete and evolve. "
        "Hover over a cell to learn what it does.");
    ImGui::SeparatorText("Statistics");
    ImGui::Text("Total population: %zu",info.population);
    ImGui::Text("Number of species: %d",info.species);
    ImGui::Text("Largest organism ever: %d cells",info.largest);
    ImGui::Text("Average mutation rate: %.2f",info.mutability);
    ImGui::SeparatorText("Cells");
    static constexpr std::array<const char*,kCellTypes-1> kCells={
        "Food: organisms eat it to reproduce.",
        "Wall: blocks movement and reproduction.",
        "Mouth: eats adjacent food.",
        "Producer: produces adjacent food.",
        "Mover: allows for movement and rotation.",
        "Killer: harms organisms in adjacent cells.",
        "Armor: blocks killers and parasites. Wears down under drills.",
        "Eye: observes cells and decides movement.",
        "Healer: slowly repairs damage.",
        "Scavenger: sometimes eats food 2 squares away.",
        "Parasite: steals food from adjacent organisms.",
        "Kamikaze: explodes on death if the organism holds enough food.",
        "Transporter: shares food with adjacent organisms of the same species.",
        "Drill: wears down armor, then breaks.",
        "Regrower: spends food to regrow lost cells."};
    for(int i=0;i<static_cast<int>(kCells.size());i++){
        const std::string text=kCells[i];
        ImGui::PushID(i);
        ImGui::ColorButton("##cell",colour(kCellColours[i+1]),ImGuiColorEditFlags_NoTooltip);
        hint(kCells[i]);
        ImGui::SameLine();
        ImGui::TextUnformatted(text.substr(0,text.find(':')).c_str());
        hint(kCells[i]);
        ImGui::PopID();
        if(i%2==0&&i+1<static_cast<int>(kCells.size()))
            ImGui::SameLine(scaled(kLabelWidth));
    }
    ImGui::SeparatorText("Keys");
    note("Space pause, . step, + and - speed, M maximum speed\n"
        "F food, D wall, G kill, S drag\n"
        "A fit view, arrows move, wheel zoom\n"
        "H draw the world, Q panel, B clear walls\n"
        "R reset, F11 full screen, Ctrl+Q quit");
}

void Sidebar::dialogs(){
    if(const auto path=files_.draw()){
        attempt([&]{
            switch(pending_){
                case Pending::load_world:{
                    const LoadReport report=session_.loadWorld(*path,load_controls_too_);
                    grid_size_[0]=session_.cols();
                    grid_size_[1]=session_.rows();
                    seed_entry_=session_.seed();
                    for(const auto& line:report.notes())
                        message_+=line+"\n";
                    break;
                }
                case Pending::save_world:session_.saveWorld(*path);break;
                case Pending::load_controls:session_.loadControls(*path);break;
                case Pending::save_controls:session_.saveControls(*path);break;
                case Pending::none:break;
            }
        });
        pending_=Pending::none;
    }

    const ImVec2 screen=ImGui::GetIO().DisplaySize;
    const auto popup=[&](const char* title){
        if(!ImGui::IsPopupOpen(title))
            ImGui::OpenPopup(title);
        ImGui::SetNextWindowPos({screen.x/2,screen.y/2},ImGuiCond_Always,{0.5f,0.5f});
        ImGui::SetNextWindowSizeConstraints({scaled(360),0},{std::min(scaled(520),screen.x),screen.y});
        return ImGui::BeginPopupModal(title,nullptr,ImGuiWindowFlags_AlwaysAutoResize);
    };
    if(!question_.empty()&&popup("Confirm")){
        ImGui::TextUnformatted(question_.c_str());
        const bool yes=ImGui::Button("Yes",{scaled(110),0})||ImGui::IsKeyPressed(ImGuiKey_Enter,false);
        ImGui::SameLine();
        const bool no=ImGui::Button("Cancel",{scaled(110),0})||ImGui::IsKeyPressed(ImGuiKey_Escape,false);
        if(yes||no){
            const auto action=std::move(action_);
            question_.clear();
            ImGui::CloseCurrentPopup();
            if(yes)
                attempt(action);
        }
        ImGui::EndPopup();
    }
    else if(!message_.empty()&&popup("Notice")){
        ImGui::PushTextWrapPos(std::min(scaled(500),screen.x-20));
        ImGui::TextUnformatted(message_.c_str());
        ImGui::PopTextWrapPos();
        if(ImGui::Button("OK",{scaled(110),0})||ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
            message_.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

}
