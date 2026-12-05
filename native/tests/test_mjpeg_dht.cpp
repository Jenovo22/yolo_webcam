#include "../daemon/v4l2_camera.hpp"

#include <simpleocv.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

bool check(bool condition, const char* message) {
    if (!condition) std::cerr << "FAIL: " << message << '\n';
    return condition;
}

bool read_generated_jpeg(std::vector<uint8_t>& jpeg) {
    char path[] = "/tmp/linux-cam-mjpeg-test-XXXXXX.jpg";
    const int fd = ::mkstemps(path, 4);
    if (fd < 0) return false;
    ::close(fd);

    cv::Mat image(48, 64, CV_8UC3);
    for (int y = 0; y < image.rows; ++y) {
        for (int x = 0; x < image.cols; ++x) {
            uint8_t* pixel = image.data + static_cast<size_t>(y) * image.cols * 3 + static_cast<size_t>(x) * 3;
            pixel[0] = static_cast<uint8_t>(25 + x * 2);
            pixel[1] = static_cast<uint8_t>(35 + y * 3);
            pixel[2] = static_cast<uint8_t>(220 - x - y);
        }
    }
    const bool written = cv::imwrite(path, image);
    if (written) {
        std::ifstream input(path, std::ios::binary);
        jpeg.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    }
    std::remove(path);
    return written && !jpeg.empty();
}

bool strip_dht(const std::vector<uint8_t>& source, std::vector<uint8_t>& result) {
    if (source.size() < 4 || source[0] != 0xff || source[1] != 0xd8) return false;
    result.assign(source.begin(), source.begin() + 2);
    size_t cursor = 2;
    while (cursor < source.size()) {
        const size_t start = cursor;
        if (source[cursor++] != 0xff) return false;
        while (cursor < source.size() && source[cursor] == 0xff) ++cursor;
        if (cursor >= source.size()) return false;
        const uint8_t marker = source[cursor++];
        if (marker == 0xd9) {
            result.insert(result.end(), source.begin() + start, source.end());
            return true;
        }
        if (marker >= 0xd0 && marker <= 0xd7) {
            result.insert(result.end(), source.begin() + start, source.begin() + cursor);
            continue;
        }
        if (source.size() - cursor < 2) return false;
        const size_t length = (static_cast<size_t>(source[cursor]) << 8) | source[cursor + 1];
        if (length < 2 || length > source.size() - cursor) return false;
        const size_t end = cursor + length;
        if (marker == 0xda) {
            result.insert(result.end(), source.begin() + start, source.end());
            return true;
        }
        if (marker != 0xc4) result.insert(result.end(), source.begin() + start, source.begin() + end);
        cursor = end;
    }
    return false;
}

bool find_scan_marker(const std::vector<uint8_t>& jpeg, size_t& scan) {
    size_t cursor = 2;
    while (cursor + 4 <= jpeg.size()) {
        const size_t start = cursor;
        if (jpeg[cursor++] != 0xff) return false;
        while (cursor < jpeg.size() && jpeg[cursor] == 0xff) ++cursor;
        if (cursor >= jpeg.size()) return false;
        const uint8_t marker = jpeg[cursor++];
        if (marker == 0xda) { scan = start; return true; }
        if (marker == 0xd8 || (marker >= 0xd0 && marker <= 0xd7)) continue;
        if (jpeg.size() - cursor < 2) return false;
        const size_t length = (static_cast<size_t>(jpeg[cursor]) << 8) | jpeg[cursor + 1];
        if (length < 2 || length > jpeg.size() - cursor) return false;
        cursor += length;
    }
    return false;
}

size_t count_dht_selector(const std::vector<uint8_t>& jpeg, uint8_t selector) {
    size_t count = 0;
    size_t cursor = 2;
    while (cursor + 4 <= jpeg.size()) {
        if (jpeg[cursor++] != 0xff) return count;
        while (cursor < jpeg.size() && jpeg[cursor] == 0xff) ++cursor;
        if (cursor >= jpeg.size()) return count;
        const uint8_t marker = jpeg[cursor++];
        if (marker == 0xda || marker == 0xd9) return count;
        if (marker == 0xd8 || (marker >= 0xd0 && marker <= 0xd7)) continue;
        if (jpeg.size() - cursor < 2) return count;
        const size_t length = (static_cast<size_t>(jpeg[cursor]) << 8) | jpeg[cursor + 1];
        if (length < 2 || length > jpeg.size() - cursor) return count;
        const size_t end = cursor + length;
        if (marker == 0xc4) {
            size_t table = cursor + 2;
            while (table < end) {
                const uint8_t info = jpeg[table++];
                size_t symbols = 0;
                for (size_t i = 0; i < 16; ++i) symbols += jpeg[table + i];
                if (info == selector) ++count;
                table += 16 + symbols;
            }
        }
        cursor = end;
    }
    return count;
}

bool test_missing_dht_matches_standard(const std::vector<uint8_t>& jpeg) {
    std::vector<uint8_t> abbreviated;
    if (!strip_dht(jpeg, abbreviated)) return check(false, "strip DHT from generated JPEG");

    cv::Mat expected = cv::imdecode(jpeg, cv::IMREAD_COLOR);
    lc::CapturedFrame frame;
    frame.width = expected.cols;
    frame.height = expected.rows;
    frame.has_mjpeg = true;
    frame.raw_mjpeg = abbreviated;
    const std::vector<uint8_t> raw_before = frame.raw_mjpeg;
    std::string error;
    const bool decoded = lc::ensure_captured_frame_bgr(frame, error);
    return check(decoded, error.empty() ? "decode repaired abbreviated JPEG" : error.c_str()) &&
           check(frame.bgr.size() == expected.total(), "decoded BGR byte count") &&
           check(std::equal(frame.bgr.begin(), frame.bgr.end(), expected.data),
                 "repaired pixels equal standard JPEG decode") &&
           check(frame.raw_mjpeg == raw_before, "raw MJPEG remains unchanged");
}

bool test_partial_and_malformed(const std::vector<uint8_t>& jpeg) {
    std::vector<uint8_t> abbreviated;
    size_t scan = 0;
    if (!strip_dht(jpeg, abbreviated) || !find_scan_marker(abbreviated, scan)) {
        return check(false, "prepare partial-DHT JPEG");
    }
    // Keep a valid table selected by DC id 0; the other three defaults are synthesized.
    const uint8_t custom_dht[] = {
        0xff, 0xc4, 0x00, 0x14, 0x00,
        0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x07
    };
    std::vector<uint8_t> partial(abbreviated.begin(), abbreviated.begin() + scan);
    partial.insert(partial.end(), std::begin(custom_dht), std::end(custom_dht));
    partial.insert(partial.end(), abbreviated.begin() + scan, abbreviated.end());
    std::vector<uint8_t> normalized;
    std::string error;
    if (!lc::normalize_mjpeg_for_decoder(partial, normalized, error)) {
        return check(false, "normalize partial DHT: parser rejected valid custom table");
    }
    if (!check(!normalized.empty(), "partial DHT receives missing defaults") ||
        !check(std::search(normalized.begin(), normalized.end(), std::begin(custom_dht), std::end(custom_dht)) != normalized.end(),
               "custom DHT bytes are preserved") ||
        !check(count_dht_selector(normalized, 0x00) == 1, "custom DC table is not overridden")) return false;

    const std::vector<uint8_t> malformed = {0xff, 0xd8, 0xff, 0xc4, 0x00, 0x03, 0x00,
                                              0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3f, 0x00};
    normalized.clear();
    error.clear();
    return check(!lc::normalize_mjpeg_for_decoder(malformed, normalized, error),
                 "malformed DHT is rejected safely");
}

bool test_camera_capture(const char* path) {
    std::ifstream input(path, std::ios::binary);
    const std::vector<uint8_t> raw{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    if (!check(!raw.empty(), "read supplied camera capture")) return false;

    cv::Mat before = cv::imdecode(raw, cv::IMREAD_COLOR);
    if (!check(!before.empty(), "decode supplied camera capture before repair")) return false;
    lc::CapturedFrame frame;
    frame.width = before.cols;
    frame.height = before.rows;
    frame.has_mjpeg = true;
    frame.raw_mjpeg = raw;
    std::string error;
    if (!check(lc::ensure_captured_frame_bgr(frame, error),
               error.empty() ? "decode supplied camera capture after repair" : error.c_str())) return false;

    uint64_t sums[3] = {};
    bool has_color_pixel = false;
    const size_t pixels = static_cast<size_t>(frame.width) * frame.height;
    for (size_t i = 0; i < pixels; ++i) {
        const uint8_t b = frame.bgr[i * 3];
        const uint8_t g = frame.bgr[i * 3 + 1];
        const uint8_t r = frame.bgr[i * 3 + 2];
        sums[0] += b;
        sums[1] += g;
        sums[2] += r;
        has_color_pixel = has_color_pixel || std::abs(static_cast<int>(b) - r) > 8 ||
                          std::abs(static_cast<int>(g) - r) > 8;
    }
    const auto before_minmax = std::minmax_element(before.data, before.data + before.total());
    std::cout << "capture " << frame.width << 'x' << frame.height
              << " prior-decoder range=" << static_cast<int>(*before_minmax.first) << '-'
              << static_cast<int>(*before_minmax.second)
              << " repaired BGR mean=" << sums[0] / pixels << ',' << sums[1] / pixels << ','
              << sums[2] / pixels << '\n';
    return check(has_color_pixel, "supplied camera capture remains visibly color after repair");
}

bool test_offline_loader(const std::vector<uint8_t>& jpeg) {
    std::vector<uint8_t> abbreviated;
    if (!strip_dht(jpeg, abbreviated)) return check(false, "prepare offline JPEG fixture");
    char path[] = "/tmp/linux-cam-offline-test-XXXXXX.jpg";
    const int fd = ::mkstemps(path, 4);
    if (!check(fd >= 0, "create offline fixture path")) return false;
    ::close(fd);
    lc::CapturedFrame complete, repaired;
    std::string error;
    {
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(jpeg.data()), jpeg.size());
    }
    bool ok = lc::load_image_bgr(path, complete, error);
    {
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(abbreviated.data()), abbreviated.size());
    }
    ok = ok && lc::load_image_bgr(path, repaired, error);
    std::remove(path);
    if (!check(ok, error.empty() ? "load offline JPEG fixtures" : error.c_str()) ||
        !check(complete.width == repaired.width && complete.height == repaired.height &&
               complete.bgr == repaired.bgr, "offline abbreviated JPEG matches complete JPEG pixels")) return false;

    // The new JPEG path must also keep non-JPEG image loading usable.
    char png_path[] = "/tmp/linux-cam-offline-test-XXXXXX.png";
    const int png_fd = ::mkstemps(png_path, 4);
    if (!check(png_fd >= 0, "create offline PNG fixture path")) return false;
    ::close(png_fd);
    cv::Mat color(complete.height, complete.width, CV_8UC3, complete.bgr.data());
    const bool written = cv::imwrite(png_path, color);
    lc::CapturedFrame png;
    ok = written && lc::load_image_bgr(png_path, png, error);
    std::remove(png_path);
    return check(ok && png.bgr == complete.bgr, "offline PNG pixels remain unchanged");
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<uint8_t> jpeg;
    if (!check(read_generated_jpeg(jpeg), "generate color JPEG fixture")) return 1;
    if (!test_missing_dht_matches_standard(jpeg) || !test_partial_and_malformed(jpeg) ||
        !test_offline_loader(jpeg)) return 1;
    return argc > 1 && !test_camera_capture(argv[1]) ? 1 : 0;
}
