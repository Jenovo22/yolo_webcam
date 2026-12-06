#include "../daemon/detector.hpp"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
void require(bool ok,const std::string& why) {if(!ok)throw std::runtime_error(why);}
void same(const std::vector<lc::Detection>& a,const std::vector<lc::Detection>& b) {
 require(a.size()==b.size(),"reuse changed detection count");
 for(size_t i=0;i<a.size();++i)
  require(a[i].class_id==b[i].class_id && a[i].label==b[i].label &&
   a[i].confidence==b[i].confidence && a[i].x1==b[i].x1 && a[i].y1==b[i].y1 &&
   a[i].x2==b[i].x2 && a[i].y2==b[i].y2,"reuse changed detection values");
}
void exercise(const std::filesystem::path& root) {
 lc::Detector detector;
 const auto custom=(root/"models/ncnn160-fp32").string();
 const auto fastest=(root/"models/yolofastestv2_coco_352").string();
 std::string error;
 std::vector<uint8_t> frame(320*240*3,24),other(640*480*3,180);
 std::vector<lc::Detection> baseline,out;
 require(detector.load(custom,1,error),error);
 require(detector.infer_bgr(frame.data(),320,240,0,baseline,error),error);
 require(!baseline.empty(),"confidence-zero path must exercise positive boxes");
 for(int i=0;i<4;++i) {
  require(detector.infer_bgr(other.data(),640,480,.3f,out,error),error);
  lc::InferenceDiagnostics diag;
  require(detector.infer_bgr(frame.data(),320,240,0,out,error,&diag),error);
  same(baseline,out);
  require(diag.anchors==525 && diag.preprocess_ms>=0 && diag.network_ms>0 && diag.postprocess_ms>=0,"stage metrics or model shape invalid");
 }
 // The same public Detector may be shared: its pools must never race or
 // release allocations while another inference still owns its output tensor.
 bool ok[2]={false,false};
 auto job=[&](int i) {std::vector<lc::Detection> local;std::string err;
  ok[i]=detector.infer_bgr(frame.data(),320,240,0,local,err);
  if(ok[i])try{same(baseline,local);}catch(...){ok[i]=false;}
 };
 std::thread first(job,0),second(job,1);first.join();second.join();
 require(ok[0]&&ok[1],"concurrent callers changed pooled inference");
 const auto rectangular=(root/"models/best_map_ncnn_320x256").string();
 require(detector.load(rectangular,1,error),error);
 lc::InferenceDiagnostics rect_diag;
 require(detector.infer_bgr(frame.data(),320,240,0,out,error,&rect_diag),error);
 require(!out.empty() && rect_diag.anchors==1680,"rectangular export must decode its own positive head shape");
 require(detector.manifest().input_width==320 && detector.manifest().input_height==256,"rectangular spatial dimensions preserved");
 require(detector.load(custom,1,error),error);
 require(detector.infer_bgr(frame.data(),320,240,0,out,error),error);same(baseline,out);
 require(detector.load(fastest,1,error),error);
 lc::InferenceDiagnostics diag;
 require(detector.infer_bgr(frame.data(),320,240,.3f,out,error,&diag),error);
 require(diag.preprocess_ms>0 && diag.network_ms>0 && diag.postprocess_ms>=0,"Fastest stage timings were erased by decoder");
 require(detector.load(custom,1,error),error);
 require(detector.infer_bgr(frame.data(),320,240,0,out,error),error);same(baseline,out);
}
}
int main(int argc,char** argv) {
 if(argc!=2)return 2;
 try{exercise(std::filesystem::absolute(argv[1]));std::cout<<"detector pooling/reload/concurrency passed\n";return 0;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
