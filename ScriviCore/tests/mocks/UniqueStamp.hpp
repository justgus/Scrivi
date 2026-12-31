#pragma once
// A name no other test shares, for a temporary folder ([I-0355], [I-0352]). The clock alone is not enough: ctest runs every
// test in a process of its own, and two that start on one tick of it shared a folder, each deleting the other's files.

#include <atomic>
#include <chrono>
#include <string>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace scrivi::testing {

inline std::string uniqueStamp()
{
    static std::atomic<int> made{0};
#ifdef _WIN32
    const int pid = _getpid();
#else
    const int pid = static_cast<int>(getpid());
#endif
    return std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(pid) + "-" + std::to_string(made++);
}

}  // namespace scrivi::testing
