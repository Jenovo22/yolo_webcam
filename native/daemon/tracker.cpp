#include "tracker.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lc {
namespace {
float cx(const Detection& d) { return (d.x1 + d.x2) * .5f; }
float cy(const Detection& d) { return (d.y1 + d.y2) * .5f; }
float bw(const Detection& d) { return std::max(1.f, d.x2 - d.x1); }
float bh(const Detection& d) { return std::max(1.f, d.y2 - d.y1); }
double dt(BoxTracker::Clock::time_point a, BoxTracker::Clock::time_point b) {
    return std::chrono::duration<double>(a - b).count();
}
float iou(const Detection& a, const Detection& b) {
    const float area = std::max(0.f, std::min(a.x2, b.x2) - std::max(a.x1, b.x1)) *
                       std::max(0.f, std::min(a.y2, b.y2) - std::max(a.y1, b.y1));
    return area / std::max(1.f, bw(a) * bh(a) + bw(b) * bh(b) - area);
}
bool valid(const Detection& d) {
    return std::isfinite(d.x1) && std::isfinite(d.y1) && std::isfinite(d.x2) &&
           std::isfinite(d.y2) && std::isfinite(d.confidence) && d.x2 > d.x1 && d.y2 > d.y1;
}
}  // namespace

void BoxTracker::configure(int hits, int age) {
    confirmation_hits_ = std::clamp(hits, 1, 5);
    max_age_ms_ = std::clamp(age, 200, 3000);
    reset();
}

void BoxTracker::reset() {
    tracks_.clear();
    history_.clear();
    next_id_ = 1;
    last_sequence_ = 0;
}

Detection BoxTracker::predict(const Track& t, uint64_t seq, Clock::time_point at,
                              int width, int height) {
    Detection d = t.box;
    // Motion uses capture time, not inference completion or browser arrival time.
    const float elapsed = static_cast<float>(std::max(0., dt(at, t.state_time)));
    d.x1 += t.vx * elapsed;
    d.x2 += t.vx * elapsed;
    d.y1 += t.vy * elapsed;
    d.y2 += t.vy * elapsed;
    d.x1 = std::clamp(d.x1, 0.f, static_cast<float>(std::max(0, width - 1)));
    d.x2 = std::clamp(d.x2, 0.f, static_cast<float>(width));
    d.y1 = std::clamp(d.y1, 0.f, static_cast<float>(std::max(0, height - 1)));
    d.y2 = std::clamp(d.y2, 0.f, static_cast<float>(height));
    d.track_id = t.id;
    d.track_predicted = seq != t.sequence;
    return d;
}

void BoxTracker::update(const std::vector<Detection>& detections, uint64_t seq,
                        Clock::time_point at) {
    if (!seq || seq <= last_sequence_ || at.time_since_epoch().count() == 0) return;
    tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(), [&](const Track& t) {
        return dt(at, t.seen) * 1000 > max_age_ms_;
    }), tracks_.end());

    // Build compatible associations before assigning either side. Class, area
    // ratio and distance gates prevent a cheap spatial match changing identity.
    struct Pair { float cost; size_t track, det; };
    std::vector<Pair> pairs;
    const size_t count = std::min<size_t>(detections.size(), 300);
    for (size_t t = 0; t < tracks_.size(); ++t) {
        const auto pred = predict(tracks_[t], seq, at, std::numeric_limits<int>::max(),
                                  std::numeric_limits<int>::max());
        for (size_t d = 0; d < count; ++d) {
            const auto& box = detections[d];
            if (!valid(box) || box.class_id != pred.class_id || box.label != pred.label) continue;
            const float ratio = bw(box) * bh(box) / (bw(pred) * bh(pred));
            if (ratio < .25f || ratio > 4.f) continue;
            const float distance = std::hypot(cx(box) - cx(pred), cy(box) - cy(pred));
            const float gate = std::max(18.f, .8f * std::hypot(bw(pred), bh(pred)));
            const float overlap = iou(pred, box);
            if (distance > gate || (overlap < .02f && distance > gate * .6f)) continue;
            pairs.push_back({.65f * (1 - overlap) + .25f * distance / gate +
                             .1f * std::abs(std::log(ratio)), t, d});
        }
    }
    // Greedy global cost ordering gives each detection and track at most one
    // partner. This bounded box-only association performs no image feature work.
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) {
        return a.cost < b.cost;
    });
    std::vector<bool> used_track(tracks_.size(), false), used_det(count, false);
    for (const auto& p : pairs) {
        if (used_track[p.track] || used_det[p.det]) continue;
        auto& t = tracks_[p.track];
        const auto& measured = detections[p.det];
        const float elapsed = static_cast<float>(dt(at, t.seen));
        if (elapsed > .001f) {
            const float limit = std::max(80.f, std::hypot(bw(measured), bh(measured)) * 3.f);
            const float vx = std::clamp((cx(measured) - cx(t.box)) / elapsed, -limit, limit);
            const float vy = std::clamp((cy(measured) - cy(t.box)) / elapsed, -limit, limit);
            t.vx = t.hits > 1 ? .6f * t.vx + .4f * vx : vx;
            t.vy = t.hits > 1 ? .6f * t.vy + .4f * vy : vy;
        }
        const auto predicted = predict(t, seq, at, std::numeric_limits<int>::max(),
                                        std::numeric_limits<int>::max());
        t.box = measured;
        // Blend geometry only; confidence and class remain the latest measured
        // detector values. This filter never rewrites the raw result/alert list.
        const float a = .7f;
        t.box.x1 = a * measured.x1 + (1 - a) * predicted.x1;
        t.box.y1 = a * measured.y1 + (1 - a) * predicted.y1;
        t.box.x2 = a * measured.x2 + (1 - a) * predicted.x2;
        t.box.y2 = a * measured.y2 + (1 - a) * predicted.y2;
        t.sequence = seq;
        t.seen = t.state_time = at;
        t.hits++;
        t.confirmed = t.confirmed || t.hits >= confirmation_hits_;
        used_track[p.track] = true;
        used_det[p.det] = true;
    }
    // Tentative tracks need consecutive matches. Confirmed tracks instead
    // survive brief misses until their capture-time lifetime expires.
    for (size_t t = 0; t < tracks_.size(); ++t)
        if (!used_track[t] && !tracks_[t].confirmed) tracks_[t].hits = 0;
    for (size_t d = 0; d < count && tracks_.size() < 64; ++d) {
        if (used_det[d] || !valid(detections[d])) continue;
        Track t;
        t.box = detections[d];
        t.id = next_id_++;
        t.sequence = seq;
        t.seen = t.state_time = at;
        t.confirmed = confirmation_hits_ == 1;
        tracks_.push_back(t);
    }
    last_sequence_ = seq;
    history_.push_back({at, tracks_});
    // History describes detector source frames for the delayed video consumer;
    // it is bounded independently of the camera's JPEG/BGR frame buffer.
    while (history_.size() > 512 ||
           (!history_.empty() && dt(at, history_.front().time) > 6.))
        history_.pop_front();
}

std::vector<Detection> BoxTracker::boxes_at(uint64_t seq, Clock::time_point at,
                                           int width, int height) const {
    std::vector<Detection> out;
    if (width <= 0 || height <= 0) return out;
    // Use only a snapshot at/before this captured frame, never a future position.
    const Snapshot* selected = nullptr;
    for (auto i = history_.rbegin(); i != history_.rend(); ++i) {
        if (i->time <= at) { selected = &*i; break; }
    }
    if (!selected) return out;
    for (const auto& t : selected->tracks) {
        const double age = dt(at, t.seen) * 1000;
        if (!t.confirmed || age < 0 || age > max_age_ms_ || t.sequence > seq) continue;
        auto box = predict(t, seq, at, width, height);
        if (bw(box) >= 2 && bh(box) >= 2 && box.x2 > box.x1 && box.y2 > box.y1)
            out.push_back(box);
    }
    return out;
}

size_t BoxTracker::active_count(Clock::time_point at) const {
    return std::count_if(tracks_.begin(), tracks_.end(), [&](const Track& t) {
        return t.confirmed && dt(at, t.seen) >= 0 && dt(at, t.seen) * 1000 <= max_age_ms_;
    });
}
}  // namespace lc
