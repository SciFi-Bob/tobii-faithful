#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <vector>

namespace tobii::wine {

struct Prefix {
    std::string path;
    std::string server_dir;
    pid_t pid = 0;
    bool has_game_process = false;
    std::string wine_binary;
};

bool IsGameProcess(const std::string& cmdline);

std::string WineBinaryFrom(const std::string& exe_path);

struct ProcessInPrefix {
    pid_t pid = 0;
    std::string prefix;
    std::string cmdline;
    std::string exe;
};

std::vector<Prefix> GroupByPrefix(const std::vector<ProcessInPrefix>& processes);

std::vector<Prefix> FindPrefixes();

std::string ServerDirFor(const std::string& prefix_path);

std::string StageForPrefix(const Prefix& prefix, const std::string& exe_path);

pid_t LaunchInPrefix(const std::string& prefix_path, const std::string& exe_path,
                     const std::vector<std::string>& args,
                     const std::string& wine_binary,
                     int* stdout_read = nullptr,
                     int* stderr_read = nullptr);

inline constexpr std::size_t kWineComplaintMax = 200;

std::string WineComplaint(std::string_view said);

}
