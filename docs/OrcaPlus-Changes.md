# Orca PLUS technical changelog

## 1 January 2027 · Windows development build

This entry covers the slicing engine, project data and Bambu Lab H3C and P3C integration. See the [interface and modeling tools](OrcaPlus-UI.md) for the workspace changes and the [German source and testing notes](../source/docs/HLSD/orca-plus-toolpaths.md) for a quick reference.

The slicing experiments are opt-in. For a useful comparison, save a baseline slice, enable one feature, then inspect the same layers and extrusion roles in **Preview**. The orange wall preview has a narrower scope than the exported G-code.

## OrcaSlicer base and rack printer support

Orca PLUS incorporates the [OrcaSlicer Nightly at 35f76e8f](https://github.com/OrcaSlicer/OrcaSlicer/commit/35f76e8fac8180470821b9c4d5a494cd0f9e411c). The [upstream comparison with 07a536b](https://github.com/OrcaSlicer/OrcaSlicer/compare/07a536bc23763bc1cf8b17f714aa0ae3cb6399dc...35f76e8fac8180470821b9c4d5a494cd0f9e411c) separates the Nightly changes from the additions below.

The Nightly includes [rack hotend calibration](https://github.com/OrcaSlicer/OrcaSlicer/pull/18116), [distinct AMS slot addresses during synchronization and calibration](https://github.com/OrcaSlicer/OrcaSlicer/pull/18632), [one filament mapping zone per hotend](https://github.com/OrcaSlicer/OrcaSlicer/pull/18588) and [external spool mapping in the Send dialog](https://github.com/OrcaSlicer/OrcaSlicer/pull/18727). The [upstream rack and multi-material discussion](https://github.com/OrcaSlicer/OrcaSlicer/issues/18438) explains how these features fit together.

Orca PLUS integrates four additional changes on top of that Nightly.

| Source | What changes for the user |
|---|---|
| [H3C profiles by norjms, #18055](https://github.com/OrcaSlicer/OrcaSlicer/pull/18055) · [source revision](https://github.com/norjms/OrcaSlicer/commit/1daaa6c417653082ef40493c70e7e7a0c69ec6e3) | Add **Bambu Lab H3C** in printer selection with a 0.2, 0.4, 0.6 or 0.8 mm nozzle. The bundle includes machine and G-code templates, process and filament presets, the N10 device definition, bed geometry and images. |
| [P3C profiles by RJAudas, #18012](https://github.com/OrcaSlicer/OrcaSlicer/pull/18012) · [source revision](https://github.com/RJAudas/OrcaSlicer/commit/8f7cde516a984e5b0957b7f7b1fcacde752594e3) | Add **Bambu Lab P3C** for the same four nozzle diameters, with the N11 device definition, 16 process presets and 134 filament presets. RJAudas adapted the [original Bambu Studio profiles](https://github.com/bambulab/BambuStudio/tree/23a33758933e712c6041e1f8f135f7d6b50004aa/resources/profiles/BBL). |
| [Rack timing by mlengle, #18831](https://github.com/OrcaSlicer/OrcaSlicer/pull/18831) | A swap to a hotend that already carries the requested filament costs a tool change in the time estimate. The estimator tracks hotend occupancy and adds load or unload time when needed. The physical swap procedure stays the same. |
| [Device filament cards by raistlin7447, #18864](https://github.com/OrcaSlicer/OrcaSlicer/pull/18864) | Click a rack card's edit icon or click an already selected card to open filament settings. Bambu spools use a view icon. The dialog also recognizes external feeds 247–253, preserving the saved pressure advance selection for those slots. |

The combined [BBL manifest](../source/resources/profiles/BBL.json) is **02.08.00.21** and [printer resources](../source/resources/printers/version.txt) are **02.00.00.33**. The P3C merge added 163 manifest entries and reused the shared PLA Palette base. All 164 H3C entries remain. Both the source and local runtime passed JSON, preset reference and image checks. A local installation can have newer profiles.

### Rack selection and synchronization

H3C (N10) and P3C (N11) have one extruder with nine and seven rack positions respectively. The [PLUS picker](../source/src/slic3r/GUI/PlusNozzleRack.ipp) retains physical slot numbers across gaps. The **Printer**, **Project** and **Profile** labels identify the source in descending order of priority. A connected printer must match the selected model and provide usable slot data. Confirming a local edit updates the project's slot, diameter and flow-type arrays. The [pre-slice refresh](../source/src/slic3r/GUI/Plater.cpp) takes the matching printer's current rack when available. It keeps the last configuration when the printer has yet to report a usable rack. Editing a card sends no hardware commands.

The [nozzle control guide](OrcaPlus-UI.md#nozzles-and-toolheads) covers the pencil, AMS and Device views. The Snapmaker U1 uses a separate read-only T1–T4 row. [Prepare](../source/src/slic3r/GUI/Plater.cpp) takes diameters from the profile and checks the connected U1's active tool ID. [Device](../source/src/slic3r/GUI/StatusPanel.cpp) uses the same [toolhead artwork](../source/resources/images/plus_u1_toolhead.svg) for the extruder.

### Bambu camera stills

[MediaPlayCtrl](../source/src/slic3r/GUI/MediaPlayCtrl.cpp) supplies the last decoded frame or requests a single printer image before playback through [PlusBambuStill](../source/src/slic3r/GUI/PlusBambuStill.hpp). The read follows the device preview in [Bambu Studio](https://github.com/bambulab/BambuStudio/blob/master/src/slic3r/GUI/MediaPlayCtrl.cpp) and its [file transfer API](https://github.com/bambulab/BambuStudio/blob/master/src/slic3r/Utils/FileTransferObject.cpp). A compatible Bambu network plugin and matching printer are required. The Windows device panel, camera hover and camera test request a still on demand. A successful response is reused for 30 seconds. LAN-only printers stay on LAN. The [monitor](../source/resources/orca_plus/monitor/DeviceReader.cs) verifies the source process, preset and device, then labels the still with the local request time. The camera test waits up to 15 seconds. Local harnesses passed 35 monitor checks and 19 simulated transport scenarios. Live images still require a hardware check.

### Snapmaker U1 pre-print dialog

[Snapmaker Orca's pre-print window](https://github.com/Snapmaker/OrcaSlicer/blob/main/src/slic3r/GUI/WebPreprintDialog.cpp) uses its own web gateway. The [PLUS dialog](../source/src/slic3r/GUI/PlusU1Preprint.ipp) is implemented in wxWidgets. Thanks to Marty at LayerLab for [Set & Send](https://layerlab.store/pages/set-and-send) on [Orca Cloud](https://cloud.orcaslicer.com/app/plugins/plugin-hub/5ff7e03e-bb1e-4bba-9c19-43ab523801e7). Version 1.0.13 was the reference for the U1's status queries, mapping commands, used tool list and print preferences.

For local single-plate U1 jobs, [Plater](../source/src/slic3r/GUI/Plater.cpp) opens the dialog directly. The [U1 host](../source/src/slic3r/GUI/PlusU1Host.hpp) queries system information and the loaded filament on each tool. With a plain address, read-only discovery may also try Moonraker on port 7125. An explicit port or API key prevents this fallback. Only **Start Print** queues a job. The host checks readiness, filament presence and nozzle sizes again before setting preferences. After the printer accepts the settings, [Moonraker](../source/src/slic3r/Utils/Moonraker.cpp) sends the G-code with the print flag. The [background process](../source/src/slic3r/GUI/BackgroundSlicingProcess.cpp) skips the optional Set & Send step for this job only. File export and presets remain independent. Offline tests used simulated HTTP replies to check cancellation, mismatches and a single upload on confirmation. Real transfers are unverified.

The [P3C rack UI proposal by aiden0rchad, #18242](https://github.com/OrcaSlicer/OrcaSlicer/pull/18242) and [Bambu Studio's NozzleSettingsCardDialog](https://github.com/bambulab/BambuStudio/blob/613ba466542f049150998e17ebfb76cb03311863/src/slic3r/GUI/Widgets/NozzleSettingsCardDialog.cpp) informed the PLUS picker. This local editor alone does not enable mixed-diameter printing. Hardware tests are pending. Check the installed hotends, filament assignments and calibration on the machine before printing.

## Creator painting and workspace controls

The [Creator brush](../source/src/slic3r/GUI/PlusCreatorBrush.hpp) samples four points per texel on the loft's outer surface and connects consecutive hits. Shift erases along the same path. The [paint mapper](../source/src/slic3r/GUI/PlusCreatorPaint.hpp) samples the unwrapped surface across the seam and refines boundary triangles to a target edge length of 0.1 mm, with a maximum subdivision depth of eight. Preview interpolates the original vertex normals. Make stores the subdivision as native facet paint on the original mesh. Brush detail is limited by the 2048 by 2048 field and mesh sampling. Existing coarse strokes retain their original outline until repainted.

A local C++ harness passed 314 checks in 11 configurations. It compared preview batches and mask coverage with the native paint encoding, including solid and hollow lofts, the seam, inverted fields and filament indices up to 32. The test read back 3MF triangle strings and the TriangleSelector data. Full interactive painting and physical prints still need user testing.

The [workspace](../source/src/slic3r/GUI/OrcaPlusWorkspace.hpp) reserves the same width for the filament control on every printer. The first tool stays anchored as extra space is distributed across the remaining tools. The [process panel](../source/src/slic3r/GUI/Tab.cpp) displays three square mask thumbnails above Fuzzy Skin. Selecting an active slot again clears the selection.

## Surface & Toolpath

Under **Process**, open **Surface** for the three mask slots, **Fuzzy Skin** and **Live Slice 3D**. Open **Toolpath** for **Vase** and **Extras**. The scope matters when a plate has several objects.

| Setting | Scope |
|---|---|
| Fine layer height | Process, object, part, modifier volume or painted modifier |
| Fuzzy Skin and its PLUS styles | Process and supported region overrides, with painted areas or a saved mask for outer-wall coverage |
| Fuzzy top, Wave Overhangs, Conformal Infill, SVG Infill and Brick Layers | Project switches in the global Process view |
| Columns \*, Mesh \* and Lace \* | **Coming soon** · G-code generation. Click **Open** for a geometry preview. |

### Fine Layers

The [Fine Layers preview branch by I-changed-a-thing](https://github.com/I-changed-a-thing/OrcaSlicer/tree/fine-layers-preview) supplies the [slicing implementation](https://github.com/I-changed-a-thing/OrcaSlicer/commit/061b558a7763cd206bc172fc97402057dffda3f5), [painting and suggestions](https://github.com/I-changed-a-thing/OrcaSlicer/commit/c53f99af9f025cd6fd1d6d8fb07993c7b86cad8e) and subsequent fixes for thin features and filament boundaries. PLUS integrates these changes with its toolbar, process controls and modifier workflow.

Under **Extras**, set **Fine layer height** to **0.05 mm** on a **0.20 mm** layer. An eligible outer skin receives four passes, each following the model at its own height. Interior walls and infill keep the nominal layer height. Set the fine height to **0** to disable it. The minimum step setting can exclude nearly vertical areas. Set it to zero to include vertical walls.

The **Fine Layers** tool can suggest faces based on slope or outward-facing walls and create a painted modifier. Advanced controls cover flow, joints, scarf length, wall overlap, travel, pass chaining, helical passes, speed and acceleration. Supports still follow the nominal layers. Check thin features, multi-material boundaries and joint strength on a small part. The [Fine Layers design notes](../source/docs/HLSD/fine-layers.md) explain rounding and other limits.

### Sparse infill

**Conformal Infill** adapts Bambu Studio's [FillConformal](https://github.com/bambulab/BambuStudio/blob/master/src/libslic3r/Fill/FillConformal.cpp) and [FillRadialZigZag](https://github.com/bambulab/BambuStudio/blob/master/src/libslic3r/Fill/FillRadialZigZag.cpp). It builds a radial zigzag inside each suitable cross-section and can add rectilinear paths at the center. Try a cylinder at 15% sparse density and inspect a middle layer. Here “conformal” refers to the shape of the fill within the XY plane.

**SVG Infill** is a PLUS implementation using NanoSVG. Enabling the switch opens a file chooser. Use a simple repeating line drawing with every path inside the SVG page. The importer flattens curves and stores the normalized paths in the project. Reopening the 3MF does not require the original SVG. Toggle the option off and on to choose another tile.

- The slicer derives repeat spacing from path length, line spacing and sparse density. The SVG paths define extrusion centerlines. Stroke thickness and filled color areas do not set extrusion width.
- Opposite tile borders share a single line where they overlap. Paths are clipped to the infill region and its holes. Only matching endpoints are joined. Internal bridge anchoring uses the same sparse paths.
- The importer accepts files up to 2 MB and up to 16,000 sampled points. Complex patterns, tiny fragments and crossings can affect path count and actual density. Inspect the result before export.

SVG and Conformal are mutually exclusive. Both apply to internal sparse fill between 0% and 100% density. Unsupported regions fall back to the selected OrcaSlicer pattern. Solid skins retain their normal paths.

### Wave Overhangs and Brick Layers

**Wave Overhangs** integrates [Dennis Klappe's OrcaSlicer port](https://github.com/dennisklappe/OrcaSlicer-WaveOverhangs) of the wave algorithm by Janis A. Andersons, based on Steven McCulloch's arc-overhang work and PrusaSlicer integration. PLUS runs the generator on external bridge fill using the layer below for support. Ordinary bridge paths cover remaining areas. Inspect the underside of a bridge with a clear span. A sloping wall alone may show no change.

**Brick Layers** is a PLUS implementation inspired by [Tenger Technologies' Bricklayers](https://github.com/TengerTechnologies/Bricklayers). It offsets eligible inner walls by half a layer and compensates extrusion at the start and end of each run. Use two walls, inner before outer, a layer height of at least 0.16 mm and a single vertical section without holes. Adjacent sections must match. Turn off Fine Layers, Spiral Vase and Fuzzy Skin. Search the exported file for `PLUS Brick Layers` to locate affected runs.

### Fuzzy Skin, masks and spiral paths

Choose **G-code manipulation** under **Fuzzy Skin**. Use **Contour** to test a complete outer contour or paint the target faces first when using **Painted only**. The three project slots store reusable masks. Loading a mask limits the XY wall effect to matching surface areas. Clearing the active mask removes the limit.

- **Non-Planar** contains PLUS interpretations of [OGcode](https://ogcode.dabi.design/) patterns. Stitches, Distortion and Swell change the XY contour. Stitches with positive **Z-tilt** and Swell can also modulate Z on eligible spiral turns. Distortion stays in XY.
- The spiral Z effect requires Spiral Vase, relative extrusion, one print object and one print region. Painting or an active surface mask disables this Z effect. The modulation tapers near transitions and is limited by layer height and local spacing.
- **Blobs** offers Regular, Staggered and Varied rows inspired by [NozzleBoss](https://github.com/Heinz-Loepmeier/nozzleboss). PLUS shapes the wall and can add local extrusion pulses on eligible outer paths. Painted or masked walls retain the outline effect with the extra flow pulse disabled.
- **Fuzzy top** is a separate PLUS experiment inspired by [Fuzzyficator](https://github.com/TengerTechnologies/Fuzzyficator). It subdivides eligible top solid fill moves and raises intermediate points by at most 0.045 mm or 20% of path height, whichever is smaller. Each move returns to nominal Z. Disable ironing when comparing surfaces.

Click the orange lines to open **Live Slice 3D**. Rotate, pan and zoom to inspect perimeter geometry. The preview runs on a copy with slicing pipeline plugins disabled. Use the final sliced preview and exported G-code to check infill, extrusion and post-processing.

**Coming soon** — The asterisk marks features without printable toolpaths. **Columns**, **Mesh** and **Lace** have geometry previews. **Coil** is also marked with an asterisk and has no G-code output yet.

## Windows notifications

The [status tracker](../source/resources/orca_plus/monitor/Printer.cs) arms on a live job. [Device status](../source/src/slic3r/GUI/OrcaPlusTabs.hpp) relays its completion or failure to [PlusMonitor](../source/resources/orca_plus/monitor/PlusMonitor.cs), which also handles LAN and HTTP status. Each Windows session shares the last alert times for each printer through memory mappings. Test alerts bypass this filter. A subsequent print can use the same filename. The [popup](../source/resources/orca_plus/monitor/Alerts.cs) creates status icons and sets taskbar progress through ITaskbarList3. Bambu error details come from the bundled HMS descriptions. Code 0300400C is associated with [cancellation on the printer](https://github.com/bambulab/BambuStudio/issues/527), while 0500400E reports cancellation without identifying who requested it.

## New Tab shortcuts

[OrcaPlusTabs.hpp](../source/src/slic3r/GUI/OrcaPlusTabs.hpp) supplies [eight website shortcuts](OrcaPlus-UI.md#workspace-and-navigation) for new profiles and upgrades the original stock grid. The first edit saves the grid version with the entries in `plus-apps.ini`. Later launches respect deletions, including an empty grid. Printer slots are independent. The [icon helper](../source/resources/orca_plus/plus_icons.py) looks for larger website icons for the supplied tiles. Tabs and tiles share the original image, size it once for the current display and fall back to a monogram when the cached artwork is too small.

## Project files and Windows profiles

PLUS saves its project switches, mask data and processed SVG tile as 3MF metadata. These extensions require a compatible PLUS build to reproduce the slice. Keep an original project when exchanging files with other slicers.

The default Windows profile is `%LOCALAPPDATA%\OrcaPLUS\Orca`. The existing development layout continues to use `build\UI-Profil\Orca` when present. The configuration filename remains `OrcaSlicer.conf` inside the separate directory. Additional printer tabs use working profiles. A 3MF can still supply its own process and printer settings.

## Verification and credits

The integrated Windows Release libraries passed 53 focused tests with 69,285 assertions. The [Fine Layers](../source/tests/fff_print/test_fine_layers.cpp) and [face suggestion](../source/tests/libslic3r/test_fine_layer_suggestion.cpp) cases account for 47 tests and 68,988 assertions. Six rack tests passed 297 assertions. This run covers the slicing libraries. Printer communication and physical prints require separate hardware tests.

### Local build checks

The Windows test build exported a 3MF and G-code for each of the H3C, P3C and U1 stock 0.4 mm profiles. The replay checked the printer, process, filament and diameter recorded in each 3MF. Separate tests used synthetic parts with the X1 Carbon profile. The counts below describe those fixtures only.

| Feature | Observation in exported G-code |
| --- | --- |
| Fine Layers | Both the cube and sloping walls went from 30 to 117 distinct wall heights at a 0.05 mm fine step. |
| Blobs | Outer-wall path segmentation increased and extrusion increments varied. |
| SVG infill | The horizontal test tile produced 132 horizontal sparse infill moves. The grid reference had 462 moves in multiple directions. |
| Conformal infill | Sparse paths differed from the reference, with 726 moves in this test. |
| Brick Layers | The test produced 28 brick markers. |
| Wave Overhangs | On the bridge fixture, bridge moves went from 103 to zero and overhang moves from 4 to 57. |

No print jobs were sent. These checks do not assess part strength, clearance, adhesion or live rack behavior.

Thanks to the OrcaSlicer, Bambu Studio and PrusaSlicer contributors, the patch authors credited above and the community members testing the new rack printers. Thanks also to the creators of the tools that inspired the PLUS experiments. The independent surface and infill experiments can produce different paths from their references.
