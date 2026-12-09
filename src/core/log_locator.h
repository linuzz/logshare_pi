#pragma once

#include <string>

namespace logshare {

// Where the logs live. OpenCPN writes opencpn.log into its private data dir
// on every platform (the -c config dir override included). On Android it
// deletes the file at each start; LogKeeper keeps the plugin's own copies in
// <private dir>/logshare/.
struct LogPaths {
    std::string dir;       // OpenCPN's private data dir
    std::string live;      // <dir>/opencpn.log
    std::string live_old;  // <dir>/opencpn.log.log, OpenCPN's 1 MB rotation; ignored
    std::string keep_dir;  // <dir>/logshare
    std::string current;   // <dir>/logshare/current.log: this run
    std::string previous;  // <dir>/logshare/previous.log: the run before
};

// Joins a directory and a name with one separator. Keeps the directory's
// own separator style ('\\' on Windows) and never doubles it.
std::string JoinPath(const std::string& dir, const std::string& name);

LogPaths LocateLogs(const std::string& private_dir);

}  // namespace logshare
