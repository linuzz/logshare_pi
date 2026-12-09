#include "open_folder.h"

#include "ocpn_headers.h"

#include <wx/intl.h>
#include <wx/log.h>
#include <wx/utils.h>

bool OpenLogFolder(wxWindow* parent, const wxString& dir) {
    if (!dir.empty() && wxLaunchDefaultApplication(dir)) {
        wxLogMessage("logshare: opened log folder %s", dir);
        return true;
    }
    wxLogMessage("logshare: cannot open log folder %s", dir);
    OCPNMessageBox_PlugIn(parent, _("The log is in this folder:") + "\n" + dir, _("LogShare"), wxOK);
    return false;
}
