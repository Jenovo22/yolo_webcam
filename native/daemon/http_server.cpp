#include "http_server.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <sstream>

namespace lc {
namespace {

constexpr int kMaxConcurrentClients = 16;
constexpr size_t kMaxRequestBytes = 16384;

bool send_all(int fd, const void* data, size_t len) {
    const auto* ptr = static_cast<const uint8_t*>(data);
    size_t sent = 0;
    while (sent < len) {
        const ssize_t n = ::send(fd, ptr + sent, len - sent, MSG_NOSIGNAL);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

bool send_str(int fd, const std::string& text) { return send_all(fd, text.data(), text.size()); }

const char* reason(int code) {
    switch (code) {
        case 200: return "OK";
        case 202: return "Accepted";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 415: return "Unsupported Media Type";
        case 422: return "Unprocessable Entity";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 503: return "Service Unavailable";
        default: return "Error";
    }
}

bool send_response(int fd, const HttpResponse& response) {
    std::ostringstream head;
    head << "HTTP/1.1 " << response.status << ' ' << reason(response.status) << "\r\n"
         << "Content-Type: " << response.content_type << "\r\n"
         << "Content-Length: " << response.body.size() << "\r\n"
         << "Cache-Control: no-store\r\n"
         << "X-Content-Type-Options: nosniff\r\n"
         << "Content-Security-Policy: frame-ancestors 'none'\r\n"
         << "Connection: close\r\n" << response.extra_headers << "\r\n";
    return send_str(fd, head.str()) && send_all(fd, response.body.data(), response.body.size());
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string trim(std::string value) {
    const size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::string url_decode(const std::string& input) {
    std::string out;
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '%' && i + 2 < input.size()) {
            char hex[3] = {input[i + 1], input[i + 2], 0};
            char* end = nullptr;
            const long value = std::strtol(hex, &end, 16);
            if (end && *end == 0) { out.push_back(static_cast<char>(value)); i += 2; continue; }
        }
        out.push_back(input[i] == '+' ? ' ' : input[i]);
    }
    return out;
}

struct ActiveGuard {
    std::atomic<int>& active;
    explicit ActiveGuard(std::atomic<int>& value) : active(value) {}
    ~ActiveGuard() { active.fetch_sub(1); }
};

}  // namespace

void SharedState::push_event(const std::string& kind, const std::string& data_json) {
    {
        std::lock_guard<std::mutex> lock(mu);
        ++event_seq;
        if (events.size() >= 100) events.pop_front();
        const std::string id = epoch + ":" + std::to_string(event_seq);
        const auto now = std::time(nullptr);
        std::tm tm{};
        gmtime_r(&now, &tm);
        char time[32];
        std::strftime(time, sizeof(time), "%Y-%m-%dT%H:%M:%SZ", &tm);
        events.push_back({event_seq, id, kind, time, data_json});
    }
    event_cv.notify_all();
}

HttpServer::HttpServer(RuntimeController& runtime) : runtime_(runtime), state_(runtime.shared_state()) {}

HttpServer::~HttpServer() { stop(); }

bool HttpServer::start(const std::string& host, int port, std::string& error) {
    std::signal(SIGPIPE, SIG_IGN);
    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) { error = std::string("socket failed: ") + std::strerror(errno); return false; }
    int reuse = 1;
    ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        error = "Invalid IPv4 bind address: " + host;
        ::close(listen_fd_); listen_fd_ = -1; return false;
    }
    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        error = std::string("bind failed: ") + std::strerror(errno);
        ::close(listen_fd_); listen_fd_ = -1; return false;
    }
    if (::listen(listen_fd_, kMaxConcurrentClients) < 0) {
        error = std::string("listen failed: ") + std::strerror(errno);
        ::close(listen_fd_); listen_fd_ = -1; return false;
    }
    accept_thread_ = std::thread(&HttpServer::accept_loop, this);
    return true;
}

void HttpServer::stop() {
    state_.stop.store(true);
    state_.frame_cv.notify_all();
    state_.event_cv.notify_all();
    if (listen_fd_ >= 0) {
        ::shutdown(listen_fd_, SHUT_RDWR);
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
    if (accept_thread_.joinable()) accept_thread_.join();
    for (int i = 0; i < 400 && active_clients_.load() > 0; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
}

void HttpServer::accept_loop() {
    while (!state_.stop.load()) {
        sockaddr_in peer{};
        socklen_t peer_length = sizeof(peer);
        const int client = ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&peer), &peer_length);
        if (client < 0) {
            if (errno == EINTR && !state_.stop.load()) continue;
            break;
        }
        if (active_clients_.load() >= kMaxConcurrentClients) {
            send_response(client, {503, "application/json; charset=utf-8", "{\"error\":\"too many connections\"}", {}});
            ::close(client);
            continue;
        }
        char address[INET_ADDRSTRLEN] = {};
        ::inet_ntop(AF_INET, &peer.sin_addr, address, sizeof(address));
        active_clients_.fetch_add(1);
        std::thread(&HttpServer::handle_client, this, client, std::string(address)).detach();
    }
}

void HttpServer::handle_client(int fd, const std::string& peer_ip) {
    ActiveGuard guard(active_clients_);
    timeval receive_timeout{5, 0};
    timeval send_timeout{10, 0};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &receive_timeout, sizeof(receive_timeout));
    ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &send_timeout, sizeof(send_timeout));

    std::string raw;
    raw.reserve(8192);
    char buffer[2048];
    size_t header_end = std::string::npos;
    size_t content_length = 0;
    while (raw.size() < kMaxRequestBytes) {
        const ssize_t n = ::recv(fd, buffer, sizeof(buffer), 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        raw.append(buffer, static_cast<size_t>(n));
        header_end = raw.find("\r\n\r\n");
        if (header_end != std::string::npos) {
            const size_t first_line_end = raw.find("\r\n");
            size_t line = first_line_end == std::string::npos ? header_end : first_line_end + 2;
            while (line < header_end) {
                const size_t end = raw.find("\r\n", line);
                if (end == std::string::npos || end > header_end) break;
                const std::string header = raw.substr(line, end - line);
                const size_t colon = header.find(':');
                if (colon != std::string::npos && lower(trim(header.substr(0, colon))) == "content-length") {
                    const std::string length_text = trim(header.substr(colon + 1));
                    char* parsed_end = nullptr;
                    const unsigned long parsed = std::strtoul(length_text.c_str(), &parsed_end, 10);
                    if (!parsed_end || *parsed_end != '\0' || parsed > kMaxRequestBytes) {
                        send_response(fd, {413, "application/json; charset=utf-8", "{\"error\":\"cuerpo demasiado grande\"}", {}});
                        ::close(fd); return;
                    }
                    content_length = static_cast<size_t>(parsed);
                }
                line = end + 2;
            }
            if (raw.size() >= header_end + 4 + content_length) break;
        }
    }
    header_end = raw.find("\r\n\r\n");
    if (header_end == std::string::npos || raw.size() < header_end + 4 + content_length) {
        send_response(fd, {400, "application/json; charset=utf-8", "{\"error\":\"solicitud HTTP incompleta\"}", {}});
        ::close(fd); return;
    }
    if (raw.size() > kMaxRequestBytes) {
        send_response(fd, {413, "application/json; charset=utf-8", "{\"error\":\"cuerpo demasiado grande\"}", {}});
        ::close(fd); return;
    }

    HttpRequest request;
    request.peer_ip = peer_ip;
    const size_t first_end = raw.find("\r\n");
    std::istringstream first(raw.substr(0, first_end));
    std::string version;
    first >> request.method >> request.target >> version;
    if (request.method.empty() || request.target.empty() || version.rfind("HTTP/", 0) != 0) {
        send_response(fd, {400, "application/json; charset=utf-8", "{\"error\":\"línea HTTP inválida\"}", {}});
        ::close(fd); return;
    }
    const size_t question = request.target.find('?');
    request.path = request.target.substr(0, question);
    if (question != std::string::npos) request.query = request.target.substr(question + 1);
    size_t line = first_end == std::string::npos ? header_end : first_end + 2;
    while (line < header_end) {
        const size_t end = raw.find("\r\n", line);
        if (end == std::string::npos || end > header_end) break;
        const std::string item = raw.substr(line, end - line);
        const size_t colon = item.find(':');
        if (colon != std::string::npos) request.headers[lower(trim(item.substr(0, colon)))] = trim(item.substr(colon + 1));
        line = end + 2;
    }
    request.body = raw.substr(header_end + 4, content_length);

    const HttpResponse access = runtime_.authorize(request);
    if (access.status != 200) {
        send_response(fd, access);
    } else if (request.method == "GET" && request.path == "/video_feed") {
        if (runtime_.stream_available()) handle_mjpeg(fd);
        else send_response(fd, {409, "application/json; charset=utf-8", "{\"error\":\"Complete el bring-up y espere el primer fotograma de la cámara.\"}", {}});
    } else if (request.method == "GET" && request.path == "/events") {
        const auto it = request.headers.find("last-event-id");
        handle_sse(fd, it == request.headers.end() ? std::string() : it->second);
    } else {
        send_response(fd, runtime_.handle(request));
    }
    ::close(fd);
}

void HttpServer::handle_mjpeg(int fd) {
    state_.mjpeg_clients.fetch_add(1);
    ActiveGuard guard(state_.mjpeg_clients);
    const std::string header =
        "HTTP/1.1 200 OK\r\nContent-Type: multipart/x-mixed-replace; boundary=frame\r\n"
        "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
        "Content-Security-Policy: frame-ancestors 'none'\r\nConnection: close\r\n\r\n";
    if (!send_str(fd, header)) return;
    // Subscribe at the current sequence. The endpoint is allowed to attach
    // before preview exists, then waits for the next frame published by capture.
    uint64_t seen = 0;
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        seen = state_.frame_seq;
    }
    std::vector<uint8_t> jpeg;
    while (!state_.stop.load()) {
        {
            std::unique_lock<std::mutex> lock(state_.mu);
            state_.frame_cv.wait_for(lock, std::chrono::seconds(1), [&] {
                return state_.stop.load() || (state_.frame_seq > seen && !state_.jpeg.empty()) || !state_.worker_alive;
            });
            if (state_.stop.load() || !state_.worker_alive) break;
            if (state_.frame_seq <= seen || state_.jpeg.empty()) continue;
            seen = state_.frame_seq;
            jpeg = state_.jpeg;
        }
        char part[128];
        const int size = std::snprintf(part, sizeof(part), "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %zu\r\n\r\n", jpeg.size());
        if (!send_all(fd, part, static_cast<size_t>(size)) || !send_all(fd, jpeg.data(), jpeg.size()) || !send_str(fd, "\r\n")) break;
    }
}

void HttpServer::handle_sse(int fd, const std::string& last_event_id) {
    uint64_t cursor = 0;
    std::string epoch;
    std::vector<EventItem> backlog;
    bool resync = false;
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        epoch = state_.epoch;
        const uint64_t current = state_.event_seq;
        if (!last_event_id.empty()) {
            const size_t colon = last_event_id.rfind(':');
            if (colon == std::string::npos || last_event_id.substr(0, colon) != epoch) {
                resync = true;
                cursor = current;
            } else {
                char* end = nullptr;
                const unsigned long long requested = std::strtoull(last_event_id.substr(colon + 1).c_str(), &end, 10);
                if (!end || *end != '\0' || requested > current) { resync = true; cursor = current; }
                else {
                    cursor = static_cast<uint64_t>(requested);
                    if (!state_.events.empty() && cursor + 1 < state_.events.front().seq) { resync = true; cursor = current; }
                    else for (const auto& event : state_.events) if (event.seq > cursor) backlog.push_back(event);
                }
            }
        } else cursor = current;
    }
    const std::string cursor_id = epoch + ":" + std::to_string(cursor);
    std::ostringstream header;
    header << "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream; charset=utf-8\r\n"
           << "Cache-Control: no-store\r\nX-Accel-Buffering: no\r\n"
           << "X-Content-Type-Options: nosniff\r\nContent-Security-Policy: frame-ancestors 'none'\r\n"
           << "Connection: close\r\n\r\n"
           << "id: " << cursor_id << "\nevent: ready\ndata: {\"cursor\":\"" << cursor_id << "\",\"reset\":" << (resync ? "true" : "false") << "}\n\n";
    if (!send_str(fd, header.str())) return;
    if (resync && !send_str(fd, "event: resync\ndata: {}\n\n")) return;
    for (auto event : backlog) {
        std::string data = event.data_json;
        const size_t end = data.rfind('}');
        if (end != std::string::npos) data.insert(end, ",\"replayed\":true");
        std::ostringstream packet;
        packet << "id: " << event.id << "\nevent: signal\ndata: " << data << "\n\n";
        if (!send_str(fd, packet.str())) return;
        cursor = event.seq;
    }
    while (!state_.stop.load()) {
        std::vector<EventItem> batch;
        {
            std::unique_lock<std::mutex> lock(state_.mu);
            state_.event_cv.wait_for(lock, std::chrono::seconds(15), [&] { return state_.stop.load() || state_.event_seq > cursor; });
            if (state_.stop.load()) break;
            for (const auto& event : state_.events) if (event.seq > cursor) batch.push_back(event);
        }
        if (batch.empty()) {
            if (!send_str(fd, ": keepalive\n\n")) break;
            continue;
        }
        for (const auto& event : batch) {
            cursor = event.seq;
            std::ostringstream packet;
            packet << "id: " << event.id << "\nevent: signal\ndata: " << event.data_json << "\n\n";
            if (!send_str(fd, packet.str())) return;
        }
    }
}

}  // namespace lc
