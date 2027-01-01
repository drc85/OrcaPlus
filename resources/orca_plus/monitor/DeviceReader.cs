using System;
using System.IO;
using System.Net;
using System.Text;
using System.Linq;
using System.Drawing;
using System.Threading;
using System.Threading.Tasks;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using Map=System.Collections.Generic.Dictionary<string,object>;
namespace OrcaMultiPrinterTabs {
internal sealed class DeviceReader {
 internal static string CameraDir;
 internal static volatile string CameraPreset;
 internal static DateTime CameraSessionUtc;
 internal static int CameraProcessId;
 sealed class NativeCapture { internal string Key,Preset; }
 internal static bool StillCurrent(Bitmap shot){
  var native=shot.Tag as NativeCapture;
  if(native==null)return true;
  try{return native.Preset==CameraPreset&&File.ReadAllText(Path.Combine(CameraDir,"lastcam.json"))==native.Key;}
  catch{return false;}
 }
 // The host owns the Bambu connection. A test only renews its per-process
 // watch signal and waits for the same validated frame as a hover preview.
 internal static async Task<Bitmap> WaitForCamera(string folder,string preset,Func<Printer> target,CancellationToken cancel){
  var clock=System.Diagnostics.Stopwatch.StartNew();
  long nextWatch=0;
  while(clock.ElapsedMilliseconds<15000&&!cancel.IsCancellationRequested&&CameraPreset==preset){
   var p=target();
   if(clock.ElapsedMilliseconds>=nextWatch){
    try{PlusMonitor.Write(Path.Combine(folder,"watch"),"1");}catch(IOException){}
    nextWatch=clock.ElapsedMilliseconds+1000;
   }
   if(p!=null){
    var shot=await Task.Run(()=>LastCamera(p,false,preset),cancel);
    if(shot!=null){
     if(!cancel.IsCancellationRequested&&clock.ElapsedMilliseconds<15000&&StillCurrent(shot))return shot;
     shot.Dispose();
    }
   }
   int remaining=15000-(int)clock.ElapsedMilliseconds;
   if(remaining>0)await Task.Delay(Math.Min(remaining,200),cancel);
  }
  return null;
 }
 internal static Bitmap LastCamera(Printer printer,bool label,string preset=null){
  if(CameraDir==null||printer==null||!printer.Bambu)return null;
  if(preset==null)preset=CameraPreset;
  if(String.IsNullOrEmpty(preset)||preset!=CameraPreset)return null;
  try{
   var key=Path.Combine(CameraDir,"lastcam.json");
   var path=Path.Combine(CameraDir,"lastcam.jpg");
   var info=File.ReadAllText(key);
   var data=new JavaScriptSerializer().Deserialize<Map>(info);
   var id=Printer.Get(data,"id");
   if(String.IsNullOrEmpty(id)||Printer.Get(data,"preset")!=preset)return null;
   if(!String.IsNullOrEmpty(printer.Serial)){if(id!=printer.Serial)return null;}
   else if(printer.Device==null||printer.Device.Pid!=CameraProcessId)return null;
   // The decoder timestamps the actual image. Polling, JPEG conversion and
   // hover refreshes must never advance the displayed capture time.
   var utc=new DateTime(1970,1,1,0,0,0,DateTimeKind.Utc).AddSeconds(Convert.ToInt64(data["captured"]));
   var age=DateTime.UtcNow-utc;
   if(utc<CameraSessionUtc||age.TotalSeconds<0)return null;
   using(var stream=new MemoryStream(File.ReadAllBytes(path)))
   using(var frame=Image.FromStream(stream)){
    if(File.ReadAllText(key)!=info||preset!=CameraPreset)return null;
    var copy=new Bitmap(frame);
    var stamp="Captured at "+utc.ToLocalTime().ToString("HH:mm:ss  dd.MM.yyyy");
    if(label)copy.Tag="Non-live image. "+stamp;
    else{
     copy.Tag=new NativeCapture{Key=info,Preset=preset};
     if(true.Equals(data["stopped"])||age.TotalSeconds>5){
      // Scale with the source so the overlay survives a narrow tab preview.
      float px=Math.Max(7f,Math.Min(copy.Width/22f,copy.Height/6f));
      using(var g=Graphics.FromImage(copy))
      using(var font=new Font(SystemFonts.MessageBoxFont.FontFamily,px,FontStyle.Regular,GraphicsUnit.Pixel))
      using(var bg=new SolidBrush(Color.FromArgb(220,32,32,38))){
       var text="Non-live image.\n"+stamp;
       var size=g.MeasureString(text,font);
       float pad=px*.36f;
       g.FillRectangle(bg,0,0,size.Width+2*pad,size.Height+2*pad);
       g.DrawString(text,font,Brushes.White,pad,pad);
      }
     }
    }
    return copy;
   }
  }catch{return null;}
 }
 internal readonly int Pid;
 internal DeviceReader(int pid){Pid=pid;}
 internal static void SetRoot(string folder){root=folder;}
 static string root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"OrcaPLUS","Orca");
 static Map Server(){return new JavaScriptSerializer().Deserialize<Map>(File.ReadAllText(Path.Combine(root,"mcp","server.json")));}
 internal static int Current(){try{return Convert.ToInt32(Server()["pid"]);}catch{return 0;}}
 string Call(string tool,object args){
  var js=new JavaScriptSerializer{MaxJsonLength=8000000};
  var server=Server();
  if(Pid<=0||Convert.ToInt32(server["pid"])!=Pid)throw new IOException();
  string url="http://127.0.0.1:"+Convert.ToInt32(server["port"])+"/mcp";
  if(url!=(string)server["url"])throw new IOException();
  var req=(HttpWebRequest)WebRequest.Create(url);
  req.ServicePoint.Expect100Continue=false;req.KeepAlive=false;req.Method="POST";req.Proxy=null;req.AllowAutoRedirect=false;
  req.ContentType="application/json";req.Accept="application/json, text/event-stream";
  req.Timeout=req.ReadWriteTimeout=4500;
  req.Headers["Authorization"]="Bearer "+(string)server["token"];
  byte[] bytes=Encoding.UTF8.GetBytes(js.Serialize(new {jsonrpc="2.0",id=1,method="tools/call",@params=new {name=tool,arguments=args}}));
  req.ContentLength=bytes.Length;
  using(var s=req.GetRequestStream())s.Write(bytes,0,bytes.Length);
  string body;
  using(var res=req.GetResponse())using(var sr=new StreamReader(res.GetResponseStream()))body=sr.ReadToEnd();
  return Result(body);
 }
 internal static string Result(string body){
  var js=new JavaScriptSerializer{MaxJsonLength=8000000};
  if(!body.TrimStart().StartsWith("{"))body=body.Split('\n').First(x=>x.StartsWith("data:")).Substring(5);
  var result=(Map)js.Deserialize<Map>(body)["result"];
  return String.Join("\n",((System.Collections.IEnumerable)result["content"]).Cast<Map>().Where(x=>x.ContainsKey("text")).Select(x=>Convert.ToString(x["text"])));
 }
 readonly object frameLock=new object();
 readonly object captureLock=new object();
 string identity="",job="";
 byte[] lastFrame;
 DateTime capturedAt;
 int generation;
 bool printing;
 internal bool HasFrame {get{lock(frameLock)return lastFrame!=null;}}
 internal void ForgetFrame(){
  lock(frameLock){generation++;lastFrame=null;}
 }
 internal Bitmap ReadFrame(Func<Bitmap> capture){
  lock(captureLock){
   int version;
   lock(frameLock)version=generation;
   Bitmap shot;
   try{shot=capture();}
   catch(Exception){
    byte[] bytes;DateTime when;
    lock(frameLock){
     if(generation!=version||lastFrame==null)throw;
     bytes=lastFrame;when=capturedAt;
    }
    using(var stream=new MemoryStream(bytes))
    using(var original=new Bitmap(stream)){
     var copy=new Bitmap(original);
     copy.Tag="Last snapshot  "+when.ToLocalTime().ToString(when.ToLocalTime().Date==DateTime.Today?"HH:mm:ss":"dd MMM HH:mm");
     return copy;
    }
   }
   try{
    using(var stream=new MemoryStream()){
     shot.Save(stream,System.Drawing.Imaging.ImageFormat.Png);
     lock(frameLock){
      if(version!=generation)throw new IOException();
      lastFrame=stream.ToArray();capturedAt=DateTime.UtcNow;
     }
    }
    return shot;
   }catch{shot.Dispose();throw;}
  }
 }
 internal void Poll(Tracker t,Printer p){
  var data=new JavaScriptSerializer().Deserialize<Map>(Call("printer_status",new{}));
  Apply(t,p,data);
 }
 internal void Apply(Tracker t,Printer p,Map data){
  if(!true.Equals(data["connected"])||false.Equals(data["online"]))throw new IOException();
  string name=Printer.Get(data,"name"),state=Printer.Get(data,"state");
  if(name==""||state=="")throw new IOException();
  string file=Printer.Get(data,"file");
  bool running=state=="RUNNING"||state=="PREPARE"||state=="PRINTING"||state=="PAUSE"||state=="PAUSED";
  if(identity!=name){identity=name;t.ResetDevice();ForgetFrame();job="";printing=false;}
  if(running&&(!printing||(file!=""&&job!=""&&file!=job)))ForgetFrame();
  printing=running;if(file!="")job=file;
  p.Name=name;
  string error=Printer.Get(data,"error_code");
  double pc=Tracker.Number(data,"percent"),left=Tracker.Number(data,"remaining_seconds");
  t.Update(state,Printer.Get(data,"file"),error==""||error=="0"?"":"Error code "+error);
  t.Percent=pc>100?-1:(int)pc;t.Minutes=left<0?-1:(int)Math.Ceiling(left/60);
  Interlocked.Exchange(ref t.Seen,DateTime.UtcNow.Ticks);
 }
 static Rectangle Widget(string text,string title){
  var m=Regex.Match(text,"label \""+Regex.Escape(title)+"\" .*?@(\\d+),(\\d+) (\\d+)x(\\d+)");
  if(!m.Success)throw new IOException();
  return new Rectangle(int.Parse(m.Groups[1].Value),int.Parse(m.Groups[2].Value),int.Parse(m.Groups[3].Value),int.Parse(m.Groups[4].Value));
 }
 internal static Rectangle CameraBounds(string text){
  if(!text.Contains("tab \"Device\" [checked]"))throw new IOException();
  var title=Widget(text,"Camera");var right=Widget(text,"Control");var play=Widget(text,"Playing...");
  int pad=title.Height;
  var box=Rectangle.FromLTRB(title.Left,title.Bottom+pad/2,right.Left-2*pad,play.Top-pad);
  if(box.Width<150||box.Height<90||Math.Abs(box.Width/(double)box.Height-1.778)>0.21||Math.Abs(title.Top-right.Top)>pad)throw new IOException();
  return box;
 }
 string Widgets(){return Call("widget_list",new{target="main",include_web=false,include_imgui=false,include_menus=false,max_nodes=250});}
 static string TabRef(string text,string name,string state){
  return Regex.Match(text,@"\[(w\d+)\] tab """+Regex.Escape(name)+@""" \["+state+@"\]").Groups[1].Value;
 }
 internal static string CameraButton(string text,string label){
  if(TabRef(text,"Device","checked")==""||TabRef(text,"Status","checked")=="")return "";
  var m=Regex.Match(text,@"label ""Camera"" \(Label\) @\d+,\d+ \d+x\d+\s+\[(w\d+)\] button \(Button\) @(\d+),(\d+) (\d+)x(\d+)\s+\[w\d+\] label """+Regex.Escape(label)+@""" \(Label\) @");
  if(!m.Success)return "";
  var title=Widget(text,"Camera");var state=Widget(text,label);
  int x=int.Parse(m.Groups[2].Value),y=int.Parse(m.Groups[3].Value),w=int.Parse(m.Groups[4].Value),h=int.Parse(m.Groups[5].Value);
  return x<=title.Left&&x+w>=title.Left&&y<=state.Top&&y+h>=state.Bottom&&w==h?m.Groups[1].Value:"";
 }
 readonly object hoverLock=new object();
 [System.Runtime.InteropServices.DllImport("user32.dll")]
 static extern bool PrintWindow(IntPtr window,IntPtr dc,uint flags);
 [System.Runtime.InteropServices.DllImport("user32.dll")]
 static extern IntPtr SendMessageTimeout(IntPtr w,uint message,IntPtr dc,IntPtr options,uint flags,uint timeout,out IntPtr result);
 internal static Bitmap WindowFrame(IntPtr window,int pid,Rectangle box){
  uint owner;Native.WindowRect bounds;
  if(window==IntPtr.Zero||pid<=0||Native.GetWindowThreadProcessId(window,out owner)==0||owner!=pid||
     !Native.GetWindowRect(window,out bounds))throw new IOException();
  int width=bounds.Right-bounds.Left,height=bounds.Bottom-bounds.Top;
  if(width<=0||height<=0||(long)width*height>20000000||box.Width<150||box.Height<90||
     !new Rectangle(0,0,width,height).Contains(box))throw new IOException();
  using(var full=new Bitmap(width,height,System.Drawing.Imaging.PixelFormat.Format24bppRgb)){
   for(int attempt=0;attempt<2;attempt++){
   using(var g=Graphics.FromImage(full)){
    g.Clear(Color.Black);
    var dc=g.GetHdc();
    try{
     if(attempt==0){if(!PrintWindow(window,dc,2))continue;}
     else{
      IntPtr result;
      if(SendMessageTimeout(window,0x317,dc,new IntPtr(30),2,1500,out result)==IntPtr.Zero)throw new IOException();
     }
    }
    finally{g.ReleaseHdc(dc);}
   }
   if(Native.GetWindowThreadProcessId(window,out owner)==0||owner!=pid)throw new IOException();
   int r0=255,r1=0,g0=255,g1=0,b0=255,b1=0;
   for(int y=box.Top+box.Height/8;y<box.Bottom-box.Height/8;y+=8)
    for(int x=box.Left+box.Width/8;x<box.Right-box.Width/8;x+=8){
     var c=full.GetPixel(x,y);
     r0=Math.Min(r0,c.R);r1=Math.Max(r1,c.R);
     g0=Math.Min(g0,c.G);g1=Math.Max(g1,c.G);
     b0=Math.Min(b0,c.B);b1=Math.Max(b1,c.B);
    }
   if(r1-r0+g1-g0+b1-b0<12)continue;
   return full.Clone(box,System.Drawing.Imaging.PixelFormat.Format24bppRgb);
   }
   throw new IOException();
  }
 }
 // The overview covers the printer workspace. A screen crop would capture the grid itself.
 internal Bitmap OverviewFrame(IntPtr window){
  return ReadFrame(()=>{
   var box=CameraBounds(Widgets());
   var image=WindowFrame(window,Pid,box);
   try{if(CameraBounds(Widgets())!=box)throw new IOException();return image;}
   catch{image.Dispose();throw;}
  });
 }
 internal void WatchOverview(CancellationToken cancel,Action<Rectangle> display){
  lock(hoverLock){
   WatchCore(cancel,null,Widgets,id=>{throw new IOException();},null,display);
  }
 }
 internal void Watch(CancellationToken cancel,Action<Bitmap> show){
  lock(hoverLock){
   WatchCore(cancel,show,Widgets,id=>{throw new IOException();},Snapshot);
  }
 }
 internal static void WatchCore(CancellationToken cancel,Action<Bitmap> show,Func<string> widgets,Action<string> click,Func<Bitmap> capture,Action<Rectangle> display=null){
  string previous=null;
  bool started=false,gotFrame=false;
  try{
   if(cancel.IsCancellationRequested)return;
   string tree=widgets();
   if(TabRef(tree,"Device","checked")==""){
    var target=TabRef(tree,"Device","unchecked");
    if(target==""||cancel.IsCancellationRequested)throw new IOException();
    if(TabRef(tree,"Prepare","checked")!="")previous="Prepare";
    else if(TabRef(tree,"Preview","checked")!="")previous="Preview";
    else throw new IOException();
    click(target);
    if(cancel.WaitHandle.WaitOne(180))return;
    tree=widgets();
   }
   var limit=DateTime.UtcNow.AddSeconds(12);
   while(!cancel.IsCancellationRequested){
    if(TabRef(tree,"Device","checked")==""||TabRef(tree,"Status","checked")=="")break;
    string play=CameraButton(tree,"Video Stopped.");
    if(play!=""){
     if(started||gotFrame)break;
     started=true;click(play);
    }else if(tree.Contains("label \"Playing...\"")){
     if(!gotFrame&&started&&cancel.WaitHandle.WaitOne(400))return;
     if(display!=null){
      display(CameraBounds(tree));gotFrame=true;
     }else{
     Bitmap bmp=capture();
     if(cancel.IsCancellationRequested){bmp.Dispose();return;}
     bool cached=bmp.Tag is string;
     show(bmp);gotFrame=true;
     if(cached)break;
     }
    }else if(gotFrame||DateTime.UtcNow>=limit)break;
    if(cancel.WaitHandle.WaitOne(gotFrame?2000:350))return;
    tree=widgets();
   }
   if(!gotFrame&&!cancel.IsCancellationRequested)throw new IOException();
  }finally{
   if(previous!=null||started){
    try{
     var tree=widgets();
     if(TabRef(tree,"Device","checked")!=""&&TabRef(tree,"Status","checked")!=""){
      string restore=previous!=null?TabRef(tree,previous,"unchecked"):started?CameraButton(tree,"Playing..."):"";
      if(restore!="")click(restore);
     }
    }catch{}
   }
  }
 }
 internal Bitmap Snapshot(){return ReadFrame(Capture);}
 Bitmap Capture(){
  var box=CameraBounds(Widgets());
  string path=Path.Combine(root,"automation","out","OrcaPlus-"+Guid.NewGuid().ToString("N")+".png");
  try{
   var info=new JavaScriptSerializer().Deserialize<Map>(Call("window_screenshot",new{target="main",include_image=false,save_path=path}));
   if(!String.Equals((string)info["path"],path,StringComparison.OrdinalIgnoreCase)||CameraBounds(Widgets())!=box)throw new IOException();
   using(var bmp=new Bitmap(path))return bmp.Clone(box,System.Drawing.Imaging.PixelFormat.Format24bppRgb);
  }finally{if(File.Exists(path))File.Delete(path);}
 }
}
}
