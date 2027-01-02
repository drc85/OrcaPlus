using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using Timer=System.Windows.Forms.Timer;
namespace OrcaMultiPrinterTabs {
public class Rule {
 public string Source="";
 public string[] Sounds;
 public bool[] Muted;
}
public partial class App {
 readonly JavaScriptSerializer js=new JavaScriptSerializer();
 readonly Dictionary<Printer,Tracker> live=new Dictionary<Printer,Tracker>();
 readonly CancellationTokenSource stop=new CancellationTokenSource();
 readonly PresetList list=new PresetList();
 internal Dictionary<string,Preset> items=new Dictionary<string,Preset>();
 // Each tab has its own monitor. Share only event timestamps for this Windows
 // session. The last process closing the mapping removes it automatically.
 readonly Dictionary<string,System.IO.MemoryMappedFiles.MemoryMappedFile> claims=new Dictionary<string,System.IO.MemoryMappedFiles.MemoryMappedFile>();
 readonly Dictionary<string,long> localClaims=new Dictionary<string,long>();
 internal bool Claim(Printer p,bool bad,long started){
  string id=(p.Bambu?"Bambu/"+p.Name:"Host/"+p.BaseUrl).Trim().ToUpperInvariant();
  string key;
  using(var sha=System.Security.Cryptography.SHA256.Create())
   key=@"Local\OrcaPlus.Notify."+BitConverter.ToString(sha.ComputeHash(System.Text.Encoding.UTF8.GetBytes(id))).Replace("-","");
  string local=key+(bad?".error":".done");
  long now=DateTime.UtcNow.Ticks;
  long previous;
  if(localClaims.TryGetValue(local,out previous)&&previous>=started)return false;
  try{
   using(var gate=new Mutex(false,key+".lock")){
    try{if(!gate.WaitOne(250))return false;}catch(AbandonedMutexException){}
    try{
     System.IO.MemoryMappedFiles.MemoryMappedFile map;
     if(!claims.TryGetValue(key,out map))
      claims[key]=map=System.IO.MemoryMappedFiles.MemoryMappedFile.CreateOrOpen(key,16);
     using(var mem=map.CreateViewAccessor()){
      int offset=bad?8:0;
      if(mem.ReadInt64(offset)>=started)return false;
      mem.Write(offset,now);
     }
    }finally{gate.ReleaseMutex();}
   }
  }catch(IOException){}catch(UnauthorizedAccessException){}
  localClaims[local]=now;
  return true;
 }
 // Use the bundled Bambu HMS catalog. With no model ID, only show a
 // description shared by all matching catalogs. Never guess a model.
 internal static string ErrorDetail(string text,string serial,string folder){
  uint code;
  if(text==null||!text.StartsWith("Error code ")||!UInt32.TryParse(text.Substring(11),out code)||code==0)return text;
  string hex=code.ToString("X8");
  try{
   var paths=Directory.GetFiles(folder,"hms_en_*.json");
   string first=String.IsNullOrEmpty(serial)||serial.Length<3?"":"hms_en_"+serial.Substring(0,3)+".json";
   var exact=paths.FirstOrDefault(x=>Path.GetFileName(x)==first);
   string found=null;
   foreach(string path in exact==null?paths:new[]{exact}){
    var data=File.ReadAllText(path);
    if(!data.Contains(hex))continue;
    var doc=new JavaScriptSerializer().Deserialize<HmsCatalog>(data);
    var row=doc.data.device_error.en.FirstOrDefault(r=>r.ecode==hex);
    if(row==null||String.IsNullOrWhiteSpace(row.intro))continue;
    if(found!=null&&row.intro!=found)return "Printer error "+hex;
    found=row.intro;
   }
   if(found!=null)return found+"  ("+hex+")";
  }catch(Exception){}
  return "Printer error "+hex;
 }
 class HmsCatalog {public HmsData data{get;set;}}
 class HmsData {public HmsErrors device_error{get;set;}}
 class HmsErrors {public HmsEntry[] en{get;set;}}
 class HmsEntry {public string ecode{get;set;}public string intro{get;set;}}
 async void LiveAlert(Printer p,Preset x,bool bad,string job,string msg,long started){
  if(p.Bambu&&bad){
   // A FAILED packet can precede its code. Allow the native status and
   // translated HMS reason to arrive before displaying an unknown fault.
   if(msg=="The printer stopped without reporting a reason.")await Task.Delay(3400);
   if(stop.IsCancellationRequested)return;
  }
  if(!Claim(p,bad,started))return;
  if(p.Bambu && bad && msg.StartsWith("Error code ")){
   string folder=Path.GetFullPath(Path.Combine(Application.StartupPath,"..","..","hms"));
   msg=await Task.Run(()=>ErrorDetail(msg,p.Serial,folder));
  }
  if(!stop.IsCancellationRequested)Popup(p,bad,job,msg,Tone(x,bad),Camera(cfg,x));
 }
 internal class NativeAlert {public string Name{get;set;} public bool Bad{get;set;} public string Reason{get;set;} public long AgeMs{get;set;}}
 internal void NativeAlerts(string folder){
  foreach(string path in Directory.GetFiles(folder,"alert-*.json")){
   var stamp=File.GetLastWriteTimeUtc(path);
   string text=File.ReadAllText(path);
   File.Delete(path);
   if(stamp<DeviceReader.CameraSessionUtc || DateTime.UtcNow-stamp>TimeSpan.FromSeconds(20))continue;
   var e=js.Deserialize<NativeAlert>(text);
   if(e==null||String.IsNullOrWhiteSpace(e.Name)||e.AgeMs<0||e.AgeMs>TimeSpan.FromDays(365).TotalMilliseconds)continue;
   var x=items.Values.FirstOrDefault(q=>q.IsBambu && Resolve(q)!=null && Resolve(q).Name==e.Name);
   var p=x==null?new Printer{Name=e.Name,Bambu=true}:Resolve(x);
   if(p==null || !Claim(p,e.Bad,stamp.AddMilliseconds(-e.AgeMs).Ticks))continue;
   Popup(p,e.Bad,"",e.Reason??"",x==null?"":Tone(x,e.Bad),x==null?new CameraChoice():Camera(cfg,x));
  }
 }


 readonly Control remoteOwner;
 internal App(Control owner){
  remoteOwner=owner;
  cfg=new Config();
  try{
   Directory.CreateDirectory(Dir);
   string path=File.Exists(file)?file:Path.Combine(Dir,"settings.json");
   if(File.Exists(path))cfg=js.Deserialize<Config>(File.ReadAllText(path))??new Config();
  }catch{}
  cfg.Printers=new Printer[0];
 }
 readonly Dictionary<Printer,CancellationTokenSource> polling=new Dictionary<Printer,CancellationTokenSource>();
 internal void RefreshConnections(Control owner,List<Printer> discovered){
  var previous=cfg.Printers;var next=new List<Printer>();
  foreach(var candidate in discovered){
   var p=previous.FirstOrDefault(x=>x.SameConnection(candidate)&&!next.Contains(x));
   if(p==null)p=candidate;
   else {p.Model=candidate.Model;p.Aliases=candidate.Aliases;}
   next.Add(p);
   if(polling.ContainsKey(p))continue;
   var session=CancellationTokenSource.CreateLinkedTokenSource(stop.Token);
   polling[p]=session;
   var cancel=session.Token;
   Tracker t=new Tracker();live[p]=t;
   // Capture one stable source and tracker for this session.
   Printer device=p;
   t.Alert=(bad,job,msg)=>{
    long started=t.Started;
    try{owner.BeginInvoke((Action)delegate{
     if(cancel.IsCancellationRequested)return;
     var profile=items.Values.FirstOrDefault(x=>x.Name==device.Name&&Resolve(x)==device)??items.Values.FirstOrDefault(x=>Resolve(x)==device);
     if(profile!=null)LiveAlert(device,profile,bad,job,msg,started);
    });}catch(InvalidOperationException){}
   };
   Task.Run(()=>{
    try{
     while(!cancel.IsCancellationRequested){
      int pause=3000;
      try{if(device.Bambu)device.Mqtt(t,cancel);else device.PollHttp(t);}
      catch{t.Status="Unavailable";Interlocked.Exchange(ref t.Seen,0);pause=7000;}
      if(cancel.WaitHandle.WaitOne(pause))return;
     }
    }finally{session.Dispose();}
   });
  }
  cfg.Printers=next.ToArray();
  foreach(var p in previous.Where(x=>!next.Contains(x))){
   CancellationTokenSource session;
   if(polling.TryGetValue(p,out session)){try{session.Cancel();}catch(ObjectDisposedException){}polling.Remove(p);}
   live.Remove(p);
  }
 }

 internal Printer linked;
 internal string linkedPreset="";
 internal Tracker linkedStatus;
 bool busy;
 DateTime nextRead;
 internal async void ReadDevice(Workspace w){
  if(busy||DateTime.UtcNow<nextRead)return;
  nextRead=DateTime.UtcNow.AddSeconds(3);
  if(w==null){if(linked!=null){linked.Device.ForgetFrame();live.Remove(linked);}linked=null;linkedPreset="";return;}
  int pid=w.Process.Id;
  if(linked==null||linked.Device.Pid!=pid||linkedPreset!=w.Printer){
   if(linked!=null){linked.Device.ForgetFrame();live.Remove(linked);}
   linked=new Printer{Device=new DeviceReader(pid),Bambu=true,Enabled=true,Name="Orca Device"};
   linkedStatus=new Tracker();live[linked]=linkedStatus;
  }
  linkedPreset=w.Printer;
  var t=linkedStatus;var p=linked;string preset=linkedPreset;
  var x=items[preset];
  bool alert=false,bad=false;string job="",message="";
  t.Alert=(b,j,m)=>{alert=true;bad=b;job=j;message=m;};
  busy=true;
  try{
   await Task.Run(()=>p.Device.Poll(t,p));
   if(!stop.IsCancellationRequested&&alert&&w.Printer==preset&&Resolve(x)==p){
    LiveAlert(p,x,bad,job,message,t.Started);
   }
  }catch{t.Status="Unavailable";Interlocked.Exchange(ref t.Seen,0);}
  finally{busy=false;}
 }
 internal void Stop(){stop.Cancel();foreach(var map in claims.Values)map.Dispose();claims.Clear();}
 internal static Rule RuleFor(Config c,Preset x){
  Rule rule;
  if(!c.Rules.TryGetValue(x.Key,out rule))c.Rules[x.Key]=rule=new Rule();
  if(rule.Sounds==null||rule.Sounds.Length!=2)rule.Sounds=(string[])c.Sounds.Clone();
  return rule;
 }
 internal static CameraChoice Camera(Config c,Preset x){
  CameraChoice v;if(!c.Cameras.TryGetValue(x.Key,out v)||v==null)c.Cameras[x.Key]=v=new CameraChoice();v.Normalize();if(x.IsBambu&&!v.Custom)v.Mode=2;return v;
 }
 static string Id(Printer p){return p.Device!=null?"Orca Device  /  "+p.Name:(p.Bambu?"Bambu LAN":p.Octo?"OctoPrint":"Moonraker")+"  /  "+p.Name;}
 internal static bool Allowed(Preset x,Printer p){
  return x.IsBambu ? p.Bambu&&x.Matches(p) : !p.Bambu;
 }
 internal static string[] StatusOptions(Preset x,Printer[] printers){
  return new[]{x.IsBambu?"Automatic  /  Orca Device / Bambu LAN":"Automatic"}.Concat(printers.Where(p=>Allowed(x,p)).Select(Id)).ToArray();
 }
 internal Printer Resolve(Preset x,Config draft=null){
  if(x==null)return null;
  var source=RuleFor(draft??cfg,x).Source;
  if(x.IsBambu){
   if(linked!=null&&linkedPreset==x.Name&&(String.IsNullOrEmpty(source)||!source.StartsWith("Bambu LAN"))&&(Interlocked.Read(ref linkedStatus.Seen)>0||linked.Device.HasFrame))return linked;
   var compatible=cfg.Printers.Where(p=>p.Bambu&&x.Matches(p)).ToArray();
   if(String.IsNullOrEmpty(source)||!source.StartsWith("Bambu LAN"))return list.Resolve(x,compatible);
   var selected=compatible.Where(p=>Id(p)==source).ToArray();
   return selected.Length==1?selected[0]:null;
  }
  // A manually selected status connection is an explicit choice.
  if(!String.IsNullOrEmpty(source)){
   var chosen=cfg.Printers.Where(p=>Allowed(x,p)&&Id(p)==source).ToArray();
   if(chosen.Length==1)return chosen[0];
   // A stale saved mapping must not prevent use of the current Orca IP.
  }
  var exact=list.Resolve(x,cfg.Printers.Where(p=>Allowed(x,p)).ToArray());
  bool native=linked!=null&&linkedPreset==x.Name&&(Interlocked.Read(ref linkedStatus.Seen)>0||linked.Device.HasFrame)&&
   (x.IsBambu||String.Equals(linked.Name,x.Name,StringComparison.OrdinalIgnoreCase)||String.Equals(linked.Name,x.Model,StringComparison.OrdinalIgnoreCase));
  // Keep the native Orca camera path used by Bambu in 3.3.3; use the
  // configured HTTP source first for other systems, then Orca Device.
  if(native&&(exact==null||exact.Bambu)){linked.Fallback=exact;return linked;}
  return exact;
 }
 internal CameraChoice PhotoFor(Preset x){return Camera(cfg,x);}
 internal Tracker Status(Preset x){
  var p=Resolve(x);if(p==null)return null;
  Tracker t;if(!live.TryGetValue(p,out t))return null;return DateTime.UtcNow.Ticks-Interlocked.Read(ref t.Seen)<TimeSpan.FromSeconds(p.Bambu?45:10).Ticks?t:null;
 }
 internal static Bitmap TestFrame(Printer p,CameraChoice c){
  if(p.Device==null||c.Custom)return p.Photo(c);
  using(var stopTest=new CancellationTokenSource(16000)){
   Bitmap first=null;
   p.Device.Watch(stopTest.Token,b=>{first=b;stopTest.Cancel();});
   if(first==null)throw new IOException();
   return first;
  }
 }

 string Tone(Preset preset,bool bad){
  var rule=RuleFor(cfg,preset);int index=bad?1:0;
  return rule.Muted!=null&&rule.Muted.Length==2&&rule.Muted[index]?null:rule.Sounds[index]??"";
 }
 DateTime modified;
 internal void Reload(){
  var timestamp=File.GetLastWriteTimeUtc(file);
  if(timestamp==modified||!File.Exists(file))return;
  var next=js.Deserialize<Config>(File.ReadAllText(file));
  if(next==null||next.Cameras==null||next.Rules==null)return;
  next.Printers=cfg.Printers;cfg=next;modified=timestamp;
 }
 internal class Preview {public string Name="",Action="",Id="";public CameraChoice Camera;public Rule Rule;}
 int previewGeneration;
 internal async Task Request(string folder){
  var audio=Path.Combine(folder,"tone.json");
  if(File.Exists(audio)){
   var path=File.ReadAllText(audio);File.Delete(audio);
   var mp3=js.Deserialize<string>(path);
   if(mp3!=null&&mp3.EndsWith(".mp3",StringComparison.OrdinalIgnoreCase)&&mp3.IndexOf('"')<0)Sound(mp3,false);
  }
  var request=Path.Combine(folder,"preview.json");
  if(!File.Exists(request))return;
  // Claim the request before reading it. The host can withdraw an
  // unclaimed test when this process has stopped responding.
  var claimed=request+"."+Guid.NewGuid().ToString("N");
  try{File.Move(request,claimed);}catch(IOException){return;}
  string data;
  try{data=File.ReadAllText(claimed);}finally{File.Delete(claimed);}
  var req=js.Deserialize<Preview>(data);
  string reply=Path.Combine(folder,"result.json");
  Preset current;
  if(req==null)return;
  int generation=++previewGeneration;
  try{
   if(req.Action=="done"||req.Action=="error"){
    // The test itself needs only a name and a tone. An unavailable status
    // source or incomplete camera setup must not block the alert.
    bool error=req.Action=="error";int n=error?1:0;
    var rule=req.Rule??new Rule();
    bool muted=rule.Muted!=null&&rule.Muted.Length>n&&rule.Muted[n];
    string sound=rule.Sounds!=null&&rule.Sounds.Length>n?rule.Sounds[n]??"":"";
    var choice=req.Camera??new CameraChoice();
    Printer printer=null;
    if(choice.Valid()&&req.Name!=null&&items.TryGetValue(req.Name,out current)){
     var draftTest=new Config{Printers=cfg.Printers};draftTest.Rules[current.Key]=rule;
     printer=Resolve(current,draftTest);
    }else choice=new CameraChoice();
    Popup(printer??new Printer{Name=req.Name??""},error,"Test print",error?"Test | Printer reported an error":"Test | Print complete",muted?null:sound,choice);
    PlusMonitor.Write(reply,js.Serialize(new {id=req.Id,status="Test notification sent"}));return;
   }
   if(!items.TryGetValue(req.Name,out current))throw new IOException();
   if(req.Action=="sources"){
    PlusMonitor.Write(reply,js.Serialize(new {id=req.Id,sources=StatusOptions(current,cfg.Printers),status=Status(current)==null?"No live printer status":Status(current).Status}));
    return;
   }
   if(req.Camera==null||!req.Camera.Valid()||req.Rule==null)throw new IOException();
   var draft=new Config{Printers=cfg.Printers};draft.Rules[current.Key]=req.Rule;
   var p=Resolve(current,draft);
   bool native=current.IsBambu&&!req.Camera.Custom;
   if(native&&current.Name!=DeviceReader.CameraPreset){
    PlusMonitor.Write(reply,js.Serialize(new {id=req.Id,status="Select this printer in the active tab before testing its camera."}));
    return;
   }
   if(p==null&&req.Camera.Custom)p=new Printer();
   if(!native&&p==null)throw new IOException();
   using(var shot=native
    ?await DeviceReader.WaitForCamera(folder,current.Name,()=>{
       if(generation!=previewGeneration)throw new OperationCanceledException();
       return HoverPrinter(current,draft);
      },stop.Token)
    :await Task.Run(()=>TestFrame(p,req.Camera))){
    if(generation!=previewGeneration)return;
    if(shot==null)throw new IOException();
    var path=Path.Combine(folder,"preview.jpg");
    shot.Save(path+".new",System.Drawing.Imaging.ImageFormat.Jpeg);
    if(!PlusMonitor.PublishCamera(path,shot))throw new IOException();
   }
   PlusMonitor.Write(reply,js.Serialize(new {id=req.Id,status=native?"Camera image received":"Camera connected",photo=true}));
  }catch{
   if(generation==previewGeneration&&!stop.IsCancellationRequested)
    PlusMonitor.Write(reply,js.Serialize(new {id=req.Id,status="Unavailable. Check the connection or start the camera in Device."}));
  }
 }
}
}
