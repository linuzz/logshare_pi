#include "check.h"
#include "share_choice.h"

#include <cmath>
#include <set>
#include <string>

using logshare::Choice;

int main() {
    // Keys round-trip and are distinct; unknown keys fall back to the whole log.
    std::set<std::string> keys;
    for (Choice choice : logshare::kChoices) {
        keys.insert(logshare::ChoiceKey(choice));
        EXPECT(logshare::ChoiceFromKey(logshare::ChoiceKey(choice)) == choice);
    }
    EXPECT(keys.size() == logshare::kChoices.size());
    EXPECT(logshare::ChoiceFromKey("") == Choice::Whole);
    EXPECT(logshare::ChoiceFromKey("garbage") == Choice::Whole);

    EXPECT(std::string(logshare::ChoiceNeedle(Choice::Whole)).empty());
    EXPECT(std::string(logshare::ChoiceNeedle(Choice::Lop)) == "lop touch:");
    EXPECT(std::string(logshare::ChoiceNeedle(Choice::NavTools)) == "navtools touch");
    EXPECT(std::string(logshare::ChoiceNeedle(Choice::Previous)).empty());

    // Order shown in the chooser (D1): whole, lop, navtools, previous.
    EXPECT(logshare::ChoiceIndex(Choice::Whole) == 0);
    EXPECT(logshare::ChoiceIndex(Choice::Lop) == 1);
    EXPECT(logshare::ChoiceIndex(Choice::NavTools) == 2);
    EXPECT(logshare::ChoiceIndex(Choice::Previous) == 3);
    EXPECT(std::string(logshare::ChoiceLabel(Choice::Previous)) == "Previous run");

    // File names: one per choice, with the stamp the caller gives.
    EXPECT(logshare::ShareFileName(Choice::Whole, "2026-12-09_134512") == "opencpn-log_whole_2026-12-09_134512.txt");
    EXPECT(logshare::ShareFileName(Choice::Lop, "2026-12-09_134512") == "opencpn-log_lop-touch_2026-12-09_134512.txt");
    EXPECT(logshare::ShareFileName(Choice::NavTools, "x") == "opencpn-log_navtools-touch_x.txt");
    EXPECT(logshare::ShareFileName(Choice::Previous, "x") == "opencpn-log_previous_x.txt");

    // 9 mm rows: a 360 dp phone at 2.625x (1080 px over about 68 mm).
    const double ppmm = logshare::PixelsPerMm(1080, 68.0, 0);
    EXPECT(std::fabs(ppmm - 1080 / 68.0) < 1e-9);
    const int row = logshare::TouchRowPixels(ppmm);
    EXPECT(row >= 9.0 * ppmm);
    EXPECT(row < 9.0 * ppmm + 1);
    // Unknown physical size: the PPI, then Android's 160 dpi baseline.
    EXPECT(std::fabs(logshare::PixelsPerMm(1080, 0, 254.0) - 10.0) < 1e-9);
    EXPECT(std::fabs(logshare::PixelsPerMm(0, 0, 0) - 160.0 / 25.4) < 1e-9);
    EXPECT(logshare::TouchRowPixels(0) == static_cast<int>(std::ceil(9.0 * 160.0 / 25.4)));
    return check::Result("share_choice");
}
