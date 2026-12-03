#pragma once

#include "tobii/middleware/port_holder.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

namespace tobii::manager {

class PortWatch {
public:
    explicit PortWatch(std::uint16_t port) : port_(port), thread_([this] { Run(); }) {}
    ~PortWatch() {
        stop_ = true;
        thread_.join();
    }
    PortWatch(const PortWatch&) = delete;
    PortWatch& operator=(const PortWatch&) = delete;

    std::optional<middleware::GamePortCheck> Latest() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return latest_;
    }

    bool FreeTwice() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return free_count_ >= 2;
    }

private:
    void Run() {
        using namespace std::chrono_literals;
        while (!stop_) {
            auto check = middleware::CheckGamePort(port_);
            {
                std::lock_guard<std::mutex> lock(mutex_);
                free_count_ = check.state == middleware::GamePort::kFree ? free_count_ + 1 : 0;
                latest_ = std::move(check);
            }
            for (int i = 0; i < 50 && !stop_; ++i) std::this_thread::sleep_for(100ms);
        }
    }

    const std::uint16_t port_;
    std::atomic<bool> stop_{false};
    mutable std::mutex mutex_;
    std::optional<middleware::GamePortCheck> latest_;
    int free_count_ = 0;
    std::thread thread_;
};

}
