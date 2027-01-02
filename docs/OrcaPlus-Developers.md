# Developing Orca+

Orca+ extends OrcaSlicer's C++17 slicing engine and wxWidgets desktop app. The Windows build adds a multi-printer workspace, modeling tools, project-level slicing experiments and device integrations. This guide follows the code from a user action to the model, exported file or printer request.

[Build](#build-and-run-on-windows) · [Workspace](#workspace-and-processes) · [Modeling](#model-editing-and-paint) · [Slicing](#from-a-process-control-to-g-code) · [Printers](#printer-specific-workflows) · [Plugins](#extend-the-workspace) · [Tests](#test-a-change) · [Contributing](#prepare-a-change-for-review)

## Build and run on Windows

Start in a clean checkout. Use the Visual Studio C++ toolchain, Windows SDK and CMake described in the [upstream instructions](../source/README.upstream.md#how-to-compile). Run the [Windows build script](../source/build_win.bat) from the [source folder](../source/). Run the remaining development and test commands from that folder as well.

```powershell
Set-Location -LiteralPath .\source
.\build_win.bat -d
.\build_win.bat -s --install
```

The first command builds the dependencies. Reuse those outputs for application changes. The second builds and stages the application under `build/OrcaSlicer`. A developer build may use `orca-slicer.exe`. The portable release uses `Orca-PLUS.exe`.

- **Monitor** — Compile the separate C# program using the [monitor build commands](OrcaPlus-Build.md#windows-development-build). The desktop application and monitor share resources and communicate across processes.
- **Python** — For a development install, set `ORCA_PLUS_PYTHON` to the Python executable if discovery fails. The optional [report composer](../source/resources/orca_plus/report_bug.py) needs Python 3.11 or newer with Tcl/Tk. The Gridfinity script declares Python 3.12 or newer.
- **Resources** — Check the files in the staged application after editing a preset, script or web dialog. A successful C++ build can still leave an older resource in a test install.
- **Profiles** — For portable testing, place an empty `OrcaPLUS.portable` file next to the executable in a fresh writable staging folder. Start the app and check for `orca_plus_data/Orca`. Keep that test profile out of release archives. See the [startup code](../source/src/OrcaSlicer.cpp) for explicit data directories, child processes and portable Python selection.

## Workspace and processes

Each printer tab runs an editor process with a project and a writable settings copy. Up to four printer windows can share a session. A tab switch can change the active printer, viewport and slice state together. When debugging a stale control, check which process owns the project and which preset it has selected.

| Change | Entry points | Regression to check |
| --- | --- | --- |
| Prepare, Preview, Slice or Print | [Workspace](../source/src/slic3r/GUI/OrcaPlusWorkspace.hpp) and [Plater](../source/src/slic3r/GUI/Plater.cpp) | Switch to Device before slicing, return to Prepare, slice and switch tabs again. Check both the main action and its arrow. |
| Tab lifetime, split view and shortcuts | [Tabs](../source/src/slic3r/GUI/OrcaPlusTabs.hpp), [app grid](../source/src/slic3r/GUI/OrcaPlusGrid.hpp) and [printer launcher](../source/resources/orca_plus/printer_tab.py) | Open two different printers, swap panes and close one. The other project should remain editable. |
| Toolbar, menus and appearance | [Dropdowns](../source/src/slic3r/GUI/OrcaPlusDropdown.hpp), [theme keys](../source/src/slic3r/GUI/OrcaPlusTheme.hpp) and [preferences](../source/src/slic3r/GUI/Preferences.cpp) | Compare a two-filament profile with ten swatches at the same window size. The Add tool should stay in place. Check contrast and scaling on both. |
| Status and camera | [Job state](../source/resources/orca_plus/monitor/Printer.cs), [monitor](../source/resources/orca_plus/monitor/PlusMonitor.cs) and [frame reader](../source/resources/orca_plus/monitor/DeviceReader.cs) | Repeat a terminal status and restart the monitor. Check for duplicate notifications. Verify that cached frames retain their source and time label. |

For a Bambu camera issue, trace [media playback](../source/src/slic3r/GUI/MediaPlayCtrl.cpp) and the [single-image request](../source/src/slic3r/GUI/PlusBambuStill.hpp) separately. A successful still can be reused for 30 seconds. A visible image alone does not establish that playback is active.

## Model editing and paint

Start with the [tool dispatcher](../source/src/slic3r/GUI/OrcaPlusToolbox.hpp) and [geometry helpers](../source/src/slic3r/GUI/PlusModelTools.hpp) for Array, Shell, Fins, Edge and Thread. Check selection constraints, preview geometry and the committed result independently. Undo the operation, redo it, save a 3MF and open it again.

**Creator** retains the old Vase identifier in [panel code](../source/src/slic3r/GUI/PlusVasePanel.ipp) and [loft generation](../source/src/slic3r/GUI/PlusVaseGeometry.hpp). Spiral Vase is a separate print setting. The [brush](../source/src/slic3r/GUI/PlusCreatorBrush.hpp) connects samples on the unwrapped surface. The [paint mapper](../source/src/slic3r/GUI/PlusCreatorPaint.hpp) refines triangles along boundaries and writes native facet paint on Make. Test a stroke across the seam, erase part of it with Shift and compare preview with the reopened model. Existing coarse strokes retain their original outline.

**Cut and Split** share the [cut gizmo](../source/src/slic3r/GUI/Gizmos/GLGizmoCut.cpp). For misplaced handles, follow [canvas input](../source/src/slic3r/GUI/GLCanvas3D.cpp) into [projection and handle logic](../source/src/slic3r/GUI/Gizmos/PlusCutHandles.ipp). For invalid joins, check the [shared surface](../source/src/slic3r/GUI/PlusSurfaceConnector.hpp) and [connector geometry](../source/src/slic3r/GUI/PlusAreaConnector.hpp). Include a case where a connector misses the shared surface.

**Masks and Stamp** use the [painter callbacks](../source/src/slic3r/GUI/Gizmos/GLGizmoPainterBase.cpp), [mask controls](../source/src/slic3r/GUI/PlusMaskUI.hpp) and [surface matching](../source/src/libslic3r/PlusSurface.hpp). The three slots hold snapshots. Clearing the active selection should preserve the saved mask. A topology change can invalidate correspondence. Test replacement, deselection and reload on the original object and on an incompatible one.

## From a process control to G-code

First decide whether a setting belongs to a print configuration or one project. This determines override behavior, persistence and the tests to add.

1. Inspect [Tab.cpp](../source/src/slic3r/GUI/Tab.cpp) for **Surface** and **Toolpath** controls and [PrintConfig.cpp](../source/src/libslic3r/PrintConfig.cpp) for typed settings. For example, `fine_layer_height` supports region overrides. Project switches such as `OrcaPlusWave` and `OrcaPlusConformal` live in model metadata.
2. Follow [3MF serialization](../source/src/libslic3r/Format/bbs_3mf.cpp) for persistent project data. The normalized SVG tile and `OrcaPlusMask01` through `OrcaPlusMask03` travel with the project. Verify that the project reopens after moving the original SVG away.
3. Slice an unchanged reference part, change one setting, then compare the same layers and extrusion roles in the exported G-code. **Live Slice 3D** previews perimeter geometry on a copy with pipeline plugins disabled. Final extrusion, infill and plugin effects need a full slice.

| Feature | Code to follow | Useful fixture and expected behavior |
| --- | --- | --- |
| Fine Layers | [Face suggestions](../source/src/libslic3r/FineLayerSuggestion.cpp), [G-code generation](../source/src/libslic3r/GCode.cpp) and [algorithm notes](../source/docs/HLSD/fine-layers.md) | Compare 0 and 0.05 mm on a sloped wall with 0.20 mm nominal layers. Eligible outer skins get finer passes. Interior walls and infill keep the nominal height. |
| SVG and Conformal Infill | `plus_project_infill` and `plus_svg_infill` in [Fill.cpp](../source/src/libslic3r/Fill/Fill.cpp) | Use 15% sparse density and a cylinder with a hole. Inspect clipping, tile seams and fallback regions. Selecting one mode clears the other. Solid skins retain their normal paths. |
| Wave Overhangs | [WaveOverhangs.cpp](../source/src/libslic3r/WaveOverhangs.cpp) and [fill dispatch](../source/src/libslic3r/Fill/Fill.cpp) | Use an external bridge with a clear span. Check the support supplied by the preceding layer and ordinary bridge paths in leftover areas. |
| Brick Layers | [GCode.cpp](../source/src/libslic3r/GCode.cpp) | Use two walls, inner first, 0.20 mm layers and a constant cross-section without holes. Disable Fine Layers, Spiral Vase and Fuzzy Skin. Look for `PLUS Brick Layers` and check inner-wall Z offsets. |
| Fuzzy styles | [Blob paths](../source/src/libslic3r/PlusBlob.hpp), [spiral handling](../source/src/libslic3r/PlusSpiral.hpp) and [surface scope](../source/src/libslic3r/PlusSurfaceScope.hpp) | Repeat a contour test with a painted region. Masked outlines can change in XY while extra blob pulses and spiral Z modulation stay disabled. |

Columns, Mesh and Lace are geometry previews only. Coil has no implemented toolpath. See the [technical changelog](OrcaPlus-Changes.md) for eligibility rules, source credits and measurements from individual fixtures.

## Printer-specific workflows

### Bambu Lab H3C and P3C

Both machines use one extruder. H3C has nine rack positions and P3C has seven. Preserve slot numbers across missing hotends. [ExtruderGroup::RefreshNozzles and EditNozzles](../source/src/slic3r/GUI/PlusNozzleRack.ipp) manage the display and local edits. [Plater.cpp](../source/src/slic3r/GUI/Plater.cpp) refreshes rack state before slicing. A matching printer with usable data takes priority over project settings, then profile defaults.

Exercise a gap in the middle of the rack, a mismatched model and an incomplete printer response. Confirm that local editing leaves hardware untouched. Check [Device controls](../source/src/slic3r/GUI/StatusPanel.cpp) and [AMS mapping](../source/src/slic3r/GUI/AmsMappingPopup.cpp) separately. A card showing a diameter does not establish mixed-diameter print support.

### Snapmaker U1

The U1 has four independent toolheads. Trace a local single-plate job through these steps.

1. [Plater](../source/src/slic3r/GUI/Plater.cpp) creates the host. [PlusU1Host::discover](../source/src/slic3r/GUI/PlusU1Host.hpp) reads printer state. An explicit port or API key suppresses fallback probing on port 7125.
2. [plusU1Preprint](../source/src/slic3r/GUI/PlusU1Preprint.ipp) presents filament mapping and print preferences. Cancel must leave the queue untouched.
3. **Start Print** queues a prepared job. The [background process](../source/src/slic3r/GUI/BackgroundSlicingProcess.cpp) skips the optional Set & Send step for that job. The host checks readiness, filament and diameter again before applying preferences and passing the upload to [Moonraker](../source/src/slic3r/Utils/Moonraker.cpp).

Use simulated replies for an empty head, duplicate mapping, changed diameter and cancellation. The successful case should issue one upload. Record hardware testing separately from simulated requests and offline slicing.

## Extend the workspace

**Recommended texture plugins** — For testing Texture Displacement, install these four libraries separately from OrcaCloud. The portable ZIP includes the Gridfinity example and leaves the texture libraries out. Subscribe, refresh **Plugins** in Orca+ and activate the packs you want.

[BumpMesh Textures](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3688fd9b-34ad-4446-bc55-7abaa7389dca) · [FHSL - Hard Surface](https://cloud.orcaslicer.com/app/plugins/shared-plugins/39e01610-37b6-43e5-a950-bf5b40f1348b) · [FHSL - Nature & Organics](https://cloud.orcaslicer.com/app/plugins/shared-plugins/36c49e1e-b7f5-46ce-9f43-16b4e72fb55c) · [FHSL - Textiles & Materials](https://cloud.orcaslicer.com/app/plugins/shared-plugins/3d6d63b7-bee0-4b14-bbd1-4f977e4dbaa5)

Start with the [Gridfinity example](../source/resources/orca_plus/examples/orca_gridfinity_plugin_any.py). Its `register_capabilities` requests tool access and registers a script. `get_default_config` exposes defaults and a version 1 `orca_plus` block. The [extension adapter](../source/src/slic3r/GUI/PlusExtensions.hpp) uses named fields to build controls. The generator submits geometry through `object_add_mesh`. Keep field keys aligned with configuration defaults and validate inputs again in the script.

- **Discovery** — [GUI_App.cpp](../source/src/slic3r/GUI/GUI_App.cpp) stages the example once per Windows profile. The user activates it and grants access. Local installation updates the selected package only. Orca+ discovers installed subscriptions after it restores the OrcaCloud session or the user signs in.
- **Installation** — In the [web dialog](../source/resources/web/dialog/PluginsDialog/index.js), `OnExploreMenuClick` dispatches the selected action via `RunSelectedInstallAction`. [PluginsDialog.cpp](../source/src/slic3r/GUI/PluginsDialog.cpp) handles `install_local_plugin` and `open_plugin_hub`. Test with the menu and the main button to catch double dispatch.
- **Automation** — [GUI tools](../source/src/slic3r/GUI/Mcp/Tools/GuiTools.cpp) register `gizmo_plus_tool`. It requires Prepare. Activating a gizmo and committing geometry are separate actions. Check process selection in the [assistant bridge](../source/resources/orca_plus/ask_orca_bridge.py) before testing multiple projects.

## Test a change

Run the plugin dialog regression suite directly with Node.js. It exercises the browser script in a test context. Also check the native file chooser manually in the staged Windows build.

```powershell
node --test resources/web/dialog/PluginsDialog/index.test.js
```

Enable the native test suites with the Windows build script. After configuring with tests enabled, you can rerun individual targets and CTest.

```powershell
.\build_win.bat -ds --run-tests
cmake --build build --config Release --target fff_print_tests
ctest --test-dir build/tests -C Release --output-on-failure
```

Follow the [test suite guide](../source/tests/AGENTS.md). Use [geometry tests](../source/tests/libslic3r/test_fine_layer_suggestion.cpp) for face selection and [slicing tests](../source/tests/fff_print/test_fine_layers.cpp) for layer and extrusion behavior. Register new test files in the suite's CMake list. For release checks, slice a small model with stock H3C, P3C and U1 0.4 mm profiles. Verify printer, process, filament and nozzle after reopening each 3MF.

## Prepare a change for review

- Branch from the published source revision. For upstream updates, use the [integration procedure](OrcaPlus-Build.md#bringing-in-a-newer-nightly) and the [recorded upstream base](OrcaPlus-Changes.md#orcaslicer-base-and-rack-printer-support). Check for overlapping rack fixes and profile entries before applying patches.
- Include a minimal reproduction, the affected configuration scope, expected behavior, observed result and commands run. Distinguish an offline replay from a hardware test. For a toolpath change, include a small before-and-after comparison.
- Inspect the staged diff, commit identity, screenshots, 3MF metadata and packaged binaries. Exclude profiles, account folders, host addresses, tokens, camera stills, logs, build paths and debug symbols. Test the final archive in a fresh writable directory.
- Preserve the [AGPLv3 license](../LICENSE.txt) and upstream notices. Document new sources and limitations alongside the relevant [workspace](OrcaPlus-UI.md) or [slicing](OrcaPlus-Changes.md) notes.

## Credits and sources

Thanks to Marty at LayerLab for [Set & Send](https://layerlab.store/pages/set-and-send) on [Orca Cloud](https://cloud.orcaslicer.com/app/plugins/plugin-hub/5ff7e03e-bb1e-4bba-9c19-43ab523801e7) and the [Snapmaker Orca team](https://github.com/Snapmaker/OrcaSlicer) for the original workflow.

Thank you to the developers and testers of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer), [Bambu Studio](https://github.com/bambulab/BambuStudio), [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) and [Slic3r](https://github.com/Slic3r/Slic3r). This build incorporates [OrcaSlicer Nightly 35f76e8f](https://github.com/OrcaSlicer/OrcaSlicer/commit/35f76e8fac8180470821b9c4d5a494cd0f9e411c).

- **Adapted code** — [Fine Layers](https://github.com/I-changed-a-thing/OrcaSlicer/tree/fine-layers-preview) by I-changed-a-thing, [Wave Overhangs](https://github.com/dennisklappe/OrcaSlicer-WaveOverhangs) by Dennis Klappe and contributors, and [Conformal Infill](https://github.com/bambulab/BambuStudio/tree/master/src/libslic3r/Fill) from Bambu Studio.
- **Rack printers** - Thanks to norjms for the [H3C profiles](https://github.com/OrcaSlicer/OrcaSlicer/pull/18055), RJAudas for the [P3C profiles](https://github.com/OrcaSlicer/OrcaSlicer/pull/18012), mlengle for [rack timing](https://github.com/OrcaSlicer/OrcaSlicer/pull/18831), raistlin7447 for [Device filament editing](https://github.com/OrcaSlicer/OrcaSlicer/pull/18864) and the [rack printer testers](https://github.com/OrcaSlicer/OrcaSlicer/issues/18438).
- **Nozzle controls** - The PLUS picker draws on [aiden0rchad's rack UI](https://github.com/OrcaSlicer/OrcaSlicer/pull/18242) and [Bambu Studio's nozzle dialog](https://github.com/bambulab/BambuStudio/blob/613ba466542f049150998e17ebfb76cb03311863/src/slic3r/GUI/Widgets/NozzleSettingsCardDialog.cpp). Bambu Studio supplied the [nozzle icons](https://github.com/bambulab/BambuStudio/tree/23a33758933e712c6041e1f8f135f7d6b50004aa/resources/images) and [toolhead images](https://github.com/bambulab/BambuStudio/tree/613ba466542f049150998e17ebfb76cb03311863/resources/images).
- **Design references** — [Bricklayers](https://github.com/TengerTechnologies/Bricklayers), [Fuzzyficator](https://github.com/TengerTechnologies/Fuzzyficator), [NozzleBoss](https://github.com/Heinz-Loepmeier/nozzleboss), [OGcode](https://ogcode.dabi.design/) and [ClaySlicer](https://gcodetools.com/clay-slicer). The PLUS implementations are independent experiments.

See the [source index and test examples](../source/docs/HLSD/orca-plus-toolpaths.md) and [original OrcaSlicer README](../source/README.upstream.md) for additional links and credits.

## License

[GNU Affero General Public License v3](../LICENSE.txt). The upstream README records the original logo credit, the GPLv3 pressure advance pattern attribution and the terms of the optional Bambu networking plugin.
