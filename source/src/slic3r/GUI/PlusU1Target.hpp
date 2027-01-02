#pragma once

#include "libslic3r/PrintConfig.hpp"
#include "PlusU1Host.hpp"
#include <wx/string.h>

class wxWindow;
namespace Slic3r { class Preset; }

namespace Slic3r::GUI::PlusU1Target {
bool activeU1();
bool sameConnection(const DynamicPrintConfig &reviewed, const DynamicPrintConfig &current);
bool testConnection(DynamicPrintConfig &config, wxString &message);
// Only the local system printer gets a machine-local connection. User printers own their settings.
bool localSystem(const Preset &preset);
bool loadConnection(const Preset &preset, DynamicPrintConfig &draft);
bool saveConnection(const Preset &preset, const DynamicPrintConfig &draft, wxString &error);
// Use only the active tab and its current printer preset.
bool resolve(DynamicPrintConfig &out, wxString &label);
bool useMainsail();
void setMainsail(bool use);
bool cached(PlusU1Host::State &out);
void clearStatus();
void remember(const DynamicPrintConfig &target, const PlusU1Host::State &data, int percent = -1);
// True when the generic monitor has no matching preset connection for this tab.
bool sessionProgress(int &percent);
}
