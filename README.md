<img src="resources/images/orca_plus_mark.svg" width="72" alt="Orca+">

# Orca+

Orca+ is an independent Windows fork of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer). Design a model, customize its surface and manage up to four printers in one workspace.

**[Download the Windows x64 beta](https://github.com/drc85/OrcaPlus/releases)** · [Developer guide](docs/OrcaPlus-Developers.md) · [Report an issue](https://github.com/drc85/OrcaPlus/issues)

## What's new

- **Workspace** — Printer tabs, split view, camera overview and a combined Process and Objects panel.
- **New Tab** — Eight website shortcuts, an editable library and support for desktop apps.
- **Appearance** — Per-printer themes, gradients, compact menus and customizable toolbar controls.
- **Creator** — Shape vases with custom profiles, SVG sections, twist, textures and direct surface painting.
- **Cut and Split** — Draw custom cuts, add connectors and split by color, paint or path.
- **Model tools** — Arrange arrays, hollow parts with Shell, add breakaway fins and create threads.
- **Paint and Stamp** — Apply text, SVGs, images and height maps. Reuse three masks per project.
- **Surface & Toolpath** — Preview wall patterns and control Fuzzy Skin, Fuzzy top and Spiral Vase in one place.
- **Slicing** — Try local or global Fine Layers, Brick Layers, Wave Overhangs, Conformal infill and SVG infill.
- **Bambu Lab** — Edit nine H3C or seven P3C rack positions and view time-stamped camera stills when available.
- **Snapmaker U1** — Review the model, map filaments to four toolheads and choose print options before sending.
- **Notifications** — Local sounds and Windows taskbar indicators for finished or failed jobs.
- **Plugins** — Add tools and process controls, install local packages and try the bundled Gridfinity example.
- **Assistant** — Connect a configured MCP client and prepare bug reports from the workspace.

## Quick start

1. Download the **portable ZIP** from Releases. Extract it to a short, writable folder and launch **Orca-PLUS.exe**.
2. Keep **OrcaPLUS.portable** beside the executable. Settings and profiles stay in **orca_plus_data**. Keep this folder private.
3. Add a printer, check nozzle and plate settings, then inspect the sliced paths before printing.

For **BumpMesh**, the **three FHSL libraries** and **Persano's Bamboo Network Plugin**, sign in to OrcaCloud and choose **Install starter plugins (5)** in the plugin menu. Review permissions before confirming.

**Beta limits** — Tested on Windows 11. Physical printer validation is ongoing. Columns, Mesh and Lace are preview-only. Report Bug needs Python 3.11+ with Tcl/Tk.

[Workspace and tools](docs/OrcaPlus-UI.md) · [Slicing and device changes](docs/OrcaPlus-Changes.md) · [Build instructions](docs/OrcaPlus-Build.md) · [Credits](docs/OrcaPlus-Developers.md#credits-and-sources) · [AGPLv3](LICENSE.txt)
