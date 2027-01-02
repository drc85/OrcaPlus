#pragma once
namespace Slic3r::GUI {
class GLCanvas3D;
namespace PlusToolFooter {
void begin(GLCanvas3D&);
void resetButton(GLCanvas3D&);
void actions(GLCanvas3D&, bool place=false);
}
}
