#include "../daemon/tracker.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
lc::Detection box(float x, const char* label="knife") {
    lc::Detection d; d.class_id=0; d.label=label; d.confidence=.85f;
    d.x1=x; d.y1=20; d.x2=x+40; d.y2=60; return d;
}
}
int main() {
    try {
        lc::BoxTracker tracker;
        using Clock=lc::BoxTracker::Clock;
        const auto start=Clock::now();
        tracker.update({box(10)},1,start);
        require(tracker.boxes_at(1,start,320,240).empty(),"tentative box must wait for a second matching inference");
        const auto second=start+std::chrono::milliseconds(200);
        tracker.update({box(20)},2,second);
        const auto confirmed=tracker.boxes_at(2,second,320,240);
        require(confirmed.size()==1 && confirmed[0].track_id!=0,"two matching frames confirm a track");
        const auto delayed=tracker.boxes_at(1,start,320,240);
        require(delayed.empty(),"delayed source timestamp must not receive a future detection");
        const auto predicted=tracker.boxes_at(3,second+std::chrono::milliseconds(300),320,240);
        require(predicted.size()==1 && predicted[0].track_predicted,"short misses retain a predicted display box");
        tracker.update({},3,second+std::chrono::milliseconds(300));
        const auto held=tracker.boxes_at(4,second+std::chrono::milliseconds(500),320,240);
        require(held.size()==1,"a brief miss should not flicker the confirmed track out");
        const auto expired=tracker.boxes_at(5,second+std::chrono::milliseconds(1500),320,240);
        require(expired.empty(),"stale track must expire");
        std::cout<<"tracker passed\n";
        return 0;
    } catch(const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
