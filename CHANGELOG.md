# Orca+ Git Changelog

## Unreleased

- Added 16 clickable screenshots to the README, covering printer and web tabs, Split View, themes, the library, filament and slicing controls, Fins, Thread, Gridfinity and the assistant.

## [1.0.3](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.3) — 2027-01-01

- Renamed the sliced plate button to **View** and aligned the eye icon with the other workspace controls.
- Added five illustrated Gridfinity presets, a live layout preview with dimensions, and settings that follow the selected shape. The compact panel slides in from the upper right and has hover scrolling and fixed Reset, Help, Make and Cancel buttons. Look for **GRID / FINITY** above **Plugin** in the toolbar.
- Hold **Alt** and drag a selected object in Prepare to make an independent copy. The plus cursor appears on Alt. A single Undo reverses the copy and move.
- **Array**, **Shell** and **Split** temporarily hide other objects. Array keeps the source selected when you click the plate, and its previews follow the source while you drag it.
- **Shell** shows the connector halves in pink and turquoise. Drag the cut line or its handle to adjust the height.
- Adjust tool sliders with the mouse wheel as soon as you hover over the slider or its value, including in **Array**.
- **Auto Split by Color** now cuts flat painted areas to an adjustable depth (0.6 mm by default). For thin walls choose a shallower depth. A progress window identifies the current filament and lets you cancel. If a region fails, the original stays intact and a message explains why.
- **Split** reads the painted mesh once and skips redundant color transfers. The default surface cut computes the insert and the remaining body together. With Keep painting enabled, support, seam, fuzzy skin and modifier markings carry over to the body too.
- **Cut** previews the outside in turquoise and the inside in pink over painted models. The preview follows edits to the contour, offset and depth.

## [1.0.2](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.2) — 2027-01-01

### Texture and surface masks

- **Stamp** now keeps the three mask thumbnails under the active texture, in the same place as the other painting tools. **Reset**, **Bake** and **Close** use compact buttons that fit their labels. **Stop** remains available during baking.
- Fixed **SET / LOAD** after colour painting, texture edits and part reordering. You can reuse a mask with a different filament without losing paint outside the mask.
- Reduced jagged colour edges on textured parts. Paint follows the mask within individual triangles, and loading the same mask repeatedly no longer widens its outline.
- Improved mask recovery after smoothing, texture baking and undo/redo. Very fine details may still change on coarser meshes.

### Printer controls

- Switching printers from **Printer** in the same tab restores the selected printer’s saved filament presets and colours, just like opening a printer in a new tab.
- If a filament sync would remove a painted colour, Orca+ asks which incoming filament should replace it. Cancel keeps the project palette. **LOAD** also tells you when the selected filament matches the part’s base colour.
- Improved the **Snapmaker U1** printer panel. The T1–T4 cards show nozzle size and let you select flow per toolhead. The U1 print window spells out **Filament Color** and **TOOLHEAD** and shows each nozzle size above its loaded material.
- Added a 3D build plate base for the **Bambu Lab H3C**. The printable area is unchanged.
- Made the **H3C Device** view more compact and moved dryer humidity next to spool 8.
- Fixed filament sync indicators on **Snapmaker and Bambu** printers. Changing a colour, preset or filament setting clears the orange check on the edited slot until the next sync.
- Updated **Nozzle Settings** to use orange checks for installed hotends.

### Workspace and startup

- Fresh installations start with the Orca+ toolbar, colours, expert controls, library layout, preview and 3D view settings. Existing preferences are preserved. Choose your own printers, filaments and plugins during setup or later.
- Fixed the brief blue Windows title bar on startup.
- Reduced toolbar redraws and tab activity while Orca+ runs in the background.

## [1.0.1](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.1) — 2027-01-01

### Plugins

- Gridfinity and other toolbar plugins with a settings form now slide in from the upper left of Prepare. The canvas stays usable while the panel is open.
- Installing a local plugin updates just its own entry. It no longer marks unrelated OrcaCloud subscriptions as missing.
- Orca+ discovers installed cloud plugins for the signed-in account after session restoration or sign-in.
- Removed the starter pack installer. The plugin menu now offers **Install plugin** for OrcaCloud and **Install local plugin** for Python files and wheels.

## 1.0.0 · Windows x64 Portable

- The Core ZIP includes the Gridfinity example and eight web shortcuts.
- [BumpMesh Textures and the three FHSL libraries](README.md#recommended-texture-plugins) are optional OrcaCloud downloads.
- [Workspace and modeling tools](docs/OrcaPlus-UI.md) · [Slicing and printers](docs/OrcaPlus-Changes.md)
