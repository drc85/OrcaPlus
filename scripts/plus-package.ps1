$ErrorActionPreference = 'Stop'
if ($env:GITHUB_RUN_ID -notmatch '^\d+$') { throw 'Missing release number' }
$dir = (Resolve-Path 'build/OrcaSlicer').Path
$monitor = Join-Path $dir 'resources/orca_plus/monitor'
$compiler = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& $compiler /nologo /target:winexe /platform:x64 /main:OrcaMultiPrinterTabs.PlusMonitor /out:"$monitor/PlusMonitor.exe" /r:System.Windows.Forms.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Web.Extensions.dll /r:System.Security.dll /r:System.Net.Http.dll (Get-ChildItem 'resources/orca_plus/monitor/*.cs').FullName
if ($LASTEXITCODE) { throw 'Monitor compilation failed' }
& $compiler /nologo /target:winexe /platform:x64 /out:"$dir\OrcaPlusUpdate.exe" /r:System.Windows.Forms.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Web.Extensions.dll /r:System.Security.dll /r:System.Net.Http.dll /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll .\scripts\OrcaPlusUpdate.cs .\scripts\OrcaPlusUpdateDialog.cs
if ($LASTEXITCODE) { throw 'PLUS updater compilation failed' }
Set-Content "$dir/resources/orca_plus/release.txt" $env:GITHUB_RUN_ID -Encoding ascii
Copy-Item "$dir/orca-slicer.exe" "$dir/Orca-PLUS.exe"
foreach ($path in 'OrcaPlusUpdate.exe','OrcaSlicer.dll','resources/orca_plus/monitor/PlusMonitor.exe','resources/orca_plus/index.html','resources/orca_plus/ask_orca_bridge.py') {
    if (!(Test-Path -LiteralPath "$dir/$path" -PathType Leaf)) { throw "Missing $path" }
}
$test = Start-Process -FilePath "$dir/Orca-PLUS.exe" -ArgumentList '--help' -WorkingDirectory $dir -WindowStyle Hidden -PassThru
if (!$test.WaitForExit(60000) -or $test.ExitCode -ne 0) { throw 'Orca PLUS startup failed' }
& 7z a -tzip -mx=5 Orca-PLUS-Windows-x64.zip "$dir\*"
if ($LASTEXITCODE) { throw 'Archive creation failed' }

