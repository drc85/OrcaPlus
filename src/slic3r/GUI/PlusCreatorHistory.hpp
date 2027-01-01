#pragma once
namespace Slic3r::GUI::PlusCreatorHistory {
inline bool active=false, canUndo=false, canRedo=false;
inline int requested=0;
inline void clear(){active=canUndo=canRedo=false;requested=0;}
}
