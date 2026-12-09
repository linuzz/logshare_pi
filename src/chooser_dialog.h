#pragma once

#include "share_choice.h"

#include <wx/string.h>

class wxWindow;

// The chooser the toolbar button opens on Android (D1): Whole log /
// "lop touch:" / "navtools touch" / Previous run. One tap on an option
// picks it and closes the chooser. The saved choice is highlighted.
// Cancel (or closing without a pick) returns false and changes nothing.
//
// previous_label: "Previous run - <date>", or empty when no previous run
// is kept (the option then reads "none kept" and is disabled).
bool ShowShareChooser(wxWindow* parent, logshare::Choice saved, const wxString& previous_label,
                      logshare::Choice* picked);
