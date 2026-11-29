#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "core/world.hpp"

namespace le{

// one byte per cell: the cell type, plus the direction an eye faces
constexpr uint8_t packCell(CellType type,Direction facing=Direction::up){
    return static_cast<uint8_t>(typeIndex(type)|(static_cast<int>(facing)<<5));
}
constexpr CellType packedType(uint8_t cell){return static_cast<CellType>(cell&31);}
constexpr Direction packedDirection(uint8_t cell){return static_cast<Direction>(cell>>5);}

// numbers describing the moment a frame was taken
struct FrameInfo{
    uint64_t ticks=0;
    size_t population=0;
    int species=0;
    int largest=0;
    int resets=0;
    double mutability=0;
    double ticks_per_second=0; // measured
    double rate=0; // the limit in ticks per second, 0 for none
    bool paused=false;
    int season=-1; // current season, -1 while seasons have no effect
    int season_ticks_left=0;
    std::string error; // why the simulation stopped, if it failed
    std::string top_species; // the one with the most members, empty without life
    int top_population=0;
    // the samples for the graphs, oldest first. a new copy only when they change
    std::shared_ptr<const std::vector<StatsPoint>> history;
};

// which zone map frames carry, if any
enum class Overlay{none,fertility,mutation};

// a zone multiplier in one byte: 128 is neutral, 255 the strongest, 0 none left
uint8_t packZone(double value,double max);

// a copy of what a viewer needs, so it never touches the running world
struct Frame{
    int cols=0;
    int rows=0;
    std::vector<uint8_t> cells; // packCell values, row by row
    std::vector<uint8_t> dirty; // per row: set by takeFrame, cleared by the viewer
    Overlay overlay=Overlay::none;
    std::vector<uint8_t> zones; // packZone values like cells, empty without an overlay
    FrameInfo info;
};

// owns a world and ticks it on a separate thread. every public function is safe to
// call from another thread. requests are carried out in order, between ticks. one
// that follows a step waits for the step to finish
class Runner{
public:
    // starts paused or running at the given rate (ticks per second, 0 for no limit)
    explicit Runner(std::unique_ptr<World> world,bool paused=false,double rate=0);
    ~Runner();
    Runner(const Runner&)=delete;
    Runner& operator=(const Runner&)=delete;

    // runs the command on the simulation thread, the only way to change the world
    void post(std::function<void(World&)> command);
    void replace(std::unique_ptr<World> world);
    void setPaused(bool paused);
    void togglePause();
    // pauses, then advances this many ticks
    void step(int count=1);
    void setRate(double ticks_per_second);
    void setOverlay(Overlay overlay);

    // asks for a new frame, prepared when the current tick ends
    void requestFrame();
    // copies the newest frame into one kept by the caller, rows that changed only.
    // false if there is nothing new. never waits for a tick to finish
    bool takeFrame(Frame& frame);
    // blocks until all earlier requests and steps are done
    void wait();

private:
    using Clock=std::chrono::steady_clock;

    void send(std::function<void()> request);
    void loop();
    void fail(const char* why);
    void publish(); // needs mutex_

    // simulation thread only
    std::unique_ptr<World> world_;
    bool paused_;
    double rate_;
    int steps_=0;
    Overlay overlay_=Overlay::none;
    double measured_rate_=0;
    Clock::time_point next_tick_;
    std::shared_ptr<const std::vector<StatsPoint>> history_; // copy of the world's
    uint64_t history_version_=0;
    std::string error_;
    std::vector<uint8_t> row_; // scratch for publish()
    std::vector<uint8_t> zone_row_;

    // shared, guarded by mutex_
    std::mutex mutex_;
    std::condition_variable wake_;
    std::condition_variable done_;
    std::deque<std::function<void()>> requests_;
    Frame shared_;
    bool fresh_=false;
    bool frame_wanted_=true;
    bool stop_=false;
    uint64_t waits_asked_=0;
    uint64_t waits_done_=0;

    // set when the thread has a reason to take the lock. without it, an unlimited
    // run would lock every tick and could keep other threads waiting
    std::atomic<bool> attention_{true};
    std::thread thread_;
};

}
