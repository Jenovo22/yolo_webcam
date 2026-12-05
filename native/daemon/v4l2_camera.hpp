#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lc {

struct CapturedFrame {
    // Width/height are the dimensions negotiated with the source. MJPEG frames
    // keep those dimensions and raw_mjpeg populated while bgr remains empty.
    int width = 0;
    int height = 0;
    std::vector<uint8_t> bgr;
    std::vector<uint8_t> raw_mjpeg;
    bool has_mjpeg = false;
};

// Validate the frame bounds and materialize a contiguous BGR image when the
// source supplied MJPEG. Compressed bytes remain available for passthrough.
bool ensure_captured_frame_bgr(CapturedFrame& frame, std::string& error);

// Offline files share the camera's abbreviated-MJPEG compatibility. Other
// image formats keep the existing simpleocv path.
bool load_image_bgr(const std::string& path, CapturedFrame& frame, std::string& error);

// For decoder input only: add Annex K baseline Huffman tables when a JPEG scan
// references tables missing from an abbreviated UVC MJPEG frame. If no repair
// is needed, normalized remains empty and the caller can decode the original.
// The source byte vector is never modified.
bool normalize_mjpeg_for_decoder(const std::vector<uint8_t>& source,
                                 std::vector<uint8_t>& normalized,
                                 std::string& error);

class Camera {
public:
    Camera() = default;
    ~Camera();

    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    bool open_device(const std::string& device, int width, int height, int fps, std::string& err);
    bool open_synthetic(int width, int height, int oscillate_every, std::string& err);
    // Copy one negotiated frame out of V4L2 buffers. MJPEG is copied compressed
    // without decoding; YUYV and synthetic sources return BGR.
    bool read(CapturedFrame& out, std::string& err);
    void close();

    bool is_open() const;
    int actual_width() const { return width_; }
    int actual_height() const { return height_; }
    const std::string& pixel_format() const { return format_name_; }

private:
    struct MmapBuffer {
        void* start = nullptr;
        size_t length = 0;
    };

    bool init_v4l2_format(uint32_t pixfmt, int width, int height, std::string& err);
    bool start_mmap(std::string& err);

    int fd_ = -1;
    bool synthetic_ = false;
    int width_ = 0;
    int height_ = 0;
    uint32_t pixfmt_ = 0;
    std::string format_name_ = "closed";
    std::vector<MmapBuffer> buffers_;
    int oscillate_every_ = 0;
    uint64_t synthetic_index_ = 0;
};

}  // namespace lc
