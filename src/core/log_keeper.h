#pragma once

#include "log_locator.h"

#include <cstdint>
#include <functional>
#include <limits>
#include <string>

namespace logshare {

enum class KeepMode { None, Link, Mirror };

const char* KeepModeName(KeepMode mode);

// Keeps this run's log and the run before, whatever their size and after a
// crash. OpenCPN on Android deletes opencpn.log at every start (and keeps
// opencpn.log.log only past 1 MB), so the plugin keeps its own copies.
//
// Start(), at plugin Init: logshare/current.log becomes previous.log, then
// current.log is hard-linked to the live opencpn.log, so it holds every line
// up to a crash and survives OpenCPN's delete at the next start. If link()
// is refused (FUSE storage on Android can), current.log is a mirror instead:
// MirrorStep() appends the bytes added since the last step (the plugin calls
// it every second and at DeInit) and starts again from 0 if the source
// shrinks. If a mirror write fails (storage full), the mirror stops, logs
// once and keeps what it copied.
class LogKeeper {
public:
    using Logger = std::function<void(const std::string&)>;

    struct Options {
        bool allow_link = true;
        // Bytes current.log may hold before writes fail; tests use it to
        // stand in for a full storage.
        std::uint64_t capacity = std::numeric_limits<std::uint64_t>::max();
    };

    LogKeeper(LogPaths paths, Logger log);
    LogKeeper(LogPaths paths, Logger log, Options options);

    KeepMode Start();
    // Mirror mode only; returns false once the mirror has stopped.
    bool MirrorStep();
    void Stop();

    KeepMode mode() const { return m_mode; }
    bool stopped() const { return m_stopped; }
    bool HasPrevious() const;
    const LogPaths& paths() const { return m_paths; }

private:
    void Rotate();
    void Log(const std::string& text) const;
    void Fail(const std::string& why);

    LogPaths m_paths;
    Logger m_log;
    Options m_options;
    KeepMode m_mode = KeepMode::None;
    std::uint64_t m_offset = 0;
    std::uint64_t m_written = 0;
    bool m_stopped = false;
};

}  // namespace logshare
