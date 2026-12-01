#include "tobii/usb/transport.hpp"

namespace tobii::usb {

std::string DescribeOpenFailure(const OpenFailure& seen) {
    if (seen.active_present && seen.access_denied) {
        return "permission denied opening the tracker (USB 2104:0313) - check that the udev "
               "rule 60-tobii-eyetracker5.rules is installed and that you are logged in at "
               "this machine";
    }
    if (seen.active_present) {
        return "the tracker (USB 2104:0313) is plugged in but could not be opened" +
               (seen.open_error.empty() ? std::string() : ": " + seen.open_error);
    }
    if (seen.inactive_present) {
        return "Device not in active state (USB 2104:0102) - unplug the tracker and plug "
               "it back in";
    }
    return "device not found (vid 0x2104 pid 0x0313) - is the tracker plugged in?";
}

}
