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
#include <cstring>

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

}  // namespace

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
    cv::Mat decoded = cv::imdecode(frame.raw_mjpeg, cv::IMREAD_COLOR);
    if (decoded.empty() || decoded.cols != frame.width || decoded.rows != frame.height ||
        decoded.channels() != 3 || decoded.data == nullptr || decoded.total() != expected_bgr_bytes) {
        error = "Failed to decode MJPEG frame with the negotiated dimensions";
        return false;
    }
    std::vector<uint8_t> decoded_bgr(decoded.data, decoded.data + expected_bgr_bytes);
    frame.bgr.swap(decoded_bgr);
    return true;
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
