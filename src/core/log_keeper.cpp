#include "log_keeper.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace logshare {

namespace {

fs::path Path(const std::string& text) { return fs::u8path(text); }

bool IsFile(const std::string& text) {
    std::error_code ec;
    return fs::is_regular_file(Path(text), ec);
}

std::uint64_t SizeOf(const std::string& text, bool* ok) {
    std::error_code ec;
    const auto size = fs::file_size(Path(text), ec);
    *ok = !ec;
    return ec ? 0 : static_cast<std::uint64_t>(size);
}

}  // namespace

const char* KeepModeName(KeepMode mode) {
    switch (mode) {
        case KeepMode::Link:
            return "link";
        case KeepMode::Mirror:
            return "mirror";
        case KeepMode::None:
            break;
    }
    return "none";
}

LogKeeper::LogKeeper(LogPaths paths, Logger log) : LogKeeper(std::move(paths), std::move(log), Options()) {}

LogKeeper::LogKeeper(LogPaths paths, Logger log, Options options)
    : m_paths(std::move(paths)), m_log(std::move(log)), m_options(options) {}

void LogKeeper::Log(const std::string& text) const {
    if (m_log) {
        m_log("logshare: " + text);
    }
}

void LogKeeper::Fail(const std::string& why) {
    if (!m_stopped) {
        m_stopped = true;
        Log("mirror stopped: " + why + "; keeping " + std::to_string(m_written) + " bytes");
    }
}

void LogKeeper::Rotate() {
    if (!IsFile(m_paths.current)) {
        return;
    }
    std::error_code ec;
    // Where OpenCPN did not delete its log (desktop), current.log is still a
    // link to the live file: keep a copy, or previous.log would keep growing.
    if (IsFile(m_paths.live) && fs::equivalent(Path(m_paths.current), Path(m_paths.live), ec) && !ec) {
        fs::copy_file(Path(m_paths.current), Path(m_paths.previous), fs::copy_options::overwrite_existing, ec);
        if (ec) {
            Log("previous run not kept: copy failed: " + ec.message());
        }
        fs::remove(Path(m_paths.current), ec);
        return;
    }
    ec.clear();
    fs::rename(Path(m_paths.current), Path(m_paths.previous), ec);
    if (ec) {
        Log("previous run not kept: rename failed: " + ec.message());
    }
}

KeepMode LogKeeper::Start() {
    m_mode = KeepMode::None;
    m_offset = 0;
    m_written = 0;
    m_stopped = false;
    std::error_code ec;
    fs::create_directories(Path(m_paths.keep_dir), ec);
    if (ec) {
        Log("keep=none: cannot create " + m_paths.keep_dir + ": " + ec.message());
        return m_mode;
    }
    Rotate();
    if (!IsFile(m_paths.live)) {
        Log("keep=none: log not found: " + m_paths.live);
        return m_mode;
    }
    std::string link_error = "link disabled";
    if (m_options.allow_link) {
        ec.clear();
        fs::create_hard_link(Path(m_paths.live), Path(m_paths.current), ec);
        if (!ec) {
            m_mode = KeepMode::Link;
            Log("keep=link");
            return m_mode;
        }
        link_error = ec.message();
    }
    {
        std::ofstream reset(Path(m_paths.current), std::ios::binary | std::ios::trunc);
        if (!reset) {
            Log("keep=none: cannot write " + m_paths.current);
            return m_mode;
        }
    }
    m_mode = KeepMode::Mirror;
    Log("keep=mirror (" + link_error + ")");
    MirrorStep();
    return m_mode;
}

bool LogKeeper::MirrorStep() {
    if (m_mode != KeepMode::Mirror || m_stopped) {
        return !m_stopped;
    }
    bool ok = false;
    const std::uint64_t size = SizeOf(m_paths.live, &ok);
    if (!ok) {
        return true;  // the live log is gone for now; try again next step
    }
    std::ios::openmode append = std::ios::binary | std::ios::app;
    if (size < m_offset) {
        // The source shrank (rewritten or truncated): copy it again from 0.
        m_offset = 0;
        m_written = 0;
        append = std::ios::binary | std::ios::trunc;
    } else if (size == m_offset) {
        return true;
    }
    std::ifstream in(Path(m_paths.live), std::ios::binary);
    std::ofstream out(Path(m_paths.current), append);
    if (!in || !out) {
        Fail(in ? "cannot write " + m_paths.current : "cannot read " + m_paths.live);
        return false;
    }
    in.seekg(static_cast<std::streamoff>(m_offset));
    std::vector<char> buffer(64 * 1024);
    std::uint64_t left = size - m_offset;
    while (left > 0) {
        const std::size_t want = static_cast<std::size_t>(std::min<std::uint64_t>(left, buffer.size()));
        in.read(buffer.data(), static_cast<std::streamsize>(want));
        const std::size_t got = static_cast<std::size_t>(in.gcount());
        if (got == 0) {
            break;
        }
        std::size_t room = got;
        if (m_written + got > m_options.capacity) {
            room = static_cast<std::size_t>(m_options.capacity - m_written);
        }
        out.write(buffer.data(), static_cast<std::streamsize>(room));
        out.flush();
        if (!out || room < got) {
            if (out) {
                m_written += room;
            }
            Fail("write failed (storage full?)");
            return false;
        }
        m_written += got;
        m_offset += got;
        left -= got;
    }
    return true;
}

void LogKeeper::Stop() {
    if (m_mode == KeepMode::Mirror) {
        MirrorStep();
    }
}

bool LogKeeper::HasPrevious() const {
    bool ok = false;
    return SizeOf(m_paths.previous, &ok) > 0 && ok;
}

}  // namespace logshare
