<img width="1695" height="780" alt="Screenshot 2027-01-02 024529" src="https://github.com/user-attachments/assets/fe886d4c-fa80-45d7-8ba8-ef728b8ebe0e" />
# Orca+

**[Download 1.0.4 BETA for Windows x64](https://github.com/drc85/OrcaPlus/releases/download/v1.0.4/OrcaPlus-1.0.4-Windows-x64-Portable-Core.zip)** · [Features](#feature-overview) · [Guide](docs/OrcaPlus-Guide.md) · [Changelog](CHANGELOG.md) · [Credits](#credits-and-license) · [Report a bug](https://github.com/drc85/OrcaPlus/issues)

Orca+ is an independent [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) fork. Model parts on the plate, paint and texture selected surfaces, shape toolpaths and monitor up to four printer workspaces.

<a name="plugin-tips"></a><a name="bambu-cloud-printing-requires-a-separate-plugin"></a><a name="recommended-texture-plugins"></a>

> [!TIP]
> <img src="docs/images/orca-plus/plugin-tips.svg" width="610" alt="Bambu Cloud. Subscribe to Persano’s Bamboo Network Plugin on OrcaCloud. Select Plugins → Refresh, enable the plugin and restart Orca+. Sign in under Bamboo Network. Local U1 printing works without it. Texture Displacement. The tool is built in. Four optional libraries add up to 199 textures. Gridfinity. Enable Gridfinity in Plugins. Open Prepare → Plugin to choose from five bin and baseplate presets.">
>
> [Persano’s Bamboo Network Plugin](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb) · [Texture libraries](docs/OrcaPlus-Guide.md#recommended-texture-plugins) · [Gridfinity presets](docs/OrcaPlus-Guide.md#gridfinity-as-a-plugin-example)
>
> [BumpMesh](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) · [Hard Surface](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) · [Nature & Organics](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) · [Textiles & Materials](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5)




> [!WARNING]
> <a href="docs/images/orca-plus/slicing-extras.png"><img src="docs/images/orca-plus/slicing-extras.png" width="97" align="right" alt="Process Extras showing Fine Layers, Wave overhangs, Conformal infill, SVG infill, Brick Layers and three previews"></a>
>
> This Windows beta is based on an OrcaSlicer nightly. Most modeling tools have been tested and are considered safe for routine model editing.
>
> <img src="docs/images/orca-plus/process-caution.svg" width="544" alt="Use the new Process settings with caution. They are implemented and expected to work, but some have yet to be tested on a physical printer. Check the final toolpaths and supervise a small test print.">
>
> In **1.0.4**, open **Process → Global → Surface & Toolpath** and scroll down to **Extras**. Select the screenshot to enlarge it.
>
> <br clear="right">



## Feature overview

[New Tools](#new-tools) · [New Features](#new-features) · [New Process Settings](#new-process-settings) · [New UI](#new-ui)


Select a tool name for instructions or a thumbnail for the full screenshot.

| Tool or feature | Where to find it | Highlights |
| --- | --- | --- |
| <a name="new-tools"></a>**🛠️ New Tools** | **Prepare** | [Modeling](docs/OrcaPlus-Guide.md#modeling-on-the-plate) · [Painting](docs/OrcaPlus-Guide.md#painting-stamps-and-masks) |
| [Creator](docs/OrcaPlus-Guide.md#creator)<br><a href="docs/images/orca-plus/creator-vase.png"><img src="docs/images/orca-plus/creator-vase.png" width="154" alt="Creator vase with an editable profile and three width handles"></a> | Creator | Custom lofts, editable profiles, twist, hollow walls, rims and Voronoi openings |
| [Transform](docs/OrcaPlus-Guide.md#workspace-controls)<br><a href="docs/images/orca-plus/transform.png"><img src="docs/images/orca-plus/transform.png" width="154" alt="Transform gizmo on a painted cube with Move, Rotate and Scale controls"></a> | Transform | Move, rotate and scale together · Alt-drag for an independent copy |
| [Array](docs/OrcaPlus-Guide.md#more-modeling-tools)<br><a href="docs/images/orca-plus/array.png"><img src="docs/images/orca-plus/array.png" width="154" alt="Array of 100 cubes on the Snapmaker U1 plate"></a> | Array | 2–400 linked instances · Grid, linear, radial, helix and Z stacks |
| [Shell](docs/OrcaPlus-Guide.md#more-modeling-tools)<br><a href="docs/images/orca-plus/shell.png"><img src="docs/images/orca-plus/shell.png" width="154" alt="Shell settings, a hollow cube, a Voronoi shell and two halves with a mating rim"></a> | Shell | Hollow bodies, mating rims, Voronoi shells and internal lattices |
| [Fins](docs/OrcaPlus-Guide.md#more-modeling-tools)<br><a href="docs/images/orca-plus/fins.png"><img src="docs/images/orca-plus/fins.png" width="154" alt="Four yellow support fins beneath a tilted cube, with thickness, spacing and breakaway gap controls"></a> | Fins | Continuous or segmented supports · Adjustable gap, thickness and spacing |
| [Edge](docs/OrcaPlus-Guide.md#more-modeling-tools)<br><a href="docs/images/orca-plus/edge.png"><img src="docs/images/orca-plus/edge.png" width="154" alt="Preview of three selected edges with a 1 mm chamfer"></a> | Edge | Fillets and chamfers on compatible right-angle edges |
| [Thread](docs/OrcaPlus-Guide.md#more-modeling-tools)<br><a href="docs/images/orca-plus/thread.png"><img src="docs/images/orca-plus/thread.png" width="154" alt="External thread preview on a 27 mm shaft with controls for pitch, depth and radial tolerance"></a> | Thread | Internal and external threads · Matched shaft and hole pairs |
| [Cut](docs/OrcaPlus-Guide.md#cut-split-and-connectors)<br><a href="docs/images/orca-plus/cut.png"><img src="docs/images/orca-plus/cut.png" width="154" alt="Cut modes and an elliptical outline through a painted cube"></a> | Cut | Plane, dovetail, rectangle, ellipse, hexagon, lasso and SVG · Limited depth or through cuts |
| [Split](docs/OrcaPlus-Guide.md#cut-split-and-connectors)<br><a href="docs/images/orca-plus/split-connectors.png"><img src="docs/images/orca-plus/split-connectors.png" width="154" alt="Freehand path, connector settings and the two matching halves"></a> | Split | Separate parts by surface path, color or painted selection |
| [Connectors](docs/OrcaPlus-Guide.md#cut-split-and-connectors) | Cut / Split | Plugs, flat-cut threads, custom STLs and shared-surface connectors |
| [Stamp](docs/OrcaPlus-Guide.md#stamps-and-texture)<br><a href="docs/images/orca-plus/stamp-preview.png"><img src="docs/images/orca-plus/stamp-preview.png" width="154" alt="SVG stamp preview next to the stamped design on the cube"></a> | Painting → Stamp<br><a href="docs/images/orca-plus/stamp-modes.png"><img src="docs/images/orca-plus/stamp-modes.png" width="154" alt="Stamp menu with SVG, images, text, surface structures and multicolor stamps"></a> | SVGs, images, text, patterns, arrays, two-color stamps and relief |
| [Texture Displacement](docs/OrcaPlus-Guide.md#stamps-and-texture)<br><a href="docs/images/orca-plus/texture-mask.png"><img src="docs/images/orca-plus/texture-mask.png" width="154" alt="Bark displacement applied to the same three regions"></a> | Texture | Height maps, tiling, mirroring, masks and texture baking |
| [Painted Modifier](docs/OrcaPlus-Guide.md#color-repair-and-masks) | Modifier | Local process changes on painted or masked areas |
| [Gridfinity](docs/OrcaPlus-Guide.md#gridfinity-as-a-plugin-example)<br><a href="docs/images/orca-plus/gridfinity.png"><img src="docs/images/orca-plus/gridfinity.png" width="154" alt="Gridfinity panel in the upper right with Bin, Divided, Pockets, Solid and Plate presets and an open bin preview"></a> | Plugin → Gridfinity | Bin, Divided, Pockets, Solid and Plate presets with live dimensions |
| <a name="new-features"></a>**✨ New Features** | **Projects and devices** | [Printers](docs/OrcaPlus-Guide.md#printers-and-monitoring) · [Plugins and AI](docs/OrcaPlus-Guide.md#plugins-and-ai) |
| [Breakaway](docs/OrcaPlus-Guide.md#breakaway)<br><a href="docs/images/orca-plus/breakaway-cut.png"><img src="docs/images/orca-plus/breakaway-cut.png" width="154" alt="Planar Cut with 20 pink contact points along the edge of a square face"></a> | Planar Cut / Z Array | Sliced contact dots between stacked parts · Height, count, diameter and placement |
| [Auto Split by Color](docs/OrcaPlus-Guide.md#split-by-color) | Split → By Color | Protrusion detection, surface inserts and full cuts · Signed offset, taper, depth and clearance |
| [Stabilizer](docs/OrcaPlus-Guide.md#freehand-brushes) | Circle / Sphere | Adjustable jitter filtering across freehand tools |
| [Stroke Smoothing](docs/OrcaPlus-Guide.md#freehand-brushes) | Circle / Sphere | Adjustable rope length · Works alone or with Stabilizer |
| [Repair borders](docs/OrcaPlus-Guide.md#color-repair-and-masks) | Color Painting | Smooth or edit borders, remove islands, fill gaps, merge colors and snap to geometry |
| [Shared masks](docs/OrcaPlus-Guide.md#color-repair-and-masks)<br><a href="docs/images/orca-plus/paint-mask.png"><img src="docs/images/orca-plus/paint-mask.png" width="154" alt="Three turquoise regions painted on a cube and saved in one mask slot"></a> | Set / Load | Three named selections saved in the 3MF and reusable across tools |
| [Paint and texture bleed](docs/OrcaPlus-Guide.md#color-repair-and-masks) | Color / Texture | Independent edge extensions that preserve the stored mask |
| [Snapmaker U1](docs/OrcaPlus-Guide.md#snapmaker-u1)<br><a href="docs/images/orca-plus/snapmaker-u1.png"><img src="docs/images/orca-plus/snapmaker-u1.png" width="154" alt="Snapmaker U1 printer tab with four 0.4 mm toolhead cards"></a> | Device → IP settings | SnOrca dashboard, Mainsail switch, live camera, job preview and four toolheads |
| [U1 filament sync](docs/OrcaPlus-Guide.md#snapmaker-u1) | Filament → Sync | Mapping and Overwriting previews · Empty heads skipped, tool numbers preserved |
| [U1 print setup](docs/OrcaPlus-Guide.md#snapmaker-u1) | Print Preprocessing | Color assignment, flow calibration, time-lapse, leveling and automatic switch to Device |
| [Bambu nozzle editor](docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c) | Printer → Nozzle Settings | H3C nine-slot and P3C seven-slot racks · Diameter, flow type, empty slots and rack sync |
| [Bambu Device](docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c)<br><a href="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2"><img src="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2" width="154" alt="Bambu Lab printer controls in Orca+"></a> | Device | Rack movement, hotend status, external AMS setup and camera stills where supported |
| [AMS sync](docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c) | Filament → Sync | Before-and-after color previews, unused spools and identical-color merging |
| [Windows notifications](docs/OrcaPlus-Guide.md#windows-notifications) | Orca PLUS → Workspace | Taskbar progress, completion sounds, cancellation and error details |
| [Plugin manager](docs/OrcaPlus-Guide.md#other-extensions)<br><a href="docs/images/orca-plus/home-menu.png"><img src="docs/images/orca-plus/home-menu.png" width="154" alt="Home menu with project commands, calibration, plugins and Orca PLUS preferences"></a> | Home → Plugins | OrcaCloud and local Python plugins · Toolbar tools, settings pages and theme colors |
| [Assistant and MCP](docs/OrcaPlus-Guide.md#other-extensions)<br><a href="docs/images/orca-plus/assistant-sidebar.png"><img src="docs/images/orca-plus/assistant-sidebar.png" width="154" alt="Orca+ assistant sidebar with Gemini Login, Open MCP Settings and example prompts beside a Snapmaker U1 plate"></a> | Assistant sidebar | Gemini or Ollama chat · MCP tools for Codex, Claude Code and OpenCode |
| [Report Bug](docs/OrcaPlus-Guide.md#other-extensions) | Title bar | Duplicate search, Markdown export and GitHub issue drafts |
| [Portable updates](docs/OrcaPlus-Guide.md#portable-updates) | Orca PLUS → Workspace | Startup checks, automatic or confirmed updates and manual checks |
| <a name="new-process-settings"></a>**⚙️ New Process Settings** | **Process → Surface & Toolpath** | [Toolpath Generator](docs/OrcaPlus-Guide.md#toolpath-generator) · [Vase and Extras](docs/OrcaPlus-Guide.md#vase-and-extras) |
| [Toolpath Generator](docs/OrcaPlus-Guide.md#toolpath-generator)<br><a href="docs/images/orca-plus/fuzzy-skin-mode.png"><img src="docs/images/orca-plus/fuzzy-skin-mode.png" width="154" alt="Fuzzy skin noise type menu with G-code manipulation highlighted below Ripple"></a> | Fuzzy Skin → G-code manipulation | Shape the whole contour or just painted areas with Non-Planar patterns and Blobs |
| [Stitches](docs/OrcaPlus-Guide.md#toolpath-generator)<br><a href="docs/images/orca-plus/stitches-preview.png"><img src="docs/images/orca-plus/stitches-preview.png" width="154" alt="Live 3D preview of the repeating Stitches pattern with depth, spacing and Z-tilt controls"></a> | Non-Planar → Structure | Repeating stitches with adjustable depth, spacing and optional spiral Z-tilt |
| [Distortion](docs/OrcaPlus-Guide.md#toolpath-generator) | Non-Planar → Structure | Sideways XY displacement at the original layer height |
| [Swell](docs/OrcaPlus-Guide.md#toolpath-generator) | Non-Planar → Structure | Alternating wide and narrow sections with optional spiral Z variation |
| [Blobs](docs/OrcaPlus-Guide.md#toolpath-generator) | G-code manipulation → Blobs | Regular, staggered or varied rows with optional extrusion pulses |
| [Live Slice 3D](docs/OrcaPlus-Guide.md#toolpath-generator) | Orange preview lines | Interactive wall preview while adjusting the pattern |
| [Fuzzy top](docs/OrcaPlus-Guide.md#toolpath-generator) | Fuzzy Skin | Small Z variations on exposed solid top fill |
| [Spiral Vase](docs/OrcaPlus-Guide.md#vase-and-extras) | Vase | Z modulation for eligible single-region Stitches and Swell paths |
| [Fine Layers](docs/OrcaPlus-Guide.md#fine-layers)<br><a href="docs/images/orca-plus/slicing-extras.png"><img src="docs/images/orca-plus/slicing-extras.png" width="70" alt="Process Extras showing Fine Layers, Wave overhangs, Conformal infill, SVG infill, Brick Layers and three previews"></a> | Extras → Fine layer height | Extra outer-wall passes while inner walls and infill keep the normal layer height |
| [Fine Layers painting](docs/OrcaPlus-Guide.md#fine-layers) | Prepare → Fine Layers | Local detail by brush, slope suggestions or painted modifier |
| [Wave Overhangs](docs/OrcaPlus-Guide.md#wave-overhangs) | Extras | Wave paths across external bridges using support from the layer below |
| [Brick Layers](docs/OrcaPlus-Guide.md#brick-layers) | Extras | Eligible inner walls staggered vertically by half a layer |
| [Conformal Infill](docs/OrcaPlus-Guide.md#conformal-infill) | Extras | Radial zigzags fitted to the XY cross-section of each layer |
| [SVG Infill](docs/OrcaPlus-Guide.md#svg-infill) | Extras | Custom repeating SVG paths clipped to sparse infill and saved with the 3MF |
| [Columns, Mesh and Lace](docs/OrcaPlus-Guide.md#vase-and-extras) | Extras → Open | **Preview only** · Three geometry studies without printable G-code |
| <a name="new-ui"></a>**🎨 New UI** | **Workspace** | [Workspace guide](docs/OrcaPlus-Guide.md#a-redesigned-interface) |
| [Printer tabs](docs/OrcaPlus-Guide.md#printer-tabs-and-split-view)<br><a href="docs/images/orca-plus/split-view-four.png"><img src="docs/images/orca-plus/split-view-four.png" width="154" alt="Two printer dashboards on the left and their build plates on the right"></a> | + → Printer | Up to four independent projects with separate printer settings |
| [Split View](docs/OrcaPlus-Guide.md#printer-tabs-and-split-view)<br><a href="docs/images/orca-plus/split-view-two.png"><img src="docs/images/orca-plus/split-view-two.png" width="154" alt="Bambu Lab H3C Device view beside the Snapmaker U1 dashboard"></a> | Tab bar | Two to four panes · Drag tabs to swap printers and projects |
| [Camera View](docs/OrcaPlus-Guide.md#printer-tabs-and-split-view) | Tab bar | Available printer cameras together in one view |
| [App launcher](docs/OrcaPlus-Guide.md#web-shortcuts)<br><a href="docs/images/orca-plus/new-tab.png"><img src="docs/images/orca-plus/new-tab.png" width="154" alt="New tab menu with printer profiles, eight web shortcuts and Edit List"></a> | + → Edit List<br><a href="docs/images/orca-plus/makerworld-tab.png"><img src="docs/images/orca-plus/makerworld-tab.png" width="154" alt="MakerWorld open beside the Bambu Lab H3C project tab"></a> | Up to eleven web and desktop shortcuts, including MakerWorld and iDither |
| [Home and toolbar](docs/OrcaPlus-Guide.md#home-and-themes)<br><a href="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183"><img src="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183" width="154" alt="Orca+ workspace"></a> | Home / Prepare | Recent projects, customizable tools, pinned menus and Slice / Reslice status |
| [Process panel](docs/OrcaPlus-Guide.md#workspace-controls) | Global / Objects | Shared settings panel, compact menus and hover scrolling |
| [Model and SVG library](docs/OrcaPlus-Guide.md#extras-and-the-model-library)<br><a href="docs/images/orca-plus/svg-library.png"><img src="docs/images/orca-plus/svg-library.png" width="154" alt="Floating library showing folders and a grid of SVG thumbnails beside the build plate"></a> | Extras → Library<br><a href="docs/images/orca-plus/extras-menu.png"><img src="docs/images/orca-plus/extras-menu.png" width="154" alt="Extras menu with Library, Project, Bambu printer tools and an optional plugin"></a> | Asset folders, thumbnails and adjustable grid size |
| [Filament menu](docs/OrcaPlus-Guide.md#workspace-controls)<br><a href="docs/images/orca-plus/filament-menu.png"><img src="docs/images/orca-plus/filament-menu.png" width="154" alt="H3C filament dropdown with two columns of color swatches, material presets and flushing controls"></a> | Filament | Two columns, per-slot actions, mixed filaments and hover arrows from 11 slots |
| [Theme Editor](docs/OrcaPlus-Guide.md#home-and-themes)<br><a href="docs/images/orca-plus/theme-editor.png"><img src="docs/images/orca-plus/theme-editor.png" width="154" alt="H3C theme settings for toolbar colors, button gradients, the viewport and the assistant"></a> | Orca PLUS → Theme Editor | Per-printer palettes, live previews, splash glows and .orcatheme sharing |
| [Workspace preferences](docs/OrcaPlus-Guide.md#workspace-controls) | Preferences → Orca PLUS | Startup behavior, camera sources, movement steps, rotation snapping and sound |

## Documentation

[Source code](source/) · [User guide](docs/OrcaPlus-Guide.md) · [Plugins and AI](docs/OrcaPlus-Guide.md#plugins-and-ai) · [Developer guide](docs/OrcaPlus-Developers.md) · [Windows build](docs/OrcaPlus-Build.md)

[Release notes](https://github.com/drc85/OrcaPlus/releases) · [Source for the revised 1.0.4 ZIP](https://github.com/drc85/OrcaPlus/tree/67ee88ba9db8984cd4528f88c5440fe9f58665d3) · [Unreleased changes](CHANGELOG.md#unreleased)

## Credits and license

**Code and profiles**

- [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) — editor, slicing engine, presets, painting tools, plugins and MCP. The project builds on [Bambu Studio](https://github.com/bambulab/BambuStudio), [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) and [Slic3r](https://github.com/Slic3r/Slic3r).
- [Fine Layers by I-changed-a-thing](https://github.com/I-changed-a-thing/OrcaSlicer/tree/fine-layers-preview) — adapted the fine outer-wall passes, brush and face suggestions.
- [Wave Overhangs by Dennis Klappe](https://github.com/dennisklappe/OrcaSlicer-WaveOverhangs) — integrated the OrcaSlicer port of Janis A. Andersons’ wave algorithm for external bridges.
- [Bambu Studio’s FillConformal](https://github.com/bambulab/BambuStudio/blob/master/src/libslic3r/Fill/FillConformal.cpp) and [FillRadialZigZag](https://github.com/bambulab/BambuStudio/blob/master/src/libslic3r/Fill/FillRadialZigZag.cpp) — adapted the radial paths for Conformal Infill.
- [H3C by norjms](https://github.com/OrcaSlicer/OrcaSlicer/pull/18055) and [P3C by RJAudas](https://github.com/OrcaSlicer/OrcaSlicer/pull/18012) — added rack-printer profiles.
- [Rack timing by mlengle](https://github.com/OrcaSlicer/OrcaSlicer/pull/18831) and [filament cards by raistlin7447](https://github.com/OrcaSlicer/OrcaSlicer/pull/18864) — improved hotend swap estimates and filament editing in Device.

**Design references and artwork**

- [Tenger Technologies’ Bricklayers](https://github.com/TengerTechnologies/Bricklayers) and [Fuzzyficator](https://github.com/TengerTechnologies/Fuzzyficator) — inspired staggered inner walls and textured top surfaces.
- [OGcode](https://ogcode.dabi.design/) and [NozzleBoss](https://github.com/Heinz-Loepmeier/nozzleboss) — inspired the surface patterns and Blobs controls.
- [ClaySlicer](https://gcodetools.com/clay-slicer) and [GCodeTools](https://gcodetools.com/freebies) — references for the SVG Infill workflow.
- [aiden0rchad’s rack UI](https://github.com/OrcaSlicer/OrcaSlicer/pull/18242) and [Bambu Studio’s editor](https://github.com/bambulab/BambuStudio/blob/613ba466542f049150998e17ebfb76cb03311863/src/slic3r/GUI/Widgets/NozzleSettingsCardDialog.cpp) — references for nozzle selection. Bambu Studio also supplied [nozzle artwork](https://github.com/bambulab/BambuStudio/tree/23a33758933e712c6041e1f8f135f7d6b50004aa/resources/images) and [toolhead images](https://github.com/bambulab/BambuStudio/tree/613ba466542f049150998e17ebfb76cb03311863/resources/images).
- [Snapmaker Orca](https://github.com/Snapmaker/OrcaSlicer/blob/main/src/slic3r/GUI/WebPreprintDialog.cpp) — reference for the U1 print dialog. [Set & Send by Marty at LayerLab](https://layerlab.store/pages/set-and-send) informed tool mapping, status checks and print options.

**Plugins and libraries**

- [Persano’s Bamboo Network Plugin](https://github.com/persano/bamboo-network-plugin) — optional Bambu Cloud connection based on [open-bamboo-networking](https://github.com/ClusterM/open-bamboo-networking).
- [BumpMesh](https://bumpmesh.com/) and [FilamentHub](docs/OrcaPlus-Guide.md#recommended-texture-plugins) — optional texture collections for surface displacement.
- [wxWidgets](https://github.com/wxWidgets/wxWidgets), [Dear ImGui](https://github.com/ocornut/imgui) and [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) — desktop windows, on-plate controls and transforms.
- [NanoSVG](https://github.com/memononen/nanosvg) and [libigl](https://github.com/libigl/libigl) — SVG parsing and mesh processing.

Built with help from [Codex](https://openai.com/codex/). [Full credits and contributors](docs/OrcaPlus-Credits.md) · [Upstream README](source/README.upstream.md)

Orca+ is released under the [GNU Affero General Public License v3](LICENSE.txt). Third-party plugins, libraries and assets retain their respective terms.
