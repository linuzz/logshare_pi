#include "check.h"
#include "log_keeper.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using logshare::KeepMode;
using logshare::LogKeeper;
using logshare::LogPaths;

namespace {

std::string Read(const std::string& path) {
    std::ifstream in(fs::u8path(path), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void Write(const std::string& path, const std::string& text, bool append = false) {
    std::ofstream out(fs::u8path(path), std::ios::binary | (append ? std::ios::app : std::ios::trunc));
    out << text;
}

bool Same(const std::string& a, const std::string& b) {
    std::error_code ec;
    return fs::equivalent(fs::u8path(a), fs::u8path(b), ec) && !ec;
}

struct Sandbox {
    explicit Sandbox(const char* name) {
        root = fs::temp_directory_path() / (std::string("logshare_test_") + name);
        fs::remove_all(root);
        fs::create_directories(root);
        paths = logshare::LocateLogs(root.u8string());
    }
    ~Sandbox() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
    LogKeeper Keeper(bool allow_link = true, std::uint64_t capacity = UINT64_MAX) {
        LogKeeper::Options options;
        options.allow_link = allow_link;
        options.capacity = capacity;
        return LogKeeper(paths, [this](const std::string& line) { log.push_back(line); }, options);
    }
    int Count(const std::string& needle) const {
        int n = 0;
        for (const auto& line : log) {
            n += line.find(needle) != std::string::npos ? 1 : 0;
        }
        return n;
    }
    fs::path root;
    LogPaths paths;
    std::vector<std::string> log;
};

// Android: OpenCPN deletes opencpn.log at each start; a hard link keeps the run.
void LinkKeepsRunAcrossRestart() {
    Sandbox box("link");
    Write(box.paths.live, "run1 start\n");
    auto first = box.Keeper();
    EXPECT(first.Start() == KeepMode::Link);
    EXPECT(box.Count("logshare: keep=link") == 1);
    EXPECT(Same(box.paths.current, box.paths.live));
    EXPECT(!first.HasPrevious());
    Write(box.paths.live, "run1 last line before crash\n", true);
    EXPECT(Read(box.paths.current) == "run1 start\nrun1 last line before crash\n");

    fs::remove(fs::u8path(box.paths.live));  // OpenCPN's delete at the next start
    Write(box.paths.live, "run2 start\n");
    auto second = box.Keeper();
    EXPECT(second.Start() == KeepMode::Link);
    EXPECT(second.HasPrevious());
    EXPECT(Read(box.paths.previous) == "run1 start\nrun1 last line before crash\n");
    EXPECT(Read(box.paths.current) == "run2 start\n");

    // A third run replaces the older previous.log.
    fs::remove(fs::u8path(box.paths.live));
    Write(box.paths.live, "run3\n");
    auto third = box.Keeper();
    third.Start();
    EXPECT(Read(box.paths.previous) == "run2 start\n");
}

// Desktop: OpenCPN keeps appending to the same file; previous.log is a copy.
void LinkWhenLogIsNotDeleted() {
    Sandbox box("desktop");
    Write(box.paths.live, "older runs\n");
    box.Keeper().Start();
    Write(box.paths.live, "run1\n", true);
    auto second = box.Keeper();
    EXPECT(second.Start() == KeepMode::Link);
    EXPECT(!Same(box.paths.previous, box.paths.live));
    EXPECT(Read(box.paths.previous) == "older runs\nrun1\n");
    Write(box.paths.live, "run2\n", true);
    EXPECT(Read(box.paths.previous) == "older runs\nrun1\n");
    EXPECT(Read(box.paths.current) == "older runs\nrun1\nrun2\n");
}

// FUSE may refuse link(): the mirror copies new bytes on each step.
void MirrorFollowsAndRestarts() {
    Sandbox box("mirror");
    Write(box.paths.live, "line 1\n");
    auto keeper = box.Keeper(false);
    EXPECT(keeper.Start() == KeepMode::Mirror);
    EXPECT(box.Count("logshare: keep=mirror") == 1);
    EXPECT(!Same(box.paths.current, box.paths.live));
    EXPECT(Read(box.paths.current) == "line 1\n");
    Write(box.paths.live, "line 2\r\n\xff\xfe binary\n", true);
    EXPECT(keeper.MirrorStep());
    EXPECT(Read(box.paths.current) == "line 1\nline 2\r\n\xff\xfe binary\n");
    EXPECT(keeper.MirrorStep());  // nothing new
    EXPECT(Read(box.paths.current) == Read(box.paths.live));

    Write(box.paths.live, "short\n");  // the source shrank
    EXPECT(keeper.MirrorStep());
    EXPECT(Read(box.paths.current) == "short\n");

    Write(box.paths.live, "last line before crash\n", true);
    keeper.Stop();  // DeInit's last read
    EXPECT(Read(box.paths.current) == "short\nlast line before crash\n");

    // Next start after a crash: the mirrored run becomes previous.log.
    fs::remove(fs::u8path(box.paths.live));
    Write(box.paths.live, "run2\n");
    auto next = box.Keeper(false);
    EXPECT(next.Start() == KeepMode::Mirror);
    EXPECT(Read(box.paths.previous) == "short\nlast line before crash\n");
    EXPECT(Read(box.paths.current) == "run2\n");
}

void MirrorStopsWhenStorageIsFull() {
    Sandbox box("full");
    Write(box.paths.live, "0123456789abcdefghij\n");
    auto keeper = box.Keeper(false, 10);
    keeper.Start();
    EXPECT(keeper.stopped());
    EXPECT(Read(box.paths.current) == "0123456789");
    Write(box.paths.live, "more\n", true);
    EXPECT(!keeper.MirrorStep());
    keeper.Stop();
    EXPECT(Read(box.paths.current) == "0123456789");
    EXPECT(box.Count("mirror stopped") == 1);
}

void MissingLog() {
    Sandbox box("missing");
    auto keeper = box.Keeper();
    EXPECT(keeper.Start() == KeepMode::None);
    EXPECT(box.Count("log not found") == 1);
    EXPECT(!keeper.HasPrevious());
    EXPECT(keeper.MirrorStep());  // not mirroring: nothing to do
}

void ModeNames() {
    EXPECT(std::string(logshare::KeepModeName(KeepMode::Link)) == "link");
    EXPECT(std::string(logshare::KeepModeName(KeepMode::Mirror)) == "mirror");
    EXPECT(std::string(logshare::KeepModeName(KeepMode::None)) == "none");
}

}  // namespace

int main() {
    LinkKeepsRunAcrossRestart();
    LinkWhenLogIsNotDeleted();
    MirrorFollowsAndRestarts();
    MirrorStopsWhenStorageIsFull();
    MissingLog();
    ModeNames();
    return check::Result("log_keeper");
}
