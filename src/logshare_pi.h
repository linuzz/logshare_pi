#pragma once

#include "ocpn_headers.h"

#include <wx/bitmap.h>
#include <wx/string.h>

class logshare_pi : public opencpn_plugin_118 {
public:
    explicit logshare_pi(void* plugin_manager);
    ~logshare_pi() override = default;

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

    int m_tool_id = -1;
};
