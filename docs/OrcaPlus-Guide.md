# Orca+ user guide

[Feature table](../README.md#feature-overview) · [Download for Windows](https://github.com/drc85/OrcaPlus/releases/latest) · [Changelog](../CHANGELOG.md)

| Guide | What you can do |
| --- | --- |
| [Workspace](#a-redesigned-interface) | Arrange printer tabs, watch cameras in Split View and customize the toolbar and themes. |
| [Modeling](#modeling-on-the-plate) | Shape a vase in Creator, add threads or connectors, and build arrays, shells and fins. |
| [Painting](#painting-stamps-and-masks) | Save masks in a 3MF, stamp multicolor artwork and apply relief to selected faces. |
| [Surface](#surface) | Preview Stitches, Distortion, Swell, Blobs and spiral Z effects with Live Slice 3D. |
| [Toolpath](#toolpath) | Paint Fine Layers, stagger inner walls, try wave bridges and use SVG or radial infill. |
| [Printers](#printers-and-monitoring) | Set up Bambu hotend racks, map U1 toolheads and configure Windows print notifications. |
| [Plugins and AI](#plugins-and-ai) | Explore the Gridfinity example, connect an assistant or use MCP tools on the plate. |

## Setup

[Bambu Cloud](#bambu-cloud-printing-requires-a-separate-plugin) · [Texture libraries](#recommended-texture-plugins)

Your settings and account data stay in **orca_plus_data**. Keep this folder private.

### Bambu Cloud printing requires a separate plugin

1. Sign in to OrcaCloud and subscribe to the [Bamboo Network Plugin by Persano](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb).
2. In Orca+, open **Plugins → Refresh**, review the permissions and enable the plugin.
3. Restart Orca+, open **Bamboo Network** and sign in to Bambu Cloud.

### Recommended texture plugins

Texture Displacement is built into Orca+. These optional libraries are separate downloads, saving about 244 MB in the portable ZIP. Choose a library on OrcaCloud, subscribe, then open **Plugins → Refresh** in Orca+ to review the permissions and enable it.

| Texture library on OrcaCloud | Best for |
| --- | --- |
| [**BumpMesh Textures**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) | Height maps and repeating patterns |
| [**FHSL — Hard Surface**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) | Manufactured surfaces and geometric details |
| [**FHSL — Nature & Organics**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) | Natural and organic surfaces |
| [**FHSL — Textiles & Materials**](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5) | Fabric and material finishes |

[See how to apply a texture to a saved mask](#color-repair-and-masks).

## A redesigned interface

<p align="center">
  <a href="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183"><img src="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183" width="640" alt="Orca+ workspace"></a>
</p>

Select any screenshot to open it at full size.

### Home and themes

- **Live colors** — Open **Theme Editor** and adjust a swatch. The toolbar and active tab share a color. Preview solid colors or gradients for Accent, Print, Canvas and AI. Right-click a swatch and choose **Reset** to restore that field. Inactive states appear briefly so you can check the new color. Set **Outer splash glow** independently of **Splash glow**. Both use the same pulse.
- **New workspace** — Switch between Prepare, View and Device from the top bar. Printer, nozzle, plate and filament controls stay together.
- **Home** — Open a recent project, customize the toolbar or go straight to Plugins, Preferences and the Theme Editor.
- **Per-printer themes** — Start with Sunset, Glacier or Violet. Edit gradients, menus, tool icons, viewport and toolpath colors. Share palettes as `.orcatheme` files and customize the splash glow.

| Home menu | Theme Editor |
| :---: | :---: |
| <a href="images/orca-plus/home-menu.png"><img src="images/orca-plus/home-menu.png" width="365" alt="Home menu with project commands, calibration, plugins and Orca PLUS preferences"></a> | <a href="images/orca-plus/theme-editor.png"><img src="images/orca-plus/theme-editor.png" width="365" alt="Snapmaker U1 theme settings with a live preview of Prepare, Slice and Print"></a> |

Use **Home** for project commands and settings. Right-click a model in Prepare for object actions. Hover over either arrow to scroll a long menu.

| Home menu | Context menus |
| :---: | :---: |
| <a href="images/orca-plus/home-menu-detail.png"><img src="images/orca-plus/home-menu-detail.png" width="155" alt="Home menu with project shortcuts, plugins and Orca PLUS settings"></a> | <a href="images/orca-plus/context-menu.png"><img src="images/orca-plus/context-menu.png" width="183" alt="Object context menu with scroll arrows and a slim scrollbar"></a> |

| Printer & camera | Workspace |
| :---: | :---: |
| <a href="images/orca-plus/preferences-printer-camera.png"><img src="images/orca-plus/preferences-printer-camera.png" width="365" alt="Printer &amp; camera. Select a printer, preview its camera and set separate sounds for completed prints and errors."></a> | <a href="images/orca-plus/preferences-workspace.png"><img src="images/orca-plus/preferences-workspace.png" width="365" alt="Workspace. Set update preferences, slider sensitivity, rotation steps and notification sounds."></a> |
| Select a printer, preview its camera and set separate sounds for completed prints and errors. | Set update preferences, slider sensitivity, rotation steps and notification sounds. |

<p align="center">
  <a href="images/orca-plus/preferences-library.png"><img src="images/orca-plus/preferences-library.png" width="420" alt="Library. Choose folders for models, SVG files and height maps. Adjust the thumbnail grid below."></a><br>
  <em>Choose folders for models, SVG files and height maps. Adjust the thumbnail grid below.</em>
</p>

### Compact toolbar

In a narrow **Prepare** window, the modeling tools move into **Tools**, next to **Device**. Open the panel and select **Pin** to keep it open. Select **Unpin** to let it close again.

<p align="center">
  <a href="images/orca-plus/compact-toolbar.png"><img src="images/orca-plus/compact-toolbar.png" width="100%" alt="Compact toolbar with Tools closed next to Device"></a><br>
  <a href="images/orca-plus/compact-tools-open.png"><img src="images/orca-plus/compact-tools-open.png" width="100%" alt="Expanded Tools panel with modeling tools, Gridfinity and the Unpin button"></a>
</p>

### Slice, View and Print

<p align="center">
  <a href="images/orca-plus/prepare-slice-view.svg"><img src="images/orca-plus/prepare-slice-view.svg" width="540" alt="Prepare before slicing, View showing the sliced plate, and Prepare with View and Print still available"></a>
</p>

1. In **Prepare**, click **Slice** to generate toolpaths. **Waiting for slice** means the plate is not ready to print.
2. In **View**, check the toolpaths. Click **Print** to review the job or **Prepare** to return to the model.
3. Back in **Prepare**, the green **View** button reopens the existing preview. **Print** stays available until a change invalidates the slice.

If you change a setting that affects the toolpaths, click **Slice** in Prepare or **Reslice** in View to update the preview.

Object details, warnings and errors share a center line below the active plate. **Slice complete** sits to their left. The cards stack when space is tight.

### Portable updates

**Orca PLUS → Workspace** groups the startup check and automatic installation preferences. Both are enabled by default.

### Printer tabs and Split View

- **Printer tabs** — Keep up to four projects open with independent printer settings. Move from a two-filament setup to ten colors without shifting the Add button and the other tools.
- **Split View and Camera View** — Arrange two to four printer workspaces side by side. Drag tabs to swap panes or check available camera views together.
- **New Tab library** — Keep up to eleven [web shortcuts and desktop apps](#web-shortcuts) in the **+** menu.

| Two panes · Monitor both printers | Four panes · Monitor and prepare |
| :---: | :---: |
| <a href="images/orca-plus/split-view-two.png"><img src="images/orca-plus/split-view-two.png" width="365" alt="Bambu Lab H3C Device view beside the Snapmaker U1 dashboard"></a> | <a href="images/orca-plus/split-view-four.png"><img src="images/orca-plus/split-view-four.png" width="365" alt="Two printer dashboards on the left and their build plates on the right"></a> |

### Web shortcuts

The **+** tab comes with eight shortcuts. Choose **Edit List** to reorder them or add a website or desktop app.

| Where to find them | Links |
| --- | --- |
| **+ tab** · Models and design | [MakerWorld](https://makerworld.com/) · [Aimia](https://makerworld.com/de/makerlab/aimia/landingPage) · [Printables](https://www.printables.com/) · [Snapmaker Models](https://space.snapmaker.com/en/models?tab=featured) |
| **+ tab** · 3D tools | [Split3MF](https://split3mf.com/) · [Sloyd](https://www.sloyd.ai/) · [Tripo](https://studio.tripo3d.com/) · [iDither](https://idither.com/) |

| Open a printer or website with **+** | Browse MakerWorld in a tab |
| :---: | :---: |
| <a href="images/orca-plus/new-tab.png"><img src="images/orca-plus/new-tab.png" width="365" alt="New tab menu with printer profiles, eight web shortcuts and Edit List"></a> | <a href="images/orca-plus/makerworld-tab.png"><img src="images/orca-plus/makerworld-tab.png" width="365" alt="MakerWorld open beside the Bambu Lab H3C project tab"></a> |

### Extras and the model library

Open **Extras** in the top right to reach **Library**, **Project** and tools for the current printer. Choose **Library** to browse SVGs and models. The **Bamboo Network** entry shown here comes from the [optional plugin](#bambu-cloud-printing-requires-a-separate-plugin).

| Extras · Workspace tools | Library · SVGs and models |
| :---: | :---: |
| <a href="images/orca-plus/extras-menu.png"><img src="images/orca-plus/extras-menu.png" width="365" alt="Extras menu with Library, Project, Bambu printer tools and an optional plugin"></a> | <a href="images/orca-plus/svg-library.png"><img src="images/orca-plus/svg-library.png" width="365" alt="Floating library showing folders and a grid of SVG thumbnails beside the build plate"></a> |

### Workspace controls

- **Filament list** — Scroll by complete rows. With 11 or more filament slots, hover over the arrows above and below the list to move through it. Each slot has a three-dot menu.
- **Object menu** — Right-click a model and hover over the arrows to reach more actions. Long menus now take up less height.
- **Transform** — Move, rotate or scale with one tool. To create an independent copy in Prepare, hold **Alt** and drag the selected object. A single undo reverses both the copy and the move.
- **Toolbar and panels** — Customize the toolbar, pin menus and switch between global and object settings in the same panel.
- **Workspace preferences** — Set movement increments, rotation snapping, startup behavior, sound and asset folders. Tune thumbnail size and grid density. Tool sliders respond to the mouse wheel immediately. In the settings panel, hover over a slider for 750 ms before scrolling to change its value.

<p align="center">
  <a href="images/orca-plus/transform.png"><img src="images/orca-plus/transform.png" width="640" alt="Combined Transform tool with rotation rings, move arrows and square scale handles"></a><br>
  <em>Transform a model with the on-plate handles or enter exact values in the panel.</em>
</p>

## Modeling on the plate

### Creator

Draw a vase, shade or container by editing its side profile and cross-sections. Link the top and bottom or shape them independently.

- Start with a circle, polygon, wave, freehand curve, SVG or image. Adjust control points, symmetry, mesh resolution and subdivision with an independent undo history.
- Twist the body, hollow it, adjust walls and rims, or add soft and hard strips, Voronoi openings, low-poly faces and height maps.
- Paint color or masks directly on compatible lofts. Hold **Shift** to erase. Creator refines triangles along paint boundaries, including strokes across the seam.

<p align="center">
  <a href="images/orca-plus/creator-vase.png"><img src="images/orca-plus/creator-vase.png" width="640" alt="Creator vase with an editable profile and three width handles"></a><br>
  <em>Drag the profile points to change the neck, shoulder and base of the vase.</em>
</p>

### Cut, Split and connectors

- **Cut** adds rectangle, ellipse, hexagon, lasso and SVG outlines alongside plane and dovetail cuts. Draw from a camera view or a picked face. Lock the plane, inspect from another angle and choose Through All or Limited Depth.
- **Split** separates a model by color, drawn path or painted region. Use the surface shared by the new parts to position connectors.
- **Connectors** include plugs, threads on flat cuts, imported STL shapes and cut-surface connections. The available choices depend on the cut geometry.

| Cut · Ellipse | Split · Surface Path |
| :---: | :---: |
| <a href="images/orca-plus/cut.png"><img src="images/orca-plus/cut.png" width="365" alt="Cut modes and an elliptical outline through a painted cube"></a> | <a href="images/orca-plus/split-connectors.png"><img src="images/orca-plus/split-connectors.png" width="365" alt="Freehand path, connector settings and the two matching halves"></a> |

#### Draw a cut outline

Choose **Rectangle**, **Ellipse**, **Hexagon** or **Lasso** for a freehand outline. Select **View Based** to draw from the current camera angle or **Face Based** to start from a face. For a reusable shape, select **SVG** and choose a closed outline from the library. Adjust the handles, check the two colored regions and choose which pieces to keep.

| Shape cuts | SVG cut |
| :---: | :---: |
| <a href="images/orca-plus/cut-shapes.png"><img src="images/orca-plus/cut-shapes.png" width="365" alt="Rectangle cut on a cube with cyan outside and magenta inside regions"></a> | <a href="images/orca-plus/cut-svg.png"><img src="images/orca-plus/cut-svg.png" width="365" alt="Arrow-shaped cut on the front of a cube with SVG selected in the Cut menu"></a> |

| Hexagon | Lasso |
| :---: | :---: |
| <a href="images/orca-plus/cut-hexagon.png"><img src="images/orca-plus/cut-hexagon.png" width="365" alt="Hexagon. A locked hexagon cuts through the cube. Cyan and magenta show which pieces you can keep."></a> | <a href="images/orca-plus/cut-lasso.png"><img src="images/orca-plus/cut-lasso.png" width="365" alt="Lasso. Draw a freehand outline and drag the points to refine the curve."></a> |
| A locked hexagon cuts through the cube. Cyan and magenta show which pieces you can keep. | Draw a freehand outline and drag the points to refine the curve. |

<p align="center">
  <a href="images/orca-plus/cut-flat-pyramid.png"><img src="images/orca-plus/cut-flat-pyramid.png" width="680" alt="Flat Pyramid plug. Select Plug, Prism and Flat Pyramid. Adjust the depth and taper angle before confirming."></a><br>
  <em>Select Plug, Prism and Flat Pyramid. Adjust the depth and taper angle before confirming.</em>
</p>

| Thread setup | Threaded pair |
| :---: | :---: |
| <a href="images/orca-plus/cut-thread-preview.png"><img src="images/orca-plus/cut-thread-preview.png" width="365" alt="Thread setup. Place the threaded connector on a flat cut and set the pitch, diameter and clearance."></a> | <a href="images/orca-plus/cut-thread-result.png"><img src="images/orca-plus/cut-thread-result.png" width="365" alt="Threaded pair. The finished cut gives one half an external thread and the other a matching socket."></a> |
| Place the threaded connector on a flat cut and set the pitch, diameter and clearance. | The finished cut gives one half an external thread and the other a matching socket. |

In **Cut → Surface** and **Thin Walls** connectors, **Edge offset** adjusts a 1 mm rim. Negative values widen the connector and positive values narrow it. The rim must allow for the tolerance plus 0.05 mm.

#### Trace a split or paint an insert

In **Split → Surface Path**, click along the model to trace a boundary across faces. Click the first point to close the path. For a wrap, go once around the model in order. With connectors enabled, a negative **Edge offset** extends the taper toward the outer shell. If the taper cannot fit, move the offset closer to zero.

<p align="center">
  <a href="images/orca-plus/split-surface-path.png"><img src="images/orca-plus/split-surface-path.png" width="640" alt="Editable split path wrapping around a cube"></a>
</p>

In **Split → Paint On**, brush over the area you want as an insert. Hold **Shift** to erase. Keep both pieces and perform the cut. In the example, the circular insert is shown next to the recess it came from.

| Paint On | Painted insert |
| :---: | :---: |
| <a href="images/orca-plus/split-paint-on.png"><img src="images/orca-plus/split-paint-on.png" width="365" alt="Paint On brush settings for a circular insert on the top face"></a> | <a href="images/orca-plus/split-paint-result.png"><img src="images/orca-plus/split-paint-result.png" width="235" alt="Circular insert beside the blue cube and its matching recess"></a> |

### Split by Color

- **Split → By Color** — Leave **Detect protrusions** on to separate projecting parts at their rim and make shallow inserts for surface details. Click a region to override the choice. **Full cut** on a flat marking cuts through the body along the face normal.
- **Fit an insert** — Set **Inset depth** and **Inward taper**. Negative **Edge offset** expands the outline and positive values shrink it. **Tolerance** leaves space on each side and **Depth gap** adds room below the insert. For small details, start with zero offset. With a 1.81 mm offset and 0.13 mm tolerance on each side, a circular dot needs a diameter greater than 3.88 mm.
- **Auto Split** — Use Objects and keep both pieces. When some faces are unpainted, strokes in the base filament stay with the body. Check that neighboring outlines do not overlap after expansion.

### Breakaway

Print several parts in one vertical stack using the same material. Small dots connect the closed faces across a gap. The dots are extrusion paths generated during slicing. The project keeps the solid parts and the interface settings together.

| Where to find Breakaway | How to enable it |
| --- | --- |
| **Cut → Planar** | Start with a horizontal plane. Check **Breakaway** just below **Cut position → Z**, before **Add connectors**. Leave connector editing first. If the box is disabled, check for modifiers, connectors, part assignments or an existing Breakaway stack. |
| **Array → Grid** | Set **Layers** to at least 2. Each grid position gets its own stack. |
| **Array → Linear** | Set **Count** to at least 2. Breakaway aligns the copies along Z and ignores X and Y steps. |
| **Array → Radial** | Set **Z repeats** to at least 2. Each position around the circle gets its own stack. |

Helix does not offer Breakaway. Click either screenshot to enlarge it.

| Planar · Find the checkbox | Grid · Stack three copies |
| :---: | :---: |
| <a href="images/orca-plus/breakaway-planar.png"><img src="images/orca-plus/breakaway-planar.png" width="340" alt="Cut in Planar mode with the Breakaway checkbox below Cut position and above Add connectors"></a> | <a href="images/orca-plus/breakaway-array.png"><img src="images/orca-plus/breakaway-array.png" width="340" alt="Array in Grid mode with three layers and 12 contact points across each top surface"></a> |

Once you have sliced the part, use **View** to inspect the interface. If you open Cut again on the finished stack, the plane can sit inside the gap. Breakaway is disabled on an existing stack. Undo the cut or return to the original model to change it.

| View · Sliced contact layers | Planar · Existing gap |
| :---: | :---: |
| <a href="images/orca-plus/breakaway-sliced.png"><img src="images/orca-plus/breakaway-sliced.png" width="340" alt="Dots between two sliced parts"></a> | <a href="images/orca-plus/breakaway-gap.png"><img src="images/orca-plus/breakaway-gap.png" width="340" alt="Disabled Breakaway option with the plane at 13.70 mm inside an existing gap"></a> |

#### Try two contact layers

1. Start with a **20 mm cube** and a fixed **0.20 mm** layer height. For **Cut → Planar**, leave the plane horizontal at 10 mm. For **Array → Grid**, use one column, one row and two levels along Z.
2. Enable **Breakaway**. Set **Interface Height** to **0.40 mm** for two layers of contact points. Cut raises the upper half without resizing either half. Array adds the interface height to the part height at each step along Z.
3. Try **20** for **Dot Count** and **1.00 mm** for **Dot Diameter**. **Outer Wall Only** follows the perimeter. **Entire Top Surface** also places dots inside the overlapping area. The pink markers in Prepare show where the contacts will go.
4. Apply the operation, slice and step through the interface in **View**. For the cut cube, look at Z **10.20** and **10.40 mm**. The finished stack is **20.40 mm** tall. Save a **3MF** to keep the settings for another slice.

<p align="center">
  <a href="images/orca-plus/breakaway-cut.png"><img src="images/orca-plus/breakaway-cut.png" width="520" alt="Planar Cut with 20 pink contact points along the edge of a square face"></a><br>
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
| <a href="images/orca-plus/array.png"><img src="images/orca-plus/array.png" width="365" alt="Array of 100 cubes on the Snapmaker U1 plate"></a> | <a href="images/orca-plus/edge.png"><img src="images/orca-plus/edge.png" width="365" alt="Preview of three selected edges with a 1 mm chamfer"></a> |

| Fins · Breakaway supports | Thread · External thread |
| :---: | :---: |
| <a href="images/orca-plus/fins.png"><img src="images/orca-plus/fins.png" width="365" alt="Four yellow support fins beneath a tilted cube, with thickness, spacing and breakaway gap controls"></a> | <a href="images/orca-plus/thread.png"><img src="images/orca-plus/thread.png" width="365" alt="External thread preview on a 27 mm shaft with controls for pitch, depth and radial tolerance"></a> |

<p align="center">
  <a href="images/orca-plus/shell.png"><img src="images/orca-plus/shell.png" width="640" alt="Shell settings, a hollow cube, a Voronoi shell and two halves with a mating rim"></a><br>
  <em>Shell with a connector, a hollow interior and a Voronoi example.</em>
</p>

## Painting, stamps and masks

### Freehand brushes

Select **Circle** or **Sphere** and look at the bottom of the brush settings. In Texture, look directly below **Brush size**. Both checkboxes start off. Your choices apply across freehand tools until you close Orca+.

- **Stabilizer** filters small hand movements. Set **Strength** from 0 to 100%.
- **Stroke Smoothing** lets you pull the tip along a visible line. Set **Rope length** from 1 to 150 pixels. The tip waits until the line is taut.

Enable both to filter jitter while pulling the brush. Release the mouse when the **brush tip** reaches the end of your line. Turn both off for direct painting.

These controls work with Color Painting, Supports, Seam, Fuzzy Skin, Painted Modifier, Fine Layers, Texture and **Split → Paint On**. Stamps, triangle selection and fills keep their direct controls.

<p align="center">
  <a href="images/orca-plus/brush-stroke-smoothing.png"><img src="images/orca-plus/brush-stroke-smoothing.png" width="650" alt="Stroke Smoothing. The guide line connects the pointer and the brush tip. Adjust Rope length to smooth the stroke."></a><br>
  <em>The guide line connects the pointer and the brush tip. Adjust Rope length to smooth the stroke.</em>
</p>

### Color repair and masks

- **Color Painting → Repair borders** — Use Smooth Border to soften jagged edges or Edit Border to grow or shrink a color. Remove Islands clears small patches. Fill Enclosed Gaps closes holes. Merge Colors groups similar shades, and Snap to Geometry follows edges. Combine the checked operations in one undoable edit.
- **Painted Modifier** — Paint a region directly or load a saved mask. Use the resulting modifier to change local settings, such as Fine Layers, without drawing the selection again.
- **Paint bleed, Texture bleed and Cut bleed** — Save the selection with **SET**. Enable bleed in Color, Texture or **Split → Paint On**, choose a value from **−5% to +5%**, then click **LOAD**. Negative values shrink the selection, zero keeps its outline and positive values expand it. The saved mask stays unchanged. Paint starts at +2.5%. Texture and Cut start with bleed off.
- **Planar Fill** — A negative offset reaches into the model from the clicked plane. Positive values include surfaces on both sides within the selected distance.
- **Three reusable masks per project** — Paint a selection once, hover over a thumbnail and choose **Set**. Load it in a compatible tool such as Color, Fuzzy Skin, Painted Modifier, Texture or Split. Rename masks, preview their overlays or clear the active one without losing the saved selection.

<p align="center">
  <a href="images/orca-plus/paint-bleed.png"><img src="images/orca-plus/paint-bleed.png" width="640" alt="Paint bleed. The red edge shows how far paint extends beyond the original gray mask."></a><br>
  <em>The red edge shows how far paint extends beyond the original gray mask.</em>
</p>

### Stamps and texture

- **Stamp** — Place SVGs, images, text or generated patterns on a surface. Choose a system font, invert the stamp or repeat it in an array. In Color, use the multicolor mode to assign separate filaments to light and dark areas. Texture uses the stamp as relief.
- **Texture Displacement** — Adjust size, mapping, tiling and mirroring for the active layer. Load a saved mask to texture a grip while leaving a logo smooth. [Browse optional texture libraries](#recommended-texture-plugins).
- **Project storage** — Save the 3MF to retain masks and custom settings. Editing the mesh can change which saved selections still fit.

| Paint · Save the mask | Texture · Reuse the mask |
| :---: | :---: |
| <a href="images/orca-plus/paint-mask.png"><img src="images/orca-plus/paint-mask.png" width="365" alt="Three turquoise regions painted on a cube and saved in one mask slot"></a> | <a href="images/orca-plus/texture-mask.png"><img src="images/orca-plus/texture-mask.png" width="365" alt="Bark displacement applied to the same three regions"></a> |

| Stamp · Choose the source | Stamp · Place the design |
| :---: | :---: |
| <a href="images/orca-plus/stamp-modes.png"><img src="images/orca-plus/stamp-modes.png" width="365" alt="Stamp menu with SVG, images, text, surface structures and multicolor stamps"></a> | <a href="images/orca-plus/stamp-preview.png"><img src="images/orca-plus/stamp-preview.png" width="365" alt="SVG stamp preview next to the stamped design on the cube"></a> |

<p align="center">
  <a href="images/orca-plus/stamp-use-surface.png"><img src="images/orca-plus/stamp-use-surface.png" width="720" alt="Use Surface. Apply the artwork across the surface and inspect how the pattern meets at the corners."></a><br>
  <em>Apply the artwork across the surface and inspect how the pattern meets at the corners.</em>
</p>

| Wrap whole object | Box mapping |
| :---: | :---: |
| <a href="images/orca-plus/stamp-whole-object.png"><img src="images/orca-plus/stamp-whole-object.png" width="365" alt="Wrap whole object. Wrap the design around the body in a single pass."></a> | <a href="images/orca-plus/stamp-box-array.png"><img src="images/orca-plus/stamp-box-array.png" width="365" alt="Box mapping. Choose Box (all faces) and set Rows and Copies to repeat the stamp across all six faces."></a> |
| Wrap the design around the body in a single pass. | Choose Box (all faces) and set Rows and Copies to repeat the stamp across all six faces. |

<a name="surface--toolpath"></a>

## Surface

Open **Process → Global → Surface** for the three mask slots, **Fuzzy Skin** and **Live Slice 3D**. A green dot marks a tab with changes. Use the reset control next to a setting to restore its value. Resetting a mask selection keeps your saved masks.

<table>
<tr><th>Fuzzy Skin</th><th>Structure</th><th>Stitches</th><th>Toolpath</th></tr>
<tr><td width="25%" valign="top"><a href="images/orca-plus/surface-fuzzy-settings.png"><img src="images/orca-plus/surface-fuzzy-settings.png" width="158" alt="Fuzzy Skin. Choose the walls and generator in the Surface tab. The three mask slots sit above Fuzzy Skin."></a></td><td width="25%" valign="top"><a href="images/orca-plus/surface-structure-menu.png"><img src="images/orca-plus/surface-structure-menu.png" width="158" alt="Structure. Choose Stitches, Distortion or Swell under Non-Planar."></a></td><td width="25%" valign="top"><a href="images/orca-plus/surface-stitches-settings.png"><img src="images/orca-plus/surface-stitches-settings.png" width="158" alt="Stitches. Adjust depth, spacing and shape while watching the orange wall preview."></a></td><td width="25%" valign="top"><a href="images/orca-plus/toolpath-extras.png"><img src="images/orca-plus/toolpath-extras.png" width="158" alt="Toolpath. Scroll down to Extras and click Open next to a study."></a></td></tr>
</table>

### Toolpath Generator

In **Fuzzy Skin**, choose **Contour** to change the whole perimeter or **Painted only** to work on selected faces. A saved mask limits the effect to its selection. The generator appears under **G-code manipulation**.

1. Set **Fuzzy skin noise type** to **G-code manipulation**.
2. Select **Non-Planar** and choose **Stitches** under **Structure**.
3. Click the orange lines to open **Live Slice 3D**. Adjust **Depth** and **Spacing**, then compare the wall preview with the final slice.

| Fuzzy Skin · Choose G-code manipulation | Stitches · Preview the toolpath |
| :---: | :---: |
| <a href="images/orca-plus/fuzzy-skin-mode.png"><img src="images/orca-plus/fuzzy-skin-mode.png" width="365" alt="Fuzzy skin noise type menu with G-code manipulation highlighted below Ripple"></a> | <a href="images/orca-plus/stitches-preview.png"><img src="images/orca-plus/stitches-preview.png" width="365" alt="Live 3D preview of the repeating Stitches pattern with depth, spacing and Z-tilt controls"></a> |

- **Live Slice 3D** — Click the orange lines to inspect how a setting changes the walls. Rotate, pan and zoom around the model. The preview runs on a copy. Check infill, extrusion and plugin changes in the final slice.
- **Stitches** — Create repeating stitch patterns around the contour. Positive Z-tilt can move the nozzle up and down along eligible spiral turns.
- **Distortion** — Shift the path sideways in XY while keeping its original height.
- **Swell** — Build up wider and narrower sections along the wall. Eligible spiral turns can also vary in Z.
- **Blobs** — Arrange raised details in regular, staggered or varied rows. Eligible outer paths can add short extrusion pulses. A painted selection or mask keeps the outline effect and disables the extra flow.
- **Fuzzy top** — Add texture to exposed solid top fill. Intermediate points rise by up to 0.045 mm or 20% of the path height, whichever is smaller, then return to the nominal layer. Turn off ironing to compare finishes.

<a name="slicing"></a>

## Toolpath

### Vase and Extras

Open **Process → Global → Toolpath** to find **Vase** and **Extras**.

- **Spiral Vase** — For Z modulation, use relative extrusion with one object and one print region. Painting or loading a surface mask switches off the spiral Z effect. XY patterns can still follow the selected area.
- **Columns \*, Mesh \* and Lace \* — Coming soon**. Open a study to preview the geometry on the selected object. G-code generation is still in development. The starred **Coil \*** option under **Structure** also has no printable path yet.

<p align="center">
  <a href="images/orca-plus/toolpath-studies.png"><img src="images/orca-plus/toolpath-studies.png" width="790" alt="Columns, Mesh and Lace. The three windows preview the geometry. They do not export G-code."></a><br>
  <em>Open a study from Toolpath → Extras to compare the three shapes.</em>
</p>

<a href="images/orca-plus/slicing-extras.png"><img src="images/orca-plus/slicing-extras.png" width="166" align="right" alt="Process Extras showing Fine Layers, Wave overhangs, Conformal infill, SVG infill, Brick Layers and three previews"></a>

The screenshot shows the **Extras** settings in the Process panel. The **Extras** menu in the top toolbar opens workspace tools. If a project switch is missing, change the scope from **Objects** to **Global**.

### Fine Layers

Print a detailed outer skin while retaining thicker interior layers. On a **0.20 mm** layer, a **0.05 mm** fine height gives an eligible outer wall four passes. Each pass follows the shape at its own height. Interior walls, infill and supports keep the regular layer schedule.

1. Select the model in **Prepare** and open **Fine Layers**. Set **Fine layer height** to **0.05 mm** for this example.
2. Click **Apply suggestion** to replace the current selection with the suggested faces. Turn off **Heat map** to see your brush strokes. Paint with the left mouse button and erase with **Shift + left click**. Orca+ stores the local setting as a painted modifier.
3. Click **Make**, then **Slice**. In **View**, choose **Line Type** and find **Fine layer**. The green selection in Prepare corresponds to the cyan paths in this example.

<table>
<tr><td width="796">
  <table align="left"><tr><td align="center" width="426"><details><summary><picture><img src="images/orca-plus/fine-layers-paint.png" width="92%" alt="Green marks the selected area of the sphere in Prepare. Set Fine layer height to 0.05 mm for four outer-wall passes per 0.20 mm layer."></picture></summary><hr width="710"></details></td></tr></table>
  <table align="right"><tr><td width="328" height="246"><strong><a href="#fine-layers">Fine Layers painting</a></strong><br>Green marks the selected area of the sphere in Prepare. Set Fine layer height to 0.05 mm for four outer-wall passes per 0.20 mm layer.</td></tr></table>
</td></tr>
<tr><td width="796">
  <table align="left"><tr><td align="center" width="426"><details><summary><picture><img src="images/orca-plus/fine-layers-preview.png" width="100%" alt="Slice the plate and choose Line Type in View. The cyan Fine layer paths follow the dome. The orange outer wall below keeps the regular layer height."></picture></summary><hr width="710"></details></td></tr></table>
  <table align="right"><tr><td width="328" height="246"><strong><a href="#fine-layers">Fine layer height in View</a></strong><br>Slice the plate and choose Line Type in View. The cyan Fine layer paths follow the dome. The orange outer wall below keeps the regular layer height.</td></tr></table>
</td></tr>
<tr><td width="796">
  <table align="left"><tr><td align="center" width="426"><details><summary><picture><img src="images/orca-plus/fine-layers-lines.png" width="100%" alt="Close-up of two narrow bands in Line Type view. Cyan Fine layer paths follow the upper band. Orange outer walls surround red top surfaces below."></picture></summary><hr width="710"></details></td></tr></table>
  <table align="right"><tr><td width="328" height="180"><strong><a href="#fine-layers">Fine layer paths up close</a></strong><br>In <strong>Line Type</strong>, toggle the eye next to <strong>Fine layer</strong> to hide or show the cyan paths. The outline can look the same. Switch to <strong>Layer Height</strong> to compare the height of each pass.</td></tr></table>
</td></tr>
</table>

- Apply it globally, per object, per part, through a modifier or with **Fine Layers** painting. Suggest faces by slope or outward-facing walls.
- Tune the minimum step, flow, wall overlap, scarf joints, pass chaining, helical passes, travel, speed and acceleration. Set the fine height to zero to switch it off.

### Brick Layers and Wave Overhangs

#### Brick Layers

Enable **Brick Layers** in **Extras** to shift eligible inner walls by half a layer. Orca+ compensates extrusion at the start and end of a run.

Try a straight-sided, two-wall shape without holes. Use a layer height of at least **0.16 mm**, print the inner wall first and turn off Fine Layers, Spiral Vase and Fuzzy Skin. Compare consecutive layers in **View**. Search the exported G-code for `PLUS Brick Layers` to locate the affected paths.

#### Wave Overhangs

1. Choose a bridge with a clear span between two supports. A sloping wall by itself may show no change.
2. Under **Extras**, turn on **Wave Overhangs** and slice the plate.
3. In **View**, isolate the first external bridge layer and inspect it from below. Wave paths start where the previous layer provides support. Ordinary bridge lines cover the remaining areas. Compare with a slice made with the setting off.

### Custom sparse infill

Choose **Conformal Infill** or **SVG Infill** in **Extras**, one at a time. Both affect internal sparse fill. Solid top and bottom skins keep their usual paths.

#### Conformal Infill

**Conformal Infill** fits radial zigzags to the shape of each suitable XY cross-section. It can fill the center with straight lines. Try a cylinder at 15% density and inspect a middle layer.

#### SVG Infill

**SVG Infill** turns your own line drawing into a repeating extrusion pattern. Orca+ scales the tile for the chosen density, clips it around holes and merges shared borders. The 3MF stores the paths so you can reopen it without the original SVG.

Enable **SVG Infill** and choose a drawing with line paths inside the SVG page. The lines define extrusion centerlines. Inspect a middle layer in **View** to check repeats and intersections.

<br clear="all">

## Printers and monitoring

<p align="center">
  <a href="images/orca-plus/filament-menu.png"><img src="images/orca-plus/filament-menu.png" width="640" alt="H3C filament dropdown with two columns of color swatches, material presets and flushing controls"></a><br>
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
  <a href="images/orca-plus/h3c-nozzle-settings.png"><img src="images/orca-plus/h3c-nozzle-settings.png" width="800" alt="Bambu Lab H3C Nozzle Settings with slot 6 selected in the nine-slot hotend rack"></a><br>
  <em>Select a slot to edit its nozzle. Here, slot 6 uses a 0.4 mm Standard nozzle and slot 8 uses TPU285.</em>
</p>

<p align="center">
  <a href="images/orca-plus/h3c-device.png"><img src="images/orca-plus/h3c-device.png" width="800" alt="Bambu Lab H3C Status with the camera feed, hotend rack controls and nine filament positions"></a><br>
  <em>In <strong>Device</strong>, the hotend rack controls sit below the bed controls. The <strong>Filament</strong> tab shows which positions are empty.</em>
</p>

### Snapmaker U1

- **Connect** — Select the U1 preset in the printer tab, then open **Device → IP settings** or click the wireless icon in **Prepare → Printer**. Enter the local address, click **Test** and confirm with **OK**. You can save the address while the printer is offline.
- **System presets on Windows** — Orca+ stores the connection for the selected preset in Windows Credential Manager. The 0.4 mm and 0.6 mm presets have separate addresses. You can switch presets or restart Orca+ without creating a user copy. To remove the connection, clear the address and click **OK**.
- **User presets** — Each uses its own saved connection. If you already have a user copy, enter the address once on the system preset to use it there too. Device, filament sync and Print use the printer selected in the current tab. An unconfigured preset stays offline.
- **Camera preview** — Hover over the U1 printer tab to see its camera. Hover over the **Camera View** icon beside Split View to check the available cameras together. If the camera is playing in Device, the preview uses that feed.
- **Monitor** — Switch between **SnOrca** and **Mainsail (IP)**. The compact Control panel leaves room for four larger toolhead images. Use **Play** to start the camera. The task panel shows the preview on the left and the U1 on the right, with elapsed time and percentage below the progress bar. Completed and cancelled jobs keep their thumbnail when available. Hover over a toolhead to see filament, color, nozzle diameter and temperatures.
- **Sync** — Open **Filament → Sync** to read the spools from the U1 in the active tab. If T2 is empty, you still see four toolheads, but the filament list contains only T1, T3 and T4. A yellow check in the upper corner marks a synced filament. You can still change individual colors directly.
- **Mapping** — Choose a loaded toolhead for each project color and compare the original model with the preview. Colors assigned to the same head merge. Leave **Add unused loaded toolheads** checked to include every loaded spool.
- **Overwriting** — Replace the palette in toolhead order, skipping empty heads. Extra project colors use the first loaded head. Check the preview and click **Synchronize now**, then slice the plate again. **Cancel** leaves the palette and paint unchanged.
- **Review a slice** — After **Slice** or **Reslice**, click the green **Print** button to open **Print Preprocessing** for the current plate. If the selected preset has no connection, close the dialog and open **Device → IP settings**. You can reopen **Print** without restarting Orca+.
- **Send** — Choose a color above the four toolheads, then select the head that should print it, even for a single-color job. Check the duration and filament weight. Selecting an occupied head swaps the assignments. Set flow calibration, time-lapse or auto leveling as needed. Only **Start Print** sends the job to a connected, ready printer. If the printer, connection or plate changes during review, reopen **Print** and check the new destination.
- **After sending** — **Switch to Device after sending** is on by default. The dashboard opens after a successful transfer if the same printer is still selected.

<p align="center">
  <a href="images/orca-plus/snapmaker-u1.png"><img src="images/orca-plus/snapmaker-u1.png" width="640" alt="Snapmaker U1 build plate and four toolhead cards with T1 selected"></a><br>
  <em>Check all four toolheads in the Snapmaker U1 printer tab.</em>
</p>

<p align="center">
  <a href="images/orca-plus/snapmaker-u1-device.png"><img src="images/orca-plus/snapmaker-u1-device.png" width="800" alt="SnOrca dashboard with the U1 offline, motion controls, camera panel and four toolheads"></a><br>
  <em>I deliberately left the U1 disconnected so you can see the red <strong>Connect U1 through IP first</strong> message at the top right. Click <strong>IP settings</strong> beside it to enter the printer’s IP address.</em>
</p>

<p align="center">
  <a href="images/orca-plus/snapmaker-u1-filament-mapping.png"><img src="images/orca-plus/snapmaker-u1-filament-mapping.png" width="485" alt="U1 filament mapping with T2 empty and project colors 3 and 4 assigned to T4"></a><br>
  <em>T2 is empty. Assigning gray and red to T4 merges both colors into the gray filament loaded there.</em>
</p>

<p align="center">
  <a href="images/orca-plus/snapmaker-u1-print.png"><img src="images/orca-plus/snapmaker-u1-print.png" width="540" alt="U1 Print Preprocessing with the first PLA color assigned to toolhead 1 and Start Print disabled while offline"></a><br>
  <em>This single-color job uses T1. The U1 is offline, so <strong>Start Print</strong> stays disabled.</em>
</p>

### Windows notifications

Open **Preferences → Orca PLUS → Printer & camera**. Choose a preset and click **Test success** or **Test error**. You can test both without starting a print or connecting the camera. If the monitor does not respond, a local test alert appears after about 1.5 seconds. MP3 playback needs the monitor.

Choose sounds for completion and errors. A green check marks a finished job. A red X marks a failure or cancellation, with the printer’s explanation when available. The monitor tracks active jobs to avoid repeating an old alert when you switch tabs or restart.

## Plugins and AI

### Gridfinity as a plugin example

I used Gridfinity to build and test the path from a Python plugin to a tool on the plate. You can try it without writing any code. Enable **Gridfinity** in **Plugins**, open the **Plugin** tool, choose a preset, check the dimensions and press **Make**.

<p align="center">
  <a href="images/orca-plus/gridfinity.png"><img src="images/orca-plus/gridfinity.png" width="640" alt="Gridfinity Divided preset with four pockets in a 2 × 2 bin on the plate"></a><br>
  <em>The Divided preset makes a 2 × 2 bin with four pockets. At four units high, the preview measures 83.5 × 83.5 × 28 mm.</em>
</p>

For a starting point for your own plugin, [follow the Python implementation](../source/resources/orca_plus/examples/orca_gridfinity_plugin_any.py#L439-L468).

1. `register_capabilities()` requests tool access and registers the script.
2. `get_default_config()` supplies the starting values for the settings panel.
3. `execute()` reads the settings. The built-in generator calls `object_add_mesh` to place the result on the plate.

The [illustrated Gridfinity panel](../source/src/slic3r/GUI/PlusGridfinityPage.ipp) is part of Orca+. The [developer guide](OrcaPlus-Developers.md) covers the plugin interface.

### Other extensions

<p align="center">
  <a href="images/orca-plus/plugin-manager.png"><img src="images/orca-plus/plugin-manager.png" width="490" alt="Plugin manager. Gridfinity is the only bundled plugin. The other entries show an example setup."></a><br>
  <em>Gridfinity is the only bundled plugin. The other entries show an example setup.</em>
</p>

- **Texture libraries** — Install the [four recommended texture plugins](#recommended-texture-plugins) separately from OrcaCloud.
- **Plugin manager** — Choose **Install plugin** to browse OrcaCloud or **Install local plugin** to select a Python file or wheel.
- **Plugin extensions** — Add toolbar tools, settings pages for printers, filaments and processes, and custom theme colors through the existing OrcaSlicer plugin system.
- **Assistant sidebar** — Connect configured Codex, Claude Code or OpenCode clients. MCP can open supported tools and adjust Creator dimensions, wall thickness and twist. Chat mode supports Gemini or a local Ollama model.
- **Report Bug** — Click the blue bug icon next to Minimize to prepare a report, search for duplicates, export Markdown or draft a GitHub issue. Review screenshots and logs before sharing. The composer needs Python 3.11+ with Tcl/Tk. In the **Troubleshoot Center**, look for the blue **Report Bug** button with a white bug. It turns red on hover. The window opens at the right below the toolbar.

<p align="center">
  <a href="images/orca-plus/assistant-sidebar.png"><img src="images/orca-plus/assistant-sidebar.png" width="640" alt="Orca+ assistant sidebar with Gemini Login, Open MCP Settings and example prompts beside a Snapmaker U1 plate"></a><br>
  <em>Use Gemini for browser chat or open MCP Settings to connect a client that can work on the plate.</em>
</p>

## Technical references

[Workspace and tools](OrcaPlus-UI.md) · [Slicing and devices](OrcaPlus-Changes.md) · [Fine Layers design](../source/docs/HLSD/fine-layers.md) · [Source credits](OrcaPlus-Credits.md)
