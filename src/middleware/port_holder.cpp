#include "tobii/middleware/port_holder.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <pwd.h>
#include <sstream>
#include <unistd.h>
#include <vector>

namespace tobii::middleware {
namespace {

std::string ReadSmallFile(const std::string& path) {
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {};
    std::string out;
    char buf[8192];
    for (ssize_t n; (n = ::read(fd, buf, sizeof(buf))) > 0;) {
        out.append(buf, static_cast<std::size_t>(n));
        if (out.size() > (4u << 20)) break;
    }
    ::close(fd);
    return out;
}

std::string UserName(uid_t uid) {
    std::vector<char> buf(16384);
    passwd pw{};
    passwd* found = nullptr;
    if (::getpwuid_r(uid, &pw, buf.data(), buf.size(), &found) == 0 && found != nullptr) {
        return pw.pw_name;
    }
    return std::to_string(uid);
}

std::string Comm(pid_t pid) {
    std::string comm = ReadSmallFile("/proc/" + std::to_string(pid) + "/comm");
    while (!comm.empty() && (comm.back() == '\n' || comm.back() == ' ')) comm.pop_back();
    return comm;
}

bool ProcessUid(pid_t pid, uid_t& uid) {
    const std::string status = ReadSmallFile("/proc/" + std::to_string(pid) + "/status");
    const std::size_t at = status.find("\nUid:");
    if (at == std::string::npos) return false;
    uid = static_cast<uid_t>(std::strtoul(status.c_str() + at + 5, nullptr, 10));
    return true;
}

std::vector<pid_t> AllPids() {
    std::vector<pid_t> pids;
    DIR* proc = ::opendir("/proc");
    if (proc == nullptr) return pids;
    while (const dirent* entry = ::readdir(proc)) {
        if (entry->d_name[0] < '0' || entry->d_name[0] > '9') continue;
        pids.push_back(static_cast<pid_t>(std::atoi(entry->d_name)));
    }
    ::closedir(proc);
    return pids;
}

pid_t PidHoldingSocket(unsigned long inode) {
    const std::string wanted = "socket:[" + std::to_string(inode) + "]";
    for (const pid_t pid : AllPids()) {
        const std::string fd_dir = "/proc/" + std::to_string(pid) + "/fd";
        DIR* fds = ::opendir(fd_dir.c_str());
        if (fds == nullptr) continue;
        pid_t holder = 0;
        while (const dirent* entry = ::readdir(fds)) {
            if (entry->d_name[0] == '.') continue;
            char link[64];
            const ssize_t n =
                ::readlink((fd_dir + "/" + entry->d_name).c_str(), link, sizeof(link) - 1);
            if (n > 0 && wanted.compare(0, std::string::npos, link, static_cast<std::size_t>(n)) == 0) {
                holder = pid;
                break;
            }
        }
        ::closedir(fds);
        if (holder != 0) return holder;
    }
    return 0;
}

}

bool ListenerInTable(const std::string& table, std::uint16_t port, uid_t& uid,
                     unsigned long& inode) {
    char want_port[8];
    std::snprintf(want_port, sizeof(want_port), "%04X", port);
    std::istringstream lines(table);
    std::string line;
    std::getline(lines, line);
    while (std::getline(lines, line)) {
        std::istringstream fields(line);
        std::string sl, local, rem, st, queues, timer, retrnsmt, uid_s, timeout, inode_s;
        if (!(fields >> sl >> local >> rem >> st >> queues >> timer >> retrnsmt >> uid_s >>
              timeout >> inode_s)) {
            continue;
        }
        if (st != "0A") continue;
        const std::size_t colon = local.rfind(':');
        if (colon == std::string::npos || local.compare(colon + 1, std::string::npos, want_port) != 0) {
            continue;
        }
        uid = static_cast<uid_t>(std::strtoul(uid_s.c_str(), nullptr, 10));
        inode = std::strtoul(inode_s.c_str(), nullptr, 10);
        return true;
    }
    return false;
}

PortHolder FindPortHolder(std::uint16_t port) {
    PortHolder holder;
    unsigned long inode = 0;
    for (const char* table : {"/proc/net/tcp", "/proc/net/tcp6"}) {
        if (ListenerInTable(ReadSmallFile(table), port, holder.uid, inode)) {
            holder.found = true;
            break;
        }
    }
    if (!holder.found) return holder;
    holder.user = UserName(holder.uid);

    if (inode != 0) holder.pid = PidHoldingSocket(inode);
    if (holder.pid == 0) {
        pid_t only = 0;
        int count = 0;
        for (const pid_t pid : AllPids()) {
            uid_t uid = 0;
            if (pid == ::getpid() || Comm(pid) != "tobii-adapter") continue;
            if (!ProcessUid(pid, uid) || uid != holder.uid) continue;
            only = pid;
            ++count;
        }
        if (count == 1) holder.pid = only;
    }
    if (holder.pid != 0) holder.program = Comm(holder.pid);
    return holder;
}

bool ObsConfigWantsPort(const std::string& config_json, std::uint16_t port) {
    const auto value_of = [&](const char* key) -> std::string {
        const std::string needle = std::string("\"") + key + "\"";
        std::size_t at = config_json.find(needle);
        if (at == std::string::npos) return {};
        at = config_json.find(':', at + needle.size());
        if (at == std::string::npos) return {};
        ++at;
        while (at < config_json.size() && std::isspace(static_cast<unsigned char>(config_json[at]))) ++at;
        std::size_t end = at;
        while (end < config_json.size() && std::isalnum(static_cast<unsigned char>(config_json[end]))) ++end;
        return config_json.substr(at, end - at);
    };
    if (value_of("server_enabled") != "true") return false;
    const std::string configured = value_of("server_port");
    const long obs_port = configured.empty() ? 4455 : std::strtol(configured.c_str(), nullptr, 10);
    return obs_port == port;
}

GamePortCheck CheckGamePort(std::uint16_t port) {
    GamePortCheck check;
    check.holder = FindPortHolder(port);
    if (!check.holder.found) {
        check.state = GamePort::kFree;
    } else if (check.holder.uid == ::getuid() && check.holder.program == "tobii-adapter") {
        check.state = GamePort::kOurs;
    } else {
        check.state = GamePort::kTaken;
    }

    std::string config_home;
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && *xdg != '\0') {
        config_home = xdg;
    } else if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') {
        config_home = std::string(home) + "/.config";
    }
    std::vector<std::string> configs;
    if (!config_home.empty()) {
        configs.push_back(config_home + "/obs-studio/plugin_config/obs-websocket/config.json");
    }
    if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') {
        configs.push_back(std::string(home) + "/.var/app/com.obsproject.Studio/config/"
                                               "obs-studio/plugin_config/obs-websocket/config.json");
    }
    for (const auto& config : configs) {
        if (ObsConfigWantsPort(ReadSmallFile(config), port)) check.obs_wants_port = true;
    }
    return check;
}

std::string PortHolderAdvice(const PortHolder& holder) {
    if (holder.program == "obs") {
        return "OBS Studio's WebSocket server uses this port by default: in OBS, open Tools > "
               "WebSocket Server Settings and turn it off or give it another port";
    }
    if (holder.program == "tobii-adapter" && holder.uid != ::getuid()) {
        return "Another account (" + holder.user + ") is running tobii-faithful, and only one "
               "can serve games at a time";
    }
    return {};
}

std::string DescribePortHolder(const PortHolder& holder) {
    if (!holder.found) return "another program";
    if (holder.pid != 0 && !holder.program.empty()) {
        return holder.program + " (pid " + std::to_string(holder.pid) + ", user " + holder.user +
               ")";
    }
    return "a program run by " + holder.user;
}

}
