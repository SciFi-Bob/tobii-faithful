#pragma once

#include <cstdio>
#include <unistd.h>

namespace tobii {

inline constexpr int kRefusedRootExit = 78;

inline bool RefuseRoot(const char* program) {
    if (::geteuid() != 0) return false;
    std::fprintf(stderr,
                 "%s: not starting as root. tobii-faithful runs as your own user, in your "
                 "desktop session - start it without sudo.\n",
                 program);
    return true;
}

}
