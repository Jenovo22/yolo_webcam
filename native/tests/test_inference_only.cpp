#include "../daemon/http_server.hpp"
#include <simpleocv.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
template<class Predicate> void await(Predicate predicate, const char* message) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(12);
    while (!predicate()) {
        if (std::chrono::steady_clock::now() >= deadline) throw std::runtime_error(message);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
std::string make_state(const std::filesystem::path& directory, const std::string& model) {
    std::filesystem::create_directories(directory);
    const std::string config = "{\"version\":1,\"configured\":true,\"settings\":{\"source_kind\":\"camera\",\"source\":\"/dev/video0\",\"model_path\":\"" + model + "\",\"confidence\":0.3,\"image_size\":320,\"width\":320,\"height\":240,\"fps\":60,\"inference_fps\":5,\"jpeg_quality\":75,\"loop_video\":false,\"inference_threads\":1,\"detection_mode\":\"manual\"}}";
    std::ofstream(directory / "config.json") << config;
    return directory.string();
}
lc::HttpRequest get(const std::string& path) { lc::HttpRequest r; r.method="GET"; r.path=path; return r; }
void test_profile(const std::string& root, const std::filesystem::path& directory) {
    const std::string model=(std::filesystem::path(root)/"models/best_map_ncnn_320").string();
    lc::SharedState state;
    make_state(directory,model);
    // The minimal launch profile supplies defaults; explicit saved modes win.
    std::ifstream saved(directory/"config.json");
    std::string config{std::istreambuf_iterator<char>(saved),std::istreambuf_iterator<char>()};
    const auto mode=config.find("\"detection_mode\":\"manual\"");
    config.replace(mode,std::string("\"detection_mode\":\"manual\"").size(),
                   "\"detection_mode\":\"continuous\",\"stream_mode\":\"inference\"");
    std::ofstream(directory/"config.json")<<config;
    lc::RuntimeController runtime(state,root,directory.string(),"127.0.0.1","","",model,true,1,true);
    std::string error;
    require(runtime.initialize(error),error.c_str());
    require(runtime.settings().detection_mode=="continuous","minimal page respects saved continuous mode");
    const auto html=runtime.handle(get("/")).body;
    require(html.find("inference-video")!=std::string::npos,"minimal video root");
    require(html.find("fetch(")==std::string::npos && html.find("EventSource")==std::string::npos && html.find("/static/")==std::string::npos,"minimal page must not poll status or load dashboard assets");
    require(runtime.handle(get("/control")).body.find("id=\"configuration\"")!=std::string::npos,"control dashboard remains available");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_inferred>=3;},"autonomous inference without browser");
    {
        std::lock_guard<std::mutex> lock(state.mu);
        require(state.jpeg.empty() && state.jpeg_encodes==0 && state.frames_published==0 && state.frame_seq==0,"capture must not publish or encode unanalysed video");
    }
    state.mjpeg_clients.store(1);
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_published>=3;},"publish analysed output with subscriber");
    std::vector<uint8_t> jpeg; uint64_t sequence=0;
    {
        std::lock_guard<std::mutex> lock(state.mu);
        require(state.frame_seq==state.inference_frame_seq && state.frame_seq>0,"stream sequence belongs to completed inference");
        require(state.frames_captured>state.frames_published,"capture must not push raw preview frames");
        require(state.jpeg_encodes==state.frames_published,"one JPEG encode per published inference");
        require(state.stream_captured_at==state.inference_captured_at,"stream and detection timestamps identify the same snapshot");
        jpeg=state.jpeg; sequence=state.frame_seq;
    }
    const cv::Mat image=cv::imdecode(jpeg,cv::IMREAD_COLOR);
    require(!image.empty() && image.cols==320 && image.rows==240,"analysed JPEG dimensions");
    const bool expected_pulse=((sequence-1)%2)==1;
    const int center=image.data[(120*320+160)*3];
    require(expected_pulse ? center>150 : center<80,"JPEG pixels must match selected inference sequence");
    lc::HttpRequest request;request.method="POST";request.path="/configure";request.peer_ip="127.0.0.1";
    request.headers["content-type"]="application/json";request.headers["x-setup-token"]=runtime.setup_token();

    state.mjpeg_clients.store(0);
    // A frame already being encoded may finish after disconnect; settle and ensure
    // subsequent autonomous inference does not encode any further images.
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.jpeg.empty();},"drop output after subscriber leaves");
    uint64_t encodes, inferred;
    {std::lock_guard<std::mutex> lock(state.mu);encodes=state.jpeg_encodes;inferred=state.frames_inferred;}
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_inferred>=inferred+3;},"inference continues after subscriber leaves");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.jpeg_encodes==encodes,"no JPEG encoding without subscribers");}
    runtime.stop();
}
// Switching modes must work even when the daemon started with --inference-only.
void test_manual_mode_switch(const std::string& root,const std::filesystem::path& directory) {
    const std::string model=(std::filesystem::path(root)/"models/yolofastestv2_knife_pistol_352_candidate_epoch60").string();
    lc::SharedState state;
    lc::RuntimeController runtime(state,root,make_state(directory,model),"127.0.0.1","","",model,true,0,true);
    std::string error;require(runtime.initialize(error),error.c_str());
    require(runtime.settings().detection_mode=="manual","minimal launch preserves explicit manual mode on restart");
    require(runtime.handle(get("/")).body.find("id=\"detect-now\"")!=std::string::npos,
            "manual root exposes capture controls even with minimal launch flag");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_captured>=3;},"manual camera captures");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.frames_inferred==0,"manual mode has no autonomous inference");}
    lc::HttpRequest request;request.method="POST";request.peer_ip="127.0.0.1";
    request.headers["content-type"]="application/json";request.headers["x-setup-token"]=runtime.setup_token();
    request.path="/detect";request.body="{}";
    require(runtime.handle(request).status==202,"manual single capture accepted");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.manual_state=="completed";},"manual result completes");
    std::string first_id;
    {std::lock_guard<std::mutex> lock(state.mu);first_id=state.manual_id;require(!state.manual_result_jpeg.empty(),"single capture produces result JPEG");}
    auto result=get("/detection-result.jpg");result.query="id="+first_id;
    require(runtime.handle(result).status==200,"manual result downloadable by current capture ID");
    uint64_t captured;
    {std::lock_guard<std::mutex> lock(state.mu);captured=state.frames_captured;}
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_captured>captured+5;},"preview continues after single capture");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.manual_id==first_id && !state.manual_busy && state.frames_inferred==0,"manual result remains fixed without extra inference");}
    request.path="/configure";request.body="{\"detection_mode\":\"continuous\",\"stream_mode\":\"continuous\",\"draw_boxes\":true,\"video_delay_ms\":100}";
    require(runtime.handle(request).status==200,"minimal launch allows tracked continuous mode");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_inferred>=2;},"continuous inference starts after manual mode");
    request.path="/configure";request.body="{\"detection_mode\":\"manual\"}";
    require(runtime.handle(request).status==200,"minimal launch allows returning to manual mode");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_captured>=3;},"manual camera resumes");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.frames_inferred==0 && state.manual_state=="idle","return to manual stops inference and clears previous result");}
    request.path="/detect";request.body="{}";
    require(runtime.handle(request).status==202,"manual capture works after continuous worker stops");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.manual_state=="completed";},"second manual result completes");
    runtime.stop();
}
void test_default(const std::string& root,const std::filesystem::path& directory) {
    const std::string model=(std::filesystem::path(root)/"models/best_map_ncnn_320").string();
    lc::SharedState state;
    lc::RuntimeController runtime(state,root,make_state(directory,model),"127.0.0.1","","",model,true,0);
    std::string error;require(runtime.initialize(error),error.c_str());
    require(runtime.settings().detection_mode=="manual","normal launch preserves manual setting");
    require(runtime.handle(get("/")).body.find("id=\"configuration\"")!=std::string::npos,"normal launch preserves dashboard");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_captured>2;},"default capture runs");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.frames_inferred==0,"default manual does not auto-infer");}
    runtime.stop();
}
void test_clean_bringup_defaults(const std::string& root,const std::filesystem::path& directory) {
    lc::SharedState state;
    lc::RuntimeController runtime(state,root,directory.string(),"127.0.0.1","","","",true,0,false);
    std::string error;require(runtime.initialize(error),error.c_str());
    require(!runtime.configured(),"clean state remains at bring-up until the operator configures it");
    require(runtime.settings().model_path=="models/best_map_ncnn_320x256","fresh bring-up selects the custom rectangular weights");
    require(runtime.settings().image_size==320,"rectangular weights retain the manifest input_size");
    require(runtime.settings().output_fps==15 && runtime.settings().video_delay_ms==1500,"fresh tracking defaults throttle output and retain temporal context");
    require(runtime.handle(get("/control")).body.find("value=\"yolofastestv2_epoch60\"")!=std::string::npos,
            "new epoch60 weights are selectable before configuration");
    const auto queue_script=runtime.handle(get("/static/mutation_queue.js"));
    require(queue_script.status==200 && queue_script.body.find("ConfigMutationQueue")!=std::string::npos,
            "native server serves the mutation queue required for configuration saves");
#ifdef LC_TARGET_RPI4_ARM64
    require(runtime.settings().inference_threads==4,"fresh Raspberry Pi 4 configuration uses all four cores");
    require(runtime.handle(get("/control")).body.find("name=\"inference_threads\" type=\"number\" min=\"1\" max=\"64\" value=\"4\"")!=std::string::npos,
            "Raspberry Pi 4 dashboard default matches runtime default");
#else
    require(runtime.settings().inference_threads==1,"host fresh configuration keeps conservative one-thread default");
#endif
    runtime.stop();
}
void test_model_capabilities(const std::string& root,const std::filesystem::path& directory) {
    const auto models=std::filesystem::path(root)/"models";
    const std::string fast=(models/"yolofastestv2_coco_352").string();
    const std::string original=(models/"best_map_ncnn_320").string();
    const auto state_dir=make_state(directory,fast);
    // The fixture intentionally retains image_size=320 for a 352 export.
    // Explicit continuous mode exercises the minimal page capability warning.
    std::ifstream saved(directory/"config.json");
    std::string config{std::istreambuf_iterator<char>(saved),std::istreambuf_iterator<char>()};
    const auto mode=config.find("\"detection_mode\":\"manual\"");
    config.replace(mode,std::string("\"detection_mode\":\"manual\"").size(),"\"detection_mode\":\"continuous\"");
    std::ofstream(directory/"config.json")<<config;
    lc::SharedState state;
    lc::RuntimeController runtime(state,root,state_dir,"127.0.0.1","","",original,true,0,true);
    std::string error;require(runtime.initialize(error),error.c_str());
    require(runtime.settings().image_size==352,"startup repairs stale saved input size from selected manifest352");
    const auto html=runtime.handle(get("/")).body;
    require(html.find("no detecta pistolas")!=std::string::npos,"minimal page warns about missing pistol capability");
    const auto document=runtime.handle(get("/documents/yolofastestv2"));
    require(document.status==200 && document.content_type=="text/plain; charset=utf-8" &&
            document.body.find("YOLO-FastestV2")!=std::string::npos,"fixed YOLO-FastestV2 documentation route");
    require(runtime.handle(get("/documents/../.runtime/config.json")).status==404,"documentation cannot read arbitrary paths");
    auto query=get("/documents/yolofastestv2");query.query="file=.runtime/config.json";
    require(runtime.handle(query).status==404,"documentation route rejects file queries");
    require(runtime.handle(get("/project")).body.find("/documents/yolofastestv2")!=std::string::npos,"Project links detector guide");

    const auto status=runtime.handle(get("/status")).body;
    require(status.find("\"architecture\":\"yolofastestv2\"")!=std::string::npos &&
            status.find("\"missing_targets\":[\"pistol\"]")!=std::string::npos &&
            status.find("\"weight_storage\":\"fp16\"")!=std::string::npos,"status exposes truthful architecture and capabilities");
    require(runtime.handle(get("/control")).body.find("max=\"2048\"")!=std::string::npos,"control does not pin model selection to320");
    lc::HttpRequest request;request.method="POST";request.path="/configure";request.peer_ip="127.0.0.1";
    request.headers["content-type"]="application/json";request.headers["x-setup-token"]=runtime.setup_token();
    request.body="{\"model_path\":\""+fast+"\",\"image_size\":320}";
    require(runtime.handle(request).status==200,"stale model size is normalized when saving");
    require(runtime.settings().image_size==352,"saved size follows manifest352");
    request.path="/factory-reset";request.body="{\"confirm\":\"RESET\"}";
    require(runtime.handle(request).status==200,"factory reset still operates after architecture switch");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.model_warning.empty(),"reset restores default model capabilities");}
    runtime.stop();
    lc::SharedState fresh_state;
    lc::RuntimeController fresh(fresh_state,root,(directory/"fresh").string(),"127.0.0.1","","",fast,true,0,true);
    require(fresh.initialize(error),error.c_str());
    require(fresh.settings().image_size==352,"new bring-up defaults match selected model352");
}
void test_multithread_and_models(const std::string& root,const std::filesystem::path& directory) {
    const auto models=std::filesystem::path(root)/"models";
    const std::string model320=(models/"best_map_ncnn_320").string();
    const std::string model640=(models/"best_map_ncnn_640").string();
    lc::SharedState state;
    lc::RuntimeController runtime(state,root,make_state(directory,model320),"127.0.0.1","","",model320,true,0,false);
    std::string error;require(runtime.initialize(error),error.c_str());

    lc::HttpRequest request;request.method="POST";request.path="/configure";request.peer_ip="127.0.0.1";
    request.headers["content-type"]="application/json";request.headers["x-setup-token"]=runtime.setup_token();

    request.body="{\"inference_threads\":4}";
    require(runtime.handle(request).status==200,"POST /configure accepts inference_threads=4");
    require(runtime.settings().inference_threads==4,"persists inference_threads=4");

    request.body="{\"inference_threads\":0}";
    require(runtime.handle(request).status==422,"POST /configure rejects inference_threads=0");

    request.body="{\"inference_threads\":65}";
    require(runtime.handle(request).status==422,"POST /configure rejects inference_threads=65");

    request.body="{\"model_path\":\""+model640+"\",\"image_size\":640}";
    require(runtime.handle(request).status==200,"POST /configure accepts best_map_ncnn_640 with image_size=640");
    require(runtime.settings().image_size==640,"persists image_size=640");

    request.body="{\"model_path\":\""+model640+"\",\"image_size\":320}";
    require(runtime.handle(request).status==200,"POST /configure normalizes mismatched image_size=320 for 640 model");
    require(runtime.settings().image_size==640,"stale size cannot override manifest640");

    const std::string epoch60=(models/"yolofastestv2_knife_pistol_352_candidate_epoch60").string();
    request.body="{\"model_path\":\""+epoch60+"\",\"image_size\":0}";
    require(runtime.handle(request).status==200,"epoch60 switch repairs zero size from a stale form");
    require(runtime.settings().image_size==352 && runtime.settings().inference_threads==4,
            "epoch60 uses manifest352 and preserves four threads");
    request.body="{\"model_path\":\""+model320+"\"}";
    require(runtime.handle(request).status==200,"model switch works without explicitly sending size");
    require(runtime.settings().image_size==320,"return to320 normalizes the inherited352 size");
    request.body="{\"model_path\":\"models/does-not-exist\",\"image_size\":352}";
    require(runtime.handle(request).status==422,"missing weights still reject clearly");
    require(runtime.settings().model_path==model320,"failed model validation preserves working configuration");

    runtime.stop();
}
// Confidence zero intentionally forces a positive detector path on synthetic pixels.
// This is a pipeline regression, never evidence of precision on real objects.
void test_stream_controls_positive(const std::string& root,const std::filesystem::path& directory) {
    const std::string model=(std::filesystem::path(root)/"models/best_map_ncnn_320").string();
    make_state(directory,model);
    std::ifstream input(directory/"config.json");
    std::string config{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
    auto pos=config.find("\"confidence\":0.3");
    config.replace(pos,std::string("\"confidence\":0.3").size(),"\"confidence\":0");
    pos=config.find("\"detection_mode\":\"manual\"");
    config.replace(pos,std::string("\"detection_mode\":\"manual\"").size(),"\"detection_mode\":\"continuous\"");
    pos=config.rfind("}}");config.insert(pos,",\"stream_mode\":\"continuous\",\"draw_boxes\":true");
    std::ofstream(directory/"config.json")<<config;
    lc::SharedState state;
    lc::RuntimeController runtime(state,root,directory.string(),"127.0.0.1","","",model,true,0,true);
    std::string error;require(runtime.initialize(error),error.c_str());
    require(runtime.settings().stream_mode=="continuous","persisted stream overrides minimal launch profile");
    state.mjpeg_clients.store(1);
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_inferred>=2 && !state.detections.empty();},"positive detections produced");
    uint64_t captured,inferred,published;
    {std::lock_guard<std::mutex> lock(state.mu);captured=state.frames_captured;inferred=state.frames_inferred;published=state.frames_published;}
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_inferred>inferred && state.frames_captured>captured+10 && state.frames_published>published+10;},"video and capture keep advancing after positive inference");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.worker_alive && state.last_error.empty(),"positive overlay leaves camera alive");require(state.frames_published>0 && state.frames_captured>state.frames_published,"delayed output publishes independently from capture and inference cadence");}
    lc::HttpRequest request;request.method="POST";request.path="/configure";request.peer_ip="127.0.0.1";
    request.headers["content-type"]="application/json";request.headers["x-setup-token"]=runtime.setup_token();
    request.body="{\"stream_mode\":\"inference\",\"draw_boxes\":false}";
    require(runtime.handle(request).status==200,"stream mode and draw boxes configurable");
    require(!runtime.settings().draw_boxes && runtime.settings().stream_mode=="inference","settings applied");
    require(runtime.settings().confidence==0,"partial update preserves existing detector configuration");
    await([&]{std::lock_guard<std::mutex> lock(state.mu);return state.frames_published>=2;},"inference-only output publishes with boxes hidden");
    {std::lock_guard<std::mutex> lock(state.mu);require(state.frame_seq==state.inference_frame_seq,"analysed-only stream belongs to inference frame");require(!state.detections.empty(),"hidden boxes preserve detections and alerts");}
    request.body="{\"draw_boxes\":\"false\"}";require(runtime.handle(request).status==400,"reject nonboolean draw_boxes");
    request.body="{\"stream_mode\":\"invalid\"}";require(runtime.handle(request).status==422,"reject unknown stream mode");
    runtime.stop();
    lc::SharedState restored;
    lc::RuntimeController reload(restored,root,directory.string(),"127.0.0.1","","",model,true,0,true);
    require(reload.initialize(error),error.c_str());
    require(!reload.settings().draw_boxes && reload.settings().stream_mode=="inference","stream controls survive restart");
    reload.stop();
}
void test_diagram_routes(const std::filesystem::path& root) {
    // Isolate routing/security behavior from generated artifacts and their size.
    const auto diagrams = root / "docs" / "diagrams";
    std::filesystem::create_directories(diagrams);
    for (const auto* name : {"software", "vision", "video", "optimizations", "functional", "code-graph"})
        std::ofstream(diagrams / (std::string(name) + ".html")) << "<!doctype html><title>Diagram fixture</title>";
    const auto verification = root / "docs" / "verification";
    std::filesystem::create_directories(verification);
    std::ofstream(verification / "index.html") << "<!doctype html><title>Verification fixture</title>";
    std::ofstream(root / "docs" / "functional_catalog.md") << "Function catalog fixture";
    std::ofstream(root / "docs" / "dashboard_metrics.md") << "Metric provenance fixture";
    lc::SharedState state;
    lc::RuntimeController runtime(state, root.string(), (root / "state").string(),
                                  "127.0.0.1", "", "", "", true);
    for (const auto* name : {"software", "vision", "video", "optimizations", "functional", "code-graph"}) {
        const auto response = runtime.handle(get("/diagrams/" + std::string(name) + ".html"));
        require(response.status == 200 && response.content_type == "text/html; charset=utf-8" &&
                response.body.find("Diagram fixture") != std::string::npos,
                "allowlisted diagrams are served as standalone HTML");
    }
    const auto matrix = runtime.handle(get("/verification.html"));
    require(matrix.status == 200 && matrix.content_type == "text/html; charset=utf-8" &&
            matrix.body.find("Verification fixture") != std::string::npos,
            "fixed visual verification matrix is served as HTML");
    auto matrix_query = get("/verification.html");
    matrix_query.query = "file=../state/config.json";
    require(runtime.handle(matrix_query).status == 404, "matrix queries are rejected");
    require(runtime.handle(get("/verification/../state/config.json")).status == 404,
            "matrix does not create an arbitrary path route");
    for (const auto* key : {"functions", "metrics"}) {
        const auto doc = runtime.handle(get("/documents/" + std::string(key)));
        require(doc.status == 200 && doc.content_type == "text/plain; charset=utf-8",
                "catalog and metric documents have fixed routes");
        auto doc_query = get("/documents/" + std::string(key));
        doc_query.query = "file=../state/config.json";
        require(runtime.handle(doc_query).status == 404, "new document queries are rejected");
    }
    auto query = get("/diagrams/software.html");
    query.query = "file=../state/config.json";
    require(runtime.handle(query).status == 404, "diagram queries are rejected");
    require(runtime.handle(get("/diagrams/../user_manual.md")).status == 404,
            "diagram traversal is rejected");
    require(runtime.handle(get("/diagrams/unknown.html")).status == 404,
            "only known generated diagrams are served");
    std::ofstream(root / "outside.html") << "private";
    std::filesystem::remove(diagrams / "software.html");
    std::filesystem::create_symlink(root / "outside.html", diagrams / "software.html");
    require(runtime.handle(get("/diagrams/software.html")).status == 404,
            "allowlisted filename cannot escape via symlink");
    std::filesystem::remove(verification / "index.html");
    std::filesystem::create_symlink(root / "outside.html", verification / "index.html");
    require(runtime.handle(get("/verification.html")).status == 404,
            "matrix filename cannot escape via symlink");
    const auto project = runtime.handle(get("/project")).body;
    for (const auto* path : {"/diagrams/video.html", "/diagrams/functional.html", "/diagrams/code-graph.html",
                             "/verification.html", "/documents/functions", "/documents/metrics"})
        require(project.find(path) != std::string::npos, "project page links documentation tools");
}
void test_setup_and_boxes(const std::string& root,const std::filesystem::path& directory) {
    lc::SharedState state;
    lc::RuntimeController runtime(state,root,directory.string(),"127.0.0.1","","","",true,0,true);
    std::string error;require(runtime.initialize(error),error.c_str());
    require(runtime.handle(get("/")).body.find("/control")!=std::string::npos,"bring-up exposes configuration link");
    std::vector<uint8_t> bgr(160*120*3,24),rgb,jpeg;
    lc::annotate_bgr(bgr,160,120,{{0,"knife",0.9f,20,20,80,80}});
    require(lc::encode_bgr_jpeg(bgr.data(),160,120,85,rgb,jpeg),"encode annotated frame");
    const cv::Mat decoded=cv::imdecode(jpeg,cv::IMREAD_COLOR);
    const uint8_t* edge=decoded.data+(40*160+20)*3;
    require(edge[2]>120 && edge[1]>80,"bounding box remains visible in encoded result");
}
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    char pattern[]="/tmp/linux-cam-inference-only-XXXXXX";
    const char* directory=::mkdtemp(pattern);
    if(!directory)return 2;
    try {
        const std::string root=std::filesystem::absolute(argv[1]).string();
        test_diagram_routes(std::filesystem::path(directory)/"diagram-root");
        test_stream_controls_positive(root,std::filesystem::path(directory)/"stream-controls");
        test_profile(root,std::filesystem::path(directory)/"profile");
        test_manual_mode_switch(root,std::filesystem::path(directory)/"manual-switch");
        test_default(root,std::filesystem::path(directory)/"default");
        test_clean_bringup_defaults(root,std::filesystem::path(directory)/"clean-defaults");
        test_setup_and_boxes(root,std::filesystem::path(directory)/"setup");
        test_model_capabilities(root,std::filesystem::path(directory)/"capabilities");
        test_multithread_and_models(root,std::filesystem::path(directory)/"multithread");
        std::filesystem::remove_all(directory);
        std::cout<<"inference-only profile passed\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';std::filesystem::remove_all(directory);return 1;
    }
}
