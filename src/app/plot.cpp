#include "app/plot.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "app/axis.hpp"
#include "app/scale.hpp"

namespace le::app{

namespace{
std::string label(double value){
    char text[32];
    if(value>=1e6)
        std::snprintf(text,sizeof text,"%gM",value/1e6);
    else if(value>=1e4)
        std::snprintf(text,sizeof text,"%gk",value/1e3);
    else
        std::snprintf(text,sizeof text,"%g",value);
    return text;
}
}

void drawPlot(const char* id,const std::vector<double>& x,const std::vector<Series>& series,
        ImVec2 size,PlotView& view){
    const ImVec2 start=ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(id,size);
    const bool hovered=ImGui::IsItemHovered();
    ImDrawList& draw=*ImGui::GetWindowDrawList();
    draw.AddRectFilled(start,{start.x+size.x,start.y+size.y},IM_COL32(16,20,24,255));
    const ImU32 text=ImGui::GetColorU32(ImGuiCol_TextDisabled);
    if(x.empty())
        return;

    // a reset leaves a chosen range with nothing in it
    double from=view.from;
    double to=view.to;
    if(to<=from||from>=x.back()||to<=x.front()){
        view.from=view.to=0;
        from=x.front();
        to=x.back();
    }
    if(to<=from)
        to=from+1;
    // the points in range, and one beyond each end so lines reach the edges
    size_t first=std::lower_bound(x.begin(),x.end(),from)-x.begin();
    size_t last=std::upper_bound(x.begin(),x.end(),to)-x.begin();
    if(first>0)
        first--;
    if(last<x.size())
        last++;

    double largest=0;
    for(const Series& line:series){
        if(line.hidden)
            continue;
        for(size_t i=first;i<last;i++)
            largest=std::max(largest,line.values[i]);
    }
    const float row=ImGui::GetTextLineHeight();
    const int steps=std::clamp(static_cast<int>(size.y/(row*2.5f)),2,8);
    const Axis axis=Axis::fit(largest,steps);

    float left=0;
    for(double value=0;value<=axis.top+axis.step/2;value+=axis.step)
        left=std::max(left,ImGui::CalcTextSize(label(value).c_str()).x);
    const ImVec2 low{start.x+left+scaled(8),start.y+size.y-row-scaled(6)};
    const ImVec2 high{start.x+size.x-scaled(8),start.y+scaled(8)};
    if(high.x<=low.x||low.y<=high.y)
        return;
    const auto atX=[&](double value){
        return static_cast<float>(low.x+(value-from)/(to-from)*(high.x-low.x));
    };
    const auto atY=[&](double value){
        return static_cast<float>(low.y-value/axis.top*(low.y-high.y));
    };
    // grid lines go on whole pixels, or thin ones come out broken

    const ImU32 grid=IM_COL32(255,255,255,28);
    const int lines=static_cast<int>(std::lround(axis.top/axis.step));
    for(int i=0;i<=lines;i++){
        const double value=i*axis.step;
        const std::string name=label(value);
        const float y=std::floor(atY(value));
        draw.AddLine({low.x,y},{high.x,y},grid);
        draw.AddText({low.x-scaled(4)-ImGui::CalcTextSize(name.c_str()).x,atY(value)-row/2},text,name.c_str());
    }
    const Axis across=Axis::fit(to-from,std::clamp(static_cast<int>((high.x-low.x)/scaled(70)),1,10));
    for(double value=std::ceil(from/across.step)*across.step;value<=to;value+=across.step){
        const std::string name=label(value);
        const float width=ImGui::CalcTextSize(name.c_str()).x;
        const float x_at=std::floor(atX(value));
        draw.AddLine({x_at,low.y},{x_at,high.y},grid);
        draw.AddText({std::clamp(atX(value)-width/2,start.x,start.x+size.x-width),low.y+scaled(3)},text,name.c_str());
    }

    draw.PushClipRect({low.x,high.y-2},{high.x+2,low.y+2},true);
    std::vector<ImVec2> points;
    for(const Series& line:series){
        if(line.hidden)
            continue;
        points.clear();
        for(size_t i=first;i<last;i++)
            points.push_back({atX(x[i]),atY(line.values[i])});
        if(points.size()==1)
            draw.AddCircleFilled(points[0],scaled(2.5f),line.colour);
        else
            draw.AddPolyline(points.data(),static_cast<int>(points.size()),line.colour,0,scaled(1.5f));
    }
    draw.PopClipRect();

    const float mouse=std::clamp(ImGui::GetIO().MousePos.x,low.x,high.x);
    const double under=from+(mouse-low.x)/(high.x-low.x)*(to-from);
    if(hovered&&ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)){
        view.from=view.to=0;
        view.dragging=false;
    }
    else if(ImGui::IsItemActivated()){
        view.dragging=true;
        view.drag_from=under;
    }
    if(view.dragging){
        const float anchor=atX(view.drag_from);
        draw.AddRectFilled({std::min(anchor,mouse),high.y},{std::max(anchor,mouse),low.y},IM_COL32(120,170,255,50));
        if(!ImGui::IsMouseDown(ImGuiMouseButton_Left)){
            view.dragging=false;
            // a click without a drag changes nothing
            if(std::abs(mouse-anchor)>scaled(5)){
                view.from=std::min(view.drag_from,under);
                view.to=std::max(view.drag_from,under);
            }
        }
    }
    if(!hovered)
        return;
    // the sample closest to the mouse
    size_t near=std::lower_bound(x.begin(),x.end(),under)-x.begin();
    if(near==x.size()||(near>0&&under-x[near-1]<x[near]-under))
        near--;
    if(x[near]>=from&&x[near]<=to)
        draw.AddLine({atX(x[near]),low.y},{atX(x[near]),high.y},IM_COL32(255,255,255,90));
    ImGui::BeginTooltip();
    ImGui::Text("Tick %.0f",x[near]);
    for(const Series& line:series){
        if(line.hidden)
            continue;
        ImGui::PushStyleColor(ImGuiCol_Text,line.colour);
        ImGui::Text("%s: %g",line.name.c_str(),std::round(line.values[near]*1000)/1000);
        ImGui::PopStyleColor();
    }
    ImGui::EndTooltip();
}

}
