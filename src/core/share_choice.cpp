#include "share_choice.h"

#include <cmath>

namespace logshare {

const char* ChoiceKey(Choice choice) {
    switch (choice) {
        case Choice::Lop:
            return "lop";
        case Choice::NavTools:
            return "navtools";
        case Choice::Previous:
            return "previous";
        case Choice::Whole:
            break;
    }
    return "whole";
}

Choice ChoiceFromKey(const std::string& key) {
    for (Choice choice : kChoices) {
        if (key == ChoiceKey(choice)) {
            return choice;
        }
    }
    return Choice::Whole;
}

const char* ChoiceNeedle(Choice choice) {
    switch (choice) {
        case Choice::Lop:
            return "lop touch:";
        case Choice::NavTools:
            return "navtools touch";
        case Choice::Whole:
        case Choice::Previous:
            break;
    }
    return "";
}

const char* ChoiceLabel(Choice choice) {
    switch (choice) {
        case Choice::Lop:
            return "Only \"lop touch:\" lines";
        case Choice::NavTools:
            return "Only \"navtools touch\" lines";
        case Choice::Previous:
            return "Previous run";
        case Choice::Whole:
            break;
    }
    return "Whole log";
}

int ChoiceIndex(Choice choice) {
    for (std::size_t i = 0; i < kChoices.size(); ++i) {
        if (kChoices[i] == choice) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

std::string ShareFileName(Choice choice, const std::string& stamp) {
    const char* tag = "whole";
    switch (choice) {
        case Choice::Lop:
            tag = "lop-touch";
            break;
        case Choice::NavTools:
            tag = "navtools-touch";
            break;
        case Choice::Previous:
            tag = "previous";
            break;
        case Choice::Whole:
            break;
    }
    return std::string("opencpn-log_") + tag + "_" + stamp + ".txt";
}

int TouchRowPixels(double pixels_per_mm) {
    if (!(pixels_per_mm > 0)) {
        pixels_per_mm = 160.0 / 25.4;  // Android's baseline density
    }
    return static_cast<int>(std::ceil(kTouchRowMm * pixels_per_mm));
}

double PixelsPerMm(int display_width_px, double display_width_mm, double fallback_ppi) {
    if (display_width_px > 0 && display_width_mm > 0) {
        return display_width_px / display_width_mm;
    }
    if (fallback_ppi > 0) {
        return fallback_ppi / 25.4;
    }
    return 160.0 / 25.4;
}

}  // namespace logshare
