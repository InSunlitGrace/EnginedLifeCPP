#include "app/dialogs.hpp"
#include <algorithm>
#include <exception>
#include <utility>
#include <imgui.h>
#include "app/scale.hpp"

namespace le::app{

void Dialogs::ask(std::string question,std::function<void()> action){
    question_=std::move(question);
    action_=std::move(action);
}

void Dialogs::attempt(const std::function<void()>& action){
    try{
        action();
    }
    catch(const std::exception& error){
        notify(error.what());
    }
}

void Dialogs::chooseFile(const char* title,bool saving,const std::string& suggested,
        std::function<void(const std::string&)> use){
    use_=std::move(use);
    files_.open(title,saving,suggested);
}

void Dialogs::draw(){
    if(const auto path=files_.draw()){
        const auto use=std::move(use_);
        attempt([&]{use(*path);});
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
