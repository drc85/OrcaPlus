# Orca PLUS UI and tools changelog

## Unreleased · Windows

This changelog covers the desktop workspace, model editing tools and local integrations in the Orca PLUS source tree. It describes the Windows implementation. A control appearing in the interface does not establish that a printer, camera or external client has been tested. For model changes, check the resulting parts and slice preview before printing.

## Workspace and navigation

- **Printer tabs.** The **+** grid opens printer workspaces, websites and external applications. Up to four printer workspaces can participate in one session. Printer tabs run in separate editor processes, each with its own project and writable settings copy. Starting another tab waits for the previous one to finish opening.
- **New Tab shortcuts.** The **+** grid starts with [MakerWorld](https://makerworld.com/), [Aimia](https://makerworld.com/de/makerlab/aimia/landingPage), [Printables](https://www.printables.com/), [Snapmaker Models](https://space.snapmaker.com/en/models?tab=featured), [Split3MF](https://split3mf.com/), [Sloyd](https://www.sloyd.ai/), [Tripo](https://studio.tripo3d.com/) and [iDither](https://idither.com/). Choose **Edit List** to change the order, remove a shortcut or add a website or desktop app. The grid holds up to eleven shortcuts alongside four printers.
- **Split view.** Arrange two to four printer windows and drag their tabs to swap panes. Ending the split returns to the tabbed layout. Camera View collects the available printer views. An inactive source can display *No signal* or a labeled last frame. Closing a tab, closing an instance and exiting all of Orca PLUS have separate commands.
- **App list.** Edit List manages eleven application positions alongside the printer positions. HTTP and HTTPS destinations open in a WebView2 tab with navigation controls. An external EXE opens in its own window. The application list lives in `plus-apps.ini` and icon caches live under `plus-icons`.
- **Workspace actions.** Printer, plate, nozzle and filament controls share the workspace with Prepare, Preview and Device. The filament button reserves five columns for up to ten swatches, keeping **Add** and the other tools in place when you switch printer tabs at the same window size. The slice action changes with the current page and slice state. An enabled **Reslice** pulses green. The left tool strip includes contextual availability and toolbar customization. **Transform** combines translation, rotation and scaling. The individual gizmos remain available.
- **Settings and context menus.** Process and object controls share the side panel. Object, plate and empty-workspace context menus use common menu drawing and command icons. The PLUS dialog helper supplies themed notices and confirmations. System file pickers and some upstream dialogs retain their native presentation.
- **Input.** The application event filter delays wheel changes on native sliders until the pointer has rested for 750 ms. Earlier wheel input goes to the surrounding panel. Leaving the slider clears the timer. Clicks, drags and numeric entry are independent of this delay.

**Implementation** — [Workspace](../source/src/slic3r/GUI/OrcaPlusWorkspace.hpp), [tabs](../source/src/slic3r/GUI/OrcaPlusTabs.hpp), [app grid](../source/src/slic3r/GUI/OrcaPlusGrid.hpp), [process panel](../source/src/slic3r/GUI/OrcaPlusProcessPanel.hpp), [menus](../source/src/slic3r/GUI/OrcaPlusDropdown.hpp), [notices](../source/src/slic3r/GUI/PlusNotice.hpp) and [input routing](../source/src/slic3r/GUI/GUI_App.cpp).

## Nozzles and toolheads

In **Prepare**, look under the printer for the numbered nozzle strip. Each card shows diameter and flow type. The H3C has nine rack positions and the P3C has seven. Both use a single extruder. Empty positions keep their numbers.

1. Check the label above the cards. **Printer** means the matching connected printer reported the rack. **Project** means the project supplied the slot data. **Profile** shows preset defaults.
2. On H3C or P3C, click the nozzle heading, the pencil or a numbered card to open **Nozzle Settings**. Even positions appear in the back row and odd positions in front. Choose **Empty** or an available diameter and type for each position. Keep at least one hotend installed.
3. Where **External AMS** is available, expand it with **+** and set the counts of four-slot and single-slot units. The indicated position needs a hotend when an AMS is assigned.
4. Choose **Confirm** to apply the local setup. The hardware stays unchanged. A matching printer can supply fresh rack data before slicing, so check the assignments again before sending a job.

In **Device**, the rack movement buttons sit below **Bed**. Select **Hotends** to find **Read All** on the right. The extruder image follows the reported rack state. It shows an unclamped head, a mounted hotend with or without filament, or a hotend being picked up or returned. The **Send** dialog uses higher contrast for the AMS picker in dark mode. Disabled positions remain unavailable. Connected-printer behavior still needs hardware testing.

**Implementation** - [Nozzle strip and editor](../source/src/slic3r/GUI/PlusNozzleRack.ipp), [Device controls](../source/src/slic3r/GUI/StatusPanel.cpp), [AMS mapping](../source/src/slic3r/GUI/AmsMappingPopup.cpp) and [rack synchronization](OrcaPlus-Changes.md#rack-selection-and-synchronization).

**Sources** - Thanks to [aiden0rchad](https://github.com/OrcaSlicer/OrcaSlicer/pull/18242) and the [Bambu Studio nozzle editor](https://github.com/bambulab/BambuStudio/blob/613ba466542f049150998e17ebfb76cb03311863/src/slic3r/GUI/Widgets/NozzleSettingsCardDialog.cpp) contributors for the UI references. Bambu Studio supplied the light and dark [prepare_nozzle_normal and prepare_nozzle_empty SVGs](https://github.com/bambulab/BambuStudio/tree/23a33758933e712c6041e1f8f135f7d6b50004aa/resources/images) and five [toolhead PNGs per model](https://github.com/bambulab/BambuStudio/tree/613ba466542f049150998e17ebfb76cb03311863/resources/images). The N10 images use the base filenames. The N11 variants carry the `_n11` suffix.

## Preferences and themes

Open **Preferences → Orca PLUS**. The four pages group related settings.

| Page | Controls and behavior |
| --- | --- |
| Printer & camera | Select a printer preset, status source and automatic or custom camera address. Test a snapshot, completion sound or error sound. **Save printer** applies the changes. |
| Workspace | Control startup cube loading, movement increments and rotation snap. Shift multiplies the arrow-key step by ten and temporarily releases rotation snapping in Transform. General notification sounds and mute controls moved here from the separate Sounds page. |
| Library | Choose asset folders and adjust thumbnail size, maximum columns and visible rows. The grid adapts to the available display area. Subfolders are included. |
| Theme Editor | Edit colors in five-column groups. The swatches choose contrasting label colors and expose descriptions and color values on hover. Choose Sunset, Glacier or Violet, restore defaults, or import and export an `.orcatheme` file. |

Most theme keys follow the selected printer preset. They cover the toolbar, button gradients, menus, change indicators, canvas, window edges, tool icons, assistant bubbles and 3D toolpath colors. The two splash glow endpoints are global because the splash appears before printer selection. Their default gradient runs from orange to pink. Changes to the splash appear at the next launch.

The theme importer accepts legacy palette lengths and fills missing entries from defaults. Enabled plugin colors can take precedence over stored theme values. A theme file contains color values, separate from printer and filament configuration.

**Implementation** — [Preferences pages](../source/src/slic3r/GUI/OrcaPlusPreferences.hpp), [editor and file format](../source/src/slic3r/GUI/Preferences.cpp), [theme keys](../source/src/slic3r/GUI/OrcaPlusTheme.hpp), [splash](../source/src/slic3r/GUI/PlusSplashGlow.hpp) and [asset browser](../source/src/slic3r/GUI/PlusLibraryDialog.ipp).

## Model editing

### Creator

The toolbar now calls the former **Vase** geometry editor **Creator**. The older name remains in internal identifiers and as an automation alias. The process option for printing in spiral vase mode is separate.

- Shape a loft using round, polygon, wave, SVG/image, cylinder, drawn and free-form sections. Edit the top and bottom independently or reset the bottom to the top. The editor includes control points, curve editing, symmetry, mesh resolution, subdivision and its own undo/redo history.
- Apply soft or hard strips, Voronoi openings, low-poly effects, surface patterns, texture or height maps and twist. Edit hollow walls and rim dimensions. Paint color or mask data on supported lofts. Drag the circular or spherical brush to paint a continuous stroke. Hold **Shift** to erase. The live preview and **Make** refine the edges of the stroke while preserving the original solid.
- Imported silhouettes must be suitable for the chosen section. The bottom outline requires one boundary crossing per ray from the center. Direct surface painting requires a compatible, non-perforated loft. A connector can fail on a narrow or interrupted rim.

**Implementation** — [Creator controls](../source/src/slic3r/GUI/PlusVasePanel.ipp), [geometry](../source/src/slic3r/GUI/PlusVaseGeometry.hpp), [drawing and import](../source/src/slic3r/GUI/PlusVaseSvg.hpp), [history](../source/src/slic3r/GUI/PlusCreatorHistory.hpp), [brush](../source/src/slic3r/GUI/PlusCreatorBrush.hpp), [paint boundaries](../source/src/slic3r/GUI/PlusCreatorPaint.hpp) and [model creation](../source/src/slic3r/GUI/OrcaPlusToolbox.hpp).

### Cut and Split

**Cut** retains plane and dovetail operations and adds rectangle, ellipse, hexagon, lasso and SVG contours. Choose a view-based or face-based drawing plane. Front, Top and Side shortcuts provide repeatable views. Through All and Limited Depth determine the cutting interval. Editing exposes offsets, dimensions and angle. The SVG route expects a simple, closed outline without holes.

**Lock** fixes the drawing plane for inspection. The handle renderer projects control points into the current camera view. Picking maps the pointer back into the drawing plane. The same mapping supports a picked face. Clicking an empty area of the plate while editing keeps the cut tool open. These changes address handles disappearing after orbiting and unintended exits during placement.

**Split** exposes Surface Path, By Color and Paint On through the cut gizmo. These operations are distinct from the existing Objects and Parts commands for disconnected meshes. By Color needs painted regions. Surface operations require a valid shared boundary and can reject a patch that leaves the model or cannot be closed.

Connector choices include plugs, a thread option for flat cuts, imported STL geometry and a shared cut-surface option. Geometry checks reject overlapping connectors, insufficient depth and placements that miss the shared surface. The available controls depend on the cut mode.

**Implementation** — [Cut and Split](../source/src/slic3r/GUI/Gizmos/GLGizmoCut.cpp), [projected handles](../source/src/slic3r/GUI/Gizmos/PlusCutHandles.ipp), [canvas events](../source/src/slic3r/GUI/GLCanvas3D.cpp), [area connectors](../source/src/slic3r/GUI/PlusAreaConnector.hpp) and [shared surfaces](../source/src/slic3r/GUI/PlusSurfaceConnector.hpp).

### Additional Prepare tools

| Tool | What changes on the plate | Main constraints |
| --- | --- | --- |
| Array | Adds linked instances in Grid, Linear, Radial or Helix layouts. | Select one compatible instance. The generator accepts 2–400 positions. A full helix needs a rise per turn. |
| Shell | Generates a cavity or Voronoi geometry with wall openings or an internal lattice. | A closed solid, sufficient wall thickness and adequate strut size are required for Voronoi generation. This creates model geometry independently of sparse infill. |
| Fins | Adds breakaway fins under accessible overhangs as a model part. Includes continuous and segmented placement. | Fin spacing must exceed thickness. Inspect placement and contact area before printing. |
| Edge | Chamfers or rounds a selected right-angle edge. | Designed for compatible edges. Arbitrary blends and complex intersections can fail. |
| Thread | Cuts internal or external threads from a circular rim. Single and paired shaft/hole modes expose pitch, depth, crest, chamfer, fit and alignment. | Disabled for incompatible selections. Choose an unpainted part with a recognizable circular rim. Paired radial clearance is applied once. |

**Implementation** — [Tool dispatch and application](../source/src/slic3r/GUI/OrcaPlusToolbox.hpp), [mesh generation](../source/src/slic3r/GUI/PlusModelTools.hpp), [array transforms](../source/src/slic3r/GUI/PlusPreview89.hpp), [edge and rim picking](../source/src/slic3r/GUI/PlusEdge.hpp) and [thread profiles](../source/src/slic3r/GUI/PlusThreadProfiles.hpp).

## Painting, masks and Stamp

Three square project slots store reusable masks. Paint or stamp a region, hover over a slot, then select **SET**. Overwriting an occupied slot requires confirmation. Select **LOAD** to apply a saved mask in a compatible tool. Paint, Texture and Cut bleed each support −5% to +5%. Adjust the margin and load again to change the result. The management menu provides overlay display, rename and delete. The process panel also shows the three slots at the top of **Surface**, above Fuzzy Skin. Open **Toolpath** for Vase and Extras. Click the selected thumbnail again to clear the active mask. This keeps its saved contents.

The shared mask UI is used by painting tools including Fuzzy Skin, Color, Painted Modifier, Texture and Split painting. Creator has its own surface mapping. Paint snapshots must resolve to a compatible surface on the selected object. Selecting another object or changing topology can invalidate a saved selection. A stored slot is a snapshot. Later brush strokes do not update it automatically.

The project stores `OrcaPlusMask01` through `OrcaPlusMask03`, optional names and the active slot in 3MF metadata. A normalized mask field can carry a surface identifier. The paint handlers restore triangle selections where possible. Keep the 3MF project to retain these data. An exported STL cannot carry the project slots.

- **Stamp** shares SVG/image, text and generated surface structure modes across its host tools. Color adds a multicolor option. Texture adds relief controls. Stamp previews sit beside Library, Use Surface, Invert and Array.
- **Text stamp** has an Input field, searchable system font list, bold and italic. It rasterizes text to a brush mask. Use the separate **Text** gizmo for editable embossed or engraved geometry.
- **Texture Displacement** uses a compact Size row with direct numeric entry, a shorter View row and separate mapping and tiling controls. Invert and Colors share the row with the mirror controls. While stamping, the active texture layer's mask slots move above the SVG/Images selector. The duplicate row under that active layer is hidden.

**Implementation** — [Mask slots](../source/src/slic3r/GUI/PlusMaskUI.hpp), [field format](../source/src/slic3r/GUI/PlusMaskField.hpp), [surface matching](../source/src/libslic3r/PlusSurface.hpp), [Stamp and painter callbacks](../source/src/slic3r/GUI/Gizmos/GLGizmoPainterBase.cpp), [Texture Displacement](../source/src/slic3r/GUI/Gizmos/GLGizmoTextureDisplacement.cpp) and [3MF metadata](../source/src/libslic3r/Format/bbs_3mf.cpp).

## Windows profiles and printer sessions

The Windows entry point chooses a PLUS data root before it decides whether to forward an opened document to another window. This also covers file associations, the G-code viewer and MCP launches.

| Context | Storage |
| --- | --- |
| Portable Windows ZIP | Keep **OrcaPLUS.portable** beside **Orca-PLUS.exe**. The first launch creates the profile under **orca_plus_data/Orca** and private **Local** and **Roaming** folders under **orca_plus_data**. Extract to a writable location. |
| Standard installation | The editor profile is under `%LOCALAPPDATA%\OrcaPLUS\Orca`, using the Windows local application data folder. The PLUS process gets private `Local` and `Roaming` directories under the same root. |
| Existing UI76 development build | If the original `build/UI-Profil/Orca` directory exists alongside `build/Nightly-07a536-UI76`, the build preserves that private workspace. |
| Explicit `--datadir` | A separate custom directory can be used for testing. The startup guard rejects the standard roaming OrcaSlicer directory and recognized portable OrcaSlicer data directories, including descendants. |
| Additional printer tabs | The Python helper prepares per-project directories under `PrinterTabs`. It copies relevant settings and preset files, assigns a separate MCP port when enabled and disables user preset sync in the child. |

The file name `OrcaSlicer.conf` remains inside the PLUS profile for compatibility with the configuration loader. The Windows application name is `OrcaPLUS`, the cloud credential service is `OrcaPLUS/Auth` and the Windows file type identifier is `OrcaPLUS.Document.1`. Existing OrcaSlicer credentials are separate. A printer tab is a working copy. Changes in a child session should not be assumed to replace the primary profile.

**Implementation** — [Windows entry point](../source/src/OrcaSlicer.cpp), [application configuration and associations](../source/src/slic3r/GUI/GUI_App.cpp), [credential storage](../source/src/slic3r/Utils/OrcaCloudServiceAgent.cpp) and [printer session helper](../source/resources/orca_plus/printer_tab.py).

## Printer monitoring and notifications

Print alerts show a red X for an error or cancellation and a green check for a completed job. Look below the camera image for the printer's explanation. A confirmed user cancellation is labeled **Print cancelled by user**. If the printer reports no cause, PLUS says so. On Windows the alert asks the taskbar for a matching red or green progress bar while the window is open. The appearance depends on Explorer and your taskbar settings.

Notifications require an observed active job. Opening another tab or restarting PLUS while a printer still reports a previous failure does not repeat the alert. Manual tests in Preferences work offline. If the monitor does not claim a test, a local alert takes over after about 1.5 seconds. MP3 playback requires the monitor.

The Windows monitor receives the current process ID, profile directory, bundled profiles and a per-window communication directory. The UI exchanges preset, status, test and frame files with the helper. Connection status and camera output are separate. **Idle** describes a printer state. A black preview area can appear while a frame is unavailable. **Test camera** requests a snapshot. A successful response does not imply continuous video.

For a supported Bambu printer, open **Device**, hover over the camera preview or select **Test camera**. PLUS requests a still through the active Bambu plugin before playback and can also show the last decoded video frame. **Non-live image** indicates a still. Its local time refers to the request or decoded frame. A printer switch clears the image. Custom camera URLs continue to use their configured source.

**Implementation** — [Monitor UI](../source/src/slic3r/GUI/OrcaPlusMonitor.hpp), [camera preview](../source/src/slic3r/GUI/OrcaPlusPreview.hpp), [monitor entry point](../source/resources/orca_plus/monitor/PlusMonitor.cs), [status and test requests](../source/resources/orca_plus/monitor/Monitor.cs) and [device reader](../source/resources/orca_plus/monitor/DeviceReader.cs).

## Plugins, automation and reporting

### Snapmaker U1

- **Prepare → Printer** shows four toolheads with their profile diameters. An orange border marks the active tool when the selected U1 reports it. These cards are read-only.
- **Device → Extruder** uses the same [toolhead SVG](../source/resources/images/plus_u1_toolhead.svg). The drawing follows the [Snapmaker U1 toolhead reference](https://wiki.snapmaker.com/en/snapmaker_u1/troubleshooting/toolhead_replacement_guide).
- **IP settings** and the wireless icon edit the connection for the U1 selected in this tab. On Windows, **OK** saves a system preset’s address locally without creating a copy. User presets keep their own connections.
- **Print** on a local U1 opens **Print Preprocessing** for the current sliced plate. Review the model, estimated time and weight. After changing the plate, reslice it and click **Print** again. If the profile has no connection, the dialog opens offline. Close it and use **Device → IP settings** to configure the printer.
- Click a toolhead card to choose a loaded toolhead with the matching nozzle diameter. For multiple filaments, select a filament first. If another filament already uses that head, the two assignments swap. Check each assignment, color and material before selecting **Start Print**.
- Choose **Extrusion Flow Calibration**, **Time-lapse Camera** and **Auto Leveling** as needed. Only **Start Print** sends the job. **Cancel** returns to the plate. The arrow beside **Print** lists only file exports. Review one plate at a time. Enable **Switch to Device after sending** to open the dashboard after a successful transfer. The built-in dialog works independently of Set & Send.

### Recommended texture plugins

For **Texture Displacement**, I recommend these four optional OrcaCloud downloads. Subscribe to the libraries you want, then refresh **Plugins** in Orca+ and activate them. The portable ZIP includes Gridfinity and leaves the four texture libraries out.

[BumpMesh Textures](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) · [FHSL - Hard Surface](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) · [FHSL - Nature & Organics](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) · [FHSL - Textiles & Materials](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5)

### Plugin controls and automation

- **Plugin UI.** The existing OrcaSlicer plugin manager supplies enabled capabilities. A version 1 `orca_plus` configuration block can contribute a script tool, settings pages targeting `printer`, `filament` or `process`, and theme colors. The native form reads existing configuration fields and supports booleans, numbers and strings. Tool ordering uses the plugin key and capability name. The extension adds controls to the existing loader and permission model.
- **MCP.** The `gizmo_plus_tool` command requires Prepare. It can activate compatible tools and set Creator dimensions, polygon sides, wall thickness and twist. Creator accepts `make` to commit geometry. Other tools require their own Make control. Opening a tool does not complete an interactive operation.
- **Assistant.** The Python bridge detects configured Codex, Claude Code and OpenCode clients. Codex can target the current project's MCP endpoint after checking its process ID. Other clients have restrictions in multi-project sessions. Chat fallback can use Gemini with a user-supplied key or a local Ollama model. Chat mode has no printer controls. External providers have their own account, data and quota policies.
- **Report Bug.** Click the blue bug icon beside Minimize. The Troubleshoot Center also has a blue button with white text and a white bug. It turns red on hover and the dialog opens below the toolbar on the right. The optional Python/Tk composer provides a local Markdown export, duplicate search, a browser issue draft and authenticated issue submission. Review screenshots and log excerpts before sharing. Text redaction cannot remove information visible in a screenshot. Opening a browser draft and submitting an issue are separate actions.

**Implementation** — [Plugin adapter](../source/src/slic3r/GUI/PlusExtensions.hpp), [Gridfinity example](../source/resources/orca_plus/examples/orca_gridfinity_plugin_any.py), [MCP tool registration](../source/src/slic3r/GUI/Mcp/Tools/GuiTools.cpp), [assistant bridge](../source/resources/orca_plus/ask_orca_bridge.py) and [report composer](../source/resources/orca_plus/report_bug.py).

## Credits and scope

Thanks to the [OrcaSlicer contributors](https://github.com/OrcaSlicer/OrcaSlicer) for the application, slicer, preset and project infrastructure, standard gizmos, plugin manager and MCP server that this fork extends. The PLUS workspace, printer session management, Creator controls, shared mask workflow, Stamp integration, added tool modes and the UI extension adapter are fork-specific work built on those systems. The existing Text, Texture Displacement, Cut and painting tools retain upstream implementation and attribution.

The Fine paint tool comes from the [Fine Layers work by I-changed-a-thing](https://github.com/I-changed-a-thing/OrcaSlicer/tree/fine-layers-preview). Its PLUS integration adds the toolbar entry and places related process controls in the reorganized panel. See the [Fine Layers design](../source/docs/HLSD/fine-layers.md) for the algorithm.

Thanks also to the projects behind [wxWidgets](https://github.com/wxWidgets/wxWidgets), [Dear ImGui](https://github.com/ocornut/imgui), [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo), [NanoSVG](https://github.com/memononen/nanosvg) and [libigl](https://github.com/libigl/libigl). These supply windowing, in-canvas controls, transforms, SVG parsing and mesh processing used by the fork. The linked upstream projects are credited for those components. The PLUS-specific tools and layout are maintained in this tree.
