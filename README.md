# Orca+

**[Download 1.0.4 BETA for Windows x64](https://github.com/drc85/OrcaPlus/releases/download/v1.0.4/OrcaPlus-1.0.4-Windows-x64-Portable-Core.zip)** · [Quick start](#quick-start) · [Features](#feature-overview) · [Screenshots](#screenshots) · [Guide](docs/OrcaPlus-Guide.md) · [Changelog](CHANGELOG.md) · [Report a bug](https://github.com/drc85/OrcaPlus/issues)

Orca+ is an independent [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) fork. Model parts on the plate, paint and texture selected surfaces, shape toolpaths and monitor up to four printer workspaces.

<p align="center">
  <a href="docs/images/orca-plus/split-view-two.png"><img src="docs/images/orca-plus/split-view-two.png" width="880" alt="Bambu Lab H3C Device view beside the Snapmaker U1 dashboard"></a><br>
  <em>Bambu Lab H3C and Snapmaker U1 in Split View</em>
</p>

## Quick start

1. Extract the full ZIP to a writable folder. Keep **OrcaPLUS.portable** beside **Orca-PLUS.exe** and run the EXE.
2. Select your printer, nozzle, plate and filament. For a Snapmaker U1, enter the address under **Device → IP settings**.
3. Open a model, select **Slice** and inspect the toolpaths in **View**.

> [!IMPORTANT]
> Upgrading from 1.0.3 or an earlier 1.0.4 build? [Download the revised ZIP manually](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.4). The updater skips builds with the same version number.

<a name="bambu-cloud-printing-requires-a-separate-plugin"></a>

> [!TIP]
> **Bambu Cloud** requires [Persano’s Bamboo Network Plugin](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb). Subscribe on OrcaCloud, open **Plugins → Refresh** and enable it. Restart Orca+ and sign in under **Bamboo Network**. Local Snapmaker U1 printing works without the plugin.

<a name="recommended-texture-plugins"></a>

> [!TIP]
> **Texture Displacement** is built in. Add up to 199 textures from [four optional libraries](docs/OrcaPlus-Guide.md#recommended-texture-plugins) on OrcaCloud.
>
> [BumpMesh](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) · [Hard Surface](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) · [Nature & Organics](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) · [Textiles & Materials](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5)

> [!TIP]
> **Gridfinity** comes with Orca+. Enable it in **Plugins**, then open **Prepare → Plugin** to create a bin or baseplate. [See the five presets](docs/OrcaPlus-Guide.md#gridfinity-as-a-plugin-example).

## Feature overview

[New Tools](#new-tools) · [New Features](#new-features) · [New Process Settings](#new-process-settings) · [New UI](#new-ui)

> [!NOTE]
> In **1.0.4**, open **Process → Global → Surface & Toolpath** for Fuzzy Skin, Vase and Extras. The **Extras** menu in the top bar opens the workspace library and printer tools.

| Tool or feature | Where to find it | Highlights |
| --- | --- | --- |
| <a name="new-tools"></a>**🛠️ New Tools** | **Prepare** | [Modeling photos](#modeling-tools) · [Paint and texture](#paint-and-texture) |
| [Creator](docs/OrcaPlus-Guide.md#creator) | Creator | Custom lofts, editable profiles, twist, hollow walls, rims and Voronoi openings |
| [Transform](docs/OrcaPlus-Guide.md#workspace-controls) | Transform | Move, rotate and scale together · Alt-drag for an independent copy |
| [Array](docs/OrcaPlus-Guide.md#more-modeling-tools) | Array | 2–400 linked instances · Grid, linear, radial, helix and Z stacks |
| [Shell](docs/OrcaPlus-Guide.md#more-modeling-tools) | Shell | Hollow bodies, mating rims, Voronoi shells and internal lattices |
| [Fins](docs/OrcaPlus-Guide.md#more-modeling-tools) | Fins | Continuous or segmented supports · Adjustable gap, thickness and spacing |
| [Edge](docs/OrcaPlus-Guide.md#more-modeling-tools) | Edge | Fillets and chamfers on compatible right-angle edges |
| [Thread](docs/OrcaPlus-Guide.md#more-modeling-tools) | Thread | Internal and external threads · Matched shaft and hole pairs |
| [Cut](docs/OrcaPlus-Guide.md#cut-split-and-connectors) | Cut | Plane, dovetail, rectangle, ellipse, hexagon, lasso and SVG · Limited depth or through cuts |
| [Split](docs/OrcaPlus-Guide.md#cut-split-and-connectors) | Split | Separate parts by surface path, color or painted selection |
| [Connectors](docs/OrcaPlus-Guide.md#cut-split-and-connectors) | Cut / Split | Plugs, flat-cut threads, custom STLs and shared-surface connectors |
| [Stamp](docs/OrcaPlus-Guide.md#stamps-and-texture) | Painting → Stamp | SVGs, images, text, patterns, arrays, two-color stamps and relief |
| [Texture Displacement](docs/OrcaPlus-Guide.md#stamps-and-texture) | Texture | Height maps, tiling, mirroring, masks and texture baking |
| [Painted Modifier](docs/OrcaPlus-Guide.md#color-repair-and-masks) | Modifier | Local process changes on painted or masked areas |
| [Gridfinity](docs/OrcaPlus-Guide.md#gridfinity-as-a-plugin-example) | Plugin → Gridfinity | Bin, Divided, Pockets, Solid and Plate presets with live dimensions |
| <a name="new-features"></a>**✨ New Features** | **Projects and devices** | [Breakaway](#cut-split-and-breakaway) · [Printer photos](#printer-controls) · [Plugins and AI](#plugins-and-assistant) |
| [Breakaway](docs/OrcaPlus-Guide.md#breakaway) | Planar Cut / Z Array | Sliced contact dots between stacked parts · Height, count, diameter and placement |
| [Auto Split by Color](docs/OrcaPlus-Guide.md#split-by-color) | Split → By Color | Protrusion detection, surface inserts and full cuts · Signed offset, taper, depth and clearance |
| [Stabilizer](docs/OrcaPlus-Guide.md#freehand-brushes) | Circle / Sphere | Adjustable jitter filtering across freehand tools |
| [Stroke Smoothing](docs/OrcaPlus-Guide.md#freehand-brushes) | Circle / Sphere | Adjustable rope length · Works alone or with Stabilizer |
| [Repair borders](docs/OrcaPlus-Guide.md#color-repair-and-masks) | Color Painting | Smooth or edit borders, remove islands, fill gaps, merge colors and snap to geometry |
| [Shared masks](docs/OrcaPlus-Guide.md#color-repair-and-masks) | Set / Load | Three named selections saved in the 3MF and reusable across tools |
| [Paint and texture bleed](docs/OrcaPlus-Guide.md#color-repair-and-masks) | Color / Texture | Independent edge extensions that preserve the stored mask |
| [Snapmaker U1](docs/OrcaPlus-Guide.md#snapmaker-u1) | Device → IP settings | SnOrca dashboard, Mainsail switch, live camera, job preview and four toolheads |
| [U1 filament sync](docs/OrcaPlus-Guide.md#snapmaker-u1) | Filament → Sync | Mapping and Overwriting previews · Empty heads skipped, tool numbers preserved |
| [U1 print setup](docs/OrcaPlus-Guide.md#snapmaker-u1) | Print Preprocessing | Color assignment, flow calibration, time-lapse, leveling and automatic switch to Device |
| [Bambu nozzle editor](docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c) | Printer → Nozzle Settings | H3C nine-slot and P3C seven-slot racks · Diameter, flow type, empty slots and rack sync |
| [Bambu Device](docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c) | Device | Rack movement, hotend status, external AMS setup and camera stills where supported |
| [AMS sync](docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c) | Filament → Sync | Before-and-after color previews, unused spools and identical-color merging |
| [Windows notifications](docs/OrcaPlus-Guide.md#windows-notifications) | Orca PLUS → Workspace | Taskbar progress, completion sounds, cancellation and error details |
| [Plugin manager](docs/OrcaPlus-Guide.md#other-extensions) | Home → Plugins | OrcaCloud and local Python plugins · Toolbar tools, settings pages and theme colors |
| [Assistant and MCP](docs/OrcaPlus-Guide.md#other-extensions) | Assistant sidebar | Gemini or Ollama chat · MCP tools for Codex, Claude Code and OpenCode |
| [Report Bug](docs/OrcaPlus-Guide.md#other-extensions) | Title bar | Duplicate search, Markdown export and GitHub issue drafts |
| [Portable updates](docs/OrcaPlus-Guide.md#portable-updates) | Orca PLUS → Workspace | Startup checks, automatic or confirmed updates and manual checks |
| <a name="new-process-settings"></a>**⚙️ New Process Settings** | **Process → Surface & Toolpath** | [Generator and Extras screenshots](#toolpath-generator-and-process-extras) |
| [Toolpath Generator](docs/OrcaPlus-Guide.md#toolpath-generator) | Fuzzy Skin → G-code manipulation | Shape the whole contour or just painted areas with Non-Planar patterns and Blobs |
| [Stitches](docs/OrcaPlus-Guide.md#toolpath-generator) | Non-Planar → Structure | Repeating stitches with adjustable depth, spacing and optional spiral Z-tilt |
| [Distortion](docs/OrcaPlus-Guide.md#toolpath-generator) | Non-Planar → Structure | Sideways XY displacement at the original layer height |
| [Swell](docs/OrcaPlus-Guide.md#toolpath-generator) | Non-Planar → Structure | Alternating wide and narrow sections with optional spiral Z variation |
| [Blobs](docs/OrcaPlus-Guide.md#toolpath-generator) | G-code manipulation → Blobs | Regular, staggered or varied rows with optional extrusion pulses |
| [Live Slice 3D](docs/OrcaPlus-Guide.md#toolpath-generator) | Orange preview lines | Interactive wall preview while adjusting the pattern |
| [Fuzzy top](docs/OrcaPlus-Guide.md#toolpath-generator) | Fuzzy Skin | Small Z variations on exposed solid top fill |
| [Spiral Vase](docs/OrcaPlus-Guide.md#vase-and-extras) | Vase | Z modulation for eligible single-region Stitches and Swell paths |
| [Fine Layers](docs/OrcaPlus-Guide.md#fine-layers) | Extras → Fine layer height | Extra outer-wall passes while inner walls and infill keep the normal layer height |
| [Fine Layers painting](docs/OrcaPlus-Guide.md#fine-layers) | Prepare → Fine Layers | Local detail by brush, slope suggestions or painted modifier |
| [Wave Overhangs](docs/OrcaPlus-Guide.md#wave-overhangs) | Extras | Wave paths across external bridges using support from the layer below |
| [Brick Layers](docs/OrcaPlus-Guide.md#brick-layers) | Extras | Eligible inner walls staggered vertically by half a layer |
| [Conformal Infill](docs/OrcaPlus-Guide.md#conformal-infill) | Extras | Radial zigzags fitted to the XY cross-section of each layer |
| [SVG Infill](docs/OrcaPlus-Guide.md#svg-infill) | Extras | Custom repeating SVG paths clipped to sparse infill and saved with the 3MF |
| [Columns, Mesh and Lace](docs/OrcaPlus-Guide.md#vase-and-extras) | Extras → Open | **Preview only** · Three geometry studies without printable G-code |
| <a name="new-ui"></a>**🎨 New UI** | **Workspace** | [Workspace photos](#workspace-and-themes) · [Tabs and library](#tabs-and-library) |
| [Printer tabs](docs/OrcaPlus-Guide.md#printer-tabs-and-split-view) | + → Printer | Up to four independent projects with separate printer settings |
| [Split View](docs/OrcaPlus-Guide.md#printer-tabs-and-split-view) | Tab bar | Two to four panes · Drag tabs to swap printers and projects |
| [Camera View](docs/OrcaPlus-Guide.md#printer-tabs-and-split-view) | Tab bar | Available printer cameras together in one view |
| [App launcher](docs/OrcaPlus-Guide.md#web-shortcuts) | + → Edit List | Up to eleven web and desktop shortcuts, including MakerWorld and iDither |
| [Home and toolbar](docs/OrcaPlus-Guide.md#home-and-themes) | Home / Prepare | Recent projects, customizable tools, pinned menus and Slice / Reslice status |
| [Process panel](docs/OrcaPlus-Guide.md#workspace-controls) | Global / Objects | Shared settings panel, compact menus and hover scrolling |
| [Model and SVG library](docs/OrcaPlus-Guide.md#extras-and-the-model-library) | Extras → Library | Asset folders, thumbnails and adjustable grid size |
| [Filament menu](docs/OrcaPlus-Guide.md#workspace-controls) | Filament | Two columns, per-slot actions, mixed filaments and hover arrows from 11 slots |
| [Theme Editor](docs/OrcaPlus-Guide.md#home-and-themes) | Orca PLUS → Theme Editor | Per-printer palettes, live previews, splash glows and .orcatheme sharing |
| [Workspace preferences](docs/OrcaPlus-Guide.md#workspace-controls) | Preferences → Orca PLUS | Startup behavior, camera sources, movement steps, rotation snapping and sound |

> [!WARNING]
> This Windows beta is based on an OrcaSlicer nightly. Check experimental paths in the final slice and try a small, supervised print first.

## Screenshots

Select a screenshot to open it at full size. [Back to the feature table](#feature-overview)

### Toolpath Generator and Process Extras

<p align="center">
  <a href="docs/images/orca-plus/fuzzy-skin-mode.png"><img src="docs/images/orca-plus/fuzzy-skin-mode.png" width="48%" alt="Fuzzy skin noise type menu with G-code manipulation highlighted below Ripple"></a>
  <a href="docs/images/orca-plus/stitches-preview.png"><img src="docs/images/orca-plus/stitches-preview.png" width="48%" alt="Live 3D preview of the repeating Stitches pattern with depth, spacing and Z-tilt controls"></a><br>
  <em>G-code manipulation in Fuzzy Skin · Stitches in Live Slice 3D</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/slicing-extras.png"><img src="docs/images/orca-plus/slicing-extras.png" width="186" alt="Process Extras showing Fine Layers, Wave overhangs, Conformal infill, SVG infill, Brick Layers and three previews"></a><br>
  <em>Process → Surface &amp; Toolpath → Extras in 1.0.4</em>
</p>

### Modeling tools

<p align="center">
  <a href="docs/images/orca-plus/creator-vase.png"><img src="docs/images/orca-plus/creator-vase.png" width="48%" alt="Creator vase with an editable profile and three width handles"></a>
  <a href="docs/images/orca-plus/transform.png"><img src="docs/images/orca-plus/transform.png" width="48%" alt="Transform gizmo on a painted cube with Move, Rotate and Scale controls"></a><br>
  <em>Creator profile editor · Move, rotate and scale</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/array.png"><img src="docs/images/orca-plus/array.png" width="48%" alt="Array of 100 cubes on the Snapmaker U1 plate"></a>
  <a href="docs/images/orca-plus/shell.png"><img src="docs/images/orca-plus/shell.png" width="48%" alt="Shell settings, a hollow cube, a Voronoi shell and two halves with a mating rim"></a><br>
  <em>Array of linked copies · Shell, hollow body and Voronoi openings</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/edge.png"><img src="docs/images/orca-plus/edge.png" width="48%" alt="Preview of three selected edges with a 1 mm chamfer"></a>
  <a href="docs/images/orca-plus/thread.png"><img src="docs/images/orca-plus/thread.png" width="48%" alt="External thread preview on a 27 mm shaft with controls for pitch, depth and radial tolerance"></a><br>
  <em>Chamfered edges · External thread</em>
</p>

### Cut, Split and Breakaway

<p align="center">
  <a href="docs/images/orca-plus/cut.png"><img src="docs/images/orca-plus/cut.png" width="48%" alt="Cut modes and an elliptical outline through a painted cube"></a>
  <a href="docs/images/orca-plus/split-connectors.png"><img src="docs/images/orca-plus/split-connectors.png" width="48%" alt="Freehand path, connector settings and the two matching halves"></a><br>
  <em>Elliptical cut · Surface path and connectors</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/breakaway-cut.png"><img src="docs/images/orca-plus/breakaway-cut.png" width="48%" alt="Planar Cut with 20 pink contact points along the edge of a square face"></a>
  <a href="docs/images/orca-plus/fins.png"><img src="docs/images/orca-plus/fins.png" width="48%" alt="Four yellow support fins beneath a tilted cube, with thickness, spacing and breakaway gap controls"></a><br>
  <em>Breakaway contact points on a horizontal cut · Support fins under an overhang</em>
</p>

### Paint and texture

<p align="center">
  <a href="docs/images/orca-plus/paint-mask.png"><img src="docs/images/orca-plus/paint-mask.png" width="48%" alt="Three turquoise regions painted on a cube and saved in one mask slot"></a>
  <a href="docs/images/orca-plus/texture-mask.png"><img src="docs/images/orca-plus/texture-mask.png" width="48%" alt="Bark displacement applied to the same three regions"></a><br>
  <em>Save painted regions as a mask · Apply texture to the same selection</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/stamp-modes.png"><img src="docs/images/orca-plus/stamp-modes.png" width="48%" alt="Stamp menu with SVG, images, text, surface structures and multicolor stamps"></a>
  <a href="docs/images/orca-plus/stamp-preview.png"><img src="docs/images/orca-plus/stamp-preview.png" width="48%" alt="SVG stamp preview next to the stamped design on the cube"></a><br>
  <em>Stamp sources · SVG preview and applied stamp</em>
</p>

### Printer controls

<p align="center">
  <a href="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2"><img src="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2" width="48%" alt="Bambu Lab printer controls in Orca+"></a>
  <a href="docs/images/orca-plus/snapmaker-u1.png"><img src="docs/images/orca-plus/snapmaker-u1.png" width="48%" alt="Snapmaker U1 printer tab with four 0.4 mm toolhead cards"></a><br>
  <em>Bambu Lab controls · Snapmaker U1 toolheads</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/filament-menu.png"><img src="docs/images/orca-plus/filament-menu.png" width="48%" alt="H3C filament dropdown with two columns of color swatches, material presets and flushing controls"></a>
  <a href="docs/images/orca-plus/split-view-four.png"><img src="docs/images/orca-plus/split-view-four.png" width="48%" alt="Two printer dashboards on the left and their build plates on the right"></a><br>
  <em>Filament presets and flushing volumes · Two dashboards and two build plates</em>
</p>

### Workspace and themes

<p align="center">
  <a href="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183"><img src="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183" width="48%" alt="Orca+ workspace"></a>
  <a href="docs/images/orca-plus/theme-editor.png"><img src="docs/images/orca-plus/theme-editor.png" width="48%" alt="H3C theme settings for toolbar colors, button gradients, the viewport and the assistant"></a><br>
  <em>Orca+ workspace · Per-printer theme colors</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/home-menu.png"><img src="docs/images/orca-plus/home-menu.png" width="48%" alt="Home menu with project commands, calibration, plugins and Orca PLUS preferences"></a>
  <a href="docs/images/orca-plus/extras-menu.png"><img src="docs/images/orca-plus/extras-menu.png" width="48%" alt="Extras menu with Library, Project, Bambu printer tools and an optional plugin"></a><br>
  <em>Home menu · Workspace Extras</em>
</p>

### Tabs and library

<p align="center">
  <a href="docs/images/orca-plus/new-tab.png"><img src="docs/images/orca-plus/new-tab.png" width="48%" alt="New tab menu with printer profiles, eight web shortcuts and Edit List"></a>
  <a href="docs/images/orca-plus/makerworld-tab.png"><img src="docs/images/orca-plus/makerworld-tab.png" width="48%" alt="MakerWorld open beside the Bambu Lab H3C project tab"></a><br>
  <em>New printer and app shortcuts · MakerWorld in a tab</em>
</p>

<p align="center">
  <a href="docs/images/orca-plus/svg-library.png"><img src="docs/images/orca-plus/svg-library.png" width="690" alt="Floating library showing folders and a grid of SVG thumbnails beside the build plate"></a><br>
  <em>Model and SVG library</em>
</p>

### Plugins and assistant

<p align="center">
  <a href="docs/images/orca-plus/gridfinity.png"><img src="docs/images/orca-plus/gridfinity.png" width="48%" alt="Gridfinity panel in the upper right with Bin, Divided, Pockets, Solid and Plate presets and an open bin preview"></a>
  <a href="docs/images/orca-plus/assistant-sidebar.png"><img src="docs/images/orca-plus/assistant-sidebar.png" width="48%" alt="Orca+ assistant sidebar with Gemini Login, Open MCP Settings and example prompts beside a Snapmaker U1 plate"></a><br>
  <em>Gridfinity bin preview · Assistant sidebar and MCP settings</em>
</p>

[Back to the feature table](#feature-overview) · [Step-by-step guide](docs/OrcaPlus-Guide.md)

## Documentation

[User guide](docs/OrcaPlus-Guide.md) · [Plugins and AI](docs/OrcaPlus-Guide.md#plugins-and-ai) · [Developer guide](docs/OrcaPlus-Developers.md) · [Windows build](docs/OrcaPlus-Build.md)

[Release notes](https://github.com/drc85/OrcaPlus/releases) · [Source for the revised 1.0.4 ZIP](https://github.com/drc85/OrcaPlus/tree/67ee88ba9db8984cd4528f88c5440fe9f58665d3) · [Unreleased changes](CHANGELOG.md#unreleased)

## Credits and license

Orca+ builds on [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer), Bambu Studio, PrusaSlicer and Slic3r. Built with help from [Codex](https://openai.com/codex/). See [contributors, original projects and artwork](docs/OrcaPlus-Credits.md) and the [upstream README](README.upstream.md).

Orca+ is released under the [GNU Affero General Public License v3](LICENSE.txt). Third-party plugins, libraries and assets retain their respective terms.
