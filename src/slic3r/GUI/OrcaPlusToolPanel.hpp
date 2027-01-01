#pragma once
namespace Slic3r::GUI {
struct PlusToolPanel {
    inline static thread_local float pending=0;
    inline static thread_local bool splitRequested=false, splitActive=false;
    explicit PlusToolPanel(float scale) { pending=scale; }
    ~PlusToolPanel(){ pending=0; }
};
}
