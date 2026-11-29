#pragma once
#include <cstdint>
#include <imgui.h>

namespace le::app{

inline void hint(const char* text){
    if(text!=nullptr&&ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
        ImGui::SetTooltip("%s",text);
}

// secondary text
inline void note(const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s",text);
    ImGui::PopStyleColor();
}

// a button that stays lit while what it chooses is in use
inline bool choice(const char* name,bool selected,ImVec2 size={0,0}){
    if(selected)
        ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    const bool pressed=ImGui::Button(name,size);
    if(selected)
        ImGui::PopStyleColor();
    return pressed;
}

// 0xRRGGBB as ImGui colours
inline ImVec4 colour(uint32_t rgb){
    return {((rgb>>16)&255)/255.0f,((rgb>>8)&255)/255.0f,(rgb&255)/255.0f,1};
}
inline ImU32 packedColour(uint32_t rgb,int alpha=255){
    return IM_COL32((rgb>>16)&255,(rgb>>8)&255,rgb&255,alpha);
}

}
