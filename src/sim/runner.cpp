#include "sim/runner.hpp"
#include <algorithm>
#include <cstring>
#include <exception>
#include <utility>

namespace le{

namespace{
// a slow simulation forgets ticks it is this far behind on, instead of rushing later
constexpr auto kMaxLag=std::chrono::milliseconds(250);
constexpr auto kMeasureEvery=std::chrono::seconds(1);
}

Runner::Runner(std::unique_ptr<World> world,bool paused,double rate)
    :world_(std::move(world)),paused_(paused),rate_(std::max(rate,0.0)),next_tick_(Clock::now()){
    thread_=std::thread([this]{loop();});
}

Runner::~Runner(){
    {
        const std::lock_guard lock(mutex_);
        stop_=true;
        attention_=true;
    }
    wake_.notify_one();
    thread_.join();
}

void Runner::send(std::function<void()> request){
    {
        const std::lock_guard lock(mutex_);
        requests_.push_back(std::move(request));
        attention_=true;
    }
    wake_.notify_one();
}

void Runner::post(std::function<void(World&)> command){
    send([this,command=std::move(command)]{command(*world_);});
}

void Runner::replace(std::unique_ptr<World> world){
    // std::function needs something it can copy
    auto holder=std::make_shared<std::unique_ptr<World>>(std::move(world));
    send([this,holder]{
        world_=std::move(*holder);
        error_.clear();
    });
}

void Runner::setPaused(bool paused){
    send([this,paused]{
        paused_=paused;
        steps_=0;
        next_tick_=Clock::now();
    });
}

void Runner::togglePause(){
    send([this]{
        paused_=!paused_;
        steps_=0;
        next_tick_=Clock::now();
    });
}

void Runner::step(int count){
    send([this,count]{
        paused_=true;
        steps_+=std::max(count,0);
    });
}

void Runner::setRate(double ticks_per_second){
    send([this,ticks_per_second]{
        rate_=std::max(ticks_per_second,0.0);
        next_tick_=Clock::now();
    });
}

void Runner::requestFrame(){
    {
        const std::lock_guard lock(mutex_);
        frame_wanted_=true;
        attention_=true;
    }
    wake_.notify_one();
}

void Runner::wait(){
    std::unique_lock lock(mutex_);
    const uint64_t mine=++waits_asked_;
    attention_=true;
    wake_.notify_one();
    done_.wait(lock,[&]{return waits_done_>=mine;});
}

bool Runner::takeFrame(Frame& frame){
    const std::lock_guard lock(mutex_);
    if(!fresh_)
        return false;
    fresh_=false;
    const bool resized=frame.cols!=shared_.cols||frame.rows!=shared_.rows;
    if(resized){
        frame.cols=shared_.cols;
        frame.rows=shared_.rows;
        frame.cells.assign(shared_.cells.size(),0);
        frame.dirty.assign(shared_.rows,0);
    }
    const size_t width=static_cast<size_t>(shared_.cols);
    for(int r=0;r<shared_.rows;r++){
        if(!shared_.dirty[r]&&!resized)
            continue;
        std::memcpy(&frame.cells[r*width],&shared_.cells[r*width],width);
        frame.dirty[r]=1;
        shared_.dirty[r]=0;
    }
    frame.info=shared_.info;
    return true;
}

void Runner::publish(){
    const Grid& grid=world_->grid();
    const int cols=grid.cols();
    const int rows=grid.rows();
    const size_t width=static_cast<size_t>(cols);
    const bool resized=shared_.cols!=cols||shared_.rows!=rows;
    if(resized){
        shared_.cols=cols;
        shared_.rows=rows;
        shared_.cells.assign(width*rows,0);
        shared_.dirty.assign(rows,0);
    }
    row_.resize(width);
    static_assert(sizeof(CellType)==1);
    for(int r=0;r<rows;r++){
        const size_t first=grid.index(0,r);
        // a packed cell without a direction is just its type
        std::memcpy(row_.data(),grid.types()+first,width);
        for(auto eye=std::find(row_.begin(),row_.end(),packCell(CellType::eye));eye!=row_.end();
                eye=std::find(eye+1,row_.end(),packCell(CellType::eye))){
            const size_t i=first+(eye-row_.begin());
            if(grid.owner(i)==kNoOwner)
                continue;
            const Organism& org=world_->organismById(grid.owner(i));
            const BodyCell& cell=org.anatomy.cells()[grid.cellIndex(i)];
            *eye=packCell(CellType::eye,combine(org.rotation,cell.direction));
        }
        uint8_t* const kept=&shared_.cells[r*width];
        if(resized||std::memcmp(kept,row_.data(),width)!=0){
            std::memcpy(kept,row_.data(),width);
            shared_.dirty[r]=1;
        }
    }
    FrameInfo& info=shared_.info;
    info.ticks=world_->ticks();
    info.population=world_->population();
    info.species=world_->species().living();
    info.largest=world_->largestOrganism();
    info.resets=world_->resets();
    info.mutability=world_->averageMutability();
    info.ticks_per_second=paused_?0:measured_rate_;
    info.rate=rate_;
    info.paused=paused_;
    info.error=error_;
    fresh_=true;
}

void Runner::fail(const char* why){
    error_=why;
    paused_=true;
    steps_=0;
}

void Runner::loop(){
    std::deque<std::function<void()>> batch;
    auto measured_from=Clock::now();
    int measured_ticks=0;
    while(true){
        // ticking with no reason to pause between ticks
        const bool unlimited=steps_>0||(!paused_&&rate_<=0);
        if(attention_.load(std::memory_order_acquire)||!unlimited){
            std::unique_lock lock(mutex_);
            // sleep while there is nothing to do
            if(!attention_&&steps_==0){
                const auto woken=[this]{return attention_.load();};
                if(paused_)
                    wake_.wait(lock,woken);
                else if(rate_>0)
                    wake_.wait_until(lock,next_tick_,woken);
            }
            attention_=false;
            if(stop_)
                break;
            batch.swap(requests_);
            if(!batch.empty()){
                // loading or resetting can be slow, so viewers are not kept waiting
                lock.unlock();
                for(const auto& request:batch){
                    try{
                        request();
                    }
                    catch(const std::exception& error){
                        fail(error.what());
                    }
                }
                batch.clear();
                lock.lock();
            }
            if(frame_wanted_){
                publish();
                frame_wanted_=false;
            }
            if(requests_.empty()&&steps_==0&&waits_done_!=waits_asked_){
                // so a frame asked for before the wait shows the finished steps
                publish();
                waits_done_=waits_asked_;
                done_.notify_all();
            }
        }

        const auto now=Clock::now();
        bool due=false;
        if(steps_>0){
            steps_--;
            due=true;
            // the last step must reach the wait check above, even while paused
            if(steps_==0)
                attention_=true;
        }
        else if(!paused_){
            if(rate_<=0)
                due=true;
            else if(now>=next_tick_){
                due=true;
                next_tick_+=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1/rate_));
                if(now-next_tick_>kMaxLag)
                    next_tick_=now;
            }
        }
        if(due){
            try{
                world_->tick();
                measured_ticks++;
            }
            catch(const std::exception& error){
                fail(error.what());
            }
        }
        if(paused_){
            measured_from=now;
            measured_ticks=0;
            measured_rate_=0;
        }
        else if(now-measured_from>=kMeasureEvery){
            measured_rate_=measured_ticks/std::chrono::duration<double>(now-measured_from).count();
            measured_from=now;
            measured_ticks=0;
        }
    }
    // let anyone still waiting go
    const std::lock_guard lock(mutex_);
    waits_done_=waits_asked_;
    done_.notify_all();
}

}
