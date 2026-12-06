#include "tracker.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace lc {
namespace {

constexpr double kTrackLifetimeSeconds = 4.0;
constexpr double kBackfillSeconds = 0.0;
constexpr size_t kMaxTracks = 64;
constexpr float kVelocitySmoothing = 0.4f;

float center_x(const Detection& d) { return (d.x1 + d.x2) * 0.5f; }
float center_y(const Detection& d) { return (d.y1 + d.y2) * 0.5f; }
float box_width(const Detection& d) { return std::max(1.0f, d.x2 - d.x1); }
float box_height(const Detection& d) { return std::max(1.0f, d.y2 - d.y1); }

float overlap(const Detection& a, const Detection& b) {
    const float x1 = std::max(a.x1, b.x1);
    const float y1 = std::max(a.y1, b.y1);
    const float x2 = std::min(a.x2, b.x2);
    const float y2 = std::min(a.y2, b.y2);
    const float intersection = std::max(0.0f, x2 - x1) * std::max(0.0f, y2 - y1);
    const float union_area = box_width(a) * box_height(a) + box_width(b) * box_height(b) - intersection;
    return union_area > 0.0f ? intersection / union_area : 0.0f;
}

float clamp_velocity(float value, float box_size) {
    const float limit = std::max(120.0f, box_size * 8.0f);
    return std::max(-limit, std::min(limit, value));
}

double seconds_between(BoxTracker::Clock::time_point a, BoxTracker::Clock::time_point b) {
    return std::chrono::duration<double>(a - b).count();
}

}  // namespace

void BoxTracker::reset() {
    tracks_.clear();
    next_id_ = 1;
    last_update_sequence_ = 0;
}

Detection BoxTracker::predict(const Track& track, uint64_t frame_sequence,
                             Clock::time_point captured_at, int frame_width,
                             int frame_height) {
    Detection box = track.detection;
    const double dt = seconds_between(captured_at, track.captured_at);
    float cx = center_x(track.detection);
    float cy = center_y(track.detection);
    float width = box_width(track.detection);
    float height = box_height(track.detection);
    if (track.velocity_valid) {
        cx += track.velocity_x * static_cast<float>(dt);
        cy += track.velocity_y * static_cast<float>(dt);
        width = std::max(2.0f, width + track.velocity_width * static_cast<float>(dt));
        height = std::max(2.0f, height + track.velocity_height * static_cast<float>(dt));
    }

    box.x1 = cx - width * 0.5f;
    box.y1 = cy - height * 0.5f;
    box.x2 = cx + width * 0.5f;
    box.y2 = cy + height * 0.5f;
    if (frame_width > 0 && frame_height > 0) {
        box.x1 = std::max(0.0f, std::min(static_cast<float>(frame_width - 1), box.x1));
        box.y1 = std::max(0.0f, std::min(static_cast<float>(frame_height - 1), box.y1));
        box.x2 = std::max(box.x1 + 1.0f, std::min(static_cast<float>(frame_width), box.x2));
        box.y2 = std::max(box.y1 + 1.0f, std::min(static_cast<float>(frame_height), box.y2));
    }
    box.track_id = track.id;
    box.track_predicted = frame_sequence != track.frame_sequence;
    return box;
}

void BoxTracker::update(const std::vector<Detection>& detections, uint64_t frame_sequence,
                       Clock::time_point captured_at) {
    if (frame_sequence == 0 || captured_at.time_since_epoch().count() == 0 ||
        frame_sequence <= last_update_sequence_) return;

    tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(), [&](const Track& track) {
        const double age = seconds_between(captured_at, track.captured_at);
        return age > kTrackLifetimeSeconds || age < -kBackfillSeconds;
    }), tracks_.end());

    std::vector<bool> track_used(tracks_.size(), false);
    std::vector<bool> detection_used(detections.size(), false);
    std::vector<size_t> detection_order(detections.size());
    for (size_t i = 0; i < detection_order.size(); ++i) detection_order[i] = i;
    std::stable_sort(detection_order.begin(), detection_order.end(), [&](size_t a, size_t b) {
        return detections[a].confidence > detections[b].confidence;
    });

    if (detection_order.size() > kMaxTracks) detection_order.resize(kMaxTracks);
    for (size_t detection_index : detection_order) {
        const Detection& detection = detections[detection_index];
        size_t best_track = tracks_.size();
        float best_cost = std::numeric_limits<float>::max();
        for (size_t track_index = 0; track_index < tracks_.size(); ++track_index) {
            if (track_used[track_index]) continue;
            const Track& track = tracks_[track_index];
            if (track.detection.class_id != detection.class_id || track.detection.label != detection.label) continue;
            const double dt = seconds_between(captured_at, track.captured_at);
            if (dt < 0.0 || dt > kTrackLifetimeSeconds) continue;
            const Detection predicted = predict(track, frame_sequence, captured_at,
                                                std::numeric_limits<int>::max(),
                                                std::numeric_limits<int>::max());
            const float dx = center_x(predicted) - center_x(detection);
            const float dy = center_y(predicted) - center_y(detection);
            const float distance = std::sqrt(dx * dx + dy * dy);
            const float diagonal = std::sqrt(box_width(predicted) * box_width(predicted) +
                                             box_height(predicted) * box_height(predicted));
            const float speed = std::sqrt(track.velocity_x * track.velocity_x +
                                          track.velocity_y * track.velocity_y);
            const float max_distance = std::max(40.0f, diagonal * 1.5f + speed * static_cast<float>(dt) * 0.25f);
            const float iou = overlap(predicted, detection);
            if (iou < 0.01f && distance > max_distance) continue;
            const float cost = (1.0f - iou) * 0.7f + std::min(1.0f, distance / max_distance) * 0.3f;
            if (cost < best_cost) { best_cost = cost; best_track = track_index; }
        }

        if (best_track == tracks_.size()) continue;
        Track& track = tracks_[best_track];
        const double dt = seconds_between(captured_at, track.captured_at);
        if (dt > 0.001) {
            const float measured_x = (center_x(detection) - center_x(track.detection)) / static_cast<float>(dt);
            const float measured_y = (center_y(detection) - center_y(track.detection)) / static_cast<float>(dt);
            const float measured_w = (box_width(detection) - box_width(track.detection)) / static_cast<float>(dt);
            const float measured_h = (box_height(detection) - box_height(track.detection)) / static_cast<float>(dt);
            const float alpha = track.velocity_valid ? kVelocitySmoothing : 1.0f;
            track.velocity_x = clamp_velocity(track.velocity_x * (1.0f - alpha) + measured_x * alpha, box_width(detection));
            track.velocity_y = clamp_velocity(track.velocity_y * (1.0f - alpha) + measured_y * alpha, box_height(detection));
            track.velocity_width = clamp_velocity(track.velocity_width * (1.0f - alpha) + measured_w * alpha, box_width(detection));
            track.velocity_height = clamp_velocity(track.velocity_height * (1.0f - alpha) + measured_h * alpha, box_height(detection));
            track.velocity_valid = true;
        }
        track.detection = detection;
        track.detection.track_id = track.id;
        track.detection.track_predicted = false;
        track.frame_sequence = frame_sequence;
        track.captured_at = captured_at;
        track_used[best_track] = true;
        detection_used[detection_index] = true;
    }

    for (size_t i : detection_order) {
        if (detection_used[i] || tracks_.size() >= kMaxTracks) continue;
        Track track;
        track.id = next_id_++;
        track.detection = detections[i];
        track.detection.track_id = track.id;
        track.detection.track_predicted = false;
        track.frame_sequence = frame_sequence;
        track.captured_at = captured_at;
        tracks_.push_back(track);
    }
    last_update_sequence_ = frame_sequence;
}

std::vector<Detection> BoxTracker::boxes_at(uint64_t frame_sequence, Clock::time_point captured_at,
                                            int frame_width, int frame_height) const {
    std::vector<Detection> boxes;
    if (captured_at.time_since_epoch().count() == 0 || frame_width <= 0 || frame_height <= 0) return boxes;
    boxes.reserve(tracks_.size());
    for (const Track& track : tracks_) {
        const double age = seconds_between(captured_at, track.captured_at);
        if (age > kTrackLifetimeSeconds || age < -kBackfillSeconds) continue;
        Detection box = predict(track, frame_sequence, captured_at, frame_width, frame_height);
        if (box.x2 - box.x1 < 2.0f || box.y2 - box.y1 < 2.0f) continue;
        boxes.push_back(std::move(box));
    }
    return boxes;
}

size_t BoxTracker::active_count(Clock::time_point captured_at) const {
    if (captured_at.time_since_epoch().count() == 0) return 0;
    size_t count = 0;
    for (const Track& track : tracks_) {
        const double age = seconds_between(captured_at, track.captured_at);
        if (age >= -kBackfillSeconds && age <= kTrackLifetimeSeconds) ++count;
    }
    return count;
}

}  // namespace lc
