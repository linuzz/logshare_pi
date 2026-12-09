#include "logshare_pi.h"

#ifdef __OCPN__ANDROID__
#include "android_share.h"
#include "chooser_dialog.h"
#include "log_filter.h"

#include <fstream>
#include <iterator>
#endif
#ifndef __OCPN__ANDROID__
#include "open_folder.h"
#endif

#include <wx/datetime.h>
#include <wx/fileconf.h>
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
    LoadConfig();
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

void logshare_pi::LoadConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath("/PlugIns/logshare_pi");
    wxString key;
    config->Read("LastChoice", &key, wxString::FromUTF8(logshare::ChoiceKey(logshare::Choice::Whole)));
    m_choice = logshare::ChoiceFromKey(key.ToStdString());
}

void logshare_pi::SaveConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath("/PlugIns/logshare_pi");
    config->Write("LastChoice", wxString::FromUTF8(logshare::ChoiceKey(m_choice)));
    config->Flush();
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
    ShareChosen();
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

#ifdef __OCPN__ANDROID__
namespace {
// EXTRA_TEXT fallback cap: the Binder buffer is 1 MB per process.
constexpr std::size_t kTextFallbackBytes = 100 * 1024;
}  // namespace

void logshare_pi::ShareLog(const std::string& source, const std::string& needle, const wxString& what,
                           const std::string& file_name) {
    wxWindow* parent = GetOCPNCanvasWindow();
    if (m_paths.keep_dir.empty()) {
        OCPNMessageBox_PlugIn(parent, _("log not found: no private data dir"), _("LogShare"), wxOK);
        return;
    }
    // Share a snapshot, never the live file.
    const std::string snapshot = logshare::JoinPath(m_paths.keep_dir, "share.txt");
    const logshare::CopyResult copy = logshare::CopyFiltered(source, snapshot, needle);
    if (!copy.ok) {
        wxLogMessage("logshare: share %s: %s", what, wxString::FromUTF8(copy.error.c_str()));
        OCPNMessageBox_PlugIn(parent, wxString::FromUTF8(copy.error.c_str()), _("LogShare"), wxOK);
        return;
    }
    if (copy.lines_kept == 0) {
        wxLogMessage("logshare: share %s: no matching lines", what);
        OCPNMessageBox_PlugIn(parent, _("no matching lines"), _("LogShare"), wxOK);
        return;
    }
    std::ifstream in(snapshot, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const logshare::Tail tail = logshare::TailText(bytes, kTextFallbackBytes);
    const std::string subject = std::string("OpenCPN log - ") + what.ToUTF8().data();
    const ShareOutcome outcome = ShareLogAndroid(bytes, file_name, subject, tail.text);
    if (outcome.ok) {
        wxLogMessage("logshare: share %s: %s, %llu lines, %llu bytes, route=%s%s%s", what, file_name.c_str(),
                     static_cast<unsigned long long>(copy.lines_kept), static_cast<unsigned long long>(copy.bytes),
                     outcome.route.c_str(), outcome.error.empty() ? "" : " after: ",
                     wxString::FromUTF8(outcome.error.c_str()));
        return;
    }
    wxLogMessage("logshare: share %s failed: %s", what, wxString::FromUTF8(outcome.error.c_str()));
    OCPNMessageBox_PlugIn(parent, _("The share sheet could not open:") + "\n" + wxString::FromUTF8(outcome.error.c_str()),
                          _("LogShare"), wxOK);
}
wxString logshare_pi::PreviousLabel() const {
    if (!m_keeper || !m_keeper->HasPrevious()) {
        return wxString();
    }
    const wxDateTime when = wxFileName(wxString::FromUTF8(m_paths.previous.c_str())).GetModificationTime();
    const wxString date = when.IsValid() ? when.Format("%Y-%m-%d %H:%M") : wxString("?");
    return wxString::Format(_("Previous run - %s"), date);
}

void logshare_pi::ShareChosen() {
    logshare::Choice picked = m_choice;
    if (!ShowShareChooser(GetOCPNCanvasWindow(), m_choice, PreviousLabel(), &picked)) {
        wxLogMessage("logshare: chooser closed without a pick");
        return;
    }
    m_choice = picked;
    SaveConfig();
    const wxString what = wxString::FromUTF8(logshare::ChoiceKey(picked));
    // Name by choice and time: now, or when the previous run's log last changed.
    wxDateTime when = wxDateTime::Now();
    if (picked == logshare::Choice::Previous) {
        const wxDateTime kept = wxFileName(wxString::FromUTF8(m_paths.previous.c_str())).GetModificationTime();
        if (kept.IsValid()) {
            when = kept;
        }
    }
    const std::string name = logshare::ShareFileName(picked, when.Format("%Y-%m-%d_%H%M%S").ToStdString());
    if (picked == logshare::Choice::Previous) {
        ShareLog(m_paths.previous, std::string(), what, name);
    } else {
        ShareLog(m_paths.live, logshare::ChoiceNeedle(picked), what, name);
    }
}
#endif
