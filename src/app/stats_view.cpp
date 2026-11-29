#include "app/stats_view.hpp"
#include <algorithm>
#include <cstdio>
#include <string>
#include "app/palette.hpp"
#include "app/scale.hpp"
#include "app/widgets.hpp"

namespace le::app{

namespace{
constexpr uint32_t kTotalColour=0xE8ECF2;
// every living type, in the order they are listed
const TypeLists kTypes{};

// dark cell colours are lightened so their lines and names can be read
uint32_t readable(uint32_t rgb){
    const int red=(rgb>>16)&255,green=(rgb>>8)&255,blue=rgb&255;
    if(red*3+green*6+blue>=900)
        return rgb;
    const auto lighter=[](int value){return static_cast<uint32_t>(value+(255-value)*2/5);};
    return lighter(red)<<16|lighter(green)<<8|lighter(blue);
}

std::string cellLabel(CellType type){
    return std::string(cellName(type));
}
}

void StatsView::rebuild(){
    ticks_.clear();
    series_.clear();
    built_=chart_;
    if(!history_)
        return;
    const auto line=[&](std::string name,uint32_t rgb,auto&& value){
        Series series{std::move(name),packedColour(readable(rgb)),{},false};
        series.values.reserve(history_->size());
        for(const StatsPoint& point:*history_)
            series.values.push_back(value(point));
        series_.push_back(std::move(series));
    };
    for(const StatsPoint& point:*history_)
        ticks_.push_back(static_cast<double>(point.tick));
    switch(chart_){
        case population:
            line("Total population",kTotalColour,[](const StatsPoint& p){return p.population;});
            break;
        case species:
            line("Number of species",kTotalColour,[](const StatsPoint& p){return p.species;});
            break;
        case mutation:
            line("Average mutation rate",kTotalColour,[](const StatsPoint& p){return p.mutability;});
            break;
        default:
            line("organism size",kTotalColour,[](const StatsPoint& p){return p.cells;});
            for(int i=0;i<kTypes.livingCount();i++){
                const int type=typeIndex(kTypes.living(i));
                line(cellLabel(kTypes.living(i)),kCellColours[type],
                    [type](const StatsPoint& p){return p.cell_counts[type];});
            }
    }
}

void StatsView::chartChoice(){
    ImGui::SetNextItemWidth(scaled(220));
    int selected=chart_;
    if(ImGui::Combo("Chart",&selected,"Population\0Species\0Organism structure\0Mutation rate\0")){
        chart_=static_cast<Chart>(selected);
        view_={};
    }
}

void StatsView::graph(float height){
    if(chart_!=built_)
        rebuild();
    const bool legend=chart_==structure;
    if(legend){
        for(size_t i=0;i<series_.size();i++)
            series_[i].hidden=hidden_[i];
    }
    drawPlot("plot",ticks_,series_,{std::max(ImGui::GetContentRegionAvail().x,scaled(100)),height},view_);
    note("Drag across the graph to zoom, double click to see it all.");
    if(!legend)
        return;
    // clicking a name hides or shows its line
    note("Averages per organism. Click a name to show or hide its line.");
    const int columns=std::max(2,static_cast<int>(ImGui::GetContentRegionAvail().x/scaled(120)));
    if(!ImGui::BeginTable("legend",columns))
        return;
    for(size_t i=0;i<series_.size();i++){
        ImGui::TableNextColumn();
        ImGui::PushStyleColor(ImGuiCol_Text,hidden_[i]?ImGui::GetColorU32(ImGuiCol_TextDisabled):series_[i].colour);
        if(ImGui::Selectable(series_[i].name.c_str()))
            hidden_[i]=!hidden_[i];
        ImGui::PopStyleColor();
    }
    ImGui::EndTable();
}

void StatsView::table(){
    if(chart_!=structure||!history_||history_->empty())
        return;
    const StatsPoint& last=history_->back();
    ImGui::SeparatorText(("Contribution at tick "+std::to_string(last.tick)).c_str());
    if(!ImGui::BeginTable("cells",3,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg))
        return;
    ImGui::TableSetupColumn("Cell type");
    ImGui::TableSetupColumn("Per organism");
    ImGui::TableSetupColumn("Share");
    ImGui::TableHeadersRow();
    for(int i=0;i<kTypes.livingCount();i++){
        const CellType type=kTypes.living(i);
        const double count=last.cell_counts[typeIndex(type)];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        const float side=ImGui::GetTextLineHeight();
        ImGui::ColorButton("##swatch",colour(kCellColours[typeIndex(type)]),ImGuiColorEditFlags_NoTooltip,{side,side});
        ImGui::PopID();
        ImGui::SameLine();
        ImGui::TextUnformatted(cellLabel(type).c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%.3f",count);
        ImGui::TableNextColumn();
        ImGui::Text("%.2f%%",last.cells>0?count/last.cells*100:0);
    }
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted("Total");
    ImGui::TableNextColumn();
    ImGui::Text("%.3f",last.cells);
    ImGui::TableNextColumn();
    ImGui::Text("%s",last.cells>0?"100%":"0%");
    ImGui::EndTable();
    note("To stay fast, species with very small populations are left out of the cell statistics.");
}

void StatsView::draw(const FrameInfo& info){
    if(info.history!=history_){
        history_=info.history;
        built_=kCharts;
    }
    ImGui::Text("Total population: %zu",info.population);
    ImGui::Text("Number of species: %d",info.species);
    if(info.top_population>0)
        ImGui::TextWrapped("Most populous species: \"%s\" (%d organisms)",info.top_species.c_str(),info.top_population);
    else
        ImGui::TextUnformatted("Most populous species: none");
    ImGui::Text("Largest organism ever: %d cells",info.largest);
    ImGui::Text("Average mutation rate: %.2f",info.mutability);
    ImGui::Separator();
    if(window_){
        if(ImGui::Button("Bring the graph back here"))
            window_=false;
        return;
    }
    chartChoice();
    if(ImGui::Button("Open in a larger window"))
        window_=true;
    graph(scaled(220));
    table();
}

void StatsView::drawWindow(const FrameInfo& info,float width,float height){
    if(!window_)
        return;
    if(info.history!=history_){
        history_=info.history;
        built_=kCharts;
    }
    ImGui::SetNextWindowPos({scaled(30),scaled(30)},ImGuiCond_Appearing);
    ImGui::SetNextWindowSize({std::min(scaled(700),width-scaled(60)),std::min(scaled(520),height-scaled(80))},
        ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints({scaled(320),scaled(260)},{width,height});
    if(ImGui::Begin("Statistics",&window_)){
        chartChoice();
        // the table and legend sit below, reached by scrolling when the window is small
        const float below=chart_==structure?scaled(150):ImGui::GetTextLineHeightWithSpacing();
        graph(std::max(ImGui::GetContentRegionAvail().y-below,scaled(160)));
        table();
    }
    ImGui::End();
}

}
