#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace le::app{

// a window for choosing a .json file to open or a name to save under
class FileDialog{
public:
    void open(std::string title,bool saving,const std::string& suggested_name);
    bool isOpen() const{return open_;}
    // call every frame. gives the chosen path once, when the user confirms
    std::optional<std::string> draw();

private:
    void list();

    std::string title_;
    bool open_=false;
    bool saving_=false;
    bool overwrite_asked_=false;
    std::filesystem::path folder_;
    std::vector<std::string> folders_;
    std::vector<std::string> files_;
    std::string problem_;
    char name_[256]={};
};

}
