#include "log_filter.h"

#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

namespace logshare {

namespace {

bool Keep(const std::string& line, const std::string& needle) {
    return needle.empty() || line.find(needle) != std::string::npos;
}

std::size_t CountLines(const std::string& data, std::size_t end) {
    std::size_t lines = 0;
    for (std::size_t i = 0; i < end; ++i) {
        lines += data[i] == '\n' ? 1 : 0;
    }
    if (end > 0 && data[end - 1] != '\n') {
        ++lines;
    }
    return lines;
}

}  // namespace

CopyResult CopyFiltered(const std::string& src, const std::string& dst, const std::string& needle,
                        std::uint64_t capacity) {
    CopyResult result;
    std::ifstream in(fs::u8path(src), std::ios::binary);
    if (!in) {
        result.error = "log not found: " + src;
        return result;
    }
    std::ofstream out(fs::u8path(dst), std::ios::binary | std::ios::trunc);
    if (!out) {
        result.error = "cannot write " + dst;
        return result;
    }
    auto emit = [&](const std::string& line) {
        if (!Keep(line, needle)) {
            return true;
        }
        if (result.bytes + line.size() > capacity) {
            return false;
        }
        out.write(line.data(), static_cast<std::streamsize>(line.size()));
        if (!out) {
            return false;
        }
        result.bytes += line.size();
        ++result.lines_kept;
        return true;
    };
    std::vector<char> buffer(64 * 1024);
    std::string line;
    while (in) {
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::size_t got = static_cast<std::size_t>(in.gcount());
        for (std::size_t i = 0; i < got; ++i) {
            line.push_back(buffer[i]);
            if (buffer[i] == '\n') {
                if (!emit(line)) {
                    result.error = "cannot write " + dst + " (storage full?)";
                    return result;
                }
                line.clear();
            }
        }
    }
    if (!line.empty() && !emit(line)) {
        result.error = "cannot write " + dst + " (storage full?)";
        return result;
    }
    out.flush();
    if (!out) {
        result.error = "cannot write " + dst + " (storage full?)";
        return result;
    }
    result.ok = true;
    return result;
}

std::string FilterText(const std::string& data, const std::string& needle) {
    std::string kept;
    std::size_t start = 0;
    while (start < data.size()) {
        std::size_t end = data.find('\n', start);
        end = end == std::string::npos ? data.size() : end + 1;
        const std::string line = data.substr(start, end - start);
        if (Keep(line, needle)) {
            kept += line;
        }
        start = end;
    }
    return kept;
}

Tail TailText(const std::string& data, std::size_t max_bytes) {
    Tail tail;
    if (data.size() <= max_bytes) {
        tail.text = data;
        return tail;
    }
    // Header length grows with the digit count; size it for the worst case.
    const std::size_t total_lines = CountLines(data, data.size());
    const std::string widest = "truncated, " + std::to_string(total_lines) + " lines omitted\n";
    if (widest.size() >= max_bytes) {
        return tail;  // no room for any line
    }
    const std::size_t room = max_bytes - widest.size();
    std::size_t start = data.size() - room;
    // Start at a whole line: after the first newline at or past start - 1.
    if (start > 0 && data[start - 1] != '\n') {
        const std::size_t newline = data.find('\n', start);
        start = newline == std::string::npos ? data.size() : newline + 1;
    }
    tail.omitted_lines = CountLines(data, start);
    tail.text = "truncated, " + std::to_string(tail.omitted_lines) + " lines omitted\n" + data.substr(start);
    return tail;
}

}  // namespace logshare
