#include "app/editor.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include "app/line.hpp"
#include "app/palette.hpp"
#include "app/scale.hpp"
#include "app/widgets.hpp"

namespace le::app{

namespace{
const TypeLists kTypes{};

// a file name made from a species name, which may hold anything
std::string fileName(const std::string& species){
    std::string name;
    for(const char c:species)
        name+=c=='/'||c=='\\'||static_cast<unsigned char>(c)<32?'_':c;
    if(name.empty()||name[0]=='.')
        name="organism"+name;
    return name+".json";
}

// the eye's slit points the way it looks, as in the grid shader
void drawSlit(ImDrawList& draw,ImVec2 corner,float side,Direction facing){
    const bool vertical=facing==Direction::up||facing==Direction::down;
    const float from=facing==Direction::up||facing==Direction::left?0.0f:0.25f;
    const ImVec2 low=vertical?ImVec2{0.375f,from}:ImVec2{from,0.375f};
    const ImVec2 high=vertical?ImVec2{0.625f,from+0.75f}:ImVec2{from+0.75f,0.625f};
    draw.AddRectFilled({corner.x+low.x*side,corner.y+low.y*side},{corner.x+high.x*side,corner.y+high.y*side},
        packedColour(kEyeSlitColour));
}
}

Editor::Editor(Session& session,Controls& controls,Dialogs& dialogs)
    :session_(session),controls_(controls),dialogs_(dialogs),design_(session.basicDesign()){}

void Editor::show(){
    open_=true;
    unfold_=true;
}

void Editor::set(Design design){
    design_=std::move(design);
    const int needed=2*design_.reach()+1;
    if(needed>grid_)
        grid_=std::min(needed+4,kMaxGrid);
    problem_=nullptr;
    naming_=false;
    stroke_.reset();
    in_world_=false;
    centring_=2;
}

// a body larger than the largest grid setting is still shown whole
int Editor::gridSize() const{
    return std::max(grid_,2*design_.reach()+1);
}

void Editor::pick(Offset at){
    if(auto found=session_.pick(at,controls_.brush)){
        set(std::move(*found));
        in_world_=true;
    }
}

void Editor::drop(std::vector<Offset> at){
    session_.drop(design_,std::move(at));
    in_world_=true;
}

void Editor::buttons(){
    const float half=(ImGui::GetContentRegionAvail().x-ImGui::GetStyle().ItemSpacing.x)/2;
    if(choice("Pick from world (Z)",controls_.action==WorldAction::pick,{half,0}))
        controls_.action=controls_.action==WorldAction::pick?WorldAction::brush:WorldAction::pick;
    hint("Click an organism in the world to copy it here");
    ImGui::SameLine();
    if(choice("Drop into world (C)",controls_.action==WorldAction::drop,{half,0}))
        controls_.action=controls_.action==WorldAction::drop?WorldAction::brush:WorldAction::drop;
    hint("Click in the world to place copies of this organism");
    if(ImGui::Button("Reset world with this organism",{-1,0}))
        dialogs_.ask("Reset the world with only this organism? The current world will be lost.",[this]{
            if(session_.resetWith(design_))
                in_world_=true;
            else
                dialogs_.notify("The organism does not fit in the middle of this grid.");
        });

    const float quarter=(ImGui::GetContentRegionAvail().x-3*ImGui::GetStyle().ItemSpacing.x)/4;
    if(ImGui::Button("Save",{quarter,0}))
        dialogs_.chooseFile("Save organism",true,fileName(design_.name),[this](const std::string& path){
            Session::saveDesign(path,design_);
        });
    ImGui::SameLine();
    if(ImGui::Button("Load",{quarter,0}))
        dialogs_.chooseFile("Load organism",false,"",[this](const std::string& path){
            LoadReport report;
            set(session_.loadDesign(path,report));
            for(const auto& line:report.notes())
                dialogs_.notify(line);
        });
    ImGui::SameLine();
    if(ImGui::Button("New",{quarter,0}))
        set(session_.basicDesign());
    hint("Start again from a single mouth");
    ImGui::SameLine();
    if(ImGui::Button("Random",{quarter,0}))
        set(session_.randomDesign());
}

void Editor::paintAt(Offset at,bool erase,bool first){
    bool changed=false;
    if(erase){
        changed=design_.erase(at,session_.names());
        if(!changed&&at.c==0&&at.r==0)
            problem_="The centre cell cannot be removed.";
    }
    // only a fresh click turns an eye, so a drag cannot spin it
    else if(first&&cell_==CellType::eye&&design_.rotateEye(at))
        problem_=nullptr;
    else
        changed=design_.place(at,cell_,session_.names());
    if(changed){
        problem_=nullptr;
        naming_=false;
        in_world_=false;
    }
}

void Editor::canvas(){
    const float spacing=ImGui::GetStyle().ItemSpacing.x;
    const float side=ImGui::GetFrameHeight();
    for(int i=0;i<kTypes.livingCount();i++){
        const CellType type=kTypes.living(i);
        ImGui::PushID(i);
        if(i>0&&ImGui::GetItemRectMax().x+spacing+side<ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x)
            ImGui::SameLine();
        const ImVec2 corner=ImGui::GetCursorScreenPos();
        if(ImGui::ColorButton("##type",colour(kCellColours[typeIndex(type)]),ImGuiColorEditFlags_NoTooltip,{side,side}))
            cell_=type;
        if(cell_==type)
            ImGui::GetWindowDrawList()->AddRect({corner.x-1,corner.y-1},{corner.x+side+1,corner.y+side+1},
                IM_COL32(255,230,60,255),0,0,scaled(2));
        const std::string name(cellName(type));
        hint(name.c_str());
        ImGui::PopID();
    }
    ImGui::Text("Painting: %s",std::string(cellName(cell_)).c_str());
    hint("Left button paints, right button removes. Click a placed eye to turn it.");

    ImGui::SetNextItemWidth(scaled(90));
    ImGui::InputInt("Grid",&grid_,2,10);
    if(ImGui::IsItemDeactivatedAfterEdit()){
        grid_=std::clamp(grid_,kMinGrid,kMaxGrid);
        centring_=2;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(scaled(90));
    if(ImGui::SliderInt("Zoom",&zoom_,3,30,"%d",ImGuiSliderFlags_AlwaysClamp))
        centring_=2;
    ImGui::SameLine();
    const bool fit=ImGui::Button("Fit");

    ImGui::SetNextWindowSizeConstraints({0,scaled(80)},{10000,10000});
    ImGui::BeginChild("board",{0,scaled(270)},ImGuiChildFlags_Borders|ImGuiChildFlags_ResizeY,
        ImGuiWindowFlags_HorizontalScrollbar|ImGuiWindowFlags_NoMove);
    const int cells=std::clamp(grid_,kMinGrid,std::max(kMaxGrid,gridSize()));
    const int shown=std::max(cells,2*design_.reach()+1);
    const ImVec2 room=ImGui::GetContentRegionAvail();
    if(fit)
        zoom_=std::clamp(static_cast<int>(std::min(room.x,room.y)/scaled(static_cast<float>(shown))),3,30);
    const float zoom=std::floor(scaled(static_cast<float>(zoom_)));
    const float length=zoom*shown;
    if(fit)
        centring_=2;
    // the scroll range is only known a frame after the size changes, so this repeats
    if(centring_>0){
        centring_--;
        ImGui::SetScrollX(std::max(length-room.x,0.0f)/2);
        ImGui::SetScrollY(std::max(length-room.y,0.0f)/2);
    }
    // in the middle when there is room to spare
    const ImVec2 cursor=ImGui::GetCursorPos();
    ImGui::SetCursorPos({cursor.x+std::floor(std::max(room.x-length,0.0f)/2),
        cursor.y+std::floor(std::max(room.y-length,0.0f)/2)});
    const ImVec2 start=ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("cells",{length,length},ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
    const bool hovered=ImGui::IsItemHovered();
    const int middle=shown/2;
    const ImVec2 mouse=ImGui::GetIO().MousePos;
    const Offset under{static_cast<int>(std::floor((mouse.x-start.x)/zoom))-middle,
        static_cast<int>(std::floor((mouse.y-start.y)/zoom))-middle};
    const bool inside=under.c>=-middle&&under.r>=-middle&&under.c<shown-middle&&under.r<shown-middle;

    if(ImGui::IsItemActivated()&&inside){
        erasing_=ImGui::IsMouseDown(ImGuiMouseButton_Right);
        stroke_=under;
        paintAt(under,erasing_,true);
    }
    else if(stroke_&&ImGui::IsItemActive()){
        // only a moving mouse extends a stroke, even if the board shifts under it
        const ImVec2 moved=ImGui::GetIO().MouseDelta;
        if(inside&&(moved.x!=0||moved.y!=0)&&(under.c!=stroke_->c||under.r!=stroke_->r)){
            for(const Offset at:line(*stroke_,under))
                paintAt(at,erasing_,false);
            stroke_=under;
        }
    }
    else
        stroke_.reset();

    ImDrawList& draw=*ImGui::GetWindowDrawList();
    const auto corner=[&](Offset at){
        return ImVec2{start.x+(at.c+middle)*zoom,start.y+(at.r+middle)*zoom};
    };
    draw.AddRectFilled(start,{start.x+length,start.y+length},packedColour(kCellColours[0]));
    if(zoom>=6){
        for(int i=0;i<=shown;i++){
            const float at=i*zoom;
            draw.AddLine({start.x+at,start.y},{start.x+at,start.y+length},IM_COL32(255,255,255,18));
            draw.AddLine({start.x,start.y+at},{start.x+length,start.y+at},IM_COL32(255,255,255,18));
        }
    }
    for(const BodyCell& cell:design_.body.anatomy.cells()){
        const ImVec2 at=corner({cell.c,cell.r});
        draw.AddRectFilled(at,{at.x+zoom,at.y+zoom},packedColour(kCellColours[typeIndex(cell.type)]));
        if(cell.type==CellType::eye)
            drawSlit(draw,at,zoom,cell.direction);
    }
    const ImVec2 centre=corner({0,0});
    draw.AddRect(centre,{centre.x+zoom,centre.y+zoom},IM_COL32(255,255,255,110));
    if(hovered&&inside){
        const ImVec2 at=corner(under);
        draw.AddRect(at,{at.x+zoom,at.y+zoom},IM_COL32(255,230,60,255));
    }
    ImGui::EndChild();
    if(problem_!=nullptr)
        ImGui::TextUnformatted(problem_);
}

void Editor::brain(){
    ImGui::SeparatorText("Brain");
    note("What to do on seeing each kind of cell.");
    if(!ImGui::BeginTable("brain",4,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg))
        return;
    ImGui::TableSetupColumn("Sees",ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("ignore",ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("away",ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("towards",ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableHeadersRow();
    const auto row=[&](CellType type){
        const int index=typeIndex(type);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(index);
        const float side=ImGui::GetTextLineHeight();
        ImGui::ColorButton("##swatch",colour(kCellColours[index]),ImGuiColorEditFlags_NoTooltip,{side,side});
        ImGui::SameLine();
        ImGui::TextUnformatted(std::string(cellName(type)).c_str());
        Decision& decision=design_.body.brain.decisions[index];
        for(const Decision option:{Decision::neutral,Decision::retreat,Decision::chase}){
            ImGui::TableNextColumn();
            ImGui::PushID(static_cast<int>(option));
            if(ImGui::RadioButton("##choice",decision==option))
                decision=option;
            ImGui::PopID();
        }
        ImGui::PopID();
    };
    row(CellType::food);
    for(int i=0;i<kTypes.livingCount();i++)
        row(kTypes.living(i));
    ImGui::EndTable();
}

void Editor::details(){
    ImGui::SeparatorText("Organism");
    if(!naming_)
        std::snprintf(name_,sizeof name_,"%s",design_.name.c_str());
    ImGui::SetNextItemWidth(scaled(180));
    ImGui::InputText("Species name",name_,sizeof name_);
    naming_=ImGui::IsItemActive();
    if(ImGui::IsItemDeactivatedAfterEdit()&&name_[0]!='\0'&&design_.name!=name_){
        // a living species is renamed in the world too
        if(in_world_&&!session_.renameSpecies(design_.name,name_))
            dialogs_.notify("Another living species already has that name.");
        else
            design_.name=name_;
    }
    ImGui::Text("Cell count: %d",design_.body.anatomy.size());
    if(!design_.natural())
        ImGui::TextColored({1,0.7f,0.2f,1},"Unnatural: evolution could not make this body.");
    Organism& body=design_.body;
    const auto number=[](const char* name,int& value,const char* help){
        ImGui::SetNextItemWidth(scaled(110));
        ImGui::InputInt(name,&value);
        hint(help);
        if(ImGui::IsItemDeactivatedAfterEdit())
            value=std::clamp(value,1,100);
    };
    if(body.anatomy.isMover())
        number("Move range",body.move_range,"Cells moved before randomly changing direction. Brain decisions override it.");
    if(!session_.params.useGlobalMutability)
        number("Mutation rate",body.mutability,"Probability that offspring will mutate");
    if(body.anatomy.isMover()&&body.anatomy.hasEyes())
        brain();
}

void Editor::draw(float width,float height){
    if(!open_)
        return;
    ImGui::SetNextWindowPos({scaled(12),scaled(12)},ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({std::min(scaled(400),width),std::min(scaled(660),height-scaled(60))},
        ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({scaled(340),scaled(200)},{width,height});
    if(unfold_){
        ImGui::SetNextWindowCollapsed(false);
        ImGui::SetNextWindowFocus();
        unfold_=false;
    }
    if(ImGui::Begin("Creature editor",&open_,ImGuiWindowFlags_AlwaysVerticalScrollbar)){
        buttons();
        canvas();
        details();
    }
    ImGui::End();
    // closing the window also ends picking and dropping
    if(!open_)
        controls_.action=WorldAction::brush;
}

}
