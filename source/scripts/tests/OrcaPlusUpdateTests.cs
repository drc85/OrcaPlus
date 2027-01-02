// Compile this file together with OrcaPlusUpdate.cs and OrcaPlusUpdateDialog.cs,
// using the references in plus-package.ps1 and /target:exe /main:Probe.
// No network or running editor needed. Optionally pass a real Core ZIP and its GitHub digest.
using System;
using System.IO;
using System.Linq;
using OrcaPlus;

internal static class Probe
{
    static void Check(bool success)
    {
        if (!success) throw new Exception("Unexpected updater result");
    }

    static void Reject(Action action)
    {
        try { action(); } catch (InvalidDataException) { return; }
        throw new Exception("Invalid update was accepted");
    }

    static void Metadata()
    {
        var file = new Update.Asset {
            name = "OrcaPlus-1.10.0-Windows-x64-Portable-Core.zip", state = "uploaded", size = 3,
            digest = "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
        };
        file.browser_download_url = "https://github.com/drc85/OrcaPlus/releases/download/v1.10.0/" + file.name;
        var release = new Update.Release { tag_name = "v1.10.0", assets = new[] { file } };
        Check(Update.SelectAsset(release, "1.9.9") == file);
        Check(Update.SelectAsset(release, "1.10.0") == null);
        Check(Update.SelectAsset(release, "2.0.0") == null);
        release.prerelease = true;
        Reject(() => Update.SelectAsset(release, "1.0.0"));
        release.prerelease = false;
        release.draft = true;
        Reject(() => Update.SelectAsset(release, "1.0.0"));
        release.draft = false;
        Reject(() => Update.SelectAsset(release, "nightly"));
        file.browser_download_url = "https://example.invalid/" + file.name;
        Reject(() => Update.SelectAsset(release, "1.0.0"));
        using (var stream = new MemoryStream(new byte[] { 97, 98, 99 }))
        {
            Update.Verify(stream, file);
            stream.WriteByte(0);
            Reject(() => Update.Verify(stream, file));
        }
        foreach (var name in new[] { "other/app.exe", "Orca-PLUS/orca_plus_data/test", "Orca-PLUS/plugins/test",
            "Orca-PLUS/resources/../bad", "Orca-PLUS/python/CON", "Orca-PLUS/resources/A:stream", "Orca-PLUS/evil.exe",
            @"Orca-PLUS/resources/..\file", "Orca-PLUS/resources//bad", "Orca-PLUS/resources/.. /bad" })
            Reject(() => Update.EntryName(name));
    }

    static void Put(string root, string name, string body)
    {
        string path = Path.Combine(root, name);
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        File.WriteAllText(path, body);
    }

    static void Replacement(string folder)
    {
        string app = Path.Combine(folder, "portable");
        string stage = Path.Combine(folder, "staged");
        string backup = Path.Combine(folder, "backup");
        Put(app, "Orca-PLUS.exe", "old");
        Put(app, "resources/old.txt", "old");
        Put(app, "orca_plus_data/Orca/test.txt", "private");
        Put(app, "plugins/test.txt", "local");
        Put(stage, "Orca-PLUS.exe", "new");
        Put(stage, "resources/new.txt", "new");
        Put(stage, "extra.dll", "new");
        bool rolledBack = false;
        try { Update.Apply(app, stage, backup, () => { throw new IOException("Simulated restart failure"); }); }
        catch (IOException) { rolledBack = true; }
        Check(rolledBack && File.ReadAllText(Path.Combine(app, "Orca-PLUS.exe")) == "old");
        Check(File.Exists(Path.Combine(app, "resources/old.txt")) && !File.Exists(Path.Combine(app, "extra.dll")));
        Check(!Directory.EnumerateFileSystemEntries(backup).Any());
        Update.Apply(app, stage, backup, () => Check(File.Exists(Path.Combine(app, "resources/new.txt"))));
        Check(File.ReadAllText(Path.Combine(app, "Orca-PLUS.exe")) == "new");
        Check(File.ReadAllText(Path.Combine(backup, "Orca-PLUS.exe")) == "old");
        Check(File.ReadAllText(Path.Combine(app, "orca_plus_data/Orca/test.txt")) == "private");
        Check(File.ReadAllText(Path.Combine(app, "plugins/test.txt")) == "local");
    }

    static void Main(string[] args)
    {
        Metadata();
        string folder = Path.Combine(Path.GetTempPath(), "plus-test-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try
        {
            Replacement(folder);
            Console.WriteLine("Metadata, integrity, paths, replacement, rollback and data retention OK");
            if (args.Length != 2) return;
            using (var zip = File.OpenRead(args[0]))
            {
                Update.Verify(zip, new Update.Asset { size = zip.Length, digest = args[1] });
                var stage = Path.Combine(folder, "core");
                int last = 0;
                Update.Extract(zip, stage, (status, percent) => { Check(percent >= last); last = percent; });
                Check(last == 91);
                Console.WriteLine("Verified and staged {0} Core files", Directory.GetFiles(stage, "*", SearchOption.AllDirectories).Length);
            }
        }
        finally { Directory.Delete(folder, true); }
    }
}
