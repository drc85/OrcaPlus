#pragma once
#include <string>

namespace Slic3r {
class AppConfig;
namespace GUI {
// Only a choice in the printer menu requests the target printer's palette.
// Project import, Undo, and unrelated preset reloads keep their own rules.
struct PlusPrinterPalette
{
    const std::string &printer;
    AppConfig         &settings;
    const PlusPrinterPalette *previous;
    inline static thread_local const PlusPrinterPalette *active = nullptr;

    PlusPrinterPalette(const std::string &name, AppConfig &config)
        : printer(name), settings(config), previous(active) { active = this; }
    ~PlusPrinterPalette() { active = previous; }
    PlusPrinterPalette(const PlusPrinterPalette &) = delete;
    PlusPrinterPalette &operator=(const PlusPrinterPalette &) = delete;
};
} // namespace GUI
} // namespace Slic3r
