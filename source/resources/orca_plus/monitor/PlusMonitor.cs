using System;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using System.Drawing;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Web.Script.Serialization;
namespace OrcaMultiPrinterTabs {
internal class Workspace {internal Process Process; internal string Printer;}
internal static class Native {
 [StructLayout(LayoutKind.Sequential)] internal struct WindowRect{public int Left,Top,Right,Bottom;}
 [DllImport("user32.dll")]internal static extern uint GetWindowThreadProcessId(IntPtr window,out uint pid);
 [DllImport("user32.dll")]internal static extern bool GetWindowRect(IntPtr window,out WindowRect rect);
}
public partial class App {
 internal Printer HoverPrinter(Preset x,Config draft=null){
  if(!x.IsBambu)return Resolve(x,draft);
  if(x.Name!=DeviceReader.CameraPreset)return null;
  // Status polling can be unavailable while a real Bambu still is available.
  // Prefer this process's Device binding over an inferred same-model LAN device.
  var source=RuleFor(draft??cfg,x).Source;
  bool automatic=String.IsNullOrEmpty(source)||source.StartsWith("Automatic");
  if(automatic&&linked!=null&&linkedPreset==x.Name&&linked.Device!=null&&
     linked.Device.Pid==DeviceReader.CameraProcessId)return linked;
  var printer=Resolve(x,draft);
  return printer!=null&&printer.Bambu&&!String.IsNullOrEmpty(printer.Serial)?printer:null;
 }
 internal void Report(string file,Preset x){
  var p=Resolve(x);Tracker t;
  if(p!=null&&live.TryGetValue(p,out t)&&t.Printing){
   PlusMonitor.Write(file,js.Serialize(new {name=p.Title,percent=t.Percent,minutes=t.Minutes}));
  }else if(File.Exists(file)) File.Delete(file);
 }
}
static class PlusMonitor{
 internal static void Write(string file,string value){
  File.WriteAllText(file+".new",value,new System.Text.UTF8Encoding(false));
  if(File.Exists(file))File.Replace(file+".new",file,null);else File.Move(file+".new",file);
 }
 internal static bool PublishCamera(string path,Bitmap shot){
  // The physical printer can change even when the process and preset do not.
  if(!DeviceReader.StillCurrent(shot)){File.Delete(path+".new");return false;}
  if(File.Exists(path))File.Replace(path+".new",path,null);else File.Move(path+".new",path);
  if(DeviceReader.StillCurrent(shot))return true;
  File.Delete(path);
  return false;
 }
 [STAThread] static void Main(string[] args){
  if(args.Length!=4)return;
  Application.EnableVisualStyles();
  var parent=Process.GetProcessById(int.Parse(args[0]));
  var owner=new Control();var handle=owner.Handle;
  var app=new App(owner);var json=new JavaScriptSerializer();
  string folder=args[3],source=Path.Combine(folder,"preset.json"),image=Path.Combine(folder,"cam.jpg");
  DeviceReader.SetRoot(args[1]);DeviceReader.CameraDir=folder;DeviceReader.CameraProcessId=parent.Id;
  // The cache directory is PID-based. Reject captures left by a previous process.
  DeviceReader.CameraSessionUtc=parent.StartTime.ToUniversalTime().AddSeconds(-1);
  string last="";bool reading=false;DateTime next=DateTime.MinValue;
  var w=new Workspace{Process=parent};
  var tick=new System.Windows.Forms.Timer{Interval=300};
  tick.Tick+=async delegate{
   if(parent.HasExited){tick.Stop();app.Stop();Application.ExitThread();return;}
   try{
    string text=File.ReadAllText(source);
    if(last!=text){
     var presets=json.Deserialize<Preset[]>(text);
     if(presets==null||presets.Length==0)return;
     w.Printer=presets[0].Name;DeviceReader.CameraPreset=w.Printer;
     if(File.Exists(image))File.Delete(image);
     app.items=presets.GroupBy(q=>q.Name).ToDictionary(q=>q.Key,q=>q.First());
     app.RefreshConnections(owner,Profiles.Read(args[1],app.items.Values,args[2]));
     last=text;
    }
    var x=app.items[w.Printer];
    app.Reload();
    app.NativeAlerts(folder);
    await app.Request(folder);
    if(parent.HasExited)return;
    if(DateTime.UtcNow<next)return;next=DateTime.UtcNow.AddMilliseconds(900);
    if(x.IsBambu)app.ReadDevice(w);
    app.Report(Path.Combine(folder,"status.json"),x);
    if(reading||DateTime.UtcNow-File.GetLastWriteTimeUtc(Path.Combine(folder,"watch"))>TimeSpan.FromSeconds(4))return;
    var choice=app.PhotoFor(x);var p=choice.Custom?app.Resolve(x):app.HoverPrinter(x);
    if(p==null&&choice.Custom)p=new Printer{Name=x.Name};
    if(p==null){
     if(x.IsBambu&&!choice.Custom&&File.Exists(image))File.Delete(image);
     return;
    }
    reading=true;
    try{
     var preset=w.Printer;
     using(var shot=await Task.Run(()=>{
      if(x.IsBambu&&!choice.Custom)return DeviceReader.LastCamera(p,false,preset);
      return App.TestFrame(p,choice);
     })){
      if(preset!=w.Printer||parent.HasExited)return;
      if(shot==null){
       if(x.IsBambu&&!choice.Custom&&File.Exists(image))File.Delete(image);
       return;
      }
      shot.Save(image+".new",System.Drawing.Imaging.ImageFormat.Jpeg);
      PublishCamera(image,shot);
     }
    }finally{reading=false;}
   }catch(Exception e){try{File.WriteAllText(Path.Combine(folder,"last-error.txt"),e.GetType().Name);}catch{}}
  };
  tick.Start();Application.Run();
  foreach(string key in new[]{"lastcam.jpg","lastcam.json","cam.jpg","status.json","watch","preset.json","settings","preview.jpg","preview.json","result.json","tone.json"})
   try{File.Delete(Path.Combine(folder,key));}catch{}
 }
}
}