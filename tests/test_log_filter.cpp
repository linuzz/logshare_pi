#include "check.h"
#include "log_filter.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using logshare::CopyFiltered;
using logshare::FilterText;
using logshare::TailText;

namespace {

std::string Read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void Write(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

const std::string kLog =
    "12:00:01.100 EST MESSAGE logshare: keep=link\r\n"
    "12:00:02.200 EST MESSAGE lop touch: tap at 10,20\n"
    "12:00:03.300 EST MESSAGE navtools touch: drag\n"
    "12:00:04.400 EST MESSAGE raw \xff\xfe bytes lop touch: second\n"
    "lop touch: at line start, no newline at end";

void CopyKeepsMatchingLinesByteForByte(const fs::path& dir) {
    const fs::path src = dir / "opencpn.log";
    const fs::path dst = dir / "share.txt";
    Write(src, kLog);

    auto whole = CopyFiltered(src.u8string(), dst.u8string(), "");
    EXPECT(whole.ok);
    EXPECT(whole.lines_kept == 5);
    EXPECT(Read(dst) == kLog);
    EXPECT(whole.bytes == kLog.size());

    auto lop = CopyFiltered(src.u8string(), dst.u8string(), "lop touch:");
    EXPECT(lop.ok);
    EXPECT(lop.lines_kept == 3);
    EXPECT(Read(dst) ==
           "12:00:02.200 EST MESSAGE lop touch: tap at 10,20\n"
           "12:00:04.400 EST MESSAGE raw \xff\xfe bytes lop touch: second\n"
           "lop touch: at line start, no newline at end");

    auto nav = CopyFiltered(src.u8string(), dst.u8string(), "navtools touch");
    EXPECT(nav.ok && nav.lines_kept == 1);
    EXPECT(Read(dst) == "12:00:03.300 EST MESSAGE navtools touch: drag\n");

    auto none = CopyFiltered(src.u8string(), dst.u8string(), "nothing like this");
    EXPECT(none.ok && none.lines_kept == 0);
    EXPECT(Read(dst).empty());

    // The source keeps changing; the copy is a snapshot.
    Write(src, kLog + "\nlater line\n");
    EXPECT(Read(dst).empty());
}

void CopyErrors(const fs::path& dir) {
    auto missing = CopyFiltered((dir / "absent.log").u8string(), (dir / "x.txt").u8string(), "");
    EXPECT(!missing.ok);
    EXPECT(missing.error.find("log not found: ") == 0);

    const fs::path src = dir / "opencpn.log";
    Write(src, kLog);
    auto full = CopyFiltered(src.u8string(), (dir / "full.txt").u8string(), "", 60);
    EXPECT(!full.ok);
    EXPECT(full.error.find("storage full") != std::string::npos);

    auto bad_dst = CopyFiltered(src.u8string(), (dir / "no_such_dir" / "x.txt").u8string(), "");
    EXPECT(!bad_dst.ok);
    EXPECT(bad_dst.error.find("cannot write") == 0);
}

void FilterInMemory() {
    EXPECT(FilterText(kLog, "") == kLog);
    EXPECT(FilterText(kLog, "navtools touch") == "12:00:03.300 EST MESSAGE navtools touch: drag\n");
    EXPECT(FilterText("", "x").empty());
}

void Tails() {
    EXPECT(TailText("a\nb\n", 100).text == "a\nb\n");
    EXPECT(TailText("a\nb\n", 100).omitted_lines == 0);

    std::string big;
    for (int i = 0; i < 1000; ++i) {
        big += "line " + std::to_string(i) + "\n";
    }
    const auto tail = TailText(big, 200);
    EXPECT(tail.text.size() <= 200);
    EXPECT(tail.text.find("truncated, ") == 0);
    EXPECT(tail.text.back() == '\n');
    EXPECT(tail.text.find("line 999\n") != std::string::npos);
    const std::string header = "truncated, " + std::to_string(tail.omitted_lines) + " lines omitted\n";
    EXPECT(tail.text.compare(0, header.size(), header) == 0);
    // Header line + kept whole lines account for every line.
    const std::string body = tail.text.substr(header.size());
    std::size_t kept = 0;
    for (char c : body) {
        kept += c == '\n' ? 1 : 0;
    }
    EXPECT(kept + tail.omitted_lines == 1000);
    EXPECT(body.find("line ") == 0);  // starts at a whole line

    EXPECT(TailText(big, 10).text.empty());  // no room even for the header
    EXPECT(TailText(std::string(300, 'x'), 100).text.find("truncated, 1 lines omitted\n") == 0);
}

}  // namespace

int main() {
    const fs::path dir = fs::temp_directory_path() / "logshare_test_filter";
    fs::remove_all(dir);
    fs::create_directories(dir);
    CopyKeepsMatchingLinesByteForByte(dir);
    CopyErrors(dir);
    FilterInMemory();
    Tails();
    fs::remove_all(dir);
    return check::Result("log_filter");
}
