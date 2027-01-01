#pragma once

#include <atomic>
#include <memory>
#include <string>

namespace Slic3r {
class DynamicPrintConfig;
namespace PlusU1 {

// A private marker on one PrintHostJob. Never sent to a printer.
inline constexpr char job_marker[] = "orca_plus_u1_preflight";
inline constexpr char plugin_uuid[] = "5ff7e03e-bb1e-4bba-9c19-43ab523801e7";
inline constexpr char step_name[] = u8"Set & Send \u00b7 U1 setup";

bool selected(const DynamicPrintConfig &config);
bool process(std::string &path, const std::string &host, std::string &name, const DynamicPrintConfig &config);

// Capture the receipt at window creation on the plugin worker, before the host
// defers the modal to the UI thread. A late submission belongs to its own job.
using Receipt = std::shared_ptr<std::atomic_bool>;
inline thread_local Receipt awaiting_dialog;  // Immediate Print only.
// A confirmed upload-only or scheduled action allows Set & Send to handle
// its own transfer. It never gives Orca permission to start a second print.
inline thread_local Receipt submitted_action;

class DialogScope {
public:
    DialogScope() : previous(awaiting_dialog), previous_action(submitted_action)
    {
        const auto immediate = std::make_shared<std::atomic_bool>(false);
        submitted_action = std::make_shared<std::atomic_bool>(false);
        awaiting_dialog  = immediate;
    }
    ~DialogScope()
    {
        awaiting_dialog  = previous;
        submitted_action = previous_action;
    }
    DialogScope(const DialogScope &) = delete;
    DialogScope &operator=(const DialogScope &) = delete;
private:
    Receipt previous, previous_action;
};

} // namespace PlusU1
} // namespace Slic3r
