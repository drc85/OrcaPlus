# Orca+ Git Changelog

## Unreleased

- **GitHub guide** — Added a close-up of Fine layer paths and how to compare their heights. Screenshots expand above their descriptions. Starred tools without printable G-code are marked **Coming soon**. Plugin tips and the Process warning appear without expand buttons. Removed two outdated U1 screenshots from the README and credits.

## [1.0.6 ALPHA](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.6) — 2027-01-02

- **Manual update** — Already running 1.0.6 ALPHA? Download and extract this ZIP manually. The version number is unchanged.
- **Snapmaker U1 connection hotfix** — Assign an IP address directly to a system preset on Windows. You no longer need a user preset just to save the IP. Device, filament sync and Print use the selected tab’s connection. Print checks it again before sending.
- **U1 camera** — Hover over the printer tab or Camera View icon to see the camera preview.
- **Printer switching** — Fixed an empty changes dialog when leaving a Bambu Lab H3C preset. All nine nozzle slots retain their settings.
- **Mask loading** — Paint, Texture and Cut bleed now support −5% to +5%. Adjust the value and click **LOAD** again to shrink or expand the selection while keeping the saved mask intact. Split painting now saves the mask thumbnail.
- **Offsets** — Planar Fill supports negative offsets into the model. Cut surface connectors and Split surface paths accept signed edge offsets within the limits of the rim and taper.
- **Notifications** — Object details and errors line up below the plate. **Slice complete** sits to the left when space allows. **Test success** and **Test error** work offline, with a local fallback if the monitor is unavailable. MP3 playback still needs the monitor.
- **Troubleshoot Center** — The window opens on the right under the toolbar. **Report Bug** is blue with white text and a white icon, and turns red on hover.
- **[Breakaway guide](docs/OrcaPlus-Guide.md#breakaway)** — Find the checkbox below **Cut position** in **Cut → Planar** or stack copies in **Array → Grid, Linear or Radial**.
- **U1 and toolbar** — See [U1 filament mapping](docs/OrcaPlus-Guide.md#snapmaker-u1), the [compact toolbar](docs/OrcaPlus-Guide.md#compact-toolbar) open and closed, plus the three [Slice, View and Print](docs/OrcaPlus-Guide.md#slice-view-and-print) states.
- **Illustrated guide** — Added Cut and connector examples, stamp layouts, brush smoothing, paint bleed, preferences and the plugin manager. Updated the Theme Editor screenshot and added Fuzzy Skin, Stitches, Toolpath and Fine Layers examples in Prepare and View. The README gallery has centered headings and expandable screenshots on the left with instructions on the right. Click the image again to collapse it.
- **Release stage** — Starting with 1.0.6, the splash screen, About and Troubleshoot Center show ALPHA.

## [1.0.5](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.5) — 2027-01-02

- **Snapmaker U1** opens Print Preprocessing for the current plate when you click **Print** after a reslice. A preset without a connection opens the dialog offline with **Start Print** disabled.
- **Report Bug** is now a blue bug icon beside Minimize.
- **Theme Editor** links the toolbar and active tab to one color. Accent, Print, Canvas and AI each have one swatch with a solid/gradient picker. Canvas shows its gradient vertically. Older theme files still import, with the toolbar color used for the active tab.
- Fixed button slider behavior and theme integration.
- **Theme preview** shows a miniature menu beside the buttons. Right-click a swatch and choose **Reset** to restore only that field, including both stops of a gradient.
- **Process** now has separate **Surface** and **Toolpath** tabs. Surface groups masks, Fuzzy Skin and Live Slice 3D. Toolpath contains Vase and Extras.
- **Process** now shows changed values, tab markers and reset controls for project overrides, active masks and Structure settings. Reset preserves saved masks.
- **Cut preview** clears the previous view when you orbit a locked shape cut. The cyan and magenta overlay no longer leaves dark silhouettes behind.
- **Prepare and Preview** show **Slice complete** beside the viewport controls. Other notifications stack from the bottom center, above the slider in Preview.
- **Screenshots** show shape and SVG cuts, a surface path and a painted insert before and after splitting. The [feature table](README.md#feature-overview) and [guide](docs/OrcaPlus-Guide.md) also show the Home and context menus, a Gridfinity divided bin, the H3C nozzle editor and Device view, and the Snapmaker U1 toolheads, IP setup prompt and print dialog.
- **Toolbar** defaults use the updated tool order on a fresh install.
- **Documentation** combines the [plugin tips](README.md#plugin-tips) in one green panel and gives each screenshot its own row in the [feature table](README.md#feature-overview). Click a larger preview on the left to expand it below the description, then click again to collapse it. The table highlights AI Assistant & MCP, Theme Editor, Orca PLUS settings and context menus. The README also notes the limits of physical testing for Process settings and lists [project credits](README.md#credits-and-license). The [illustrated guide](docs/OrcaPlus-Guide.md#toolpath-generator) covers the Toolpath Generator, Wave Overhangs, Brick Layers and custom infill.
- **Repository layout** groups the slicer, dependencies and build scripts under `source/`. The [Windows build instructions](docs/OrcaPlus-Build.md#windows-development-build) and development links follow the new layout.

## [1.0.4](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.4) — 2027-01-01

### Brushes, Split and filament sync · January 2, 2027

- **Stabilizer** and **Stroke Smoothing** now have separate checkboxes for Circle and Sphere. Use either one or both together. **Strength** controls how much jitter the brush filters out. **Rope length** sets how far the pointer can move before the brush follows. Both settings start off and are shared across freehand tools for the session.
- **Split → By Color** combines protrusion detection with inset depth, inward taper, edge offset, tolerance and depth gap. A negative edge offset expands the outline. Flat regions set to **Full cut** now cut through the body. Auto Split keeps strokes in the base filament with the unpainted body. If the fit removes a small region, a warning identifies the filament and region and leaves the original intact.
- **Snapmaker U1** has a shorter Control panel and larger toolheads. The printer image sits slightly lower in Printing Task.
- **Bambu AMS** uses smaller previews and tighter spacing so the expanded sync options fit more screens.

### Snapmaker U1 update · January 2, 2027

- **Filament → Sync** reads the four toolheads in the active tab and skips empty ones. When T2 is empty, the three loaded colors stay assigned to T1, T3 and T4. Yellow checks mark synced filaments.
- **Mapping** and **Overwriting** share one dialog with before-and-after previews. Mapping combines colors assigned to the same toolhead. Overwriting uses loaded heads in order and assigns extra colors to the first loaded head. Confirm once with **Synchronize now**, then slice again. Manual color changes need no confirmation.
- Toolhead details in **Print Preprocessing** open above the color assignments.
- Already running 1.0.4? Download the updated portable ZIP manually. The version number is unchanged.

### Breakaway

- Added optional **Breakaway** contacts for horizontal Planar Cut and Z stacks in Array. The two halves stay aligned and retain their original dimensions. Array adds the interface height between each pair of copies.
- Set **Interface Height**, **Dot Count**, **Dot Diameter** and **Placement**. Preview the dots along the outer wall or across the overlapping surface in Prepare. The slicer generates extrusion paths, closes the facing surfaces and excludes automatic supports from the contact area. Save a 3MF to retain the setup.
- Use a flat bed, fixed layer heights and overlapping faces. Spiral vase mode and variable layer heights are unsupported. Check bridging in View and test separation on a small part before printing a full stack.

### Printers and filament

- Fixed a Windows startup failure when local printer discovery initialized before Winsock.
- **Snapmaker U1** opens in **SnOrca** by default. The dashboard stays visible offline. The header uses the printer in the active tab. The duplicate printer picker and clickable header have been removed.
- **Print** is available with a U1 system preset. If the address is missing, use **IP settings** in Device. Cancel discards connection changes. Saving a system preset creates a user copy. Sending requires a verified, ready U1. An unbound tab no longer shows another printer’s progress.
- Choose **SnOrca** or **Mainsail (IP)** in Device or the send dialog. **Switch to Device after sending** defaults to on. A successful transfer opens Device if the same printer is still selected. Experimental printer agents use their own workflow.
- T1–T4 use the same full printhead image in the dropdown, send dialog and dashboard. The color assignment buttons above the four heads are visible for single-color jobs too. Hover in Send or Device to see the material, color and nozzle size. Device also shows temperatures.
- **Play** and **Stop** control the U1 camera. On Windows, Play requests the camera monitor and displays refreshed frames. Printing Task places the model preview on the left, the U1 image at the top right and progress below the bar. Completed and cancelled jobs keep their preview while the printer provides it.
- Grouped T1–T4 with temperatures, extrusion and docking. The other controls cover step size, Home, light, fan, speed, XY and bed movement. Jogging requires homed axes and known travel limits. Feeding and retracting require a loaded, mounted tool at 170 °C or above and permission from the firmware.
- Select nozzle flow on a single-extruder rack using the orange slider. Its choices come from the printer profile. Filament rows added later now reserve the same space for their three-dot menu buttons as the initial rows. The list scrolls in whole rows, with hover arrows from 11 filaments onward.

### Painting and splitting

- In **Color Painting → Repair borders**, combine Smooth Border, Edit Border, Remove Islands, Fill Enclosed Gaps, Merge Colors and Snap to Geometry in a single undoable step. Edit Border grows or shrinks the selected filament within the current paint resolution.
- **Paint bleed** starts at 2.5% and **Texture bleed** at 0%. Adjust them independently without changing the saved mask.
- **Split by Color** detects protrusions and surface details. Adjust sensitivity or override individual regions. Flat inserts follow the painted outline after mask expansion and border repair.

### Workspace and updates

- Preview theme colors while editing. Inactive states appear for two seconds. **Outer splash glow** has its own color. The splash glows pulse together and the rounded plus blends into its glow throughout the pulse.
- Long object context menus use less vertical space, a thinner scrollbar and the same hover arrow height as Process. Mouse-wheel scrolling follows the visible settings page immediately after a tab change.
- Moved **Report Bug** beside Minimize. It opens the Troubleshoot Center in every settings mode.
- Windows portable builds check the latest Orca+ GitHub release at startup, verify the ZIP and restart after installation. Both options default to on in **Orca PLUS → Workspace**. Turn off **Auto update** to confirm each update, or disable startup checks and use **Help → Check for Updates**. Install 1.0.4 manually if you are upgrading from 1.0.3.
- Reworked the README with a Breakaway walkthrough, U1 connection steps and screenshots of the workspace, modeling tools and bundled Gridfinity example plugin.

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
