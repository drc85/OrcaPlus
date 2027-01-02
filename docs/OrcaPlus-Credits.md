# Credits and project links

[Back to Orca+](../README.md) · [License](../LICENSE.txt)

Built with help from [Codex](https://openai.com/codex/).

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
