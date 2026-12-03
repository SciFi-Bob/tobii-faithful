#pragma once

#include <cstdint>
#include <string>
#include <sys/types.h>

namespace tobii::middleware {

struct PortHolder {
    bool found = false;
    uid_t uid = 0;
    std::string user;
    pid_t pid = 0;
    std::string program;
};

PortHolder FindPortHolder(std::uint16_t port);

std::string DescribePortHolder(const PortHolder& holder);

std::string PortHolderAdvice(const PortHolder& holder);

enum class GamePort {
    kOurs,
    kFree,
    kTaken,
};

struct GamePortCheck {
    GamePort state = GamePort::kFree;
    PortHolder holder;
    bool obs_wants_port = false;
};

GamePortCheck CheckGamePort(std::uint16_t port);

bool ObsConfigWantsPort(const std::string& config_json, std::uint16_t port);

bool ListenerInTable(const std::string& table, std::uint16_t port, uid_t& uid,
                     unsigned long& inode);

}
