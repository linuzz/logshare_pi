#include "logshare_pi.h"

#ifndef __OCPN__ANDROID__
#include "open_folder.h"
#endif

#include <wx/filename.h>
#include <wx/intl.h>
#include <wx/log.h>
#include <wx/timer.h>

#if defined(__WXMSW__)
#define LOGSHARE_EXPORT __declspec(dllexport)
#else
#define LOGSHARE_EXPORT __attribute__((visibility("default")))
#endif

namespace {

// The toolbar SVGs ship in <plugin data dir>/data/. OpenCPN caches the
// rendered PNG by file path, so a redrawn icon needs a new file name.
wxString ToolbarSvg(const char* name) {
    const wxString root = GetPluginDataDir("logshare_pi");
    if (root.empty()) {
        return wxString();
    }
    wxFileName path(root, wxString::FromUTF8(name));
    path.AppendDir("data");
    return path.FileExists() ? path.GetFullPath() : wxString();
}

// Mirror mode only: copies the bytes OpenCPN added to its log each second.
class MirrorTimer : public wxTimer {
public:
    explicit MirrorTimer(logshare::LogKeeper* keeper) : m_keeper(keeper) {}
    void Notify() override {
        if (!m_keeper->MirrorStep()) {
            Stop();
        }
    }

private:
    logshare::LogKeeper* m_keeper;
};

void LogLine(const std::string& line) { wxLogMessage("%s", wxString::FromUTF8(line.c_str())); }

}  // namespace

extern "C" LOGSHARE_EXPORT opencpn_plugin* create_pi(void* plugin_manager) {
    return new logshare_pi(plugin_manager);
}

extern "C" LOGSHARE_EXPORT void destroy_pi(opencpn_plugin* plugin) { delete plugin; }

logshare_pi::logshare_pi(void* plugin_manager) : opencpn_plugin_118(plugin_manager) {}

logshare_pi::~logshare_pi() { StopKeeper(); }

int logshare_pi::Init() {
    StartKeeper();
    m_tool_id = InstallToolbarTool();
    return INSTALLS_TOOLBAR_TOOL | WANTS_CONFIG;
}

void logshare_pi::StartKeeper() {
    if (m_keeper) {
        return;
    }
    const wxString* dir = GetpPrivateApplicationDataLocation();
    if (!dir || dir->empty()) {
        wxLogMessage("logshare: keep=none: no private data dir");
        return;
    }
    m_paths = logshare::LocateLogs(dir->ToUTF8().data());
    m_keeper = std::make_unique<logshare::LogKeeper>(m_paths, LogLine);
    if (m_keeper->Start() == logshare::KeepMode::Mirror && !m_keeper->stopped()) {
        m_mirror_timer = std::make_unique<MirrorTimer>(m_keeper.get());
        m_mirror_timer->Start(1000);
    }
}

void logshare_pi::StopKeeper() {
    if (m_mirror_timer) {
        m_mirror_timer->Stop();
        m_mirror_timer.reset();
    }
    if (m_keeper) {
        m_keeper->Stop();
        m_keeper.reset();
    }
}

bool logshare_pi::DeInit() {
    StopKeeper();
    if (m_tool_id >= 0) {
        RemovePlugInTool(m_tool_id);
        m_tool_id = -1;
    }
    return true;
}

int logshare_pi::GetAPIVersionMajor() { return 1; }
int logshare_pi::GetAPIVersionMinor() { return 18; }
int logshare_pi::GetPlugInVersionMajor() { return 0; }
int logshare_pi::GetPlugInVersionMinor() { return 1; }
int logshare_pi::GetPlugInVersionPatch() { return 0; }
int logshare_pi::GetPlugInVersionPost() { return 0; }
const char* logshare_pi::GetPlugInVersionPre() { return ""; }
const char* logshare_pi::GetPlugInVersionBuild() { return ""; }

wxBitmap* logshare_pi::GetPlugInBitmap() {
    static wxBitmap* bitmap = nullptr;
    if (!bitmap) {
        const wxString svg = ToolbarSvg("logshare.svg");
        wxBitmap rendered;
        if (!svg.empty()) {
            rendered = GetBitmapFromSVGFile(svg, 32, 32);
        }
        bitmap = rendered.IsOk() ? new wxBitmap(rendered) : new wxBitmap(32, 32);
    }
    return bitmap;
}

wxString logshare_pi::GetCommonName() { return _("LogShare"); }

wxString logshare_pi::GetShortDescription() { return _("Share opencpn.log through the Android share sheet"); }

wxString logshare_pi::GetLongDescription() {
    wxString text = _(
        "One toolbar button sends opencpn.log through the Android share sheet: the whole log, only the lines of one "
        "plugin, or the previous run, kept even after a crash. On Windows and Linux the button opens the folder that "
        "holds the log. The plugin has no network code: the log goes only where you pick.\n\n");
    text += wxString::Format(_("Version %s. OpenCPN API 1.18."), wxString::FromUTF8(LOGSHARE_VERSION));
    return text;
}

int logshare_pi::GetToolbarToolCount() { return 1; }

void logshare_pi::OnToolbarToolCallback(int) {
#ifdef __OCPN__ANDROID__
    wxLogMessage("logshare: share is not wired yet");
#else
    // The live log's folder; it also holds logshare/ with the kept runs.
    OpenLogFolder(GetOCPNCanvasWindow(), wxString::FromUTF8(m_paths.dir.c_str()));
#endif
}

int logshare_pi::InstallToolbarTool() {
    const wxString tip = _("Share log");
    const wxString help = _("Shares opencpn.log, or opens its folder on the desktop");
    const wxString normal = ToolbarSvg("logshare.svg");
    const wxString rollover = ToolbarSvg("logshare_rollover.svg");
    const wxString toggled = ToolbarSvg("logshare_toggled.svg");
    int tool_id = -1;
    if (!normal.empty() && !rollover.empty() && !toggled.empty()) {
        tool_id = InsertPlugInToolSVG(tip, normal, rollover, toggled, wxITEM_NORMAL, tip, help, nullptr, -1, 0, this);
    }
    if (tool_id <= 0) {
        wxLogMessage("logshare: toolbar SVG missing in %s, using a bitmap", GetPluginDataDir("logshare_pi"));
        wxBitmap* bitmap = GetPlugInBitmap();
        tool_id = InsertPlugInTool(tip, bitmap, bitmap, wxITEM_NORMAL, tip, help, nullptr, -1, 0, this);
    }
    return tool_id;
}
