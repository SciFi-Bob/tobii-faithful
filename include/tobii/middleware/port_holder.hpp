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

bool ListenerInTable(const std::string& table, std::uint16_t port, uid_t& uid,
                     unsigned long& inode);

}
