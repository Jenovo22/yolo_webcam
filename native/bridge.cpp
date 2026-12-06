// Local C ABI around ncnn. No Python, PyTorch, OpenCV or C++ ABI crosses the boundary.
#include <net.h>
#include <mat.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <string>

namespace {
thread_local char last_error[1024] = "";
void error(const char* text) { std::snprintf(last_error, sizeof(last_error), "%s", text); }
struct Context { ncnn::Net net; std::string input, output; int width, height; };
}
extern "C" {
int lc_ncnn_abi() { return 1; }
const char* lc_ncnn_error() { return last_error; }
const char* lc_ncnn_target() {
#ifdef LC_TARGET_C906
 return "c906-xtheadvector-rvv0.7.1";
#elif defined(LC_TARGET_C906_NOVEC)
 return "c906-xtheadc-novec";
#elif defined(LC_TARGET_SCALAR)
 return "riscv64-scalar";
#elif defined(LC_TARGET_RPI4_ARM64)
 return "rpi4-arm64-neon-omp";
#else
 return "host-cpu";
#endif
}
void* lc_ncnn_create_rect(const char* param, const char* bin, const char* input,
                          const char* output, int width, int height, int threads, int fp16) {
 try {
  if (!param || !bin || !input || !output || width < 32 || width > 2048 ||
      height < 32 || height > 2048 || threads < 1 || threads > 64) {
   error("Invalid native model arguments"); return nullptr;
  }
  std::unique_ptr<Context> c(new Context);
  c->input=input; c->output=output; c->width=width; c->height=height;
  c->net.opt.num_threads=threads;
  c->net.opt.use_vulkan_compute=false;
  c->net.opt.lightmode=true;
  c->net.opt.use_fp16_packed=fp16 != 0;
  c->net.opt.use_fp16_storage=fp16 != 0;
  c->net.opt.use_fp16_arithmetic=fp16 != 0;
  c->net.opt.use_int8_inference=true;
  if (c->net.load_param(param) != 0 || c->net.load_model(bin) != 0) {
   error("ncnn could not load param/bin"); return nullptr;
  }
  return c.release();
 } catch(const std::exception& e) { error(e.what()); return nullptr; }
 catch(...) { error("Unknown exception creating ncnn context"); return nullptr; }
}
void* lc_ncnn_create(const char* param, const char* bin, const char* input,
                     const char* output, int size, int threads, int fp16) {
 return lc_ncnn_create_rect(param, bin, input, output, size, size, threads, fp16);
}
void lc_ncnn_destroy(void* handle) { try { delete static_cast<Context*>(handle); } catch(...) {} }
// input: normalized contiguous RGB CHW float32. output: decoded YOLO [6,N] float32.
int lc_ncnn_infer(void* handle, const float* input, int input_count,
                   float* output, int output_capacity, int* output_w, int* output_h) {
 try {
  Context* c=static_cast<Context*>(handle);
  if(!c || !input || !output || !output_w || !output_h || input_count!=3*c->width*c->height) {
   error("Invalid input shape/buffers"); return -1;
  }
  ncnn::Mat image(c->width,c->height,3);
  if(image.empty()) { error("Input tensor allocation failed"); return -7; }
  const int plane=c->width*c->height;
  for(int channel=0;channel<3;channel++) std::memcpy(image.channel(channel),input+channel*plane,plane*sizeof(float));
  ncnn::Extractor ex=c->net.create_extractor();
  if(ex.input(c->input.c_str(),image)!=0) { error("ncnn input blob not found"); return -2; }
  ncnn::Mat result;
  if(ex.extract(c->output.c_str(),result)!=0 || result.empty()) { error("ncnn output extraction failed"); return -3; }
  if(result.elempack!=1) { ncnn::Mat unpacked; ncnn::convert_packing(result,unpacked,1); result=unpacked; }
  if(result.elembits()==16) { ncnn::Mat cast; ncnn::cast_float16_to_float32(result,cast); result=cast; }
  if(result.dims!=2 || result.h!=6 || result.elembits()!=32 || result.w*result.h>output_capacity) {
   error("Expected decoded float32 output [6,N] with sufficient output capacity"); return -4;
  }
  *output_w=result.w; *output_h=result.h;
  for(int row=0;row<result.h;row++) std::memcpy(output+row*result.w,result.row(row),result.w*sizeof(float));
  return 0;
 } catch(const std::exception& e) { error(e.what()); return -5; }
 catch(...) { error("Unknown exception running ncnn"); return -6; }
}
}
