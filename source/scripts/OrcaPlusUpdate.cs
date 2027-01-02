using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;

namespace OrcaPlus
{
    public static class Update
    {
        const string Api = "https://api.github.com/repos/drc85/OrcaPlus/releases/latest";
        const string Downloads = "https://github.com/drc85/OrcaPlus/releases/download/";
        const string Launcher = "Orca-PLUS.exe";
        const string Helper = "OrcaPlusUpdate.exe";
        const string Marker = "OrcaPLUS.portable";
        const long MaxDownload = 1024L * 1024 * 1024;
        const long MaxExpanded = 3 * MaxDownload;
        static readonly string Here = new DirectoryInfo(AppDomain.CurrentDomain.BaseDirectory).FullName.TrimEnd('\\');
        static readonly StringComparer Paths = StringComparer.OrdinalIgnoreCase;

        [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr GetProp(IntPtr hwnd, string key);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern uint RegisterWindowMessage(string name);
        [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window, out int pid);
        [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);

        public sealed class Release
        {
            public string tag_name { get; set; }
            public bool draft { get; set; }
            public bool prerelease { get; set; }
            public Asset[] assets { get; set; }
        }

        public sealed class Asset
        {
            public string name { get; set; }
            public string state { get; set; }
            public string browser_download_url { get; set; }
            public long size { get; set; }
            public string digest { get; set; }
        }

        static Version Parse(string label)
        {
            Version version;
            if (!Regex.IsMatch(label ?? "", @"\Av?[0-9]{1,6}\.[0-9]{1,6}\.[0-9]{1,6}\z") ||
                !Version.TryParse(label.TrimStart('v'), out version))
                throw new InvalidDataException();
            return version;
        }

        internal static Asset SelectAsset(Release release, string current)
        {
            if (release == null || release.draft || release.prerelease) throw new InvalidDataException();
            var latest = Parse(release.tag_name);
            if (latest <= Parse(current)) return null;
            var name = "OrcaPlus-" + latest + "-Windows-x64-Portable-Core.zip";
            var asset = (release.assets ?? new Asset[0]).SingleOrDefault(a => a != null && a.name == name);
            if (asset == null || asset.state != "uploaded" || asset.size <= 0 || asset.size > MaxDownload ||
                asset.browser_download_url != Downloads + release.tag_name + "/" + name ||
                !Regex.IsMatch(asset.digest ?? "", @"\Asha256:[0-9a-fA-F]{64}\z"))
                throw new InvalidDataException();
            return asset;
        }

        // Follow only HTTPS redirects to GitHub's release storage. No credentials or local settings.
        static HttpWebResponse Open(string url, bool metadata)
        {
            var uri = new Uri(url);
            for (int i = 0; i < 5; i++)
            {
                if (uri.Scheme != "https" || !uri.IsDefaultPort || uri.UserInfo.Length != 0 ||
                    (metadata ? uri.Host != "api.github.com" :
                     uri.Host != "github.com" && uri.Host != "release-assets.githubusercontent.com" &&
                     uri.Host != "objects.githubusercontent.com" && uri.Host != "github-releases.githubusercontent.com"))
                    throw new InvalidDataException();
                var request = (HttpWebRequest)WebRequest.Create(uri);
                request.UserAgent = "Orca-PLUS-Updater";
                request.Accept = metadata ? "application/vnd.github+json" : "application/octet-stream";
                request.AllowAutoRedirect = false;
                request.Timeout = request.ReadWriteTimeout = metadata ? 12000 : 45000;
                var response = (HttpWebResponse)request.GetResponse();
                if (response.StatusCode == HttpStatusCode.OK) return response;
                using (response)
                {
                    if ((int)response.StatusCode < 300 || (int)response.StatusCode >= 400 ||
                        String.IsNullOrEmpty(response.Headers["Location"])) throw new InvalidDataException();
                    uri = new Uri(uri, response.Headers["Location"]);
                }
            }
            throw new InvalidDataException();
        }

        static Release Latest()
        {
            using (var response = Open(Api, true))
            using (var reader = new StreamReader(response.GetResponseStream()))
            {
                var buffer = new char[1024 * 1024];
                int count = reader.ReadBlock(buffer, 0, buffer.Length);
                if (count == buffer.Length) throw new InvalidDataException();
                return new JavaScriptSerializer().Deserialize<Release>(new string(buffer, 0, count));
            }
        }

        static string Hash(byte[] bytes) { return BitConverter.ToString(bytes).Replace("-", "").ToLowerInvariant(); }

        internal static void Verify(Stream stream, Asset asset)
        {
            stream.Position = 0;
            using (var sha = SHA256.Create())
                if (stream.Length != asset.size ||
                    !String.Equals("sha256:" + Hash(sha.ComputeHash(stream)), asset.digest, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException();
            stream.Position = 0;
        }

        static void Download(Asset asset, Stream output, Action<string, int> progress)
        {
            progress("Downloading update", 1);
            using (var response = Open(asset.browser_download_url, false))
            using (var input = response.GetResponseStream())
            {
                if (response.ContentLength >= 0 && response.ContentLength != asset.size) throw new InvalidDataException();
                var buffer = new byte[128 * 1024];
                int count;
                while ((count = input.Read(buffer, 0, buffer.Length)) > 0)
                {
                    if (output.Length + count > asset.size) throw new InvalidDataException();
                    output.Write(buffer, 0, count);
                    progress("Downloading update", 1 + (int)(output.Length * 68 / asset.size));
                }
            }
            progress("Verifying download", 70);
            Verify(output, asset);
        }

        // Only the two packaged runtime trees and named application files belong to Core.
        // In particular, never extract into or replace orca_plus_data or a local plugin folder.
        internal static string EntryName(string entry)
        {
            const string prefix = "Orca-PLUS/";
            if (!entry.StartsWith(prefix, StringComparison.Ordinal) || entry.Contains('\\')) throw new InvalidDataException();
            string path = entry.Substring(prefix.Length);
            if (path.Length == 0) return "";
            if (path.EndsWith("/")) path = path.Substring(0, path.Length - 1);
            string[] parts = path.Split('/');
            foreach (var part in parts)
                if (part.Length == 0 || part.EndsWith(".") || part.EndsWith(" ") ||
                    part.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 ||
                    Regex.IsMatch(part, @"\A(?:con|prn|aux|nul|com[0-9]|lpt[0-9])(?:\.|\z)", RegexOptions.IgnoreCase))
                    throw new InvalidDataException();
            if (parts[0] != "resources" && parts[0] != "python" &&
                (parts.Length != 1 || (path != Launcher && path != Helper && path != Marker &&
                 path != "LICENSE.txt" && path != "START-HERE.txt" && !path.EndsWith(".dll", StringComparison.OrdinalIgnoreCase))))
                throw new InvalidDataException();
            return path.Replace('/', '\\');
        }

        internal static void Extract(Stream zip, string stage, Action<string, int> progress)
        {
            Directory.CreateDirectory(stage);
            using (var archive = new ZipArchive(zip, ZipArchiveMode.Read, true))
            {
                if (archive.Entries.Count > 100000) throw new InvalidDataException();
                long total = archive.Entries.Sum(e => e.Length);
                if (total <= 0 || total > MaxExpanded) throw new InvalidDataException();
                long written = 0;
                var buffer = new byte[65536];
                foreach (var entry in archive.Entries)
                {
                    string name = EntryName(entry.FullName);
                    if (entry.FullName.EndsWith("/")) continue;
                    string target = Path.Combine(stage, name);
                    Directory.CreateDirectory(Path.GetDirectoryName(target));
                    // CreateNew also rejects collisions on case-insensitive file systems.
                    // ZIP links are never materialized as filesystem links.
                    using (var src = entry.Open())
                    using (var dest = new FileStream(target, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                    {
                        int count;
                        while ((count = src.Read(buffer, 0, buffer.Length)) != 0)
                        {
                            if (dest.Length + count > entry.Length) throw new InvalidDataException();
                            dest.Write(buffer, 0, count);
                            written += count;
                        }
                        if (dest.Length != entry.Length) throw new InvalidDataException();
                    }
                    progress("Preparing files", 71 + (int)(written * 20 / total));
                }
            }
            foreach (string file in new[] { Launcher, Helper, Marker, "OrcaSlicer.dll", @"python\python.exe",
                                            @"resources\orca_plus\monitor\PlusMonitor.exe" })
                if (new FileInfo(Path.Combine(stage, file)).Length == 0) throw new InvalidDataException();
        }

        static bool Portable(string root)
        {
            return File.Exists(Path.Combine(root, Marker)) && File.Exists(Path.Combine(root, Launcher)) &&
                   File.Exists(Path.Combine(root, Helper)) && File.Exists(Path.Combine(root, "OrcaSlicer.dll"));
        }

        static bool OwnWindow(IntPtr window, int pid)
        {
            int owner;
            return window != IntPtr.Zero && GetWindowThreadProcessId(window, out owner) != 0 && owner == pid;
        }

        static void RequireSingleInstance(string root, int except)
        {
            foreach (var process in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(Launcher)))
                using (process)
                {
                    if (process.Id == except || process.HasExited) continue;
                    try
                    {
                        if (Paths.Equals(process.MainModule.FileName, Path.Combine(root, Launcher)))
                            throw new UpdateError("Close the other Orca PLUS windows and printer tabs, then check for updates again.");
                    }
                    catch (InvalidOperationException) { if (!process.HasExited) throw; }
                }
        }

        // Let Orca ask about unsaved work and active jobs. A veto or a timeout leaves the install alone.
        static void CloseEditor(Process editor, IntPtr frame)
        {
            var bar = GetProp(frame, "OrcaPLUS.TabBar");
            var message = RegisterWindowMessage("OrcaPLUS.UpdateClose.v1");
            int id = Process.GetCurrentProcess().Id;
            using (var cancel = new EventWaitHandle(false, EventResetMode.ManualReset, @"Local\OrcaPLUS.UpdateCancel." + id))
            {
                if (editor.HasExited || !OwnWindow(frame, editor.Id) || !OwnWindow(bar, editor.Id) || message == 0 ||
                    !PostMessage(bar, message, new IntPtr(id), IntPtr.Zero))
                    throw new UpdateError("Orca PLUS could not close. Please try again when the workspace is ready.");
                var clock = Stopwatch.StartNew();
                while (!editor.WaitForExit(150))
                {
                    if (cancel.WaitOne(0)) throw new OperationCanceledException();
                    if (clock.Elapsed.TotalMinutes >= 3)
                        throw new UpdateError("Orca PLUS is still running. The update was postponed.");
                }
                // A veto takes precedence even if the user then immediately exits.
                if (cancel.WaitOne(0)) throw new OperationCanceledException();
            }
        }

        static void Move(string from, string to)
        {
            bool directory = Directory.Exists(from);
            // The camera monitor and antivirus scanners can briefly hold files after exit.
            for (int attempt = 0; ; ++attempt)
            {
                try
                {
                    if (directory) Directory.Move(from, to);
                    else File.Move(from, to);
                    return;
                }
                catch (Exception e)
                {
                    if (attempt >= 30 || !(e is IOException || e is UnauthorizedAccessException) ||
                        File.Exists(to) || Directory.Exists(to)) throw;
                    Thread.Sleep(200);
                }
            }
        }

        sealed class UpdateError : Exception
        {
            public UpdateError(string message) : base(message) { }
        }

        // Stage, backup and install share one volume. Undo each completed rename in reverse order.
        // Never delete a backup on a failed rollback.
        internal static void Apply(string root, string stage, string backup, Action restart)
        {
            Directory.CreateDirectory(backup);
            var undo = new Stack<Action>();
            try
            {
                var files = Directory.GetFileSystemEntries(stage)
                    .OrderBy(x => Paths.Equals(Path.GetFileName(x), Launcher) ? 0 : 1).ToArray();
                foreach (var source in files)
                {
                    string name = Path.GetFileName(source);
                    EntryName("Orca-PLUS/" + name);
                    string target = Path.Combine(root, name);
                    if (File.Exists(target) || Directory.Exists(target))
                    {
                        if ((File.GetAttributes(target) & FileAttributes.ReparsePoint) != 0 ||
                            Directory.Exists(source) != Directory.Exists(target))
                            throw new InvalidDataException();
                        string old = Path.Combine(backup, name);
                        Move(target, old);
                        undo.Push(() => Move(old, target));
                    }
                }
                // Restore the launcher last so the folder cannot start midway through the swap.
                foreach (var source in files.Reverse())
                {
                    string target = Path.Combine(root, Path.GetFileName(source));
                    Move(source, target);
                    undo.Push(() => Move(target, source));
                }
                restart();
            }
            catch
            {
                bool restored = true;
                while (undo.Count > 0)
                    try { undo.Pop()(); } catch { restored = false; }
                if (!restored)
                    throw new UpdateError("Recovery could not finish. Keep the backup in " +
                        Path.GetFileName(Path.GetDirectoryName(backup)) + @"\previous next to Orca PLUS.");
                throw;
            }
        }

        delegate bool WindowVisitor(IntPtr hwnd, IntPtr context);
        [DllImport("user32.dll")] static extern bool EnumWindows(WindowVisitor visitor, IntPtr context);

        static bool Ready(int pid)
        {
            bool found = false;
            EnumWindows((hwnd, context) => {
                if (OwnWindow(hwnd, pid) && OwnWindow(GetProp(hwnd, "OrcaPLUS.TabBar"), pid))
                    found = true;
                return !found;
            }, IntPtr.Zero);
            return found;
        }

        static bool Restart(string root)
        {
            var start = new ProcessStartInfo(Path.Combine(root, Launcher)) { WorkingDirectory = root, UseShellExecute = false };
            var env = start.EnvironmentVariables;
            foreach (string key in env.Keys.Cast<string>().ToArray())
                if (key.StartsWith("ORCA_PLUS_", StringComparison.OrdinalIgnoreCase)) env.Remove(key);
            env["APPDATA"] = Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData);
            env["LOCALAPPDATA"] = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            env["ORCA_PLUS_SKIP_UPDATE"] = "1";
            using (var process = Process.Start(start))
            {
                if (process == null) throw new IOException();
                // A splash screen alone is not evidence that the workspace loaded.
                // Only roll back once the child is known to have exited.
                try
                {
                    for (int i = 0; i < 360; ++i)
                    {
                        if (process.WaitForExit(250)) throw new IOException();
                        if (Ready(process.Id)) return true;
                    }
                    return false;
                }
                catch (InvalidOperationException) { return false; }
                catch (System.ComponentModel.Win32Exception) { return false; }
            }
        }

        static void RemoveTree(string directory)
        {
            // Only our freshly-created work directory's stage and completed backup are disposable.
            try { if (Directory.Exists(directory)) Directory.Delete(directory, true); }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }

        static void Install(string root, Process editor, IntPtr frame, string current, string tag, Action<string,int> progress)
        {
            string stage = Path.Combine(Here, "new");
            string backup = Path.Combine(Here, "previous");
            if (Directory.Exists(stage) || Directory.Exists(backup)) throw new InvalidDataException();
            try
            {
                // Re-read GitHub in the independent worker. Never trust a URL, digest or path from the command line.
                var release = Latest();
                var asset = SelectAsset(release, current);
                if (asset == null || release.tag_name != tag) throw new InvalidDataException();
                using (var zip = new FileStream(Path.Combine(Here, "core.zip"), FileMode.CreateNew,
                    FileAccess.ReadWrite, FileShare.None, 131072, FileOptions.DeleteOnClose))
                {
                    Download(asset, zip, progress);
                    Extract(zip, stage, progress);
                }
                var header = File.ReadLines(Path.Combine(stage, "START-HERE.txt")).FirstOrDefault();
                if (header == null || !header.StartsWith("Orca+ " + Parse(tag) + " |", StringComparison.Ordinal))
                    throw new InvalidDataException();

                if (editor.HasExited) throw new OperationCanceledException();
                RequireSingleInstance(root, editor.Id);
                progress("Closing Orca PLUS", 92);
                CloseEditor(editor, frame);
                RequireSingleInstance(root, -1);
                progress("Installing update", 95);
                bool ready = false;
                try
                {
                    Apply(root, stage, backup, () => {
                        progress("Restarting Orca PLUS", 99);
                        ready = Restart(root);
                    });
                }
                catch (UpdateError) { throw; }
                catch
                {
                    Restart(root);
                    throw new UpdateError("Installation failed. Your previous version has been restored.");
                }
                if (!ready)
                    throw new UpdateError("Orca PLUS has not finished starting. The previous version is in " +
                        Path.GetFileName(Here) + @"\previous next to the application.");
                progress("Restarting Orca PLUS", 100);
                RemoveTree(backup);
            }
            finally { RemoveTree(stage); }
        }

        static bool WorkName(string name) { return Regex.IsMatch(name, @"\A\.plus-[0-9a-f]{32}\z"); }

        static void Cleanup(string name)
        {
            if (!WorkName(name)) return;
            string folder = Path.Combine(Here, name);
            if (!Directory.Exists(folder) || (File.GetAttributes(folder) & FileAttributes.ReparsePoint) != 0) return;
            for (int i = 0; i < 40; ++i)
            {
                try
                {
                    File.Delete(Path.Combine(folder, Helper));
                    Directory.Delete(folder, false);
                    return;
                }
                catch (Exception e)
                {
                    if (!(e is IOException || e is UnauthorizedAccessException)) return;
                    Thread.Sleep(125);
                }
            }
        }

        static void StartHelper(string folder, string args)
        {
            var start = new ProcessStartInfo(Path.Combine(folder, Helper), args)
                { WorkingDirectory = folder, UseShellExecute = false, CreateNoWindow = true };
            using (var process = Process.Start(start))
                if (process == null) throw new IOException();
        }

        static void Check(string mode, string current, Process editor, IntPtr frame)
        {
            bool manual = mode == "--check";
            var release = Latest();
            var asset = SelectAsset(release, current);
            if (editor.HasExited || !OwnWindow(frame, editor.Id)) return;
            if (asset == null)
            {
                if (manual) UpdateDialog.Notice("Orca PLUS " + current + " is up to date.", false);
                return;
            }
            if (!Portable(Here) || !Paths.Equals(editor.MainModule.FileName, Path.Combine(Here, Launcher)))
            {
                if (manual) UpdateDialog.Notice("Orca PLUS " + release.tag_name +
                    " is available. Automatic installation requires the Windows Portable Core build.", false);
                return;
            }
            if (mode != "--auto" && !UpdateDialog.Ask(Parse(release.tag_name).ToString())) return;
            if (editor.HasExited) return;
            RequireSingleInstance(Here, editor.Id);
            // The installed helper itself must be replaceable. Run an identical copy from the staging folder.
            string name = ".plus-" + Guid.NewGuid().ToString("N");
            string work = Path.Combine(Here, name);
            try
            {
                Directory.CreateDirectory(work);
                File.Copy(Path.Combine(Here, Helper), Path.Combine(work, Helper));
                StartHelper(work, "--install " + current + " " + editor.Id + " " + frame.ToInt64() + " " + release.tag_name);
            }
            catch
            {
                try { Cleanup(name); } catch { }
                throw new UpdateError("Could not start the installer. Check that the Orca PLUS folder is writable.");
            }
        }

        static string ErrorMessage(Exception error)
        {
            if (error is UpdateError) return error.Message;
            if (error is WebException) return "Could not reach the Orca PLUS release on GitHub. Try again later.";
            if (error is InvalidDataException)
                return "The release or ZIP could not be verified. No update was installed.";
            return "Could not complete the update. Check free disk space and folder permissions, then try again.";
        }

        static int RunWorker(string root, Process editor, IntPtr frame, string current, string tag)
        {
            Exception failure = null;
            using (var dialog = new UpdateDialog())
            {
                dialog.Shown += async delegate {
                    try
                    {
                        int last = -1;
                        await Task.Run(() => Install(root, editor, frame, current, tag, (status, percent) => {
                            if (percent == last) return;
                            last = percent;
                            dialog.BeginInvoke(new Action(() => {
                                dialog.SetProgress(status, percent);
                                if (percent == 100) dialog.Hide();
                            }));
                        }));
                    }
                    catch (OperationCanceledException) { }
                    catch (Exception e) { failure = e; }
                    finally { dialog.Close(); }
                };
                Application.Run(dialog);
            }
            if (failure == null) return 0;
            UpdateDialog.Notice(ErrorMessage(failure), true);
            return 1;
        }

        [STAThread]
        public static int Main(string[] args)
        {
            if (args.Length == 1 && args[0] == "--test")
                return Parse("v1.10.0") > Parse("1.9.9") &&
                    SelectAsset(new Release { tag_name = "v1.0.3" }, "1.0.3") == null ? 0 : 1;
            if (args.Length == 2 && args[0] == "--cleanup")
            {
                try { Cleanup(args[1]); } catch { return 1; }
                return 0;
            }
            bool worker = args.Length == 5 && args[0] == "--install";
            if (!worker && (args.Length != 4 ||
                (args[0] != "--auto" && args[0] != "--ask" && args[0] != "--check"))) return 1;

            SetProcessDPIAware();
            Application.EnableVisualStyles();
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
            string root = Here;
            bool cleanup = false;
            try
            {
                int pid;
                long window;
                if (!Int32.TryParse(args[2], out pid) || !Int64.TryParse(args[3], out window)) return 1;
                var frame = new IntPtr(window);
                if (worker)
                {
                    if (!WorkName(Path.GetFileName(Here)) || (File.GetAttributes(Here) & FileAttributes.ReparsePoint) != 0)
                        return 1;
                    root = Directory.GetParent(Here).FullName;
                    if (!Portable(root) || Parse(args[4]) <= Parse(args[1])) return 1;
                }
                string id;
                using (var sha = SHA256.Create()) id = Hash(sha.ComputeHash(Encoding.UTF8.GetBytes(root.ToUpperInvariant())));
                using (var gate = new Mutex(false, @"Local\OrcaPLUS.Update." + id))
                {
                    try { if (!gate.WaitOne(worker ? 10000 : 0)) return 0; }
                    catch (AbandonedMutexException) { }
                    try
                    {
                        using (var editor = Process.GetProcessById(pid))
                        {
                            if (!OwnWindow(frame, pid) ||
                                !Paths.Equals(Path.GetDirectoryName(editor.MainModule.FileName), root)) return 1;
                            if (worker)
                            {
                                if (!Paths.Equals(editor.MainModule.FileName, Path.Combine(root, Launcher))) return 1;
                                cleanup = true;
                                return RunWorker(root, editor, frame, args[1], args[4]);
                            }
                            Check(args[0], args[1], editor, frame);
                            return 0;
                        }
                    }
                    finally { gate.ReleaseMutex(); }
                }
            }
            catch (Exception e)
            {
                // A failed background check must not interrupt offline work.
                if (worker || args[0] == "--check" || e is UpdateError) UpdateDialog.Notice(ErrorMessage(e), true);
                return 1;
            }
            finally
            {
                if (cleanup)
                    try { StartHelper(root, "--cleanup " + Path.GetFileName(Here)); } catch { }
            }
        }
    }
}
