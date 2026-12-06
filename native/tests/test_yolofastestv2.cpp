#include "../daemon/detector.hpp"
#include "../daemon/model_integrity.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <unistd.h>

namespace {
void require(bool condition,const std::string& message) { if(!condition) throw std::runtime_error(message); }
void near(float actual,float expected) { require(std::abs(actual-expected)<1e-5f,"decoded value mismatch"); }
std::string read(const std::filesystem::path& path) {std::ifstream f(path);return {std::istreambuf_iterator<char>(f),{}};}
void write(const std::filesystem::path& path,const std::string& text) { std::ofstream(path)<<text; }
lc::ModelManifest fixture() {
    lc::ModelManifest m;m.format="yolofastestv2-ncnn";m.input_size=m.input_width=m.input_height=32;
    m.names={"knife","pistol"};m.anchors={10,10,10,10,10,10,30,30,30,30,30,30};m.strides={16,32};m.nms_iou=.25f;
    return m;
}
std::vector<ncnn::Mat> empty_heads(int classes) {
    std::vector<ncnn::Mat> heads={ncnn::Mat(15+classes,2,2),ncnn::Mat(15+classes,1,1)};
    for(auto& head:heads)head.fill(0.f);
    return heads;
}
void test_decode() {
    auto m=fixture();auto heads=empty_heads(2);
    float* first=heads[0].channel(0);for(int i=0;i<12;++i)first[i]=.5f;
    first[12]=.8f;first[13]=.6f;first[15]=.75f;first[16]=.25f;
    float* second=heads[1].channel(0);for(int i=0;i<12;++i)second[i]=.5f;
    second[12]=.9f;second[15]=.1f;second[16]=.9f;
    std::vector<lc::Detection> result;lc::InferenceDiagnostics diagnostics;std::string error;
    require(lc::decode_yolofastestv2(heads,m,64,96,.3f,result,error,&diagnostics),error);
    require(result.size()==2,"class-aware NMS must suppress only same-class duplicate");
    require(result[0].label=="pistol"&&result[0].class_id==1,"custom pistol class identity");
    near(result[0].confidence,.81f);near(result[0].x1,2);near(result[0].y1,3);near(result[0].x2,62);near(result[0].y2,93);
    require(result[1].label=="knife"&&result[1].class_id==0,"custom knife class identity");
    near(result[1].confidence,.6f);near(result[1].x1,6);near(result[1].y1,9);near(result[1].x2,26);near(result[1].y2,39);
    require(diagnostics.anchors==15&&diagnostics.anchors_above_threshold==3,"head anchor counts before NMS");
    near(diagnostics.max_class_score[0],.6f);near(diagnostics.max_class_score[1],.81f);
    require(lc::decode_yolofastestv2(heads,m,64,96,.9f,result,error),error);require(result.empty(),"confidence product filtering");
    second[15]=std::numeric_limits<float>::quiet_NaN();
    require(!lc::decode_yolofastestv2(heads,m,64,96,.3f,result,error)&&result.empty(),"reject non-finite tensor");
    second[15]=.1f;heads[0]=ncnn::Mat(17,1,2);
    require(!lc::decode_yolofastestv2(heads,m,64,96,.3f,result,error),"reject wrong grid shape");
}
void test_coco_identity_and_clipping() {
    auto m=fixture();m.names.assign(80,"other");m.names[0]="person";m.names[43]="knife";
    auto heads=empty_heads(80);float* row=heads[0].channel(0);
    row[0]=row[1]=0;row[2]=row[3]=1;row[12]=.9f;row[15+43]=.9f;row[15]=.1f;
    std::vector<lc::Detection> result;lc::InferenceDiagnostics diagnostics;std::string error;
    require(lc::decode_yolofastestv2(heads,m,32,32,.3f,result,error,&diagnostics),error);
    require(result.size()==1&&result[0].class_id==43&&result[0].label=="knife","COCO knife keeps class43");
    near(result[0].x1,0);near(result[0].y1,0);near(result[0].x2,12);near(result[0].y2,12);
    near(diagnostics.max_class_score[1],0);
    row[15]=.95f;
    require(lc::decode_yolofastestv2(heads,m,32,32,.3f,result,error,&diagnostics),error);
    require(result.empty(),"winning person must not be relabeled knife or pistol");
    require(m.supported_targets()==std::vector<std::string>{"knife"}&&m.missing_targets()==std::vector<std::string>{"pistol"},"unsupported pistol capability");
}
std::string replace_array(std::string text,const std::string& key,const std::string& replacement) {
    const auto start=text.find('[',text.find('"'+key+'"'));const auto end=text.find(']',start);
    require(start!=std::string::npos&&end!=std::string::npos,"array fixture key missing");
    text.replace(start,end-start+1,replacement);return text;
}
void test_manifest(const std::filesystem::path& root,const std::filesystem::path& temp) {
    const auto model=root/"models/yolofastestv2_coco_352";
    for(const auto name:{"model.ncnn.param","model.ncnn.bin"}) std::filesystem::copy_file(model/name,temp/name);
    const auto original=read(model/"manifest.json");write(temp/"manifest.json",original);
    lc::ModelManifest m;std::string error;
    require(lc::load_manifest(temp.string(),m,error),error);
    require(m.names.size()==80&&m.names[43]=="knife"&&m.weight_storage=="fp16"&&m.precision=="fp32","manifest storage and compute separated");
    for(const auto bad:{replace_array(original,"anchors","[-1]"),replace_array(original,"strides","[8,16]"),
                        replace_array(original,"output_blobs","[\"same\",\"same\"]"),replace_array(original,"names","[\"person\"]"),
                        replace_array(original,"names","[\"knife\",\"knife\"]")}) {
        write(temp/"manifest.json",bad);require(!lc::load_manifest(temp.string(),m,error),"malformed manifest must be rejected");
    }
    write(temp/"manifest.json",original);
    write(temp/"model.ncnn.bin","corrupted");
    require(!lc::load_manifest(temp.string(),m,error),"artifact hash mismatch must be rejected");
    require(lc::load_manifest((root/"models/best_map_ncnn_320").string(),m,error),error);
    require(!m.is_yolofastestv2()&&m.names==std::vector<std::string>({"knife","pistol"})&&m.input_size==320,"YOLOv8 contract unchanged");
    write(temp/"sha-test","");require(lc::detail::file_sha256((temp/"sha-test").string())=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855","SHA256 empty vector");
    write(temp/"sha-test","abc");require(lc::detail::file_sha256((temp/"sha-test").string())=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","SHA256 abc vector");
}
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    char pattern[]="/tmp/linux-cam-yfast-test-XXXXXX";const char* path=::mkdtemp(pattern);if(!path)return 2;
    try {test_decode();test_coco_identity_and_clipping();test_manifest(std::filesystem::absolute(argv[1]),path);
         std::filesystem::remove_all(path);std::cout<<"YOLO-FastestV2 decode and manifest tests passed\n";return 0;}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';std::filesystem::remove_all(path);return 1;}
}
