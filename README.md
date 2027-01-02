# Orca+

**[Download 1.0.4 BETA for Windows x64](https://github.com/drc85/OrcaPlus/releases/download/v1.0.4/OrcaPlus-1.0.4-Windows-x64-Portable-Core.zip)** · [Quick start](#quick-start) · [User guide](docs/OrcaPlus-Guide.md) · [Changelog](CHANGELOG.md) · [Report a bug](https://github.com/drc85/OrcaPlus/issues)

Orca+ is an independent fork of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) for modeling, painting and slicing on the build plate. Use a tab for each printer and monitor one job in Split View while preparing the next.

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

<p align="center">
  <a href="docs/images/orca-plus/split-view-two.png"><img src="docs/images/orca-plus/split-view-two.png" width="820" alt="Bambu Lab H3C and Snapmaker U1 dashboards side by side in Orca+ Split View"></a>
</p>

## Quick start

1. Extract the entire [portable ZIP](https://github.com/drc85/OrcaPlus/releases/tag/v1.0.4) to a writable folder. Run **Orca-PLUS.exe** and keep **OrcaPLUS.portable** beside it.
2. Select your printer, nozzle, build plate and filament. For a Snapmaker U1, enter the printer address under **Device → IP settings**.
3. Start with a small model. Select **Slice**, then open **View** to check the toolpaths before printing.

**Updating from 1.0.3 or an earlier 1.0.4 build?** Download the ZIP manually. The updater skips builds with the same version number. [Update settings](docs/OrcaPlus-Guide.md#portable-updates)

> [!WARNING]
> This beta is based on an OrcaSlicer nightly. I’ve tested it on Windows 11 with the Snapmaker U1 and Bambu Lab H3C. Check experimental settings on a small part and stay with the printer during the test.

## What you can do

| Guide | Example |
| --- | --- |
| [**Model on the plate**](docs/OrcaPlus-Guide.md#modeling-on-the-plate) | Shape a vase in Creator, hollow a part with Shell or add threads, chamfers and support fins. |
| [**Stack parts with Breakaway**](docs/OrcaPlus-Guide.md#breakaway) | Connect horizontal cuts or stacked copies with small dots that break away after printing. |
| [**Paint and texture**](docs/OrcaPlus-Guide.md#painting-stamps-and-masks) | Use **Stabilizer** and **Stroke Smoothing** together or separately. Reuse masks with independent paint and texture bleed. |
| [**Split by color**](docs/OrcaPlus-Guide.md#split-by-color) | Turn a painted region into a shallow insert or a full cut. A negative edge offset expands the outline. |
| [**Shape the toolpath**](docs/OrcaPlus-Guide.md#surface--toolpath) | Preview Stitches, Swell, Blobs and spiral Z effects in Live Slice 3D. |
| [**Tune the slice**](docs/OrcaPlus-Guide.md#slicing) | Paint Fine Layers on detailed surfaces, stagger inner walls, try wave bridges or turn an SVG into infill. |
| [**Sync and monitor printers**](docs/OrcaPlus-Guide.md#printers-and-monitoring) | Edit [Bambu hotend racks](docs/OrcaPlus-Guide.md#bambu-lab-h3c-and-p3c), preview AMS mapping or sync loaded [Snapmaker U1 toolheads](docs/OrcaPlus-Guide.md#snapmaker-u1). |
| [**Customize Orca+**](docs/OrcaPlus-Guide.md#a-redesigned-interface) | Arrange up to four printer tabs, preview theme colors live and add websites or desktop apps to the **+** menu. |

| [Creator](docs/OrcaPlus-Guide.md#creator) | [Breakaway](docs/OrcaPlus-Guide.md#breakaway) |
| :---: | :---: |
| <a href="docs/images/orca-plus/creator-vase.png"><img src="docs/images/orca-plus/creator-vase.png" width="395" alt="Editing the neck and base of a vase with profile handles"></a> | <a href="docs/images/orca-plus/breakaway-cut.png"><img src="docs/images/orca-plus/breakaway-cut.png" width="395" alt="Twenty contact points around a horizontal cut"></a> |

## Documentation

[Illustrated user guide](docs/OrcaPlus-Guide.md) · [Plugins and AI](docs/OrcaPlus-Guide.md#plugins-and-ai) · [Developer guide](docs/OrcaPlus-Developers.md) · [Windows build](docs/OrcaPlus-Build.md)

[Release notes](https://github.com/drc85/OrcaPlus/releases) · [Source for the revised 1.0.4 ZIP](https://github.com/drc85/OrcaPlus/tree/67ee88ba9db8984cd4528f88c5440fe9f58665d3) · [Changes planned for 1.0.5](CHANGELOG.md#unreleased)

## Credits and license

Orca+ builds on [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer), Bambu Studio, PrusaSlicer and Slic3r. Built with help from [Codex](https://openai.com/codex/). See [contributors, original projects and artwork](docs/OrcaPlus-Credits.md) and the [upstream README](README.upstream.md).

Orca+ is released under the [GNU Affero General Public License v3](LICENSE.txt). Third-party plugins, libraries and assets retain their respective terms.
