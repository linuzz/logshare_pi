#pragma once

#include <wx/string.h>

class wxWindow;

// Desktop fallback: opens the folder that holds the log in the system file
// manager. wxLaunchDefaultApplication is Explorer on Win32 and xdg-open on
// Linux; inside Flatpak xdg-open goes through the OpenURI portal. If it
// fails (no file manager, sandbox), a message shows the path instead.
bool OpenLogFolder(wxWindow* parent, const wxString& dir);
