#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <string>
#include <unordered_map>

using Store = std::unordered_map<std::string, std::string>;

// TCP may split a frame across multiple reads or writes.
bool transfer(int fd, void* buffer, size_t left, bool writing) {
    auto* p = static_cast<char*>(buffer);
    while (left) {
        ssize_t n = writing ? write(fd, p, left) : read(fd, p, left);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        p += n;
        left -= n;
    }
    return true;
}

std::string execute(Store& db, const std::string& request) {
    auto first = request.find(' ');
    if (first == std::string::npos) return "ERR missing key";
    auto op = request.substr(0, first);
    auto last = request.find(' ', first + 1);
    auto key = request.substr(first + 1, last - first - 1);
    if (key.empty()) return "ERR empty key";

    if (op == "SET") {
        if (last == std::string::npos) return "ERR missing value";
        db[key] = request.substr(last + 1);
        return "OK";
    }
    if (last != std::string::npos) return "ERR extra arguments";
    if (op == "DEL") return std::to_string(db.erase(key));
    if (op == "GET") {
        auto it = db.find(key);
        if (it == db.end()) return "NIL";
        return "VALUE " + it->second;
    }
    return "ERR unknown command";
}

void serve(int fd, Store& db) {
    uint32_t header;
    while (transfer(fd, &header, sizeof header, false)) {
        auto length = ntohl(header);
        if (length > 65536) return;
        std::string request(length, '\0');
        if (!transfer(fd, request.data(), length, false)) return;
        auto reply = execute(db, request);
        header = htonl(reply.size());
        if (!transfer(fd, &header, sizeof header, true) ||
            !transfer(fd, reply.data(), reply.size(), true)) return;
    }
}

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) { perror("socket"); return 1; }
    int on = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(1234);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0 ||
        listen(listener, 16) < 0) {
        perror("server startup");
        return 1;
    }
    Store db;
    puts("Listening on 127.0.0.1:1234");
    for (;;) {
        int fd = accept(listener, nullptr, nullptr);
        if (fd < 0 && errno == EINTR) continue;
        if (fd < 0) { perror("accept"); return 1; }
        serve(fd, db);
        close(fd);
    }
}
