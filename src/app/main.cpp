// the window application
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <raylib.h>
#include <rlgl.h>
#include <imgui.h>
#include <rlImGui.h>
#include "app/grid_renderer.hpp"
#include "app/line.hpp"
#include "app/palette.hpp"
#include "app/scale.hpp"
#include "app/sidebar.hpp"
#include "app/view.hpp"
#include "cli/commands.hpp"
#include "io/save.hpp"
#include "sim/session.hpp"

namespace le::app{
namespace{

constexpr const char* kUsage=
    "usage: le_app [options]\n"
    "  --load file          open a world save\n"
    "  --seed N             simulation seed (random)\n"
    "  --cols N --rows N    grid size of a new world (fits the window at 5 pixels a cell)\n"
    "  --speed N|max        ticks per second (60)\n"
    "  --paused             start paused\n"
    "  --ui-scale X         size of the controls, 0.5 to 4 (1)\n"
    "  --width N --height N window size (1360 800)\n"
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
    int width=1360;
    int height=800;
    int speed=60;
    int frames=60;
    float ui_scale=1;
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
        else if(arg=="--ui-scale"){
            options.ui_scale=cli::number<float>(value());
            if(!(options.ui_scale>=0.5f&&options.ui_scale<=4))
                throw std::invalid_argument("--ui-scale takes a number from 0.5 to 4");
        }
        else if(arg=="--width")options.width=count(640);
        else if(arg=="--height")options.height=count(400);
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
        const int cols=options.cols?options.cols:std::max((options.width-static_cast<int>(Sidebar::kWidth*options.ui_scale))/5,World::kMinSize);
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
    if(world->grid().cols()>Session::kMaxSide||world->grid().rows()>Session::kMaxSide)
        throw std::runtime_error("the window can draw grids up to "+
            std::to_string(Session::kMaxSide)+" cells a side");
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
    const char* hint="Q: panel";
    // the larger text when the window is wide enough for it
    const int size=MeasureText(text,20)+MeasureText(hint,20)+40<=width?20:10;
    const int top=height-(kBarHeight+size)/2;
    DrawText(text,10,top,size,{220,226,234,255});
    DrawText(hint,width-MeasureText(hint,size)-10,top,size,{140,150,164,255});
    if(!info.error.empty())
        DrawText(TextFormat("Simulation stopped: %s",info.error.c_str()),10,10,20,RED);
}

// the squares a stroke would cover
void drawBrush(const View& view,const Controls& controls,Offset at){
    const Brush& brush=controls.brush;
    const float side=static_cast<float>(view.zoom);
    const auto square=[&](int c,int r,int cells){
        const Point corner=view.toScreen({static_cast<double>(c),static_cast<double>(r)});
        return Rectangle{static_cast<float>(corner.x),static_cast<float>(corner.y),side*cells,side*cells};
    };
    if(brush.shape==BrushShape::square){
        const Rectangle area=square(at.c-brush.size,at.r-brush.size,brush.size*2+1);
        DrawRectangleRec(area,{255,255,255,30});
        DrawRectangleLinesEx(area,1,{255,255,255,140});
        return;
    }
    for(const Offset part:brush.offsets())
        DrawRectangleRec(square(at.c+part.c,at.r+part.r,1),{255,255,255,50});
}

// closes the window when it goes out of scope, after everything that draws
// the organism that a click would drop
void drawGhost(const View& view,const Design& design,Offset at,const Hyperparams& params,int cols,int rows){
    const float side=static_cast<float>(view.zoom);
    for(const BodyCell& cell:design.body.anatomy.cells()){
        int c=at.c+cell.c,r=at.r+cell.r;
        if(params.wrapX)
            c=(c%cols+cols)%cols;
        if(params.wrapY)
            r=(r%rows+rows)%rows;
        const Point corner=view.toScreen({static_cast<double>(c),static_cast<double>(r)});
        const uint32_t rgb=kCellColours[typeIndex(cell.type)];
        DrawRectangleRec({static_cast<float>(corner.x),static_cast<float>(corner.y),side,side},
            {static_cast<unsigned char>(rgb>>16),static_cast<unsigned char>(rgb>>8),static_cast<unsigned char>(rgb),150});
    }
}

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

// the interface library, for as long as the window is open
struct Interface{
    explicit Interface(float scale){
        rlImGuiSetup(true);
        ImGui::GetIO().IniFilename=nullptr; // the layout is fixed, so nothing to remember
        ImGui::GetStyle().ScaleAllSizes(scale);
        ImGui::GetStyle().FontScaleMain=scale;
    }
    ~Interface(){rlImGuiShutdown();}
};

void run(const Options& options){
    auto world=makeWorld(options);
    const Window window(options.width,options.height);
    const Interface interface(options.ui_scale);
    GridRenderer renderer;
    Session session(std::move(world),options.paused,options.speed);

    Controls controls;
    controls.speed=options.speed;
    controls.limited_speed=options.speed?options.speed:60;
    controls.fit_view=true;
    Dialogs dialogs;
    Editor editor(session,controls,dialogs);
    Sidebar sidebar(session,controls,dialogs,editor);
    Frame frame;
    View view;
    int shown_cols=0,shown_rows=0;
    bool dragging=false;
    bool erasing=false;
    std::optional<Offset> stroke; // where the current stroke last painted
    WorldAction stroke_action=WorldAction::brush;
    int target_fps=60;

    for(int drawn=0;!WindowShouldClose();drawn++){
        const int width=GetScreenWidth();
        const int height=GetScreenHeight();
        const bool control=IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL);
        if(control&&IsKeyPressed(KEY_Q))
            break;

        // whether the interface is using the keyboard or mouse, as of the last frame
        const ImGuiIO& io=ImGui::GetIO();
        const bool keys=!control&&!io.WantTextInput&&!dialogs.busy();
        if(keys){
            if(IsKeyPressed(KEY_SPACE))
                session.runner().togglePause();
            if(pressed(KEY_PERIOD))
                session.runner().step();
            if(pressed(KEY_EQUAL)||pressed(KEY_KP_ADD))
                sidebar.setSpeed(changeSpeed(controls.speed,1));
            if(pressed(KEY_MINUS)||pressed(KEY_KP_SUBTRACT))
                sidebar.setSpeed(changeSpeed(controls.speed,-1));
            if(IsKeyPressed(KEY_M))
                sidebar.setSpeed(controls.speed?0:controls.limited_speed);
            if(IsKeyPressed(KEY_F))sidebar.selectTool(Tool::food);
            if(IsKeyPressed(KEY_D))sidebar.selectTool(Tool::wall);
            if(IsKeyPressed(KEY_G))sidebar.selectTool(Tool::kill);
            if(IsKeyPressed(KEY_S))sidebar.selectTool(Tool::drag);
            if(IsKeyPressed(KEY_X)){
                editor.show();
                controls.action=WorldAction::brush;
            }
            if(IsKeyPressed(KEY_Z)){
                editor.show();
                controls.action=WorldAction::pick;
            }
            if(IsKeyPressed(KEY_C))controls.action=WorldAction::drop;
            if(IsKeyPressed(KEY_A))controls.fit_view=true;
            if(IsKeyPressed(KEY_H))controls.draw_world=!controls.draw_world;
            if(IsKeyPressed(KEY_Q))controls.show_panel=!controls.show_panel;
            if(IsKeyPressed(KEY_B))sidebar.clearWalls();
            if(IsKeyPressed(KEY_R))sidebar.askReset();
            if(IsKeyPressed(KEY_F11))ToggleBorderlessWindowed();
        }

        // the newest picture of the world, then ask for the next one
        session.runner().takeFrame(frame);
        if(controls.draw_world)
            renderer.upload(frame); // only rows that changed since the last upload
        session.runner().requestFrame();
        // fewer redraws leave the simulation more time
        const int wanted_fps=controls.draw_world?60:20;
        if(wanted_fps!=target_fps){
            target_fps=wanted_fps;
            SetTargetFPS(target_fps);
        }

        const float panel=controls.show_panel?scaled(Sidebar::kWidth):0;
        view.width=std::max(width-panel,1.0f);
        view.height=std::max(height-kBarHeight,1);
        if(frame.cols>0&&(frame.cols!=shown_cols||frame.rows!=shown_rows||controls.fit_view)){
            shown_cols=frame.cols;
            shown_rows=frame.rows;
            controls.fit_view=false;
            view.fit(frame.cols,frame.rows);
        }

        const Vector2 mouse=GetMousePosition();
        const bool in_view=mouse.x>=0&&mouse.y>=0&&mouse.x<view.width&&mouse.y<view.height;
        const bool over_grid=in_view&&!io.WantCaptureMouse&&!dialogs.busy();
        const float wheel=GetMouseWheelMove();
        if(wheel!=0&&over_grid)
            view.zoomAt({mouse.x,mouse.y},std::pow(1.2,wheel));
        const Point under=view.toGrid({mouse.x,mouse.y});
        const Offset square{static_cast<int>(std::floor(under.x)),static_cast<int>(std::floor(under.y))};

        const bool brushing=controls.action==WorldAction::brush;
        const bool drag_tool=brushing&&controls.tool==Tool::drag;
        if(over_grid&&(IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)||
                (drag_tool&&(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)))))
            dragging=true;
        if(dragging&&(IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)||
                (drag_tool&&(IsMouseButtonDown(MOUSE_BUTTON_LEFT)||IsMouseButtonDown(MOUSE_BUTTON_RIGHT))))){
            const Vector2 moved=GetMouseDelta();
            view.drag(moved.x,moved.y);
        }
        else
            dragging=false;

        if(!drag_tool&&controls.draw_world){
            // erasing is only for brushes
            const bool left=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            const bool right=brushing&&IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
            std::vector<Offset> touched;
            if(over_grid&&(left||right)){
                erasing=right;
                stroke=square;
                stroke_action=controls.action;
                touched={square};
            }
            else if(stroke&&stroke_action==controls.action&&
                    IsMouseButtonDown(erasing?MOUSE_BUTTON_RIGHT:MOUSE_BUTTON_LEFT)){
                // nothing happens under the panel or the status bar
                if(in_view&&(square.c!=stroke->c||square.r!=stroke->r)){
                    touched=line(*stroke,square);
                    stroke=square;
                }
            }
            else
                stroke.reset();
            if(!touched.empty()){
                if(brushing)
                    session.paint(controls.tool,erasing,std::move(touched),controls.brush);
                else if(controls.action==WorldAction::drop)
                    editor.drop(std::move(touched));
                else if(left&&over_grid) // one organism per click
                    editor.pick(square);
            }
        }
        else
            stroke.reset();

        if(keys&&!io.WantCaptureKeyboard){
            const double pan=600*GetFrameTime();
            view.drag((IsKeyDown(KEY_LEFT)-IsKeyDown(KEY_RIGHT))*pan,(IsKeyDown(KEY_UP)-IsKeyDown(KEY_DOWN))*pan);
        }
        if(frame.cols>0)
            view.keepOnGrid(frame.cols,frame.rows);

        BeginDrawing();
        ClearBackground({40,46,56,255});
        if(controls.draw_world){
            renderer.draw(view);
            if(over_grid&&!drag_tool&&square.c>=0&&square.r>=0&&square.c<frame.cols&&square.r<frame.rows){
                if(controls.action==WorldAction::drop)
                    drawGhost(view,editor.design(),square,session.params,frame.cols,frame.rows);
                else
                    drawBrush(view,controls,square);
            }
        }
        else
            DrawText("Drawing is off (H)",20,20,20,{140,150,164,255});
        drawBar(frame.info,static_cast<int>(view.width),height);
        rlImGuiBegin();
        if(!controls.show_panel){
            ImGui::SetNextWindowPos({width-10.0f,10},ImGuiCond_Always,{1,0});
            ImGui::Begin("show",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|
                ImGuiWindowFlags_NoBackground);
            if(ImGui::Button("Show panel"))
                controls.show_panel=true;
            ImGui::End();
        }
        sidebar.draw(frame.info,static_cast<float>(width),static_cast<float>(height));
        editor.draw(view.width,static_cast<float>(height));
        dialogs.draw();
        rlImGuiEnd();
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
