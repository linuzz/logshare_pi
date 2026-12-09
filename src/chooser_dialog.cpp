#include "chooser_dialog.h"

#include "ocpn_headers.h"

#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/display.h>
#include <wx/font.h>
#include <wx/gdicmn.h>
#include <wx/intl.h>
#include <wx/log.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>

#include <algorithm>

namespace {

constexpr int kFirstId = wxID_HIGHEST + 100;
constexpr double kDialogWidthMm = 70.0;
constexpr double kGapMm = 1.5;

double DisplayPixelsPerMm() {
    const wxSize display = wxGetDisplaySize();
#ifdef __OCPN__ANDROID__
    const double width_mm = PlugInGetDisplaySizeMM();
#else
    const double width_mm = 0;
#endif
    return logshare::PixelsPerMm(display.GetWidth(), width_mm, wxGetDisplayPPI().GetWidth());
}

wxString LabelFor(logshare::Choice choice, const wxString& previous_label) {
    if (choice != logshare::Choice::Previous) {
        return wxGetTranslation(wxString::FromUTF8(logshare::ChoiceLabel(choice)));
    }
    return previous_label.empty() ? wxString(_("Previous run - none kept")) : previous_label;
}

class ChooserDialog : public wxDialog {
public:
    ChooserDialog(wxWindow* parent, logshare::Choice saved, const wxString& previous_label)
        : wxDialog(parent, wxID_ANY, _("Share log"), wxDefaultPosition, wxDefaultSize,
                   wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER) {
        const double ppmm = DisplayPixelsPerMm();
        const int row = logshare::TouchRowPixels(ppmm);
        const int gap = std::max(2, static_cast<int>(kGapMm * ppmm));
        const wxSize display = wxGetDisplaySize();
        const int width = std::min(static_cast<int>(display.GetWidth() * 0.9),
                                   std::max(row * 4, static_cast<int>(kDialogWidthMm * ppmm)));

        // Finger scroll if the rows do not fit (landscape phone).
        auto* scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
        scroll->SetScrollRate(0, std::max(1, row / 3));
        auto* rows = new wxBoxSizer(wxVERTICAL);
        for (logshare::Choice choice : logshare::kChoices) {
            const int index = logshare::ChoiceIndex(choice);
            auto* button = new wxButton(scroll, kFirstId + index, LabelFor(choice, previous_label),
                                        wxDefaultPosition, wxSize(-1, row));
            button->SetMinSize(wxSize(-1, row));
            if (choice == logshare::Choice::Previous && previous_label.empty()) {
                button->Disable();
            }
            if (choice == saved && button->IsEnabled()) {
                wxFont font = button->GetFont();
                font.SetWeight(wxFONTWEIGHT_BOLD);
                button->SetFont(font);
                button->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT));
                button->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT));
                button->SetDefault();
            }
            // wxQt on Android drops the EndModal code, so the pick is kept here.
            // One tap can arrive as a burst of clicks: only the first counts.
            button->Bind(wxEVT_BUTTON, [this, index](wxCommandEvent&) {
                if (m_pick >= 0) {
                    return;
                }
                m_pick = index;
                EndModal(wxID_OK);
            });
            rows->Add(button, 0, wxEXPAND | wxBOTTOM, gap);
        }
        scroll->SetSizer(rows);
        scroll->FitInside();

        // Taps outside a modal dialog do nothing on Android, so Cancel closes
        // it without a pick. It sits below the scroll area, always in view.
        auto* cancel = new wxButton(this, wxID_CANCEL, _("Cancel"), wxDefaultPosition, wxSize(-1, row));
        cancel->SetMinSize(wxSize(-1, row));
        cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (m_pick < 0) {
                EndModal(wxID_CANCEL);
            }
        });

        const int content = static_cast<int>(logshare::kChoices.size()) * (row + gap);
        const int height = std::min(content, static_cast<int>(display.GetHeight() * 0.7) - row - gap);
        scroll->SetMinSize(wxSize(width, height));
        auto* outer = new wxBoxSizer(wxVERTICAL);
        outer->Add(scroll, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, gap);
        outer->Add(cancel, 0, wxEXPAND | wxALL, gap);
        SetSizerAndFit(outer);
        CentreOnParent();
    }

    // Index into logshare::kChoices, or -1 when closed without a pick.
    int Pick() const { return m_pick; }

private:
    int m_pick = -1;
};

}  // namespace

bool ShowShareChooser(wxWindow* parent, logshare::Choice saved, const wxString& previous_label,
                      logshare::Choice* picked) {
    ChooserDialog dialog(parent, saved, previous_label);
    dialog.ShowModal();
    const int index = dialog.Pick();
    if (index < 0 || index >= static_cast<int>(logshare::kChoices.size())) {
        return false;
    }
    *picked = logshare::kChoices[static_cast<std::size_t>(index)];
    wxLogMessage("logshare: pick %s", logshare::ChoiceKey(*picked));
    return true;
}
