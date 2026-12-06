// YOLO-FastestV2 head decoding adapted from Q-engineering's BSD-3-Clause
// implementation (copyright 2022 Q-engineering), commit
// 18ffe3ad70ad45918722ec4ef9538ddb09f8e134. See native/THIRD_PARTY.md.
#include "detector.hpp"

#include <algorithm>
#include <cmath>
#include <chrono>

namespace lc {
namespace {
float overlap(const Detection& a, const Detection& b) {
    const float intersection = std::max(0.f, std::min(a.x2,b.x2)-std::max(a.x1,b.x1)) *
                               std::max(0.f, std::min(a.y2,b.y2)-std::max(a.y1,b.y1));
    const float total=(a.x2-a.x1)*(a.y2-a.y1)+(b.x2-b.x1)*(b.y2-b.y1)-intersection;
    return total>0 ? intersection/total : 0;
}
int domain_index(const std::string& label) { return label == "knife" ? 0 : label == "pistol" ? 1 : -1; }
}

bool decode_yolofastestv2(const std::vector<ncnn::Mat>& heads, const ModelManifest& m,
                         int source_width, int source_height, float confidence,
                         std::vector<Detection>& detections, std::string& error,
                         InferenceDiagnostics* diagnostics) {
    detections.clear();
    error.clear();
    if (diagnostics) *diagnostics = InferenceDiagnostics{};
    if (heads.size()!=2 || m.anchors.size()!=12 || m.strides.size()!=2 || m.names.empty() ||
        m.input_width<=0 || m.input_height<=0 || source_width<=0 || source_height<=0 ||
        !std::isfinite(confidence) || confidence<0 || confidence>1 ||
        !std::isfinite(m.nms_iou) || m.nms_iou<=0 || m.nms_iou>1) {
        error="Invalid YOLO-FastestV2 decoder parameters"; return false;
    }
    for (const float anchor : m.anchors) {
        if (!std::isfinite(anchor) || anchor<=0) { error="Invalid YOLO-FastestV2 anchor"; return false; }
    }
    const float scale_w=static_cast<float>(source_width)/m.input_width;
    const float scale_h=static_cast<float>(source_height)/m.input_height;
    std::vector<Detection> candidates;
    for (size_t head_index=0; head_index<2; ++head_index) {
        const auto& head=heads[head_index];
        const int stride=m.strides[head_index];
        if (stride<=0 || m.input_width%stride || m.input_height%stride || head.empty() ||
            head.dims!=3 || head.elempack!=1 || head.elembits()!=32 ||
            head.c!=m.input_height/stride || head.h!=m.input_width/stride ||
            head.w!=15+static_cast<int>(m.names.size())) {
            error="Unexpected YOLO-FastestV2 head layout (expected gridH, gridW, 15+classes)";
            return false;
        }
        if (diagnostics) diagnostics->anchors += head.c*head.h*3;
        for (int y=0; y<head.c; ++y) {
            const float* row=head.channel(y);
            for (int x=0; x<head.h; ++x, row+=head.w) {
                for (int value=0; value<head.w; ++value) {
                    if (!std::isfinite(row[value]) || row[value]<-0.001f || row[value]>1.001f) {
                        error="Non-finite or invalid YOLO-FastestV2 probability output";
                        detections.clear(); return false;
                    }
                }
                const int category=static_cast<int>(std::max_element(row+15,row+head.w)-(row+15));
                const int target=domain_index(m.names[category]);
                for (int anchor=0; anchor<3; ++anchor) {
                    const float objectness=row[12+anchor];
                    if (diagnostics) {
                        for (size_t cls=0; cls<m.names.size(); ++cls) {
                            const int domain=domain_index(m.names[cls]);
                            if (domain>=0) diagnostics->max_class_score[domain]=std::max(
                                diagnostics->max_class_score[domain],objectness*row[15+cls]);
                        }
                    }
                    const float score=objectness*row[15+category];
                    if (target<0 || score<confidence) continue;
                    if (diagnostics) ++diagnostics->anchors_above_threshold;
                    const float center_x=((row[anchor*4]*2.f-.5f)+x)*stride;
                    const float center_y=((row[anchor*4+1]*2.f-.5f)+y)*stride;
                    const float width=std::pow(row[anchor*4+2]*2.f,2.f)*m.anchors[head_index*6+anchor*2];
                    const float height=std::pow(row[anchor*4+3]*2.f,2.f)*m.anchors[head_index*6+anchor*2+1];
                    const auto clip_x=[&](float value){return std::clamp(value*scale_w,0.f,static_cast<float>(source_width));};
                    const auto clip_y=[&](float value){return std::clamp(value*scale_h,0.f,static_cast<float>(source_height));};
                    Detection box{category,m.names[category],score,clip_x(center_x-width*.5f),clip_y(center_y-height*.5f),
                                  clip_x(center_x+width*.5f),clip_y(center_y+height*.5f)};
                    if (box.x2>box.x1 && box.y2>box.y1) candidates.push_back(box);
                }
            }
        }
    }
    std::stable_sort(candidates.begin(),candidates.end(),[](const Detection& a,const Detection& b){return a.confidence>b.confidence;});
    for (const auto& box : candidates) {
        bool suppressed=false;
        for (const auto& kept : detections) {
            if (box.class_id==kept.class_id && overlap(box,kept)>m.nms_iou) { suppressed=true; break; }
        }
        if (!suppressed) detections.push_back(box);
        if (detections.size()==300) break;
    }
    return true;
}

bool Detector::infer_yolofastestv2(const uint8_t* bgr, int width, int height, float confidence,
                                  std::vector<Detection>& detections, std::string& error,
                                  InferenceDiagnostics* diagnostics) const {
    const auto preprocess_started = std::chrono::steady_clock::now();
    // These weights were trained with direct BGR resize; do not apply YOLOv8's RGB letterbox.
    ncnn::Mat input=ncnn::Mat::from_pixels_resize(bgr,ncnn::Mat::PIXEL_BGR,width,height,
                                                 manifest_.input_width,manifest_.input_height,&blob_pool_);
    if (input.empty()) { error="Failed to resize YOLO-FastestV2 input"; return false; }
    const float normalize[3]={1.f/255,1.f/255,1.f/255};
    input.substract_mean_normalize(nullptr,normalize);
    const auto network_started = std::chrono::steady_clock::now();
    if (diagnostics) diagnostics->preprocess_ms = std::chrono::duration<double, std::milli>(network_started-preprocess_started).count();
    auto extractor=net_.create_extractor();
    if (extractor.input(manifest_.input_blob.c_str(),input)!=0) {
        error="YOLO-FastestV2 input blob not found"; return false;
    }
    std::vector<ncnn::Mat> heads(2);
    for (size_t i=0;i<heads.size();++i) {
        if (extractor.extract(manifest_.output_blobs[i].c_str(),heads[i])!=0 || heads[i].empty()) {
            error="YOLO-FastestV2 output blob extraction failed"; return false;
        }
        if (heads[i].elempack!=1) { ncnn::Mat unpacked; ncnn::convert_packing(heads[i],unpacked,1); heads[i]=unpacked; }
        if (heads[i].elembits()==16) { ncnn::Mat cast; ncnn::cast_float16_to_float32(heads[i],cast); heads[i]=cast; }
    }
    const auto postprocess_started = std::chrono::steady_clock::now();
    const bool decoded = decode_yolofastestv2(heads,manifest_,width,height,confidence,detections,error,diagnostics);
    if (diagnostics) {
        diagnostics->preprocess_ms = std::chrono::duration<double, std::milli>(network_started-preprocess_started).count();
        diagnostics->network_ms = std::chrono::duration<double, std::milli>(postprocess_started-network_started).count();
        diagnostics->postprocess_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-postprocess_started).count();
    }
    return decoded;
}
} // namespace lc
