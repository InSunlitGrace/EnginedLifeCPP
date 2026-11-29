// the window application
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <raylib.h>
#include <rlgl.h>
#include "app/grid_renderer.hpp"
#include "app/view.hpp"
#include "cli/commands.hpp"
#include "io/save.hpp"
#include "sim/runner.hpp"

namespace le::app{
namespace{

constexpr const char* kUsage=
    "usage: le_app [options]\n"
    "  --load file          open a world save\n"
    "  --seed N             simulation seed (random)\n"
    "  --cols N --rows N    grid size of a new world (fits the window at 5 pixels a cell)\n"
    "  --speed N|max        ticks per second (60)\n"
    "  --paused             start paused\n"
    "  --width N --height N window size (1280 800)\n"
    "  --screenshot file --frames N\n"
    "                       save a picture after N frames and quit\n";

// ticks per second offered by the + and - keys. 0 is unlimited
constexpr std::array<int,10> kSpeeds={1,2,5,10,30,60,120,300,1000,0};
constexpr int kBarHeight=32;

struct Options{
    std::string load;
    std::string screenshot;
    uint32_t seed=0;
    bool has_seed=false;
    bool paused=false;
    int cols=0;
    int rows=0;
    int width=1280;
    int height=800;
    int speed=60;
    int frames=60;
};

Options parse(int argc,char** argv){
    Options options;
    for(int n=1;n<argc;n++){
        const std::string_view arg=argv[n];
        const auto value=[&]()->std::string_view{
            if(++n>=argc)
                throw std::invalid_argument("missing value for "+std::string(arg));
            return argv[n];
        };
        const auto count=[&](int min){
            const int result=cli::number<int>(value());
            if(result<min)
                throw std::invalid_argument(std::string(arg)+" is too small");
            return result;
        };
        if(arg=="--load")options.load=value();
        else if(arg=="--seed"){options.seed=cli::number<uint32_t>(value());options.has_seed=true;}
        else if(arg=="--cols")options.cols=count(World::kMinSize);
        else if(arg=="--rows")options.rows=count(World::kMinSize);
        else if(arg=="--speed"){
            const std::string_view speed=value();
            options.speed=speed=="max"?0:cli::number<int>(speed);
            if(options.speed<0||(options.speed==0&&speed!="max"))
                throw std::invalid_argument("--speed takes a positive number or max");
        }
        else if(arg=="--paused")options.paused=true;
        else if(arg=="--width")options.width=count(320);
        else if(arg=="--height")options.height=count(200);
        else if(arg=="--screenshot")options.screenshot=value();
        else if(arg=="--frames")options.frames=count(1);
        else throw std::invalid_argument("unknown option "+std::string(arg));
    }
    return options;
}

std::unique_ptr<World> makeWorld(const Options& options){
    const uint32_t seed=options.has_seed?options.seed:Rng::newSeed();
    std::unique_ptr<World> world;
    if(options.load.empty()){
        const int cols=options.cols?options.cols:options.width/5;
        const int rows=options.rows?options.rows:(options.height-kBarHeight)/5;
        world=std::make_unique<World>(cols,rows,seed);
        world->originOfLife();
    }
    else{
        LoadReport report;
        world=loadWorld(readJson(options.load),Hyperparams{},seed,true,report);
        for(const auto& note:report.notes())
            std::fprintf(stderr,"%s\n",note.c_str());
    }
    if(world->grid().cols()>GridRenderer::kMaxSide||world->grid().rows()>GridRenderer::kMaxSide)
        throw std::runtime_error("the window can draw grids up to "+
            std::to_string(GridRenderer::kMaxSide)+" cells a side");
    return world;
}

// the next speed up or down from the current one
int changeSpeed(int speed,int direction){
    // unlimited counts as faster than any number
    const auto order=[](int value){return value==0?1'000'000'000:value;};
    if(direction>0){
        for(const int next:kSpeeds){
            if(order(next)>order(speed))
                return next;
        }
    }
    else{
        for(auto next=kSpeeds.rbegin();next!=kSpeeds.rend();++next){
            if(order(*next)<order(speed))
                return *next;
        }
    }
    return speed;
}

bool pressed(int key){return IsKeyPressed(key)||IsKeyPressedRepeat(key);}

void drawBar(const FrameInfo& info,int width,int height){
    DrawRectangle(0,height-kBarHeight,width,kBarHeight,{24,30,38,255});
    const std::string speed=info.rate>0?std::string(TextFormat("%.0f",info.rate)):std::string("max");
    const char* text=TextFormat("%s  speed %s  %.0f/s  tick %llu  orgs %zu  species %d  largest %d  mut %.1f  resets %d",
        info.paused?"PAUSED":"running",speed.c_str(),info.ticks_per_second,
        static_cast<unsigned long long>(info.ticks),info.population,info.species,info.largest,
        info.mutability,info.resets);
    const char* hint="H: help";
    // the larger text when the window is wide enough for it
    const int size=MeasureText(text,20)+MeasureText(hint,20)+40<=width?20:10;
    const int top=height-(kBarHeight+size)/2;
    DrawText(text,10,top,size,{220,226,234,255});
    DrawText(hint,width-MeasureText(hint,size)-10,top,size,{140,150,164,255});
    if(!info.error.empty())
        DrawText(TextFormat("Simulation stopped: %s",info.error.c_str()),10,10,20,RED);
}

void drawHelp(){
    static constexpr std::array<std::array<const char*,2>,10> kKeys={{
        {"Space","pause / run"},
        {".","one tick"},
        {"+  -","faster / slower"},
        {"M","maximum speed on / off"},
        {"R","reset the world"},
        {"Wheel","zoom"},
        {"Drag, arrows","move around"},
        {"F","fit the grid to the window"},
        {"F11","full screen"},
        {"Ctrl+Q","quit"}}};
    constexpr int kLine=26;
    DrawRectangle(10,10,450,static_cast<int>(kKeys.size())*kLine+20,{0,0,0,215});
    for(int i=0;i<static_cast<int>(kKeys.size());i++){
        DrawText(kKeys[i][0],24,24+i*kLine,20,{255,214,110,255});
        DrawText(kKeys[i][1],175,24+i*kLine,20,RAYWHITE);
    }
}

// closes the window when it goes out of scope, after everything that draws
struct Window{
    Window(int width,int height){
        // raylib crashes instead of failing when there is no display at all
        const char* display=std::getenv("DISPLAY");
        if(display==nullptr||*display=='\0')
            throw std::runtime_error("no display: run this in a desktop session (X11 or XWayland)");
        SetTraceLogLevel(LOG_WARNING);
        SetConfigFlags(FLAG_WINDOW_RESIZABLE|FLAG_VSYNC_HINT);
        InitWindow(width,height,"Life Engine");
        if(!IsWindowReady())
            throw std::runtime_error("cannot open a window");
        SetExitKey(KEY_NULL); // Escape would be too easy to hit
        SetTargetFPS(60);
    }
    ~Window(){CloseWindow();}
};

void run(const Options& options){
    auto world=makeWorld(options);
    const Window window(options.width,options.height);
    GridRenderer renderer;
    Runner runner(std::move(world),options.paused,options.speed);

    Frame frame;
    View view;
    int speed=options.speed;
    int limited_speed=speed?speed:60; // where M returns to
    int shown_cols=0,shown_rows=0;
    bool help=false;
    bool dragging=false;

    for(int drawn=0;!WindowShouldClose();drawn++){
        const int width=GetScreenWidth();
        const int height=GetScreenHeight();
        const bool control=IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL);
        if(control&&IsKeyPressed(KEY_Q))
            break;

        if(IsKeyPressed(KEY_SPACE))
            runner.togglePause();
        if(pressed(KEY_PERIOD))
            runner.step();
        int change=0;
        if(pressed(KEY_EQUAL)||pressed(KEY_KP_ADD))change=1;
        if(pressed(KEY_MINUS)||pressed(KEY_KP_SUBTRACT))change=-1;
        if(change!=0||IsKeyPressed(KEY_M)){
            if(change!=0)
                speed=changeSpeed(speed,change);
            else
                speed=speed?0:limited_speed;
            if(speed!=0)
                limited_speed=speed;
            runner.setRate(speed);
        }
        if(IsKeyPressed(KEY_R))
            runner.post([](World& w){w.reset();});
        if(IsKeyPressed(KEY_H)||IsKeyPressed(KEY_F1))
            help=!help;
        if(IsKeyPressed(KEY_F11))
            ToggleBorderlessWindowed();

        // the newest picture of the world, then ask for the next one
        if(runner.takeFrame(frame))
            renderer.upload(frame);
        runner.requestFrame();

        view.width=width;
        view.height=std::max(height-kBarHeight,1);
        if(frame.cols!=shown_cols||frame.rows!=shown_rows||IsKeyPressed(KEY_F)){
            shown_cols=frame.cols;
            shown_rows=frame.rows;
            if(frame.cols>0)
                view.fit(frame.cols,frame.rows);
        }
        const Vector2 mouse=GetMousePosition();
        const float wheel=GetMouseWheelMove();
        if(wheel!=0)
            view.zoomAt({mouse.x,mouse.y},std::pow(1.2,wheel));
        bool clicked=false,held=false;
        for(const int button:{MOUSE_BUTTON_LEFT,MOUSE_BUTTON_RIGHT,MOUSE_BUTTON_MIDDLE}){
            clicked=clicked||IsMouseButtonPressed(button);
            held=held||IsMouseButtonDown(button);
        }
        if(clicked&&mouse.y<view.height)
            dragging=true;
        if(dragging&&held){
            const Vector2 moved=GetMouseDelta();
            view.drag(moved.x,moved.y);
        }
        else
            dragging=false;
        const double pan=600*GetFrameTime();
        view.drag((IsKeyDown(KEY_LEFT)-IsKeyDown(KEY_RIGHT))*pan,(IsKeyDown(KEY_UP)-IsKeyDown(KEY_DOWN))*pan);
        if(frame.cols>0)
            view.keepOnGrid(frame.cols,frame.rows);

        BeginDrawing();
        ClearBackground({40,46,56,255});
        renderer.draw(view);
        drawBar(frame.info,width,height);
        if(help)
            drawHelp();
        const bool capture=!options.screenshot.empty()&&drawn+1>=options.frames;
        if(capture){
            // read the picture before it is swapped away
            rlDrawRenderBatchActive();
            const Image picture=LoadImageFromScreen();
            const bool saved=ExportImage(picture,options.screenshot.c_str());
            UnloadImage(picture);
            if(!saved)
                std::fprintf(stderr,"le_app: cannot save %s\n",options.screenshot.c_str());
        }
        EndDrawing();
        if(capture)
            break;
    }
}

}
}

int main(int argc,char** argv){
    try{
        if(argc==2&&std::string_view(argv[1])=="--help"){
            std::printf("%s",le::app::kUsage);
            return 0;
        }
        le::app::run(le::app::parse(argc,argv));
    }
    catch(const std::exception& error){
        std::fprintf(stderr,"le_app: %s\n",error.what());
        // usage only helps with mistakes on the command line
        if(dynamic_cast<const std::invalid_argument*>(&error))
            std::fprintf(stderr,"%s",le::app::kUsage);
        return 2;
    }
    return 0;
}
