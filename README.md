
# OrcaPlus

**[Download Orca+ for Windows x64](https://github.com/drc85/OrcaPlus/releases/latest)** · [Features](#feature-overview) · [Guide](docs/OrcaPlus-Guide.md) · [1.0.6 ALPHA changelog](CHANGELOG.md) · [Credits](#credits-and-license) · [Report a bug](https://github.com/drc85/OrcaPlus/issues)

Orca+ is an independent [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) fork. Model parts on the plate, paint and texture selected surfaces, shape toolpaths and monitor up to four printer workspaces.

**New in 1.0.6 ALPHA · Snapmaker U1** — With help from Codex, I added the option to save an IP address directly on a U1 system preset. Select the preset, open **Device → IP settings**, enter the address and click **OK**. Windows saves the connection locally, so you no longer need a user preset just to enter an IP. [See the U1 setup guide](docs/OrcaPlus-Guide.md#snapmaker-u1).

<a name="plugin-tips"></a><a name="bambu-cloud-printing-requires-a-separate-plugin"></a><a name="recommended-texture-plugins"></a>

> [!TIP]
> <img src="docs/images/orca-plus/plugin-tips.svg" width="610" alt="Bambu Cloud. Subscribe to Persano’s Bamboo Network Plugin on OrcaCloud. Select Plugins → Refresh, enable the plugin and restart Orca+. Sign in under Bamboo Network. Local U1 printing works without it. Texture Displacement. The tool is built in. Four optional libraries add up to 199 textures. Gridfinity. Enable Gridfinity in Plugins. Open Prepare → Plugin to choose from five bin and baseplate presets.">
>
> [Persano’s Bamboo Network Plugin](https://cloud.orcaslicer.com/app/plugins/shared-plugins/5d35283e-0378-474d-8d3a-6d8f718fddeb) · [Texture libraries](docs/OrcaPlus-Guide.md#recommended-texture-plugins) · [Gridfinity presets](docs/OrcaPlus-Guide.md#gridfinity-as-a-plugin-example)
>
> [BumpMesh](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) · [Hard Surface](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) · [Nature & Organics](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) · [Textiles & Materials](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5)




> [!WARNING]
> <table align="right"><tr><td width="124"><details><summary><picture><img src="docs/images/orca-plus/slicing-extras.png" width="100%" alt="Process Extras showing Fine Layers, Wave overhangs, Conformal infill, SVG infill, Brick Layers and three previews"></picture></summary><hr width="293"></details></td></tr></table>
>
> **Orca+ 1.0.6 ALPHA** is based on an OrcaSlicer nightly. So far, I've tested Orca+ only on Windows 11 with the Bambu Lab H3C and Snapmaker U1. These tests cover most modeling tools.
>
> I plan to move to BETA with Orca+ 2.0 and ship the first stable version with Orca+ 3.0.
>
> <img src="docs/images/orca-plus/process-caution.svg" width="544" alt="Use the new Process settings with caution. They are implemented and expected to work, but some have yet to be tested on a physical printer. Check the final toolpaths and supervise a small test print.">
>
> In **1.0.6**, open **Process → Global → Toolpath** and scroll down to **Extras**. Click the screenshot to enlarge it. Click again to shrink it.
>
> <br clear="right">



## Feature overview

[New Tools](#new-tools) · [New Features](#new-features) · [New Process Settings](#new-process-settings) · [New UI](#new-ui)


Select a tool name for instructions. Click a screenshot to expand it below its description. Click it again to shrink it.

<table>
<thead><tr><th width="459">Screenshots</th><th width="361">Tools and features</th></tr></thead>
<tbody>
<tr><th colspan="2" align="left"><a name="new-tools"></a><strong>🛠️ New Tools</strong> &nbsp;·&nbsp; <strong>Prepare</strong> &nbsp; · &nbsp; <a href="docs/OrcaPlus-Guide.md#modeling-on-the-plate">Modeling</a> · <a href="docs/OrcaPlus-Guide.md#painting-stamps-and-masks">Painting</a></th></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#creator">Creator</a></strong><br>Custom Vases with lofts, editable profiles, twist, hollow walls, rims and Voronoi openings</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/creator-vase.png" width="100%" alt="Creator vase with an editable profile and three width handles"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#workspace-controls">Transform</a></strong><br>Move, rotate and scale together · Alt-drag for an independent copy</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/transform.png" width="100%" alt="Transform gizmo on a painted cube with Move, Rotate and Scale controls"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#more-modeling-tools">Array</a></strong><br>2–400 linked instances · Grid, linear, radial, helix and Z stacks</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/array.png" width="100%" alt="Array of 100 cubes on the Snapmaker U1 plate"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#more-modeling-tools">Shell</a></strong><br>Hollow bodies, mating rims, Voronoi shells and internal lattices</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/shell.png" width="100%" alt="Shell settings, a hollow cube, a Voronoi shell and two halves with a mating rim"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#more-modeling-tools">Fins</a></strong><br>Continuous or segmented supports · Adjustable gap, thickness and spacing</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/fins.png" width="100%" alt="Four yellow support fins beneath a tilted cube, with thickness, spacing and breakaway gap controls"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#more-modeling-tools">Edge</a></strong><br>Fillets and chamfers on compatible right-angle edges</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/edge.png" width="100%" alt="Preview of three selected edges with a 1 mm chamfer"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#more-modeling-tools">Thread</a></strong><br>Internal and external threads · Matched shaft and hole pairs</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/thread.png" width="100%" alt="External thread preview on a 27 mm shaft with controls for pitch, depth and radial tolerance"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Cut</a></strong><br>Plane, dovetail, rectangle, ellipse, hexagon, lasso and SVG · Limited depth or through cuts</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/cut.png" width="100%" alt="Cut modes and an elliptical outline through a painted cube"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Shape cuts</a></strong> · Cut<br>Draw a rectangle, ellipse, hexagon or freehand lasso. Adjust the outline from the current view or a selected face.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/cut-shapes.png" width="100%" alt="Rectangle cut on a cube with cyan outside and magenta inside regions"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr>
  <td width="50%" valign="top"><strong>Hexagon</strong><br><a href="docs/images/orca-plus/cut-hexagon.png"><img src="docs/images/orca-plus/cut-hexagon.png" width="100%" alt="Hexagon. A locked hexagon cuts through the cube. Cyan and magenta show which pieces you can keep."></a><br>A locked hexagon cuts through the cube. Cyan and magenta show which pieces you can keep.</td>
  <td width="50%" valign="top"><strong>Lasso</strong><br><a href="docs/images/orca-plus/cut-lasso.png"><img src="docs/images/orca-plus/cut-lasso.png" width="100%" alt="Lasso. Draw a freehand outline and drag the points to refine the curve."></a><br>Draw a freehand outline and drag the points to refine the curve.</td>
</tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">SVG cut</a></strong> · Cut → SVG<br>Choose a closed outline from the SVG Library, then position, scale and rotate it on the model.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/cut-svg.png" width="100%" alt="Arrow-shaped cut on the front of a cube with SVG selected in the Cut menu"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Split</a></strong><br>Separate parts by surface path, color or painted selection</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/split-connectors.png" width="100%" alt="Freehand path, connector settings and the two matching halves"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Surface Path</a></strong> · Split → Surface Path<br>Click points on the model to trace the split across faces. Click the first point to close the path.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/split-surface-path.png" width="100%" alt="Editable split path wrapping around a cube"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Paint On</a></strong> · Split → Paint On<br>Paint the area to remove as an insert. Hold Shift to erase. Stabilizer and Stroke Smoothing work together or separately.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/split-paint-on.png" width="100%" alt="Paint On brush settings for a circular insert on the top face"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="388"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Painted insert</a></strong> · Split → Paint On<br>Keep both pieces to get a separate insert and a matching recess in the original body.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/split-paint-result.png" width="100%" alt="Circular insert beside the blue cube and its matching recess"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Connectors</a></strong> · Cut / Split<br>Plugs, flat-cut threads, custom STLs and shared-surface connectors</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#cut-split-and-connectors">Flat Pyramid plug</a></strong><br>Select Plug, Prism and Flat Pyramid. Adjust the depth and taper angle before confirming.</td></tr></table>
  <table align="left"><tr><td width="445"><a href="docs/images/orca-plus/cut-flat-pyramid.png"><img src="docs/images/orca-plus/cut-flat-pyramid.png" width="100%" alt="Flat Pyramid plug. Select Plug, Prism and Flat Pyramid. Adjust the depth and taper angle before confirming."></a></td></tr></table>
</td></tr>
<tr>
  <td width="50%" valign="top"><strong>Thread setup</strong><br><a href="docs/images/orca-plus/cut-thread-preview.png"><img src="docs/images/orca-plus/cut-thread-preview.png" width="100%" alt="Thread setup. Place the threaded connector on a flat cut and set the pitch, diameter and clearance."></a><br>Place the threaded connector on a flat cut and set the pitch, diameter and clearance.</td>
  <td width="50%" valign="top"><strong>Threaded pair</strong><br><a href="docs/images/orca-plus/cut-thread-result.png"><img src="docs/images/orca-plus/cut-thread-result.png" width="100%" alt="Threaded pair. The finished cut gives one half an external thread and the other a matching socket."></a><br>The finished cut gives one half an external thread and the other a matching socket.</td>
</tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#stamps-and-texture">Stamp</a></strong> · Painting → Stamp<br>Place an SVG, image, text or pattern on the model. Preview the design and repeat it in an array.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/stamp-preview.png" width="100%" alt="SVG stamp preview next to the stamped design on the cube"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#stamps-and-texture">Stamp modes</a></strong> · Color / Texture → Stamp<br>Assign two filaments to light and dark areas or use the stamp to create surface relief.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/stamp-modes.png" width="100%" alt="Stamp menu with SVG, images, text, surface structures and multicolor stamps"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr>
  <td colspan="2" valign="top"><strong>Use Surface</strong><br><a href="docs/images/orca-plus/stamp-use-surface.png"><img src="docs/images/orca-plus/stamp-use-surface.png" width="100%" alt="Use Surface. Apply the artwork across the surface and inspect how the pattern meets at the corners."></a><br>Apply the artwork across the surface and inspect how the pattern meets at the corners.</td>
</tr>
<tr>
  <td width="50%" valign="top"><strong>Wrap whole object</strong><br><a href="docs/images/orca-plus/stamp-whole-object.png"><img src="docs/images/orca-plus/stamp-whole-object.png" width="100%" alt="Wrap whole object. Wrap the design around the body in a single pass."></a><br>Wrap the design around the body in a single pass.</td>
  <td width="50%" valign="top"><strong>Box mapping</strong><br><a href="docs/images/orca-plus/stamp-box-array.png"><img src="docs/images/orca-plus/stamp-box-array.png" width="100%" alt="Box mapping. Choose Box (all faces) and set Rows and Copies to repeat the stamp across all six faces."></a><br>Choose Box (all faces) and set Rows and Copies to repeat the stamp across all six faces.</td>
</tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#stamps-and-texture">Texture Displacement</a></strong> · Texture<br>Height maps, tiling, mirroring, masks and texture baking</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/texture-mask.png" width="100%" alt="Bark displacement applied to the same three regions"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#color-repair-and-masks">Painted Modifier</a></strong> · Modifier<br>Local process changes on painted or masked areas</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#gridfinity-as-a-plugin-example">Gridfinity</a></strong> · Plugin → Gridfinity<br>Choose Bin, Divided, Pockets, Solid or Plate. Check the dimensions in the live preview before selecting Make.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/gridfinity.png" width="100%" alt="Gridfinity Divided preset with four pockets in a 2 × 2 bin on the plate"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#plugins-and-ai">AI Assistant &amp; MCP</a></strong> · Orca PLUS AI → Open MCP Settings<br>Chat with Gemini or Ollama. Connect Codex, Claude Code or OpenCode through MCP to work on the plate.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/assistant-sidebar.png" width="100%" alt="Orca+ assistant sidebar with Gemini Login, Open MCP Settings and example prompts beside a Snapmaker U1 plate"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><th colspan="2" align="left"><a name="new-features"></a><strong>✨ New Features</strong> &nbsp;·&nbsp; <strong>Projects and devices</strong> &nbsp; · &nbsp; <a href="docs/OrcaPlus-Guide.md#printers-and-monitoring">Printers</a> · <a href="docs/OrcaPlus-Guide.md#plugins-and-ai">Plugins and AI</a></th></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#breakaway">Breakaway</a></strong> · Planar Cut / Z Array<br>Sliced contact dots between stacked parts · Height, count, diameter and placement</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/breakaway-cut.png" width="100%" alt="Planar Cut with 20 pink contact points along the edge of a square face"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#split-by-color">Auto Split by Color</a></strong> · Split → By Color<br>Protrusion detection, surface inserts and full cuts · Signed offset, taper, depth and clearance</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#freehand-brushes">Stabilizer</a></strong> · Circle / Sphere<br>Adjustable jitter filtering across freehand tools</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#freehand-brushes">Stroke Smoothing</a></strong> · Circle / Sphere<br>Adjustable rope length · Works alone or with Stabilizer</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#color-repair-and-masks">Repair borders</a></strong> · Color Painting<br>Smooth or edit borders, remove islands, fill gaps, merge colors and snap to geometry</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#color-repair-and-masks">Shared masks</a></strong> · Set / Load<br>Three named selections saved in the 3MF and reusable across tools</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/paint-mask.png" width="100%" alt="Three turquoise regions painted on a cube and saved in one mask slot"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#color-repair-and-masks">Paint and texture bleed</a></strong> · Color / Texture<br>Independent edge extensions that preserve the stored mask</td></tr>
<tr>
  <td width="50%" valign="top"><strong>Paint bleed</strong><br><a href="docs/images/orca-plus/paint-bleed.png"><img src="docs/images/orca-plus/paint-bleed.png" width="100%" alt="Paint bleed. The red edge shows how far paint extends beyond the original gray mask."></a><br>The red edge shows how far paint extends beyond the original gray mask.</td>
  <td width="50%" valign="top"><strong>Stroke Smoothing</strong><br><a href="docs/images/orca-plus/brush-stroke-smoothing.png"><img src="docs/images/orca-plus/brush-stroke-smoothing.png" width="100%" alt="Stroke Smoothing. The guide line connects the pointer and the brush tip. Adjust Rope length to smooth the stroke."></a><br>The guide line connects the pointer and the brush tip. Adjust Rope length to smooth the stroke.</td>
</tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#snapmaker-u1">Snapmaker U1 toolheads</a></strong> · Prepare → Printer<br>Check nozzle size and type for T1 through T4. Select a toolhead to review its settings.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/snapmaker-u1.png" width="100%" alt="Snapmaker U1 build plate and four toolhead cards with T1 selected"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#snapmaker-u1">U1 dashboard</a></strong> · Device → SnOrca<br>I left the U1 disconnected on purpose to show the red <strong>Connect U1 through IP first</strong> prompt. Click <strong>IP settings</strong> next to it to enter the printer’s IP address.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/snapmaker-u1-device.png" width="100%" alt="SnOrca dashboard with the U1 offline, motion controls, camera panel and four toolheads"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#snapmaker-u1">U1 filament sync</a></strong> · Filament → Sync<br>Choose <strong>Mapping</strong> to assign project colors to loaded toolheads. In this example, T2 is empty and colors 3 and 4 share T4. Compare the previews before clicking <strong>Synchronize now</strong>.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/snapmaker-u1-filament-mapping.png" width="100%" alt="U1 filament mapping with T2 empty and project colors 3 and 4 assigned to T4"></picture></summary><hr width="614"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="410"><strong><a href="docs/OrcaPlus-Guide.md#snapmaker-u1">U1 print setup</a></strong> · Print Preprocessing<br>After slicing or reslicing, click <strong>Print</strong> to review the current plate. Assign each color to a toolhead and choose calibration, time-lapse and leveling options. <strong>Start Print</strong> is disabled here because the U1 is offline.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/snapmaker-u1-print.png" width="100%" alt="U1 Print Preprocessing with the first PLA color assigned to toolhead 1 and Start Print disabled while offline"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c">Bambu nozzle editor</a></strong> · Printer → Nozzle Settings<br>Set diameter and flow type, mark empty slots or sync the rack. The H3C has nine slots and the P3C has seven.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/h3c-nozzle-settings.png" width="100%" alt="Bambu Lab H3C Nozzle Settings with slot 6 selected in the nine-slot hotend rack"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c">Bambu Device</a></strong> · Device → Status<br>Monitor the camera, move the hotend rack and check filament assignments. Configure an external AMS where supported.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/h3c-device.png" width="100%" alt="Bambu Lab H3C Status with the camera feed, hotend rack controls and nine filament positions"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c">AMS sync</a></strong> · Filament → Sync<br>Before-and-after color previews, unused spools and identical-color merging</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#windows-notifications">Windows notifications</a></strong> · Orca PLUS → Workspace<br>Taskbar progress, completion sounds, cancellation and error details</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#other-extensions">Plugin manager</a></strong><br>Gridfinity is the only bundled plugin. The other entries show an example setup.</td></tr></table>
  <table align="left"><tr><td width="445"><a href="docs/images/orca-plus/plugin-manager.png"><img src="docs/images/orca-plus/plugin-manager.png" width="100%" alt="Plugin manager. Gridfinity is the only bundled plugin. The other entries show an example setup."></a></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#other-extensions">Report Bug</a></strong> · Title bar<br>Click the blue bug icon beside Minimize to search for duplicates, export Markdown or draft a GitHub issue.</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#portable-updates">Portable updates</a></strong> · Orca PLUS → Workspace<br>Startup checks, automatic or confirmed updates and manual checks</td></tr>
<tr><th colspan="2" align="left"><a name="new-process-settings"></a><strong>⚙️ New Process Settings</strong> &nbsp;·&nbsp; <strong>Process → Surface / Toolpath</strong> &nbsp; · &nbsp; <a href="docs/OrcaPlus-Guide.md#toolpath-generator">Toolpath Generator</a> · <a href="docs/OrcaPlus-Guide.md#vase-and-extras">Vase and Extras</a></th></tr>
<tr><td colspan="2">
<table>
<tr><th>Fuzzy Skin</th><th>Structure</th><th>Stitches</th><th>Toolpath</th></tr>
<tr><td width="25%" valign="top"><a href="docs/images/orca-plus/surface-fuzzy-settings.png"><img src="docs/images/orca-plus/surface-fuzzy-settings.png" width="100%" alt="Fuzzy Skin. Choose the walls and generator in the Surface tab. The three mask slots sit above Fuzzy Skin."></a></td><td width="25%" valign="top"><a href="docs/images/orca-plus/surface-structure-menu.png"><img src="docs/images/orca-plus/surface-structure-menu.png" width="100%" alt="Structure. Choose Stitches, Distortion or Swell under Non-Planar."></a></td><td width="25%" valign="top"><a href="docs/images/orca-plus/surface-stitches-settings.png"><img src="docs/images/orca-plus/surface-stitches-settings.png" width="100%" alt="Stitches. Adjust depth, spacing and shape while watching the orange wall preview."></a></td><td width="25%" valign="top"><a href="docs/images/orca-plus/toolpath-extras.png"><img src="docs/images/orca-plus/toolpath-extras.png" width="100%" alt="Toolpath. Scroll down to Extras and click Open next to a study."></a></td></tr>
</table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#toolpath-generator">Toolpath Generator</a></strong> · Fuzzy Skin → G-code manipulation<br>Shape the whole contour or just painted areas with Non-Planar patterns and Blobs</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/fuzzy-skin-mode.png" width="100%" alt="Fuzzy skin noise type menu with G-code manipulation highlighted below Ripple"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#toolpath-generator">Stitches</a></strong> · Non-Planar → Structure<br>Repeating stitches with adjustable depth, spacing and optional spiral Z-tilt</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/stitches-preview.png" width="100%" alt="Live 3D preview of the repeating Stitches pattern with depth, spacing and Z-tilt controls"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#toolpath-generator">Distortion</a></strong> · Non-Planar → Structure<br>Sideways XY displacement at the original layer height</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#toolpath-generator">Swell</a></strong> · Non-Planar → Structure<br>Alternating wide and narrow sections with optional spiral Z variation</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#toolpath-generator">Blobs</a></strong> · G-code manipulation → Blobs<br>Regular, staggered or varied rows with optional extrusion pulses</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#toolpath-generator">Live Slice 3D</a></strong> · Orange preview lines<br>Interactive wall preview while adjusting the pattern</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#toolpath-generator">Fuzzy top</a></strong> · Fuzzy Skin<br>Small Z variations on exposed solid top fill</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#vase-and-extras">Spiral Vase</a></strong> · Vase<br>Z modulation for eligible single-region Stitches and Swell paths</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#fine-layers">Fine Layers</a></strong> · Extras → Fine layer height<br>Extra outer-wall passes while inner walls and infill keep the normal layer height</td></tr></table>
  <table align="left"><tr><td width="176"><details><summary><picture><img src="docs/images/orca-plus/slicing-extras.png" width="100%" alt="Process Extras showing Fine Layers, Wave overhangs, Conformal infill, SVG infill, Brick Layers and three previews"></picture></summary><hr width="293"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#fine-layers">Fine Layers painting</a></strong> · Prepare → Fine Layers<br>Local detail by brush, slope suggestions or painted modifier</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#wave-overhangs">Wave Overhangs</a></strong> · Extras<br>Wave paths across external bridges using support from the layer below</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#brick-layers">Brick Layers</a></strong> · Extras<br>Eligible inner walls staggered vertically by half a layer</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#conformal-infill">Conformal Infill</a></strong> · Extras<br>Radial zigzags fitted to the XY cross-section of each layer</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#svg-infill">SVG Infill</a></strong> · Extras<br>Custom repeating SVG paths clipped to sparse infill and saved with the 3MF</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#vase-and-extras">Columns, Mesh and Lace</a></strong> · Extras → Open<br><strong>Preview only</strong> · Three geometry studies without printable G-code<br><a href="docs/images/orca-plus/toolpath-studies.png"><img src="docs/images/orca-plus/toolpath-studies.png" width="100%" alt="Columns, Mesh and Lace. The three windows preview the geometry. They do not export G-code."></a></td></tr>
<tr><th colspan="2" align="left"><a name="new-ui"></a><strong>🎨 New UI</strong> &nbsp;·&nbsp; <strong>Workspace</strong> &nbsp; · &nbsp; <a href="docs/OrcaPlus-Guide.md#a-redesigned-interface">Workspace guide</a></th></tr>
<tr>
  <td width="50%" valign="top"><strong>Printer &amp; camera</strong><br><a href="docs/images/orca-plus/preferences-printer-camera.png"><img src="docs/images/orca-plus/preferences-printer-camera.png" width="100%" alt="Printer &amp; camera. Select a printer, preview its camera and set separate sounds for completed prints and errors."></a><br>Select a printer, preview its camera and set separate sounds for completed prints and errors.</td>
  <td width="50%" valign="top"><strong>Workspace</strong><br><a href="docs/images/orca-plus/preferences-workspace.png"><img src="docs/images/orca-plus/preferences-workspace.png" width="100%" alt="Workspace. Set update preferences, slider sensitivity, rotation steps and notification sounds."></a><br>Set update preferences, slider sensitivity, rotation steps and notification sounds.</td>
</tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#home-and-themes">Library</a></strong><br>Choose folders for models, SVG files and height maps. Adjust the thumbnail grid below.</td></tr></table>
  <table align="left"><tr><td width="445"><a href="docs/images/orca-plus/preferences-library.png"><img src="docs/images/orca-plus/preferences-library.png" width="100%" alt="Library. Choose folders for models, SVG files and height maps. Adjust the thumbnail grid below."></a></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#home-and-themes">Theme Editor</a></strong> · Home → Theme Editor<br>Customize colors, gradients and splash glows for each printer. Preview changes and share .orcatheme files.<br>1.0.5 · Fixed button slider behavior and theme integration.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/theme-editor.png" width="100%" alt="Snapmaker U1 theme settings with a live preview of Prepare, Slice and Print"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="408"><strong><a href="docs/OrcaPlus-Guide.md#home-and-themes">Home menu</a></strong> · Home<br>Create or open a project, access recent files, manage plugins or jump to the Theme Editor.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/home-menu-detail.png" width="36%" alt="Home menu with project shortcuts, plugins and Orca PLUS settings"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#workspace-controls">Orca PLUS settings</a></strong> · Home → Orca PLUS Preferences<br>Set up printer cameras, startup options, movement steps, rotation snapping, sounds and library folders.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/home-menu.png" width="100%" alt="Home menu with project commands, calibration, plugins and Orca PLUS preferences"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="267"><strong><a href="docs/OrcaPlus-Guide.md#workspace-controls">Context menus</a></strong> · Prepare → Right-click<br>Right-click a model, the plate or empty space for the relevant commands. Hover over the arrows to scroll through long menus.</td></tr></table>
  <table align="left"><tr><td width="445" align="center"><details><summary><picture><img src="docs/images/orca-plus/context-menu.png" width="33%" alt="Object context menu with scroll arrows and a slim scrollbar"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#printer-tabs-and-split-view">Printer tabs</a></strong> · + → Printer<br>Up to four independent projects with separate printer settings</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/split-view-four.png" width="100%" alt="Two printer dashboards on the left and their build plates on the right"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#printer-tabs-and-split-view">Split View</a></strong> · Tab bar<br>Two to four panes · Drag tabs to swap printers and projects</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/split-view-two.png" width="100%" alt="Bambu Lab H3C Device view beside the Snapmaker U1 dashboard"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#printer-tabs-and-split-view">Camera View</a></strong> · Tab bar<br>Available printer cameras together in one view</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#web-shortcuts">App launcher</a></strong> · + → Edit List<br>Add and reorder up to eleven shortcuts to websites and desktop apps.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/new-tab.png" width="100%" alt="New tab menu with printer profiles, eight web shortcuts and Edit List"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#web-shortcuts">Web tabs</a></strong> · + → MakerWorld<br>Browse MakerWorld, Printables or iDither in a tab alongside your printer projects.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/makerworld-tab.png" width="100%" alt="MakerWorld open beside the Bambu Lab H3C project tab"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#home-and-themes">Home and toolbar</a></strong> · Home / Prepare<br>Recent projects, customizable tools, pinned menus and Slice / Reslice status</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="https://github.com/user-attachments/assets/0fcde65c-d11b-4632-81bf-298d529d0183" width="100%" alt="Orca+ workspace"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#compact-toolbar">Compact toolbar</a></strong> · Prepare → Tools<br>In a narrow window, open <strong>Tools</strong> beside <strong>Device</strong> to access the modeling tools. Pin the panel to keep it open.</td></tr>
<tr><td colspan="2">
  <a href="docs/images/orca-plus/compact-toolbar.png"><img src="docs/images/orca-plus/compact-toolbar.png" width="100%" alt="Compact toolbar with Tools closed next to Device"></a><br>
  <a href="docs/images/orca-plus/compact-tools-open.png"><img src="docs/images/orca-plus/compact-tools-open.png" width="100%" alt="Expanded Tools panel with modeling tools, Gridfinity and the Unpin button"></a>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#slice-view-and-print">Slice, View and Print</a></strong> · Top bar<br>Orange marks the active workspace. Click <strong>Slice</strong> to preview the toolpaths. Return to <strong>Prepare</strong> without editing the plate and you can still open <strong>View</strong> or click <strong>Print</strong>.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/prepare-slice-view.svg" width="100%" alt="Prepare before slicing, View showing the sliced plate, and Prepare with View and Print still available"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2"><strong><a href="docs/OrcaPlus-Guide.md#workspace-controls">Process panel</a></strong> · Global / Objects<br>Shared settings panel, compact menus and hover scrolling</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#extras-and-the-model-library">Extras menu</a></strong> · Top bar → Extras<br>Open the model library, project information and tools for the current printer.</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/extras-menu.png" width="100%" alt="Extras menu with Library, Project, Bambu printer tools and an optional plugin"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#extras-and-the-model-library">Model and SVG library</a></strong> · Extras → Library<br>Asset folders, thumbnails and adjustable grid size</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/svg-library.png" width="100%" alt="Floating library showing folders and a grid of SVG thumbnails beside the build plate"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
<tr><td colspan="2">
  <table align="right"><tr><td width="330" height="262"><strong><a href="docs/OrcaPlus-Guide.md#workspace-controls">Filament menu</a></strong> · Filament<br>Two columns, per-slot actions, mixed filaments and hover arrows from 11 slots</td></tr></table>
  <table align="left"><tr><td width="445"><details><summary><picture><img src="docs/images/orca-plus/filament-menu.png" width="100%" alt="H3C filament dropdown with two columns of color swatches, material presets and flushing controls"></picture></summary><hr width="762"></details></td></tr></table>
</td></tr>
</tbody>
</table>

## Documentation

[Source code](source/) · [User guide](docs/OrcaPlus-Guide.md) · [Plugins and AI](docs/OrcaPlus-Guide.md#plugins-and-ai) · [Developer guide](docs/OrcaPlus-Developers.md) · [Windows build](docs/OrcaPlus-Build.md)

[Release notes](https://github.com/drc85/OrcaPlus/releases) · [1.0.6 changes](CHANGELOG.md) · [Unreleased changes](CHANGELOG.md#unreleased)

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

<p align="center">
  <a href="https://github.com/user-attachments/assets/4b2a60b1-bd03-449a-84e3-1f4dd88c31b0"><img src="https://github.com/user-attachments/assets/4b2a60b1-bd03-449a-84e3-1f4dd88c31b0" width="48%" alt="Earlier U1 interface with the four toolheads in Prepare"></a>
  <a href="https://github.com/user-attachments/assets/e182c981-0f90-4f18-a843-a9ce4a8a15ba"><img src="https://github.com/user-attachments/assets/e182c981-0f90-4f18-a843-a9ce4a8a15ba" width="48%" alt="Earlier U1 Print Preprocessing dialog with tool mapping"></a>
  <br><em>Earlier U1 designs for printer setup and print preparation.</em>
</p>

**Plugins and libraries**

- [Persano’s Bamboo Network Plugin](https://github.com/persano/bamboo-network-plugin) — optional Bambu Cloud connection based on [open-bamboo-networking](https://github.com/ClusterM/open-bamboo-networking).
- [BumpMesh](https://bumpmesh.com/) and [FilamentHub](docs/OrcaPlus-Guide.md#recommended-texture-plugins) — optional texture collections for surface displacement.
- [wxWidgets](https://github.com/wxWidgets/wxWidgets), [Dear ImGui](https://github.com/ocornut/imgui) and [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) — desktop windows, on-plate controls and transforms.
- [NanoSVG](https://github.com/memononen/nanosvg) and [libigl](https://github.com/libigl/libigl) — SVG parsing and mesh processing.

Built with help from [Codex](https://openai.com/codex/). [Full credits and contributors](docs/OrcaPlus-Credits.md) · [Upstream README](source/README.upstream.md)

Orca+ is released under the [GNU Affero General Public License v3](LICENSE.txt). Third-party plugins, libraries and assets retain their respective terms.
