#include "check.h"
#include "log_locator.h"

using logshare::JoinPath;
using logshare::LocateLogs;

int main() {
    EXPECT(JoinPath("/data/opencpn", "opencpn.log") == "/data/opencpn/opencpn.log");
    EXPECT(JoinPath("/data/opencpn/", "opencpn.log") == "/data/opencpn/opencpn.log");
    EXPECT(JoinPath("/data/opencpn//", "/opencpn.log") == "/data/opencpn/opencpn.log");
    EXPECT(JoinPath("C:\\ProgramData\\opencpn", "opencpn.log") == "C:\\ProgramData\\opencpn\\opencpn.log");
    EXPECT(JoinPath("C:\\ProgramData\\opencpn\\", "opencpn.log") == "C:\\ProgramData\\opencpn\\opencpn.log");
    EXPECT(JoinPath("", "opencpn.log") == "opencpn.log");
    EXPECT(JoinPath("/", "opencpn.log") == "/opencpn.log");

    const auto android = LocateLogs("/storage/emulated/0/Android/data/org.opencpn.opencpn/files");
    EXPECT(android.live == "/storage/emulated/0/Android/data/org.opencpn.opencpn/files/opencpn.log");
    EXPECT(android.live_old == "/storage/emulated/0/Android/data/org.opencpn.opencpn/files/opencpn.log.log");
    EXPECT(android.keep_dir == "/storage/emulated/0/Android/data/org.opencpn.opencpn/files/logshare");
    EXPECT(android.current == "/storage/emulated/0/Android/data/org.opencpn.opencpn/files/logshare/current.log");
    EXPECT(android.previous == "/storage/emulated/0/Android/data/org.opencpn.opencpn/files/logshare/previous.log");

    const auto windows = LocateLogs("C:\\ProgramData\\opencpn\\");
    EXPECT(windows.live == "C:\\ProgramData\\opencpn\\opencpn.log");
    EXPECT(windows.current == "C:\\ProgramData\\opencpn\\logshare\\current.log");
    return check::Result("log_locator");
}
