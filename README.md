# Orca+ 1.0.3 BETA

<p align="center">
  <a href="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183"><img src="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183" width="640" alt="Orca+ workspace"></a>
</p>

⚠️ IMPORTANT NOTE – PLEASE READ BEFORE TESTING

Orca+ is based on a nightly build of OrcaSlicer and should still be considered experimental.

While everything should work as intended, there are so many features, settings and possible combinations that I simply haven't had enough time to test them all. I cannot guarantee that everything will work flawlessly or that nothing will go wrong.
So far, I've only tested Orca+ on Windows 11 with the Snapmaker U1 and Bambu Lab H3C.
If you're relatively new to 3D printing or feel uncomfortable testing experimental software, I'd recommend waiting for a more thoroughly tested release.
Please NEVER leave your printer unattended while testing Orca+! Stay close enough to stop the print immediately if anything unexpected happens.
Please use it at your own risk, and feel free to report any bugs you encounter. Your feedback helps me improve Orca+ for everyone! ❤️

## Bambu Cloud printing requires a separate plugin

> [!IMPORTANT]
> **[Get Persano’s Bamboo Network Plugin on OrcaCloud →](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb)**
>
> **This plugin is not included in the ZIP.** I highly recommend it for Bambu Lab printers. You’ll need it to send prints from Orca+ through Bambu Cloud. Keeping it separate lets you update or disable networking independently of the main build. 😉
>
> **Setup** — Subscribe on OrcaCloud, open **Plugins** in Orca+, refresh the list and enable **Persano’s Bamboo Network Plugin**. Restart Orca+, finish setup in the **Bamboo Network** tab and sign in to **Bambu Cloud**. You can skip this for local Snapmaker U1 printing.

**Made with the help of [CODEX](https://openai.com/codex/)** · I’ve personally tested Orca+ only on **Windows 11** with the **Snapmaker U1** and **Bambu Lab H3C**.

**[Download a Windows x64 portable build](https://github.com/drc85/OrcaPlus/releases)** · [Changelog](CHANGELOG.md) · [Developer guide](docs/OrcaPlus-Developers.md) · [Report a bug](https://github.com/drc85/OrcaPlus/issues)

Orca+ is my independent fork of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer). I started with a plugin and wanted more freedom to change the interface. That grew into a new workspace for multiple printers, tools for building models directly on the plate and experiments with how the nozzle lays down material.

> [!TIP]
> **Gridfinity is included as a working example plugin.** I built it to develop and test the new plugin structure and show what you can add to Orca+. Enable **Gridfinity** in **Plugins** to make bins and baseplates. [See the panel](#gridfinity-as-a-plugin-example) or [open the Python example](resources/orca_plus/examples/orca_gridfinity_plugin_any.py) to see how it works.

### New in the 1.0.3 build

- **Gridfinity** has five illustrated presets and a live preview. Look for **GRID / FINITY** above **Plugin** in the toolbar. Its settings slide in from the upper right.
- **Prepare** shows a plus cursor when you hold **Alt** over a selected object. Drag to copy it. Use **View** to open the sliced plate.
- **Array** keeps the original selected and moves the preview with it. Adjust a tool slider with the mouse wheel over the track or its value.
- **Shell, Array and Split** hide other objects while you work. Drag the Shell connector line to change the cut height.
- **Cut** shows the outside in turquoise and the inside in pink. **Auto Split by Color** adds an adjustable depth for flat paint, a progress window and a cancel option. See the [changelog](CHANGELOG.md) for details.

### New in 1.0.2

- **Texture Displacement** keeps all three saved masks under your active texture, even in Stamp mode. Reset, Bake and Close now fit side by side at the default size.
- **SET / LOAD** can recover masks after painting, texture edits, smoothing and baking. Switching filaments keeps paint outside the mask intact.
- **Mask edges** follow the painted shape more closely on textured surfaces. Fine details still depend on mesh resolution and layer height.
- **Printer** now restores saved filament colours and presets when you switch printers in the same tab.
- **Snapmaker U1** lets you select flow directly on the T1–T4 nozzle cards. **Bambu Lab H3C** gains a 3D plate and a more compact Device view with dryer humidity next to spool 8.
- **Filament sync** asks you to reassign painted colours before dropping their slots. Changing a colour, preset or setting clears the orange check on that slot until you sync again.
- **First launch** opens in English with expert controls, the Orca+ toolbar and colours, a 3×3 library and the updated 3D and preview settings. Existing preferences stay in place.
- **Windows** startup and background behaviour improved. See the [full changelog](CHANGELOG.md) for details.

## What’s in the ZIP

- **Gridfinity** is the only bundled plugin. It doubles as a modeling tool and a [reference for plugin developers](#plugins-and-ai).
- **Eight web shortcuts** come with the **+** tab. Choose **Edit List** to change the order, add websites or launch desktop apps.

### Recommended texture plugins

**The four texture plugins are separate downloads.** I highly recommend them for **Texture Displacement**. Together they add 199 texture images. Keeping them on OrcaCloud saves about 244 MB in the portable download.

| Texture library | Best for | Download |
| --- | --- | --- |
| [**BumpMesh Textures**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) | Height maps and repeating patterns | [Open on OrcaCloud ↗](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) |
| [**FHSL — Hard Surface**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) | Manufactured surfaces and geometric details | [Open on OrcaCloud ↗](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) |
| [**FHSL — Nature & Organics**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) | Natural and organic surfaces | [Open on OrcaCloud ↗](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) |
| [**FHSL — Textiles & Materials**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5) | Fabric and material finishes | [Open on OrcaCloud ↗](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5) |

Sign in to OrcaCloud and subscribe to the libraries you want. In Orca+, open **Plugins**, click **Refresh**, review the permissions and activate your downloads.

### 10 useful links

| Where to find them | Links |
| --- | --- |
| **+ tab** · Models and design | [MakerWorld](https://makerworld.com/) · [Aimia](https://makerworld.com/de/makerlab/aimia/landingPage) · [Printables](https://www.printables.com/) · [Snapmaker Models](https://space.snapmaker.com/en/models?tab=featured) |
| **+ tab** · 3D tools | [Split3MF](https://split3mf.com/) · [Sloyd](https://www.sloyd.ai/) · [Tripo](https://studio.tripo3d.com/) · [iDither](https://idither.com/) |
| **Additional resources** | [Bamboo Network Plugin on OrcaCloud](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb) · [BumpMesh Textures on OrcaCloud](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) |

| Open a printer or website with **+** | Browse MakerWorld in a tab |
| :---: | :---: |
| <a href="docs/images/orca-plus/new-tab.png"><img src="docs/images/orca-plus/new-tab.png" width="365" alt="New tab menu with printer profiles, eight web shortcuts and Edit List"></a> | <a href="docs/images/orca-plus/makerworld-tab.png"><img src="docs/images/orca-plus/makerworld-tab.png" width="365" alt="MakerWorld open beside the Bambu Lab H3C project tab"></a> |

## What changed at a glance

- **New UI** with printer tabs, split view, camera overview, per-printer themes and a combined settings panel.
- **Modeling** with Creator, custom cuts, connectors, Split, Array, Shell, Fins, Edge and Thread.
- **Painting** with reusable 3MF masks, multicolor stamps, surface relief and height maps.
- **Surface & Toolpath** with Live Slice 3D, Stitches, Distortion, Swell, Blobs, Fuzzy top and spiral Z effects.
- **Slicing** with painted Fine Layers, staggered inner walls, wave bridges and custom SVG or radial infill.
- **Printer workflows** with editable Bambu hotend racks, U1 toolhead mapping and local print notifications.
- **Extensions** with the Gridfinity example, optional texture libraries, an assistant sidebar, MCP tool controls and bug reporting.

[New UI](#a-redesigned-interface) · [Modeling](#modeling-on-the-plate) · [Painting](#painting-stamps-and-masks) · [Surface & Toolpath](#surface--toolpath) · [Slicing](#slicing) · [Printers](#printers-and-monitoring) · [Plugins and AI](#plugins-and-ai) · [Credits](#credits-and-project-links)

## Quick start

1. Open [Releases](https://github.com/drc85/OrcaPlus/releases) and choose the **Windows x64 Portable Core ZIP** under **Assets**. Extract the entire folder to a short, writable path.
2. Launch **Orca-PLUS.exe**. Leave **OrcaPLUS.portable** beside it. Your settings and accounts stay in **orca_plus_data**. Keep this folder private.
3. Add a printer and check its nozzle, build plate and filament. For a local U1 or another Klipper printer, enter the printer’s address in the host settings.
4. For Bambu Cloud printing, follow the [separate plugin setup](#bambu-cloud-printing-requires-a-separate-plugin) at the top of this page.

## A redesigned interface

Select a screenshot to open it at full size.

### Home and themes

- **New workspace** — Switch between Prepare, View and Device from the top bar. Printer, nozzle, plate and filament controls stay together. The main action changes from Slice to Reslice as the plate changes.
- **Home** — Open a recent project, customize the toolbar or go straight to Plugins, Preferences and the Theme Editor.
- **Per-printer themes** — Start with Sunset, Glacier or Violet. Edit gradients, menus, tool icons, viewport and toolpath colors. Share palettes as `.orcatheme` files and customize the splash glow.

| Home menu | Theme Editor |
| :---: | :---: |
| <a href="docs/images/orca-plus/home-menu.png"><img src="docs/images/orca-plus/home-menu.png" width="365" alt="Home menu with project commands, calibration, plugins and Orca PLUS preferences"></a> | <a href="docs/images/orca-plus/theme-editor.png"><img src="docs/images/orca-plus/theme-editor.png" width="365" alt="H3C theme settings for toolbar colors, button gradients, the viewport and the assistant"></a> |

### Printer tabs and Split View

- **Printer tabs** — Keep up to four projects open with independent printer settings. Move from a two-filament setup to ten colors without shifting the Add button and the other tools.
- **Split View and Camera View** — Arrange two to four printer workspaces side by side. Drag tabs to swap panes or check available camera views together.
- **New Tab library** — Open websites in tabs, launch desktop apps and edit up to eleven shortcuts. The starter list includes MakerWorld, Aimia, Printables, Snapmaker Models, Split3MF, Sloyd, Tripo and iDither.

| Two panes · Monitor both printers | Four panes · Monitor and prepare |
| :---: | :---: |
| <a href="docs/images/orca-plus/split-view-two.png"><img src="docs/images/orca-plus/split-view-two.png" width="365" alt="Bambu Lab H3C Device view beside the Snapmaker U1 dashboard"></a> | <a href="docs/images/orca-plus/split-view-four.png"><img src="docs/images/orca-plus/split-view-four.png" width="365" alt="Two printer dashboards on the left and their build plates on the right"></a> |

### Extras and the model library

Open **Extras** in the top right to reach **Library**, **Project** and tools for the current printer. Choose **Library** to browse SVGs and models. The **Bamboo Network** entry shown here comes from the [optional plugin](#bambu-cloud-printing-requires-a-separate-plugin).

| Extras · Workspace tools | Library · SVGs and models |
| :---: | :---: |
| <a href="docs/images/orca-plus/extras-menu.png"><img src="docs/images/orca-plus/extras-menu.png" width="365" alt="Extras menu with Library, Project, Bambu printer tools and an optional plugin"></a> | <a href="docs/images/orca-plus/svg-library.png"><img src="docs/images/orca-plus/svg-library.png" width="365" alt="Floating library showing folders and a grid of SVG thumbnails beside the build plate"></a> |

### Workspace controls

- **Fewer trips through menus** — Global process and object settings share one panel. Customize the toolbar, pin menus and move, rotate or scale with the combined Transform tool.
- **Workspace preferences** — Set movement increments, rotation snapping, startup behavior, sound and asset folders. Tune thumbnail size and grid density. Tool sliders respond to the mouse wheel immediately. In the settings panel, hover over a slider for 750 ms before scrolling to change its value.

<p align="center">
  <a href="docs/images/orca-plus/transform.png"><img src="docs/images/orca-plus/transform.png" width="640" alt="Transform gizmo on a painted cube with Move, Rotate and Scale controls"></a><br>
  <em>Transform a model with the on-plate handles or enter exact values in the panel.</em>
</p>

## Modeling on the plate

### Creator

Draw a vase, shade or container by editing its side profile and cross-sections. Link the top and bottom or shape them independently.

- Start with a circle, polygon, wave, freehand curve, SVG or image. Adjust control points, symmetry, mesh resolution and subdivision with an independent undo history.
- Twist the body, hollow it, adjust walls and rims, or add soft and hard strips, Voronoi openings, low-poly faces and height maps.
- Paint color or masks directly on compatible lofts. Hold **Shift** to erase. Creator refines triangles along paint boundaries, including strokes across the seam.

<p align="center">
  <a href="docs/images/orca-plus/creator-vase.png"><img src="docs/images/orca-plus/creator-vase.png" width="640" alt="Creator vase with an editable profile and three width handles"></a><br>
  <em>Drag the profile points to change the neck, shoulder and base of the vase.</em>
</p>

### Cut, Split and connectors

- **Cut** adds rectangle, ellipse, hexagon, lasso and SVG outlines alongside plane and dovetail cuts. Draw from a camera view or a picked face. Lock the plane, inspect from another angle and choose Through All or Limited Depth.
- **Split** separates a model by color, drawn path or painted region. Use the surface shared by the new parts to position connectors.
- **Connectors** include plugs, threads on flat cuts, imported STL shapes and cut-surface connections. The available choices depend on the cut geometry.

| Cut · Ellipse | Split · Surface Path |
| :---: | :---: |
| <a href="docs/images/orca-plus/cut.png"><img src="docs/images/orca-plus/cut.png" width="365" alt="Cut modes and an elliptical outline through a painted cube"></a> | <a href="docs/images/orca-plus/split-connectors.png"><img src="docs/images/orca-plus/split-connectors.png" width="365" alt="Freehand path, connector settings and the two matching halves"></a> |

### More modeling tools

| Tool | What you can do |
| --- | --- |
| **Array** | Create 2–400 linked instances in a grid, line, radial pattern or helix. |
| **Shell** | Hollow a solid or generate Voronoi openings and internal lattice geometry. |
| **Fins** | Add continuous or segmented breakaway supports below overhangs as a model part. |
| **Edge** | Round or chamfer a compatible right-angle edge. |
| **Thread** | Pick a circular rim for internal or external threads. Match a shaft and hole by adjusting pitch, depth, crest, chamfer, clearance and alignment. |

| Array · 10 × 10 grid | Edge · Chamfer |
| :---: | :---: |
| <a href="docs/images/orca-plus/array.png"><img src="docs/images/orca-plus/array.png" width="365" alt="Array of 100 cubes on the Snapmaker U1 plate"></a> | <a href="docs/images/orca-plus/edge.png"><img src="docs/images/orca-plus/edge.png" width="365" alt="Preview of three selected edges with a 1 mm chamfer"></a> |

| Fins · Breakaway supports | Thread · External thread |
| :---: | :---: |
| <a href="docs/images/orca-plus/fins.png"><img src="docs/images/orca-plus/fins.png" width="365" alt="Four yellow support fins beneath a tilted cube, with thickness, spacing and breakaway gap controls"></a> | <a href="docs/images/orca-plus/thread.png"><img src="docs/images/orca-plus/thread.png" width="365" alt="External thread preview on a 27 mm shaft with controls for pitch, depth and radial tolerance"></a> |

<p align="center">
  <a href="docs/images/orca-plus/shell.png"><img src="docs/images/orca-plus/shell.png" width="640" alt="Shell settings, a hollow cube, a Voronoi shell and two halves with a mating rim"></a><br>
  <em>Shell with a connector, a hollow interior and a Voronoi example.</em>
</p>

## Painting, stamps and masks

- **Three reusable masks per project** — Paint a selection once, hover over a thumbnail and choose **Set**. Load it in a compatible tool such as Color, Fuzzy Skin, Painted Modifier, Texture or Split. Rename masks, preview their overlays or clear the active one without losing the saved selection.
- **Stamp** — Place SVGs, images, text or generated patterns on a surface. Choose a system font, invert the stamp or repeat it in an array. Color supports multicolor stamps. Texture uses the stamp as relief.
- **Texture Displacement** — Adjust size, mapping, tiling and mirroring for the active layer. Use a mask to keep a grip textured while leaving a logo smooth.
- **Project storage** — Save the 3MF to retain masks and custom settings. Editing the mesh can change which saved selections still fit.

| Paint · Save the mask | Texture · Reuse the mask |
| :---: | :---: |
| <a href="docs/images/orca-plus/paint-mask.png"><img src="docs/images/orca-plus/paint-mask.png" width="365" alt="Three turquoise regions painted on a cube and saved in one mask slot"></a> | <a href="docs/images/orca-plus/texture-mask.png"><img src="docs/images/orca-plus/texture-mask.png" width="365" alt="Bark displacement applied to the same three regions"></a> |

| Stamp · Choose the source | Stamp · Place the design |
| :---: | :---: |
| <a href="docs/images/orca-plus/stamp-modes.png"><img src="docs/images/orca-plus/stamp-modes.png" width="365" alt="Stamp menu with SVG, images, text, surface structures and multicolor stamps"></a> | <a href="docs/images/orca-plus/stamp-preview.png"><img src="docs/images/orca-plus/stamp-preview.png" width="365" alt="SVG stamp preview next to the stamped design on the cube"></a> |

## Surface & Toolpath

Open **Process → Surface & Toolpath** to find the mask thumbnails, Fuzzy Skin, Vase and Extras. Use **Contour** for a whole perimeter or **Painted only** for selected areas.

To try the pattern shown below, set **Fuzzy skin noise type** to **G-code manipulation**. Select **Non-Planar**, choose **Stitches** under **Structure** and adjust **Depth** and **Spacing** in the live preview.

| Fuzzy Skin · Choose G-code manipulation | Stitches · Preview the toolpath |
| :---: | :---: |
| <a href="docs/images/orca-plus/fuzzy-skin-mode.png"><img src="docs/images/orca-plus/fuzzy-skin-mode.png" width="365" alt="Fuzzy skin noise type menu with G-code manipulation highlighted below Ripple"></a> | <a href="docs/images/orca-plus/stitches-preview.png"><img src="docs/images/orca-plus/stitches-preview.png" width="365" alt="Live 3D preview of the repeating Stitches pattern with depth, spacing and Z-tilt controls"></a> |

- **Live Slice 3D** — Click the orange lines to inspect how a setting changes the walls. Rotate, pan and zoom around the model. The preview runs on a copy. Check infill, extrusion and plugin changes in the final slice.
- **Stitches** — Create repeating stitch patterns around the contour. Positive Z-tilt can move the nozzle up and down along eligible spiral turns.
- **Distortion** — Shift the path sideways in XY while keeping its original height.
- **Swell** — Build up wider and narrower sections along the wall. Eligible spiral turns can also vary in Z.
- **Blobs** — Arrange raised details in regular, staggered or varied rows. Eligible outer paths can add short extrusion pulses. A painted selection or mask keeps the outline effect and disables the extra flow.
- **Fuzzy top** — Add texture to exposed solid top fill. Intermediate points rise by up to 0.045 mm or 20% of the path height, whichever is smaller, then return to the nominal layer. Turn off ironing to compare finishes.
- **Spiral Vase** — For Z modulation, use relative extrusion with one object and one print region. Painting or loading a surface mask switches off the spiral Z effect. XY patterns can still follow the selected area.
- **Columns, Mesh and Lace** — Explore the shape on a selected object. These three studies are preview-only and currently produce no printable lattice paths.

## Slicing

<a href="docs/images/orca-plus/slicing-extras.png"><img src="docs/images/orca-plus/slicing-extras.png" width="166" align="right" alt="Process Extras showing Fine Layers, Wave overhangs, Conformal infill, SVG infill, Brick Layers and three previews"></a>

Find these controls under **Process → Surface & Toolpath → Extras** in the left panel. The **Open** buttons for Columns, Mesh and Lace launch previews.

### Fine Layers

Print a detailed outer skin while retaining thicker interior layers. On a **0.20 mm** layer, a **0.05 mm** fine height gives an eligible outer wall four passes. Each pass follows the shape at its own height. Interior walls, infill and supports keep the regular layer schedule.

- Apply it globally, per object, per part, through a modifier or with **Fine Layers** painting. Suggest faces by slope or outward-facing walls.
- Tune the minimum step, flow, wall overlap, scarf joints, pass chaining, helical passes, travel, speed and acceleration. Set the fine height to zero to switch it off.

### Brick Layers and Wave Overhangs

- **Brick Layers** shifts eligible inner walls by half a layer, compensating extrusion at the start and end. Try a simple two-wall shape with inner walls first, at least 0.16 mm layer height and no holes. Turn off Fine Layers, Spiral Vase and Fuzzy Skin for this comparison.
- **Wave Overhangs** generates wave paths across external bridge fill using support from the layer below. Ordinary bridge lines cover the remaining areas. Inspect the underside of a clear span to see where the waves begin.

### Custom sparse infill

- **Conformal Infill** fits radial zigzags to the shape of each suitable XY cross-section. It can fill the center with straight lines. Try a cylinder at 15% density and inspect a middle layer.
- **SVG Infill** turns your own line drawing into a repeating extrusion pattern. Orca+ scales the tile for the chosen density, clips it around holes and merges shared borders. The 3MF stores the paths so you can reopen it without the original SVG.

Choose one of these two infill modes at a time. Both affect internal sparse fill. Solid top and bottom skins keep their usual paths.

<br clear="all">

## Printers and monitoring

<p align="center">
  <a href="docs/images/orca-plus/filament-menu.png"><img src="docs/images/orca-plus/filament-menu.png" width="640" alt="H3C filament dropdown with two columns of color swatches, material presets and flushing controls"></a><br>
  <em>Select the colored numbers in the toolbar to edit filaments, set flushing volumes or add a mixed filament.</em>
</p>

### Bambu Lab H3C and P3C

- **Nozzle editor** — See nine H3C or seven P3C rack positions. Click a numbered card, the heading or the pencil to set diameter, flow type or an empty slot. The two rows match the rack layout.
- **Rack synchronization** — Check whether slots came from the printer, project or profile. A matching printer can refresh the layout before slicing. Editing the local setup leaves the physical rack unchanged.
- **Device controls** — Move the rack below the bed controls, read all hotends, check the mounted tool and edit filament assignments. Configure external AMS units where supported. The time estimate accounts for swaps to a hotend that already carries the requested filament.
- **Camera preview** — Request a time-stamped still before playback or on hover when supported. A non-live label distinguishes the last frame from a live stream.

<p align="center">
  <a href="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2"><img src="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2" width="640" alt="Bambu Lab printer controls in Orca+"></a>
</p>

### Snapmaker U1

- **Four toolheads** — See each diameter and the reported active tool in Prepare. Print opens a dedicated dark pre-print window for the current plate.
- **Filament mapping** — Check the model, time, material weight, loaded colors and toolheads. Click a matching head to assign a filament. Selecting an occupied head swaps the assignments.
- **Print options** — Choose flow calibration, time-lapse and auto leveling. Only **Start Print** sends the job. The built-in workflow keeps Preview open and works independently of Set & Send.

<p align="center">
  <a href="docs/images/orca-plus/snapmaker-u1.png"><img src="docs/images/orca-plus/snapmaker-u1.png" width="640" alt="Snapmaker U1 printer tab with four 0.4 mm toolhead cards"></a><br>
  <em>Check all four toolheads in the Snapmaker U1 printer tab.</em>
</p>

### Windows notifications

Choose sounds for completion and errors. A green check marks a finished job. A red X marks a failure or cancellation, with the printer’s explanation when available. The monitor tracks active jobs to avoid repeating an old alert when you switch tabs or restart.

## Plugins and AI

### Gridfinity as a plugin example

I used Gridfinity to build and test the path from a Python plugin to a tool on the plate. You can try it without writing any code. Enable **Gridfinity** in **Plugins**, open the **Plugin** tool, choose a preset, check the dimensions and press **Make**.

<p align="center">
  <a href="docs/images/orca-plus/gridfinity.png"><img src="docs/images/orca-plus/gridfinity.png" width="640" alt="Gridfinity panel in the upper right with Bin, Divided, Pockets, Solid and Plate presets and an open bin preview"></a><br>
  <em>A 2 × 1 bin, four units high. Check the dimensions in the preview before choosing Make.</em>
</p>

For a starting point for your own plugin, [follow the Python implementation](resources/orca_plus/examples/orca_gridfinity_plugin_any.py#L439-L468).

1. `register_capabilities()` requests tool access and registers the script.
2. `get_default_config()` supplies the starting values for the settings panel.
3. `execute()` reads the settings. The built-in generator calls `object_add_mesh` to place the result on the plate.

The [illustrated Gridfinity panel](src/slic3r/GUI/PlusGridfinityPage.ipp) is part of Orca+. The [developer guide](docs/OrcaPlus-Developers.md) covers the plugin interface.

### Other extensions

- **Texture libraries** — Install the [four recommended texture plugins](#recommended-texture-plugins) separately from OrcaCloud.
- **Plugin manager** — Choose **Install plugin** to browse OrcaCloud or **Install local plugin** to select a Python file or wheel.
- **Plugin extensions** — Add toolbar tools, settings pages for printers, filaments and processes, and custom theme colors through the existing OrcaSlicer plugin system.
- **Assistant sidebar** — Connect configured Codex, Claude Code or OpenCode clients. MCP can open supported tools and adjust Creator dimensions, wall thickness and twist. Chat mode supports Gemini or a local Ollama model.
- **Report Bug** — Prepare a report, search for duplicates, export Markdown or draft a GitHub issue. Review screenshots and logs before sharing. The composer needs Python 3.11+ with Tcl/Tk.

<p align="center">
  <a href="docs/images/orca-plus/assistant-sidebar.png"><img src="docs/images/orca-plus/assistant-sidebar.png" width="640" alt="Orca+ assistant sidebar with Gemini Login, Open MCP Settings and example prompts beside a Snapmaker U1 plate"></a><br>
  <em>Use Gemini for browser chat or open MCP Settings to connect a client that can work on the plate.</em>
</p>

## Documentation

[Developer guide](docs/OrcaPlus-Developers.md) · [Windows build instructions](docs/OrcaPlus-Build.md) · [Workspace and tools](docs/OrcaPlus-UI.md) · [Slicing and devices](docs/OrcaPlus-Changes.md) · [Fine Layers design](docs/HLSD/fine-layers.md)

## Credits and project links

I built Orca+ on the work of many other developers. Thank you to everyone who shared code, profiles, design ideas and test results. Here’s where those contributions show up in this fork.

### Foundation

- [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) provides the editor, slicing engine, presets, painting tools, plugin manager and MCP server. This build incorporates [Nightly 35f76e8f](https://github.com/OrcaSlicer/OrcaSlicer/commit/35f76e8fac8180470821b9c4d5a494cd0f9e411c).
- Thanks to [Bambu Studio](https://github.com/bambulab/BambuStudio), [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) and [Slic3r](https://github.com/Slic3r/Slic3r) for the generations of slicer development behind OrcaSlicer.

### Code adapted for Orca+

- **Fine Layers** — [I-changed-a-thing’s preview branch](https://github.com/I-changed-a-thing/OrcaSlicer/tree/fine-layers-preview), including [fine skin passes](https://github.com/I-changed-a-thing/OrcaSlicer/commit/061b558a7763cd206bc172fc97402057dffda3f5) and [painting and face suggestions](https://github.com/I-changed-a-thing/OrcaSlicer/commit/c53f99af9f025cd6fd1d6d8fb07993c7b86cad8e).
- **Wave Overhangs** — [Dennis Klappe’s OrcaSlicer port](https://github.com/dennisklappe/OrcaSlicer-WaveOverhangs), using Janis A. Andersons’ wave algorithm and building on Steven McCulloch’s arc-overhang work.
- **Conformal Infill** — Bambu Studio’s [FillConformal](https://github.com/bambulab/BambuStudio/blob/master/src/libslic3r/Fill/FillConformal.cpp) and [FillRadialZigZag](https://github.com/bambulab/BambuStudio/blob/master/src/libslic3r/Fill/FillRadialZigZag.cpp).

### Printer profiles, fixes and UI references

- [norjms’ H3C profiles](https://github.com/OrcaSlicer/OrcaSlicer/pull/18055) and [RJAudas’ P3C profiles](https://github.com/OrcaSlicer/OrcaSlicer/pull/18012) supply the rack-printer presets. Thanks also to the [rack printer testers](https://github.com/OrcaSlicer/OrcaSlicer/issues/18438).
- [mlengle’s rack timing](https://github.com/OrcaSlicer/OrcaSlicer/pull/18831) improves swap estimates. [raistlin7447’s filament cards](https://github.com/OrcaSlicer/OrcaSlicer/pull/18864) add Device editing.
- The upstream Nightly brought [hotend calibration](https://github.com/OrcaSlicer/OrcaSlicer/pull/18116), [AMS slot addressing](https://github.com/OrcaSlicer/OrcaSlicer/pull/18632), [per-hotend filament zones](https://github.com/OrcaSlicer/OrcaSlicer/pull/18588) and [external spool mapping](https://github.com/OrcaSlicer/OrcaSlicer/pull/18727).
- [aiden0rchad’s rack UI](https://github.com/OrcaSlicer/OrcaSlicer/pull/18242) and [Bambu Studio’s nozzle editor](https://github.com/bambulab/BambuStudio/blob/613ba466542f049150998e17ebfb76cb03311863/src/slic3r/GUI/Widgets/NozzleSettingsCardDialog.cpp) informed the picker. Bambu Studio supplied the [nozzle artwork](https://github.com/bambulab/BambuStudio/tree/23a33758933e712c6041e1f8f135f7d6b50004aa/resources/images) and [toolhead images](https://github.com/bambulab/BambuStudio/tree/613ba466542f049150998e17ebfb76cb03311863/resources/images).
- [Bambu Studio’s camera control](https://github.com/bambulab/BambuStudio/blob/master/src/slic3r/GUI/MediaPlayCtrl.cpp) and [file transfer API](https://github.com/bambulab/BambuStudio/blob/master/src/slic3r/Utils/FileTransferObject.cpp) informed the still-image workflow.
- [Snapmaker Orca’s print window](https://github.com/Snapmaker/OrcaSlicer/blob/main/src/slic3r/GUI/WebPreprintDialog.cpp) inspired the U1 dialog. Special thanks to **Marty at LayerLab** for [Set & Send](https://layerlab.store/pages/set-and-send) on [OrcaCloud](https://cloud.orcaslicer.com/app/plugins/plugin-hub/5ff7e03e-bb1e-4bba-9c19-43ab523801e7), the reference for tool mapping, status queries and print options.

<p align="center">
  <a href="https://github.com/user-attachments/assets/4b2a60b1-bd03-449a-84e3-1f4dd88c31b0"><img src="https://github.com/user-attachments/assets/4b2a60b1-bd03-449a-84e3-1f4dd88c31b0" width="640" alt="Printer interface reference"></a>
</p>

<p align="center">
  <a href="https://github.com/user-attachments/assets/e182c981-0f90-4f18-a843-a9ce4a8a15ba"><img src="https://github.com/user-attachments/assets/e182c981-0f90-4f18-a843-a9ce4a8a15ba" width="640" alt="Printer controls reference"></a>
</p>

### Ideas behind the surface and toolpath experiments

- [Tenger Technologies’ Bricklayers](https://github.com/TengerTechnologies/Bricklayers) inspired the staggered wall heights. [Fuzzyficator](https://github.com/TengerTechnologies/Fuzzyficator) inspired Fuzzy top.
- [OGcode](https://ogcode.dabi.design/) inspired the non-planar surface patterns. [NozzleBoss](https://github.com/Heinz-Loepmeier/nozzleboss) inspired the Blobs controls.
- [ClaySlicer](https://gcodetools.com/clay-slicer) and [GCodeTools’ test patterns](https://gcodetools.com/freebies) were references for the SVG workflow. Orca+ uses its own implementation for these experiments.

### Plugins, artwork and libraries

- **Persano** — [Bamboo Network Plugin](https://github.com/persano/bamboo-network-plugin), [network library fork](https://github.com/persano/bamboo-network) and [ClusterM’s original open-bamboo-networking](https://github.com/ClusterM/open-bamboo-networking). This optional plugin is a [separate download](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb) and is excluded from the portable ZIP. Its [NOTICE](https://github.com/persano/bamboo-network-plugin/blob/HEAD/NOTICE) describes the bundled libraries and their embedded application credential.
- **xcaliburr101** — [BumpMesh Textures on OrcaCloud](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca). Thanks to [CNC Kitchen](https://bumpmesh.com/) and [Steve Schoger’s Hero Patterns](https://heropatterns.com/) for the texture resources.
- **FilamentHub** — [Hard Surface](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b), [Nature & Organics](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) and [Textiles & Materials](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5).
- [wxWidgets](https://github.com/wxWidgets/wxWidgets), [Dear ImGui](https://github.com/ocornut/imgui), [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo), [NanoSVG](https://github.com/memononen/nanosvg) and [libigl](https://github.com/libigl/libigl) support the desktop UI, on-canvas controls, transforms, SVG parsing and mesh processing.

## License

Orca+ is an independent fork released under the [GNU Affero General Public License v3](LICENSE.txt). See the [original OrcaSlicer README](README.upstream.md) for additional credits and notices. Third-party plugins, libraries and assets retain their respective terms.
