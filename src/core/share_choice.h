#pragma once

#include <array>
#include <string>

namespace logshare {

// The chooser's options, in the order they show. The last pick is saved in
// opencpn.ini under its key and shown as the default next time.
enum class Choice { Whole, Lop, NavTools, Previous };

inline constexpr std::array<Choice, 4> kChoices = {Choice::Whole, Choice::Lop, Choice::NavTools,
                                                   Choice::Previous};

const char* ChoiceKey(Choice choice);
// Unknown or empty keys give Choice::Whole.
Choice ChoiceFromKey(const std::string& key);
// The text a kept line must contain; empty keeps every line.
const char* ChoiceNeedle(Choice choice);
// The English button label, without the previous run's date.
const char* ChoiceLabel(Choice choice);
int ChoiceIndex(Choice choice);
// The shared file's name: opencpn-log_<tag>_<stamp>.txt, tag whole,
// lop-touch, navtools-touch or previous; stamp as YYYY-MM-DD_HHMMSS.
std::string ShareFileName(Choice choice, const std::string& stamp);

// Touch rows: at least 9 mm tall on the phone, all the same height.
inline constexpr double kTouchRowMm = 9.0;
int TouchRowPixels(double pixels_per_mm);
// Pixels per millimetre from the display width; falls back to the PPI
// when OpenCPN does not know the physical size (0 or less).
double PixelsPerMm(int display_width_px, double display_width_mm, double fallback_ppi);

}  // namespace logshare
