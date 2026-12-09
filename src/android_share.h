#pragma once

#include <string>

// Android share sheet through JNI (Qt5AndroidExtras). No wx in here: the
// Qt and wx headers stay in separate translation units.
//
// Route 1: copy the snapshot into Downloads via MediaStore
// (Download/logshare/<file_name>; the plugin's earlier copies there are
// deleted first; API 29+, no storage permission) and send its content:// URI with ACTION_SEND and
// FLAG_GRANT_READ_URI_PERMISSION. OpenCPN's manifest has no FileProvider.
// Route 2, if route 1 fails: ACTION_SEND with the tail of the log as
// EXTRA_TEXT (the caller caps it, 100 KB).
struct ShareOutcome {
    bool ok = false;
    std::string route;  // "mediastore" or "text"
    std::string error;  // why route 1, or both routes, failed
};

ShareOutcome ShareLogAndroid(const std::string& bytes, const std::string& file_name, const std::string& subject,
                             const std::string& fallback_text);
