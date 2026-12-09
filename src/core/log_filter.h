#pragma once

#include <cstdint>
#include <limits>
#include <string>

namespace logshare {

struct CopyResult {
    bool ok = false;
    std::uint64_t lines_kept = 0;
    std::uint64_t bytes = 0;
    std::string error;  // "log not found: <path>", "cannot write <path>", ...
};

// Copies src into dst, keeping only the lines that contain `needle` (every
// line when it is empty). "Contains", not "starts with": OpenCPN puts a
// timestamp first. Bytes are copied as they are (CRLF, non-UTF-8); a last
// line without a newline is kept as it is. The copy is a snapshot, never
// the live file. `capacity` stands in for a full storage in the tests.
CopyResult CopyFiltered(const std::string& src, const std::string& dst, const std::string& needle,
                        std::uint64_t capacity = std::numeric_limits<std::uint64_t>::max());

// The same filter on text in memory.
std::string FilterText(const std::string& data, const std::string& needle);

struct Tail {
    std::string text;
    std::uint64_t omitted_lines = 0;
};

// The last whole lines of `data` that fit in max_bytes. When lines are
// left out, the first line says "truncated, N lines omitted" and counts
// toward max_bytes. For the EXTRA_TEXT fallback of the Android share.
Tail TailText(const std::string& data, std::size_t max_bytes);

}  // namespace logshare
