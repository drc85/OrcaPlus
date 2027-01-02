# Orca+ 1.0.4 BETA

[Download for Windows x64](https://github.com/drc85/OrcaPlus/releases) · [Quick start](#quick-start) · [Changelog](CHANGELOG.md) · [Developer guide](docs/OrcaPlus-Developers.md) · [Report a bug](https://github.com/drc85/OrcaPlus/issues)

Orca+ is my independent fork of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer). I wanted to keep an eye on one printer while preparing the next job, build parts directly on the plate and experiment with the paths the nozzle follows. Each printer gets its own tab. Split View lets you work on a model and monitor a print side by side.

<p align="center">
  <a href="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183"><img src="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183" width="640" alt="Orca+ workspace"></a>
</p>

## Try these in 1.0.4

- **[Smooth a brush stroke](#painting-stamps-and-masks)** — Use Stabilizer and Stroke Smoothing separately or together with Circle and Sphere.
- **[Stack parts with Breakaway](#breakaway)** — Cut a model horizontally or repeat it along Z. Preview the small contact points that hold the parts together, then inspect the actual extrusion paths layer by layer.
- **[Sync a Snapmaker U1](#snapmaker-u1)** — Check all four toolheads, then preview how the colors loaded in your printer will look on the model. Empty heads stay out of the filament list.
- **[Clean up painted details](#painting-stamps-and-masks)** — Repair borders, adjust how far paint and texture extend past a mask, then split a painted region into a full part or a shallow insert.
- **[Customize the workspace](#home-and-themes)** — Preview color changes as you make them and set the outer splash glow separately. The title bar now keeps **Report Bug** beside Minimize.

> [!TIP]
> **Gridfinity is the working example plugin included in the ZIP.** I built it to develop and test the plugin system and show what other plugins can add. Enable it under **Plugins** to generate bins and baseplates. Open the [example source](resources/orca_plus/examples/orca_gridfinity_plugin_any.py) to see how the [panel and preview](#gridfinity-as-a-plugin-example) work.

> [!WARNING]
> This experimental build is based on an OrcaSlicer nightly. I’ve tested it on Windows 11 with the Snapmaker U1 and Bambu Lab H3C. New features and combinations of settings still need testing. Start with a small model, check the sliced paths and stay with the printer throughout the test.

Built with help from [Codex](https://openai.com/codex/).

## Bambu Cloud printing requires a separate plugin

For Bambu Cloud, subscribe to [Persano’s Bamboo Network Plugin on OrcaCloud](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb). Open **Plugins**, refresh the list and enable it. Restart Orca+, complete setup in the **Bamboo Network** tab and sign in to Bambu Cloud. The plugin is distributed separately. Local Snapmaker U1 printing works without it.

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

### Portable updates

Download the [updated 1.0.4 portable ZIP](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.4) manually if you have 1.0.3 or the first 1.0.4 build. The version number is unchanged, so the updater skips this download on an earlier 1.0.4 installation. Under **Orca PLUS → Workspace**, startup checks and automatic updates are both enabled by default. Leave the startup check on and disable **Auto update** to decide before each installation. With startup checks off, use **Help → Check for Updates**. The updater verifies the Windows portable ZIP and restarts Orca+ after installation.

## A redesigned interface

Select a screenshot to open it at full size.

### Home and themes

- **Live colors** — Open **Theme Editor** and adjust a swatch. Inactive states appear briefly so you can check the new color. Set **Outer splash glow** independently of **Splash glow**. Both use the same pulse.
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

- **Filament list** — Scroll by complete rows. With 11 or more filament slots, hover over the arrows above and below the list to move through it. Each slot has a three-dot menu.
- **Object menu** — Right-click a model and hover over the arrows to reach more actions. Long menus now take up less height.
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

### Breakaway

Print several parts in one vertical stack using the same material. Small dots connect the closed faces across a gap. The dots are extrusion paths generated during slicing. The project keeps the solid parts and the interface settings together.

1. Start with a **20 mm cube** and a fixed **0.20 mm** layer height. For **Cut → Planar**, leave the plane horizontal at 10 mm. For **Array → Grid**, use one column, one row and two levels along Z.
2. Enable **Breakaway**. Set **Interface Height** to **0.40 mm** for two layers of contact points. Cut raises the upper half without resizing either half. Array adds the interface height to the part height at each step along Z.
3. Try **20** for **Dot Count** and **1.00 mm** for **Dot Diameter**. **Outer Wall Only** follows the perimeter. **Entire Top Surface** also places dots inside the overlapping area. The pink markers in Prepare show where the contacts will go.
4. Apply the operation, slice and step through the interface in **View**. For the cut cube, look at Z **10.20** and **10.40 mm**. The finished stack is **20.40 mm** tall. Save a **3MF** to keep the settings for another slice.

<p align="center">
  <a href="docs/images/orca-plus/breakaway-cut.png"><img src="docs/images/orca-plus/breakaway-cut.png" width="520" alt="Planar Cut with 20 pink contact points along the edge of a square face"></a><br>
  <em>Twenty perimeter contacts on a horizontal cut at 10 mm.</em>
</p>

Breakaway is off by default. It requires overlapping faces, a flat bed and fixed layer heights. Turn off spiral vase mode. The slicer closes the facing surfaces and blocks automatic supports in the contact area. Start with a test piece to check bridging and how easily the parts separate. [Video inspiration](https://www.youtube.com/shorts/2FkBJ_pof28)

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

Select **Circle** or **Sphere** and look at the bottom of the brush settings. In Texture, look directly below **Brush size**. Both checkboxes start off. Your choices apply across freehand tools until you close Orca+.

- **Stabilizer** filters small hand movements. Set **Strength** from 0 to 100%.
- **Stroke Smoothing** lets you pull the tip along a visible line. Set **Rope length** from 1 to 150 pixels. The tip waits until the line is taut.

Enable both to filter jitter while pulling the brush. Release the mouse when the **brush tip** reaches the end of your line. Turn both off for direct painting.

These controls work with Color Painting, Supports, Seam, Fuzzy Skin, Painted Modifier, Fine Layers, Texture and **Split → Paint On**. Stamps, triangle selection and fills keep their direct controls.

- **Color Painting → Repair borders** — Use Smooth Border to soften jagged edges or Edit Border to grow or shrink a color. Remove Islands clears small patches. Fill Enclosed Gaps closes holes. Merge Colors groups similar shades, and Snap to Geometry follows edges. Combine the checked operations in one undoable edit.
- **Paint bleed and Texture bleed** — Extend paint past the mask to cover the edge of a texture. Paint starts at 2.5% and texture at 0%. Each tool has its own slider. The saved mask stays unchanged.
- **Split → By Color** — Leave **Detect protrusions** on to separate projecting parts at their rim and make shallow inserts for surface details. Click a region to override the choice. **Full cut** on a flat marking cuts through the body along the face normal.
- **Fit an insert** — Set **Inset depth** and **Inward taper**. Negative **Edge offset** expands the outline and positive values shrink it. **Tolerance** leaves space on each side and **Depth gap** adds room below the insert. For a small painted dot, start at zero offset. A circular dot must be wider than twice the sum of the offset and tolerance. For example, 1.81 mm offset and 0.13 mm tolerance require more than 3.88 mm diameter.
- **Auto Split** — Use Objects and keep both pieces. When some faces are unpainted, strokes in the base filament stay with the body. Check that neighboring outlines do not overlap after expansion.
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

- **AMS sync** — Compare the smaller original and mapped previews, then expand **Advanced settings** to include unused filaments or merge identical colors.
- **Nozzle flow** — On a single-extruder nozzle rack, click a segment or drag the orange selector to the flow type you want. The available choices follow the printer profile.
- **Nozzle editor** — See nine H3C or seven P3C rack positions. Click a numbered card, the heading or the pencil to set diameter, flow type or an empty slot. The two rows match the rack layout.
- **Rack synchronization** — Check whether slots came from the printer, project or profile. A matching printer can refresh the layout before slicing. Editing the local setup leaves the physical rack unchanged.
- **Device controls** — Move the rack below the bed controls, read all hotends, check the mounted tool and edit filament assignments. Configure external AMS units where supported. The time estimate accounts for swaps to a hotend that already carries the requested filament.
- **Camera preview** — Request a time-stamped still before playback or on hover when supported. A non-live label distinguishes the last frame from a live stream.

<p align="center">
  <a href="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2"><img src="https://github.com/user-attachments/assets/a905caef-2f2b-4d9f-879f-432628022fd2" width="640" alt="Bambu Lab printer controls in Orca+"></a>
</p>

### Snapmaker U1

- **Connect** — Open **Device** on the active printer tab. SnOrca opens even if the preset has no address. Use **IP settings** to configure the connection. When starting from a system preset, save a user copy. The header shows the selected printer and no longer opens another picker.
- **Monitor** — Switch between **SnOrca** and **Mainsail (IP)**. The compact Control panel leaves room for four larger toolhead images. Use **Play** to start the camera. The task panel shows the preview on the left and the U1 on the right, with elapsed time and percentage below the progress bar. Completed and cancelled jobs keep their thumbnail when available. Hover over a toolhead to see filament, color, nozzle diameter and temperatures.
- **Sync** — Open **Filament → Sync** to read the spools from the U1 in the active tab. The four head positions stay visible. If T2 is empty, the loaded list contains T1, T3 and T4. A yellow check in the upper corner marks a synced filament. You can still change individual colors directly.
- **Mapping** — Choose a loaded toolhead for each project color and compare the original model with the preview. Colors assigned to the same head merge. Leave **Add unused loaded toolheads** checked to include every loaded spool.
- **Overwriting** — Replace the palette in toolhead order, skipping empty heads. Extra project colors use the first loaded head. Check the preview and click **Synchronize now**, then slice the plate again. **Cancel** leaves the palette and paint unchanged.
- **Send** — Choose a color above the four toolheads, then select the head that should print it. This also works for a single color. Check the duration and filament weight. Selecting an occupied head swaps the assignments. Set flow calibration, time-lapse or auto leveling as needed. Only **Start Print** sends the job to a connected, ready printer.
- **After sending** — **Switch to Device after sending** is on by default. The dashboard opens after a successful transfer if the same printer is still selected.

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
