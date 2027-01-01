# Building and updating Orca PLUS

The public source tree should contain the complete slicer, third-party notices, resources, tests and build scripts. Keep the Git history when making a fork. The portable Windows ZIP is a separate release artifact.

## Windows development build

Use the [Windows build script](../build_win.bat) and the [upstream build notes](../README.upstream.md#how-to-compile) for the Visual Studio C++ toolchain, Windows SDK and CMake prerequisites. Start in the repository root. Allow plenty of space for C++ dependencies and build products.

```powershell
.\build_win.bat -d
.\build_win.bat -s --install
```

The first command builds dependencies. Reuse them for later builds unless the upstream dependency definitions change. The second command stages the Windows application. The executable may still be named `orca-slicer.exe` in a developer build.

The printer monitor is a separate Windows program. To test it in a clean staging directory, use the .NET Framework x64 compiler after staging the slicer.

```powershell
$stage = (Resolve-Path 'build/OrcaSlicer').Path
$monitor = Join-Path $stage 'resources/orca_plus/monitor'
$sources = (Get-ChildItem 'resources/orca_plus/monitor/*.cs').FullName
$compiler = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
& $compiler /nologo /target:winexe /platform:x64 /main:OrcaMultiPrinterTabs.PlusMonitor `
    "/out:$monitor/PlusMonitor.exe" /r:System.Windows.Forms.dll /r:System.Core.dll `
    /r:System.Drawing.dll /r:System.Web.Extensions.dll /r:System.Security.dll `
    /r:System.Net.Http.dll $sources
if ($LASTEXITCODE -ne 0) { throw 'Monitor compilation failed' }
```

Some PLUS tools need an installed Python interpreter. Set `ORCA_PLUS_PYTHON` to its executable if discovery fails. Assistant integrations also need a configured provider. Keep personal configuration and authentication outside the repository.

## Bringing in a newer Nightly

This version integrates [35f76e8f](https://github.com/OrcaSlicer/OrcaSlicer/commit/35f76e8fac8180470821b9c4d5a494cd0f9e411c). The H3C profiles and two rack patches are separate additions. See the [integration notes](OrcaPlus-Changes.md). A Nightly tag can move. Fetch the exact revision once and record the full hash.

Start from a clean clone of the PLUS branch. Commit your changes to your own branch before testing an update. Nothing in the commands below pushes to GitHub.

```powershell
if (git status --porcelain) { throw 'Commit or set aside local changes first' }
$base = '35f76e8fac8180470821b9c4d5a494cd0f9e411c'
git fetch --no-tags https://github.com/OrcaSlicer/OrcaSlicer.git refs/tags/nightly-builds
if ($LASTEXITCODE -ne 0) { throw 'Nightly fetch failed' }
$nightly = git rev-parse 'FETCH_HEAD^{commit}'
git merge-base --is-ancestor $base $nightly
if ($LASTEXITCODE -ne 0) { throw 'Check the upstream history before continuing' }
if ($nightly -eq $base) { throw 'This revision is already integrated' }
git switch -c "test/nightly-$($nightly.Substring(0,8))"
if ($LASTEXITCODE -ne 0) { throw 'Could not create the integration branch' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -eq 0) {
    git merge --no-ff --no-commit $nightly
} else {
    # A source snapshot may contain the base changes without its Git commit.
    # In that case apply only the upstream delta since the recorded base.
    $patch = git rev-parse --git-path orca-plus-nightly.patch
    git diff --binary --full-index "--output=$patch" $base $nightly
    if ($LASTEXITCODE -ne 0) { throw 'Could not generate the Nightly delta' }
    git apply --3way --index $patch
}
git status --short
```

The snapshot fallback stages a patch and does not create an upstream merge parent. For the next update, use the last successfully tested upstream hash as the new base. For a regular merge, keep the upstream parent. Inspect conflicts file by file, especially changes in `PrintConfig`, `GCode`, `Fill`, calibration, `Plater`, `Tab`, device integration and the profile manifests. Check whether upstream has already integrated each additional patch.

## Verification before a release

1. Reconfigure and rebuild the affected libraries and all consumers of changed headers. Run the tests documented in [tests](../tests/AGENTS.md). Compare an ordinary slice, fine walls, the rack timing cases and each experimental infill.
2. Use a fresh PLUS profile. Check the first launch, file associations, additional printer tabs, H3C nozzle choices and the bundled printer resources. Test any hardware-dependent claims separately.
3. Inspect the staged diff and Git history for personal details, credentials, machine paths, local services and accidental artifacts. Review any enabled workflow that publishes automatically before pushing.
4. Capture only the app or the canvas with clean sample files. Inspect every image and animation frame for sensitive content, including filenames, account names, device identifiers, camera feeds and notifications.
5. Package only a clean install tree. Keep build caches, user profiles, logs, network credentials, local backups and development symbols out of the ZIP. Inspect the final extracted ZIP, including paths embedded in binaries, and run it independently of the development installation.
6. Document the tested commit, public sources, third-party notices and limitations alongside the portable build. Keep the signed-off ZIP and the source revision together in the release.
