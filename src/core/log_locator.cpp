#include "log_locator.h"

namespace logshare {

std::string JoinPath(const std::string& dir, const std::string& name) {
    if (dir.empty()) {
        return name;
    }
    const bool backslash = dir.find('\\') != std::string::npos && dir.find('/') == std::string::npos;
    const char separator = backslash ? '\\' : '/';
    std::string joined = dir;
    while (joined.size() > 1 && (joined.back() == '/' || joined.back() == '\\')) {
        joined.pop_back();
    }
    if (joined.back() != '/' && joined.back() != '\\') {
        joined += separator;
    }
    std::size_t start = 0;
    while (start < name.size() && (name[start] == '/' || name[start] == '\\')) {
        ++start;
    }
    return joined + name.substr(start);
}

LogPaths LocateLogs(const std::string& private_dir) {
    LogPaths paths;
    paths.dir = private_dir;
    paths.live = JoinPath(private_dir, "opencpn.log");
    paths.live_old = JoinPath(private_dir, "opencpn.log.log");
    paths.keep_dir = JoinPath(private_dir, "logshare");
    paths.current = JoinPath(paths.keep_dir, "current.log");
    paths.previous = JoinPath(paths.keep_dir, "previous.log");
    return paths;
}

}  // namespace logshare
