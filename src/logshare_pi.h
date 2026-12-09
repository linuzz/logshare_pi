#pragma once

#include "log_keeper.h"
#include "ocpn_headers.h"
#include "share_choice.h"

#include <memory>
#include <string>

#include <wx/bitmap.h>
#include <wx/string.h>

class wxTimer;

class logshare_pi : public opencpn_plugin_118 {
public:
    explicit logshare_pi(void* plugin_manager);
    ~logshare_pi() override;

    int Init() override;
    bool DeInit() override;

    int GetAPIVersionMajor() override;
    int GetAPIVersionMinor() override;
    int GetPlugInVersionMajor() override;
    int GetPlugInVersionMinor() override;
    int GetPlugInVersionPatch() override;
    int GetPlugInVersionPost() override;
    const char* GetPlugInVersionPre() override;
    const char* GetPlugInVersionBuild() override;

    wxBitmap* GetPlugInBitmap() override;
    wxString GetCommonName() override;
    wxString GetShortDescription() override;
    wxString GetLongDescription() override;
    int GetToolbarToolCount() override;
    void OnToolbarToolCallback(int id) override;

private:
    int InstallToolbarTool();
    void StartKeeper();
    void StopKeeper();
    void LoadConfig();
    void SaveConfig();
#ifdef __OCPN__ANDROID__
    // Snapshot `source` (only lines holding `needle`, or all) and share it.
    void ShareLog(const std::string& source, const std::string& needle, const wxString& what,
                  const std::string& file_name);
    void ShareChosen();
    wxString PreviousLabel() const;
#endif

    int m_tool_id = -1;
    logshare::LogPaths m_paths;
    std::unique_ptr<logshare::LogKeeper> m_keeper;
    std::unique_ptr<wxTimer> m_mirror_timer;
    logshare::Choice m_choice = logshare::Choice::Whole;
};
