#include "app/file_dialog.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <system_error>
#include <imgui.h>
#include "app/scale.hpp"

namespace le::app{

namespace fs=std::filesystem;

void FileDialog::open(std::string title,bool saving,const std::string& suggested_name){
    title_=std::move(title);
    open_=true;
    saving_=saving;
    overwrite_asked_=false;
    std::snprintf(name_,sizeof name_,"%s",suggested_name.c_str());
    std::error_code error;
    if(folder_.empty())
        folder_=fs::current_path(error);
    list();
}

void FileDialog::list(){
    folders_.clear();
    files_.clear();
    problem_.clear();
    std::error_code error;
    for(auto entry=fs::directory_iterator(folder_,fs::directory_options::skip_permission_denied,error);
            !error&&entry!=fs::directory_iterator();entry.increment(error)){
        const std::string name=entry->path().filename().string();
        if(name.empty()||name[0]=='.')
            continue;
        std::error_code unreadable;
        if(entry->is_directory(unreadable))
            folders_.push_back(name);
        else if(entry->path().extension()==".json")
            files_.push_back(name);
    }
    if(error)
        problem_="Cannot read this folder: "+error.message();
    std::sort(folders_.begin(),folders_.end());
    std::sort(files_.begin(),files_.end());
}

std::optional<std::string> FileDialog::draw(){
    if(!open_)
        return std::nullopt;
    if(!ImGui::IsPopupOpen(title_.c_str()))
        ImGui::OpenPopup(title_.c_str());
    const ImVec2 screen=ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({screen.x/2,screen.y/2},ImGuiCond_Always,{0.5f,0.5f});
    ImGui::SetNextWindowSize({std::min(scaled(560),screen.x-20),std::min(scaled(440),screen.y-20)});
    std::optional<std::string> chosen;
    bool still_open=true;
    if(!ImGui::BeginPopupModal(title_.c_str(),&still_open,ImGuiWindowFlags_NoResize)){
        open_=false;
        return std::nullopt;
    }
    ImGui::TextWrapped("%s",folder_.string().c_str());
    if(ImGui::Button("Up")){
        folder_=folder_.parent_path();
        list();
    }
    if(const char* home=std::getenv("HOME")){
        ImGui::SameLine();
        if(ImGui::Button("Home")){
            folder_=home;
            list();
        }
    }
    bool confirm=false;
    const float below=ImGui::GetFrameHeightWithSpacing()*2+ImGui::GetTextLineHeightWithSpacing();
    ImGui::BeginChild("entries",{0,-below},ImGuiChildFlags_Borders);
    std::string enter;
    for(const auto& folder:folders_){
        if(ImGui::Selectable((folder+"/").c_str(),false,ImGuiSelectableFlags_NoAutoClosePopups))
            enter=folder;
    }
    for(const auto& file:files_){
        if(ImGui::Selectable(file.c_str(),file==name_,
                ImGuiSelectableFlags_NoAutoClosePopups|ImGuiSelectableFlags_AllowDoubleClick)){
            std::snprintf(name_,sizeof name_,"%s",file.c_str());
            overwrite_asked_=false;
            confirm=ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        }
    }
    ImGui::EndChild();
    if(!enter.empty()){
        folder_/=enter;
        list();
    }
    ImGui::SetNextItemWidth(-1);
    if(ImGui::InputTextWithHint("##name","file name",name_,sizeof name_,ImGuiInputTextFlags_EnterReturnsTrue))
        confirm=true;
    if(ImGui::IsItemEdited())
        overwrite_asked_=false;
    if(ImGui::Button(saving_?(overwrite_asked_?"Overwrite":"Save"):"Open",{scaled(110),0}))
        confirm=true;
    ImGui::SameLine();
    if(ImGui::Button("Cancel",{scaled(110),0})||ImGui::IsKeyPressed(ImGuiKey_Escape))
        still_open=false;
    if(!problem_.empty()){
        ImGui::SameLine();
        ImGui::TextUnformatted(problem_.c_str());
    }

    if(confirm&&name_[0]!='\0'){
        fs::path path=folder_/name_; // a full path typed as the name replaces the folder
        std::error_code error;
        if(fs::is_directory(path,error)){
            folder_=path;
            name_[0]='\0';
            list();
        }
        else if(saving_){
            if(path.extension()!=".json")
                path+=".json";
            if(fs::exists(path,error)&&!overwrite_asked_){
                overwrite_asked_=true;
                problem_="That file exists.";
            }
            else
                chosen=path.string();
        }
        else if(fs::exists(path,error))
            chosen=path.string();
        else
            problem_="No such file.";
    }
    if(chosen||!still_open){
        open_=false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return chosen;
}

}
