#pragma once
#include <functional>
#include <string>
#include "app/file_dialog.hpp"

namespace le::app{

// the questions, notices and file windows that take over from everything else
class Dialogs{
public:
    // runs the action if the answer is yes
    void ask(std::string question,std::function<void()> action);
    void notify(const std::string& message){message_+=message+"\n";}
    // runs an action and shows what went wrong, if anything
    void attempt(const std::function<void()>& action);
    // calls use with the path the user picks. its errors are shown
    void chooseFile(const char* title,bool saving,const std::string& suggested,
        std::function<void(const std::string&)> use);
    // true while one of them has the user's attention
    bool busy() const{return files_.isOpen()||!question_.empty()||!message_.empty();}
    // call once a frame, between rlImGuiBegin and rlImGuiEnd
    void draw();

private:
    FileDialog files_;
    std::function<void(const std::string&)> use_;
    std::string question_;
    std::function<void()> action_;
    std::string message_;
};

}
