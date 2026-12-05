#include "v4l2_camera.hpp"

#include <simpleocv.h>

#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>

namespace lc {

namespace {

constexpr int kMaxCapturedDimension = 4096;
constexpr size_t kMaxCapturedPixels = static_cast<size_t>(kMaxCapturedDimension) *
                                      static_cast<size_t>(kMaxCapturedDimension);

int xioctl(int fd, unsigned long request, void* arg) {
    int r = 0;
    do {
        r = ::ioctl(fd, request, arg);
    } while (r == -1 && errno == EINTR);
    return r;
}

inline uint8_t clamp_u8(int v) {
    return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
}

void yuyv_to_bgr(const uint8_t* yuyv, int width, int height, std::vector<uint8_t>& bgr) {
    const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
    bgr.resize(pixels * 3);
    const size_t pairs = pixels / 2;
    uint8_t* dst = bgr.data();
    for (size_t i = 0; i < pairs; ++i) {
        const int y0 = yuyv[0];
        const int u = yuyv[1] - 128;
        const int y1 = yuyv[2];
        const int v = yuyv[3] - 128;
        yuyv += 4;

        const int r_off = (359 * v) >> 8;
        const int g_off = ((88 * u) + (183 * v)) >> 8;
        const int b_off = (454 * u) >> 8;

        dst[0] = clamp_u8(y0 + b_off);
        dst[1] = clamp_u8(y0 - g_off);
        dst[2] = clamp_u8(y0 + r_off);

        dst[3] = clamp_u8(y1 + b_off);
        dst[4] = clamp_u8(y1 - g_off);
        dst[5] = clamp_u8(y1 + r_off);
        dst += 6;
    }
}

struct StandardHuffmanTable {
    uint8_t info;
    const uint8_t* counts;
    const uint8_t* values;
    size_t value_count;
};

constexpr uint8_t kDcLumaCounts[] = {0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0};
constexpr uint8_t kDcChromaCounts[] = {0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0};
constexpr uint8_t kAcLumaCounts[] = {0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d};
constexpr uint8_t kAcChromaCounts[] = {0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77};
constexpr uint8_t kDcValues[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
constexpr uint8_t kAcLumaValues[] = {
    0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,
    0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,
    0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
    0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,
    0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,
    0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
    0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,
    0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,
    0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
    0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
    0xf9,0xfa
};
constexpr uint8_t kAcChromaValues[] = {
    0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,
    0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,
    0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
    0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,
    0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,
    0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
    0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,
    0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,
    0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
    0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
    0xf9,0xfa
};

constexpr StandardHuffmanTable kStandardHuffmanTables[] = {
    {0x00, kDcLumaCounts, kDcValues, sizeof(kDcValues)},
    {0x10, kAcLumaCounts, kAcLumaValues, sizeof(kAcLumaValues)},
    {0x01, kDcChromaCounts, kDcValues, sizeof(kDcValues)},
    {0x11, kAcChromaCounts, kAcChromaValues, sizeof(kAcChromaValues)},
};

bool parse_dht_payload(const std::vector<uint8_t>& jpeg, size_t begin, size_t end,
                       bool present[2][4], std::string& error) {
    size_t cursor = begin;
    bool found_table = false;
    while (cursor < end) {
        if (end - cursor < 17) {
            error = "DHT segment has a truncated table header";
            return false;
        }
        const uint8_t info = jpeg[cursor++];
        const uint8_t table_class = info >> 4;
        const uint8_t table_id = info & 0x0f;
        if (table_class > 1 || table_id > 3) {
            error = "DHT segment contains an unsupported table selector";
            return false;
        }

        size_t symbol_count = 0;
        int available_codes = 1;
        for (int length = 0; length < 16; ++length) {
            const uint8_t count = jpeg[cursor + static_cast<size_t>(length)];
            symbol_count += count;
            available_codes = available_codes * 2 - count;
            if (available_codes < 0) {
                error = "DHT segment contains an oversubscribed Huffman table";
                return false;
            }
        }
        cursor += 16;
        if (symbol_count == 0 || symbol_count > 256 || symbol_count > end - cursor) {
            error = "DHT segment contains an invalid Huffman symbol count";
            return false;
        }
        cursor += symbol_count;
        present[table_class][table_id] = true;
        found_table = true;
    }
    if (!found_table) {
        error = "DHT segment is empty";
        return false;
    }
    return true;
}

bool is_standalone_marker(uint8_t marker) {
    return marker == 0x01 || (marker >= 0xd0 && marker <= 0xd7);
}

bool parse_baseline_frame(const std::vector<uint8_t>& jpeg, size_t begin, size_t end,
                          std::vector<uint8_t>& component_ids, std::string& error) {
    if (end - begin < 6 || jpeg[begin] != 8) {
        error = "SOF0 frame header is truncated or has unsupported precision";
        return false;
    }
    const uint16_t height = static_cast<uint16_t>((jpeg[begin + 1] << 8) | jpeg[begin + 2]);
    const uint16_t width = static_cast<uint16_t>((jpeg[begin + 3] << 8) | jpeg[begin + 4]);
    const uint8_t count = jpeg[begin + 5];
    if (width == 0 || height == 0 || count == 0 || count > 4 || end - begin != 6 + static_cast<size_t>(count) * 3) {
        error = "SOF0 frame dimensions or component list are invalid";
        return false;
    }
    component_ids.clear();
    component_ids.reserve(count);
    for (uint8_t index = 0; index < count; ++index) {
        const uint8_t component_id = jpeg[begin + 6 + static_cast<size_t>(index) * 3];
        if (std::find(component_ids.begin(), component_ids.end(), component_id) != component_ids.end()) {
            error = "SOF0 frame contains duplicate component ids";
            return false;
        }
        component_ids.push_back(component_id);
    }
    return true;
}

void append_standard_table(const StandardHuffmanTable& table, std::vector<uint8_t>& payload) {
    payload.push_back(table.info);
    const uint8_t* counts = table.counts;
    payload.insert(payload.end(), counts, counts + 16);
    payload.insert(payload.end(), table.values, table.values + table.value_count);
}

bool find_missing_baseline_tables(const std::vector<uint8_t>& jpeg,
                                  size_t& scan_marker,
                                  bool missing[2][2],
                                  std::string& error) {
    if (jpeg.size() < 4 || jpeg[0] != 0xff || jpeg[1] != 0xd8) {
        error = "MJPEG payload is not a JPEG stream";
        return false;
    }

    bool present[2][4] = {};
    bool has_baseline_frame = false;
    std::vector<uint8_t> component_ids;
    size_t cursor = 2;
    while (cursor < jpeg.size()) {
        const size_t marker_start = cursor;
        if (jpeg[cursor++] != 0xff) {
            error = "JPEG marker stream is malformed before the image scan";
            return false;
        }
        while (cursor < jpeg.size() && jpeg[cursor] == 0xff) ++cursor;
        if (cursor >= jpeg.size()) {
            error = "JPEG ends inside a marker";
            return false;
        }
        const uint8_t marker = jpeg[cursor++];
        if (marker == 0xd9) break;
        if (marker == 0xd8 || is_standalone_marker(marker)) {
            if (marker == 0xd8) {
                error = "JPEG contains a nested SOI marker";
                return false;
            }
            continue;
        }
        if (jpeg.size() - cursor < 2) {
            error = "JPEG segment length is truncated";
            return false;
        }
        const size_t segment_length = (static_cast<size_t>(jpeg[cursor]) << 8) | jpeg[cursor + 1];
        if (segment_length < 2 || segment_length > jpeg.size() - cursor) {
            error = "JPEG segment length is invalid";
            return false;
        }
        const size_t payload_begin = cursor + 2;
        const size_t payload_end = cursor + segment_length;
        cursor = payload_end;

        if (marker == 0xc4 && !parse_dht_payload(jpeg, payload_begin, payload_end, present, error)) {
            return false;
        }
        if (marker == 0xc0) {
            if (!parse_baseline_frame(jpeg, payload_begin, payload_end, component_ids, error)) return false;
            has_baseline_frame = true;
        } else if (marker == 0xda) {
            scan_marker = marker_start;
            if (!has_baseline_frame) return true;  // Other JPEG processes keep their existing decoder path.
            const size_t payload_size = payload_end - payload_begin;
            if (payload_size < 6) {
                error = "JPEG scan header is truncated";
                return false;
            }
            const size_t scan_components = jpeg[payload_begin];
            if (scan_components == 0 || payload_size != 1 + scan_components * 2 + 3) {
                error = "JPEG scan component list is invalid";
                return false;
            }
            for (size_t index = 0; index < scan_components; ++index) {
                const size_t entry = payload_begin + 1 + index * 2;
                const uint8_t component_id = jpeg[entry];
                const uint8_t selector = jpeg[entry + 1];
                if (std::find(component_ids.begin(), component_ids.end(), component_id) == component_ids.end()) {
                    error = "JPEG scan references an unknown frame component";
                    return false;
                }
                const uint8_t dc_id = selector >> 4;
                const uint8_t ac_id = selector & 0x0f;
                if (dc_id > 3 || ac_id > 3) {
                    error = "JPEG scan references an unsupported Huffman table";
                    return false;
                }
                if (!present[0][dc_id]) {
                    if (dc_id > 1) {
                        error = "JPEG scan references a missing nonstandard DC table";
                        return false;
                    }
                    missing[0][dc_id] = true;
                }
                if (!present[1][ac_id]) {
                    if (ac_id > 1) {
                        error = "JPEG scan references a missing nonstandard AC table";
                        return false;
                    }
                    missing[1][ac_id] = true;
                }
            }
            return true;
        }
    }
    error = "JPEG scan header was not found";
    return false;
}

}  // namespace

bool normalize_mjpeg_for_decoder(const std::vector<uint8_t>& source,
                                 std::vector<uint8_t>& normalized,
                                 std::string& error) {
    normalized.clear();
    error.clear();
    bool missing[2][2] = {};
    size_t scan_marker = 0;
    if (!find_missing_baseline_tables(source, scan_marker, missing, error)) return false;

    std::vector<uint8_t> dht_payload;
    for (const auto& table : kStandardHuffmanTables) {
        const size_t table_class = table.info >> 4;
        const size_t table_id = table.info & 0x0f;
        if (missing[table_class][table_id]) append_standard_table(table, dht_payload);
    }
    if (dht_payload.empty()) return true;

    const size_t dht_length = dht_payload.size() + 2;
    if (dht_length > 0xffff) {
        error = "Synthesized JPEG Huffman segment is too large";
        return false;
    }
    normalized.reserve(source.size() + dht_payload.size() + 4);
    normalized.insert(normalized.end(), source.begin(), source.begin() + scan_marker);
    normalized.push_back(0xff);
    normalized.push_back(0xc4);
    normalized.push_back(static_cast<uint8_t>(dht_length >> 8));
    normalized.push_back(static_cast<uint8_t>(dht_length & 0xff));
    normalized.insert(normalized.end(), dht_payload.begin(), dht_payload.end());
    normalized.insert(normalized.end(), source.begin() + scan_marker, source.end());
    return true;
}

Camera::~Camera() {
    close();
}

bool Camera::is_open() const {
    return synthetic_ || fd_ >= 0;
}

bool Camera::init_v4l2_format(uint32_t pixfmt, int width, int height, std::string& err) {
    struct v4l2_format fmt {};
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = static_cast<uint32_t>(width);
    fmt.fmt.pix.height = static_cast<uint32_t>(height);
    fmt.fmt.pix.pixelformat = pixfmt;
    fmt.fmt.pix.field = V4L2_FIELD_ANY;
    if (xioctl(fd_, VIDIOC_S_FMT, &fmt) < 0) {
        err = std::string("VIDIOC_S_FMT failed: ") + std::strerror(errno);
        return false;
    }
    if (fmt.fmt.pix.pixelformat != pixfmt) {
        err = "Device rejected requested pixel format";
        return false;
    }
    if (fmt.fmt.pix.width == 0 || fmt.fmt.pix.height == 0 ||
        fmt.fmt.pix.width > kMaxCapturedDimension || fmt.fmt.pix.height > kMaxCapturedDimension ||
        static_cast<size_t>(fmt.fmt.pix.width) * static_cast<size_t>(fmt.fmt.pix.height) > kMaxCapturedPixels) {
        err = "Device negotiated a frame outside the supported dimensions";
        return false;
    }
    width_ = static_cast<int>(fmt.fmt.pix.width);
    height_ = static_cast<int>(fmt.fmt.pix.height);
    pixfmt_ = fmt.fmt.pix.pixelformat;
    return true;
}

bool Camera::start_mmap(std::string& err) {
    struct v4l2_requestbuffers req {};
    req.count = 2;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    if (xioctl(fd_, VIDIOC_REQBUFS, &req) < 0 || req.count < 1) {
        err = std::string("VIDIOC_REQBUFS failed: ") + std::strerror(errno);
        return false;
    }

    buffers_.resize(req.count);
    for (uint32_t i = 0; i < req.count; ++i) {
        struct v4l2_buffer buf {};
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        if (xioctl(fd_, VIDIOC_QUERYBUF, &buf) < 0) {
            err = std::string("VIDIOC_QUERYBUF failed: ") + std::strerror(errno);
            return false;
        }
        void* mapped = ::mmap(nullptr, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, buf.m.offset);
        if (mapped == MAP_FAILED) {
            err = std::string("mmap failed: ") + std::strerror(errno);
            return false;
        }
        buffers_[i].start = mapped;
        buffers_[i].length = buf.length;

        if (xioctl(fd_, VIDIOC_QBUF, &buf) < 0) {
            err = std::string("VIDIOC_QBUF failed: ") + std::strerror(errno);
            return false;
        }
    }

    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (xioctl(fd_, VIDIOC_STREAMON, &type) < 0) {
        err = std::string("VIDIOC_STREAMON failed: ") + std::strerror(errno);
        return false;
    }
    return true;
}

bool Camera::open_device(const std::string& device, int width, int height, int fps, std::string& err) {
    close();
    fd_ = ::open(device.c_str(), O_RDWR | O_NONBLOCK);
    if (fd_ < 0) {
        err = "Failed to open V4L2 device " + device + ": " + std::strerror(errno);
        return false;
    }

    struct v4l2_capability cap {};
    if (xioctl(fd_, VIDIOC_QUERYCAP, &cap) < 0 || !(cap.capabilities & V4L2_CAP_VIDEO_CAPTURE) ||
        !(cap.capabilities & V4L2_CAP_STREAMING)) {
        err = "Device does not support V4L2 streaming video capture";
        close();
        return false;
    }

    std::string fmt_err;
    if (init_v4l2_format(V4L2_PIX_FMT_MJPEG, width, height, fmt_err)) {
        format_name_ = "MJPG";
    } else if (init_v4l2_format(V4L2_PIX_FMT_YUYV, width, height, fmt_err)) {
        format_name_ = "YUYV";
    } else {
        err = "Could not negotiate MJPG or YUYV format: " + fmt_err;
        close();
        return false;
    }

    if (fps > 0) {
        struct v4l2_streamparm parm {};
        parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        parm.parm.capture.timeperframe.numerator = 1;
        parm.parm.capture.timeperframe.denominator = static_cast<uint32_t>(fps);
        xioctl(fd_, VIDIOC_S_PARM, &parm);
    }

    if (!start_mmap(err)) {
        close();
        return false;
    }
    return true;
}

bool Camera::open_synthetic(int width, int height, int oscillate_every, std::string& err) {
    (void)err;
    close();
    synthetic_ = true;
    width_ = width > 0 ? width : 320;
    height_ = height > 0 ? height : 240;
    oscillate_every_ = oscillate_every;
    synthetic_index_ = 0;
    format_name_ = "SYNTHETIC";
    return true;
}

bool ensure_captured_frame_bgr(CapturedFrame& frame, std::string& error) {
    error.clear();
    if (frame.width <= 0 || frame.height <= 0 || frame.width > kMaxCapturedDimension ||
        frame.height > kMaxCapturedDimension) {
        error = "Captured frame dimensions are outside the supported range";
        return false;
    }
    const size_t pixels = static_cast<size_t>(frame.width) * static_cast<size_t>(frame.height);
    if (pixels == 0 || pixels > kMaxCapturedPixels) {
        error = "Captured frame pixel count is outside the supported range";
        return false;
    }
    const size_t expected_bgr_bytes = pixels * 3;
    if (!frame.bgr.empty()) {
        if (frame.bgr.size() != expected_bgr_bytes) {
            error = "Captured BGR frame has an invalid byte length";
            return false;
        }
        return true;
    }
    // Bound compressed input before imdecode allocates its output: four bytes
    // per negotiated pixel plus a small JPEG header margin.
    const size_t max_mjpeg_bytes = pixels * 4 + 65536;
    if (!frame.has_mjpeg || frame.raw_mjpeg.empty() || frame.raw_mjpeg.size() > max_mjpeg_bytes) {
        error = "Captured frame has neither valid BGR pixels nor a bounded MJPEG payload";
        return false;
    }
    std::vector<uint8_t> normalized_mjpeg;
    if (!normalize_mjpeg_for_decoder(frame.raw_mjpeg, normalized_mjpeg, error)) return false;
    const std::vector<uint8_t>& decoder_input = normalized_mjpeg.empty() ? frame.raw_mjpeg : normalized_mjpeg;
    cv::Mat decoded = cv::imdecode(decoder_input, cv::IMREAD_COLOR);
    if (decoded.empty() || decoded.cols != frame.width || decoded.rows != frame.height ||
        decoded.channels() != 3 || decoded.data == nullptr || decoded.total() != expected_bgr_bytes) {
        error = "Failed to decode MJPEG frame with the negotiated dimensions";
        return false;
    }
    std::vector<uint8_t> decoded_bgr(decoded.data, decoded.data + expected_bgr_bytes);
    frame.bgr.swap(decoded_bgr);
    return true;
}

bool load_image_bgr(const std::string& path, CapturedFrame& frame, std::string& error) {
    frame = CapturedFrame{};
    error.clear();
    std::ifstream input(path, std::ios::binary);
    unsigned char signature[2] = {};
    if (!input.read(reinterpret_cast<char*>(signature), 2)) {
        error = "Cannot read image file: " + path;
        return false;
    }
    cv::Mat decoded;
    if (signature[0] == 0xff && signature[1] == 0xd8) {
        input.seekg(0, std::ios::end);
        const auto length = input.tellg();
        if (length <= 0 || length > static_cast<std::streamoff>(kMaxCapturedPixels * 4 + 65536)) {
            error = "JPEG file is outside the supported byte bounds";
            return false;
        }
        input.seekg(0);
        std::vector<uint8_t> raw(static_cast<size_t>(length));
        if (!input.read(reinterpret_cast<char*>(raw.data()), length)) {
            error = "Failed to read complete JPEG file";
            return false;
        }
        std::vector<uint8_t> normalized;
        if (!normalize_mjpeg_for_decoder(raw, normalized, error)) return false;
        decoded = cv::imdecode(normalized.empty() ? raw : normalized, cv::IMREAD_COLOR);
    } else {
        decoded = cv::imread(path, cv::IMREAD_COLOR);
    }
    if (decoded.empty() || decoded.channels() != 3 || decoded.cols <= 0 || decoded.rows <= 0 ||
        decoded.cols > kMaxCapturedDimension || decoded.rows > kMaxCapturedDimension) {
        error = "Failed to decode an image within the supported dimensions";
        return false;
    }
    frame.width = decoded.cols;
    frame.height = decoded.rows;
    frame.bgr.assign(decoded.data, decoded.data + decoded.total());
    return ensure_captured_frame_bgr(frame, error);
}

// Contract: return one owned snapshot while the V4L2 mmap buffer is still
// valid. MJPEG stays compressed and reports negotiated dimensions; only YUYV
// and synthetic sources are converted to BGR here. Callers decode MJPEG only
// when inference or validation actually needs pixels.
bool Camera::read(CapturedFrame& out, std::string& err) {
    err.clear();
    out.width = 0;
    out.height = 0;
    out.bgr.clear();
    out.has_mjpeg = false;
    out.raw_mjpeg.clear();

    if (synthetic_) {
        out.width = width_;
        out.height = height_;
        out.bgr.assign(static_cast<size_t>(width_) * static_cast<size_t>(height_) * 3, 24);
        const bool pulse = oscillate_every_ > 0 && ((synthetic_index_ / static_cast<uint64_t>(oscillate_every_)) % 2 == 1);
        if (pulse) {
            const int x0 = width_ / 4;
            const int x1 = (width_ * 3) / 4;
            const int y0 = height_ / 4;
            const int y1 = (height_ * 3) / 4;
            for (int y = y0; y < y1; ++y) {
                uint8_t* row = out.bgr.data() + static_cast<size_t>(y) * width_ * 3;
                for (int x = x0; x < x1; ++x) {
                    row[x * 3 + 0] = 220;
                    row[x * 3 + 1] = 220;
                    row[x * 3 + 2] = 220;
                }
            }
        }
        ++synthetic_index_;
        return true;
    }

    if (fd_ < 0) {
        err = "Camera is not open";
        return false;
    }

    struct pollfd pfd {};
    pfd.fd = fd_;
    pfd.events = POLLIN;
    int ready = 0;
    do {
        ready = ::poll(&pfd, 1, 5000);
    } while (ready < 0 && errno == EINTR);

    if (ready <= 0) {
        err = ready == 0 ? "Timeout waiting for V4L2 frame" : std::string("poll failed: ") + std::strerror(errno);
        return false;
    }

    struct v4l2_buffer buf {};
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    if (xioctl(fd_, VIDIOC_DQBUF, &buf) < 0) {
        err = std::string("VIDIOC_DQBUF failed: ") + std::strerror(errno);
        return false;
    }

    bool ok = false;
    const bool valid_buffer = buf.index < buffers_.size();
    if (!valid_buffer) {
        err = "V4L2 returned an invalid buffer index";
    } else if (buf.bytesused == 0 || buf.bytesused > buffers_[buf.index].length) {
        err = "V4L2 returned an empty or oversized frame buffer";
    } else {
        const uint8_t* ptr = static_cast<const uint8_t*>(buffers_[buf.index].start);
        if (pixfmt_ == V4L2_PIX_FMT_MJPEG) {
            const size_t pixels = static_cast<size_t>(width_) * static_cast<size_t>(height_);
            const size_t max_mjpeg_bytes = pixels * 4 + 65536;
            if (width_ > 0 && height_ > 0 && pixels <= kMaxCapturedPixels &&
                static_cast<size_t>(buf.bytesused) <= max_mjpeg_bytes) {
                out.width = width_;
                out.height = height_;
                out.raw_mjpeg.assign(ptr, ptr + buf.bytesused);
                out.has_mjpeg = true;
                ok = true;
            } else {
                err = "V4L2 MJPEG frame exceeds the negotiated frame bounds";
            }
        } else if (pixfmt_ == V4L2_PIX_FMT_YUYV) {
            const size_t expected = static_cast<size_t>(width_) * static_cast<size_t>(height_) * 2;
            if (buf.bytesused >= expected) {
                out.width = width_;
                out.height = height_;
                yuyv_to_bgr(ptr, width_, height_, out.bgr);
                ok = true;
            } else {
                err = "Incomplete V4L2 YUYV frame";
            }
        }
    }
    if (!ok && err.empty()) err = "Unsupported V4L2 pixel format";

    if (valid_buffer && xioctl(fd_, VIDIOC_QBUF, &buf) < 0) {
        err = std::string("VIDIOC_QBUF failed: ") + std::strerror(errno);
        return false;
    }
    return ok;
}

void Camera::close() {
    if (fd_ >= 0) {
        enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        xioctl(fd_, VIDIOC_STREAMOFF, &type);
        for (const auto& b : buffers_) {
            if (b.start && b.start != MAP_FAILED) {
                ::munmap(b.start, b.length);
            }
        }
        buffers_.clear();
        ::close(fd_);
        fd_ = -1;
    }
    synthetic_ = false;
    width_ = 0;
    height_ = 0;
    pixfmt_ = 0;
    format_name_ = "closed";
}

}  // namespace lc
