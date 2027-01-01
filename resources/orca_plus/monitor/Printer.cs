using System;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Net.Security;
using System.Security.Authentication;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.Web.Script.Serialization;
using System.Drawing;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Diagnostics;
using System.Linq;
using Map = System.Collections.Generic.Dictionary<string,object>;

namespace OrcaMultiPrinterTabs {
public class Printer {
 public string Name="", Host="", Serial="", Secret="", Camera="", Model="", Endpoint="", WebEndpoint="", Protocol="";
 public List<string> Aliases=new List<string>();
 internal DeviceReader Device;
 internal Printer Fallback;
 public bool Octo;
 public bool Bambu=false, Enabled=false;
 public string Title {get{return Name.Length>0?Name:Host;}}
 public static string Protect(string s,bool save){
  if(s=="")return "";
  if(save)return Convert.ToBase64String(ProtectedData.Protect(Encoding.UTF8.GetBytes(s),null,DataProtectionScope.CurrentUser));
  return Encoding.UTF8.GetString(ProtectedData.Unprotect(Convert.FromBase64String(s),null,DataProtectionScope.CurrentUser));
 }
 public string BaseUrl {get{return Endpoint!=""?Endpoint.TrimEnd('/'):"http://"+Host;}}
 public string Root {get{
  var uri=new Uri(BaseUrl);
  return uri.IsDefaultPort&&uri.Scheme=="http"&&uri.AbsolutePath=="/"?
   new UriBuilder(uri){Port=7125}.Uri.AbsoluteUri.TrimEnd('/'):BaseUrl;
 }}
 internal bool SameKey(string other){try{return Protect(Secret,false)==Protect(other,false);}catch{return Secret==other;}}
 internal bool SameConnection(Printer other){
  return Name==other.Name&&Host==other.Host&&Endpoint==other.Endpoint&&WebEndpoint==other.WebEndpoint&&Bambu==other.Bambu&&Octo==other.Octo&&Serial==other.Serial&&Protocol==other.Protocol&&SameKey(other.Secret);
 }
 public static string Get(Map m,string key){return m!=null&&m.ContainsKey(key)?Convert.ToString(m[key]):"";}
 static HttpWebRequest Request(string url,string key){
  var req=(HttpWebRequest)WebRequest.Create(url);
  req.Timeout=req.ReadWriteTimeout=3500;req.AllowAutoRedirect=false;req.Proxy=null;
  req.KeepAlive=false;
  if(key!="")req.Headers["X-Api-Key"]=Protect(key,false);
  return req;
 }
 static byte[] Fetch(string url,string key,CancellationToken cancel=default(CancellationToken)){
  var req=Request(url,key);
  using(cancel.Register(()=>req.Abort()))
  using(var res=req.GetResponse())using(var stream=res.GetResponseStream())using(var buf=new MemoryStream()){
   byte[] b=new byte[16384];int n;
   var timer=Stopwatch.StartNew();
   while((n=stream.Read(b,0,b.Length))>0){
    cancel.ThrowIfCancellationRequested();buf.Write(b,0,n);
    if(buf.Length>12000000||timer.ElapsedMilliseconds>8000)throw new IOException("Response too large or slow");
   }
   return buf.ToArray();
  }
 }
 // The configured key is sent to the printer API only, never to an unrelated
 // webcam origin. No redirects, no certificate bypass.
 string KeyForApi(string url){
  try{
   var target=new Uri(url);var configured=new Uri(BaseUrl);
   if(target.Scheme==configured.Scheme&&target.Host.Equals(configured.Host,StringComparison.OrdinalIgnoreCase)&&
      (target.Port==configured.Port||(configured.Port==80&&target.Port==7125)))return Secret;
  }catch{}
  return "";
 }
 internal void PollHttp(Tracker t){
  // Some Klipper machines report "OctoPrint" in Orca because they implement
  // its upload API. Camera discovery is independent; status can try both.
  // The U1 can advertise OctoPrint compatibility, but print_stats carries
  // the terminal cancelled state and the actual firmware error message.
  if(Octo && !String.Equals(Model,"Snapmaker U1",StringComparison.OrdinalIgnoreCase)){try{OctoStatus(t);return;}catch{} Moon(t);}
  else {try{Moon(t);return;}catch{} OctoStatus(t);}
 }
 public void OctoStatus(Tracker t){
  var j=new JavaScriptSerializer().Deserialize<Map>(Encoding.UTF8.GetString(Fetch(BaseUrl+"/api/job",Secret)));
  var job=j["job"] as Map;var data=job==null?null:job["file"] as Map;
  var progress=j["progress"] as Map;
  string state=Get(j,"state").ToUpperInvariant();
  double pct=Tracker.Number(progress,"completion"),left=Tracker.Number(progress,"printTimeLeft");
  if(state=="OPERATIONAL")state=pct>=100?"COMPLETE":"IDLE";
  if(state=="CANCELLING")state="CANCELLED";
  t.Update(state,data==null?"":Get(data,"name"),Get(j,"error"));
  t.Percent=pct<=100?(int)pct:-1;t.Minutes=left<0?-1:(int)Math.Ceiling(left/60);
  Interlocked.Exchange(ref t.Seen,DateTime.UtcNow.Ticks);
 }
 public void Moon(Tracker t){
  string suffix="/printer/objects/query?print_stats&webhooks&virtual_sdcard=progress";
  byte[] bytes;
  try{bytes=Fetch(Root+suffix,KeyForApi(Root+suffix));}
  catch{if(Root==BaseUrl)throw;bytes=Fetch(BaseUrl+suffix,Secret);}
  var data=new JavaScriptSerializer().Deserialize<Map>(Encoding.UTF8.GetString(bytes));
  var status=(Map)((Map)data["result"])["status"];var stats=(Map)status["print_stats"];
  string state=Get(stats,"state"), msg=Get(stats,"message");
  if(status.ContainsKey("webhooks")){
   var w=(Map)status["webhooks"];
   if(Get(w,"state")=="shutdown"){state="error";msg=Get(w,"state_message");}
  }
  var sd=status.ContainsKey("virtual_sdcard")?status["virtual_sdcard"] as Map:null;
  t.Update(state,Get(stats,"filename"),msg);
  t.MoonProgress(sd,stats);
 }
 internal string ResolveCamera(string value){
  Uri target;
  var site=new Uri((WebEndpoint!=""?WebEndpoint:BaseUrl)+"/");
  // Moonraker's conventional API port is not normally the camera proxy.
  if(site.Port==7125)site=new UriBuilder(site){Port=-1}.Uri;
  if(string.IsNullOrWhiteSpace(value)||!Uri.TryCreate(site,value,out target)
     ||(target.Scheme!="http"&&target.Scheme!="https")||target.UserInfo!="")return null;
  if(target.IsLoopback||target.Host=="0.0.0.0"||target.Host=="[::]")target=new UriBuilder(target){Host=site.Host}.Uri;
  // A camera on a separate LAN IP is legitimate. Keep automatic URLs local
  // or on the explicitly configured printer host.
  return target.Host.Equals(site.Host,StringComparison.OrdinalIgnoreCase)||Profiles.Local(target.Host)?target.AbsoluteUri:null;
 }
 static void AddUrl(List<string> urls,string url){if(!String.IsNullOrWhiteSpace(url)&&!urls.Contains(url))urls.Add(url);}
 void AddCamera(List<string> urls,Map cam){
  if(cam==null||(cam.ContainsKey("enabled")&&false.Equals(cam["enabled"])))return;
  foreach(string key in new[]{"snapshot_url","snapshotUrl","snapshot","stream_url","streamUrl","stream","url"})
   AddUrl(urls,ResolveCamera(Get(cam,key)));
 }
 void ReadCameras(List<string> urls,object value){
  var map=value as Map;
  if(map!=null){
   AddCamera(urls,map);
   foreach(var key in new[]{"webcam","webcams","result","config","compat"})
    if(map.ContainsKey(key))ReadCameras(urls,map[key]);
   // OctoPrint providers may be keyed by arbitrary webcam ID.
   foreach(var kv in map.Where(kv=>kv.Value is Map&&!new[]{"webcam","webcams","result","config","compat"}.Contains(kv.Key)))
    AddCamera(urls,kv.Value as Map);
  }else if(value is System.Collections.IEnumerable&&!(value is string)){
   foreach(var item in (System.Collections.IEnumerable)value)if(item is Map)ReadCameras(urls,item);
  }
 }
 IEnumerable<string> Cameras(CancellationToken cancel){
  var urls=new List<string>();
  var api=new List<string>();
  var moonRoots=new[]{Root,BaseUrl}.Distinct();
  if(Octo){api.Add(BaseUrl+"/api/webcam");api.Add(BaseUrl+"/api/settings");}
  foreach(var root in moonRoots)api.Add(root+"/server/webcams/list");
  if(!Octo){api.Add(BaseUrl+"/api/webcam");api.Add(BaseUrl+"/api/settings");}
  // Prefer configured camera URLs and snapshots over guessed paths.
  foreach(var endpoint in api.Distinct()){
   cancel.ThrowIfCancellationRequested();
   try{
    var raw=Fetch(endpoint,KeyForApi(endpoint),cancel);
    var data=new JavaScriptSerializer{MaxJsonLength=12000000}.DeserializeObject(Encoding.UTF8.GetString(raw));
    ReadCameras(urls,data);
   }catch{}
   foreach(var url in urls){cancel.ThrowIfCancellationRequested();yield return url;}
   urls.Clear();
  }
  foreach(string path in new[]{"/webcam/?action=snapshot","/webcam/snapshot.jpg","/snapshot.jpg","/?action=snapshot","/webcam/?action=stream","/?action=stream"}){
   cancel.ThrowIfCancellationRequested();var url=ResolveCamera(path);if(url!=null)yield return url;
  }
  yield return Root+"/server/files/camera/monitor.jpg";
  // Common separate MJPEG service on the exact IP explicitly entered in Orca.
  var origin=new Uri(BaseUrl);
  if(origin.Scheme=="http"&&Profiles.Local(origin.Host)&&!origin.IsDefaultPort&&origin.Port!=7125){
   var service=new UriBuilder(origin){Port=-1,Path="/",Query=""}.Uri;
   yield return new Uri(service,"/webcam/?action=snapshot").AbsoluteUri;
   yield return new Uri(service,"/webcam/?action=stream").AbsoluteUri;
  }
  if(origin.Scheme=="http"&&Profiles.Local(origin.Host)&&origin.Port!=8080){
   var service=new UriBuilder(origin){Port=8080,Path="/",Query=""}.Uri;
   yield return new Uri(service,"/?action=snapshot").AbsoluteUri;
   yield return new Uri(service,"/?action=stream").AbsoluteUri;
  }
 }
 // Fetch one frame from a finite image OR a continuous HTTP MJPEG response.
 // In particular, do not wait for EOF on multipart/x-mixed-replace streams.
 internal static Bitmap CameraFrame(string url,string key,CancellationToken cancel){
  var req=Request(url,key);
  using(cancel.Register(()=>req.Abort()))
  using(var res=req.GetResponse())using(var stream=res.GetResponseStream())using(var buf=new MemoryStream()){
   var type=(res.ContentType??"").ToLowerInvariant();
   bool multipart=type.Contains("multipart")||type.Contains("mjpeg")||type.Contains("motion-jpeg");
   var timer=Stopwatch.StartNew();byte[] chunk=new byte[8192];
   int n,previous=-1;bool started=false;long scanned=0;
   while((n=stream.Read(chunk,0,chunk.Length))>0){
    cancel.ThrowIfCancellationRequested();
    scanned+=n;
    if(scanned>12000000||timer.ElapsedMilliseconds>8000)throw new IOException("Camera frame too large or slow");
    if(!multipart){buf.Write(chunk,0,n);continue;}
    for(int i=0;i<n;i++){
     int current=chunk[i];
     if(!started){
      if(previous==255&&current==216){started=true;buf.WriteByte(255);buf.WriteByte(216);}
     }else{
      buf.WriteByte((byte)current);
      if(previous==255&&current==217){
       try{return Decode(buf.ToArray());}catch(ArgumentException){}catch(System.Runtime.InteropServices.ExternalException){}
       buf.SetLength(0);started=false;
      }
     }
     previous=current;
    }
   }
   if(multipart)throw new IOException("No complete MJPEG frame");
   return Decode(buf.ToArray());
  }
 }
 string CameraKey(string url){
  // The Moonraker file endpoint may require the existing printer API key.
  try{return new Uri(url).AbsolutePath.StartsWith("/server/",StringComparison.OrdinalIgnoreCase)?KeyForApi(url):"";}catch{return "";}
 }
 readonly object cameraLock=new object();
 string preferredCamera="";
 public Bitmap Photo(CameraChoice choice){return Photo(choice,CancellationToken.None);}
 internal Bitmap Photo(CameraChoice choice,CancellationToken cancel){
  if(choice==null)choice=new CameraChoice();
  cancel.ThrowIfCancellationRequested();
  // Custom works without any printer status connection, and never uses MCP.
  if(choice.Custom){
   if(!choice.Valid())throw new IOException("Invalid camera URL");
   var address=new Uri(choice.Address());
   if(address.AbsolutePath!="/"||address.Query!="")return CameraFrame(address.AbsoluteUri,"",cancel);
   var paths=new[]{"/","/webcam/?action=snapshot","/?action=snapshot","/snapshot.jpg","/webcam/snapshot.jpg","/webcam/?action=stream","/?action=stream"};
   foreach(var path in paths){
    cancel.ThrowIfCancellationRequested();
    try{return CameraFrame(new Uri(address,path).AbsoluteUri,"",cancel);}catch{}
   }
   if(address.Scheme=="http"&&address.IsDefaultPort&&Profiles.Local(address.Host)){
    var service=new UriBuilder(address){Port=8080,Path="/",Query=""}.Uri;
    foreach(var path in new[]{"/?action=snapshot","/?action=stream"}){
     cancel.ThrowIfCancellationRequested();
     try{return CameraFrame(new Uri(service,path).AbsoluteUri,"",cancel);}catch{}
    }
   }
   throw new IOException("No camera frame found");
  }
  if(Device!=null&&choice.Mode==2)return Device.Snapshot();
  if(Device!=null){
   try{return Device.Snapshot();}catch{if(Fallback==null)throw;return Fallback.Photo(choice,cancel);}
  }
  if(Host=="")throw new IOException("Camera unavailable");
  if(Bambu)return Jpeg();
  string cached;lock(cameraLock)cached=preferredCamera;
  var tried=new HashSet<string>();
  if(cached!=""){
   tried.Add(cached);
   try{return CameraFrame(cached,CameraKey(cached),cancel);}catch{lock(cameraLock)preferredCamera="";}
  }
  foreach(string url in Cameras(cancel)){
   cancel.ThrowIfCancellationRequested();if(!tried.Add(url))continue;
   try{
    var frame=CameraFrame(url,CameraKey(url),cancel);
    lock(cameraLock)preferredCamera=url;
    return frame;
   }catch{}
  }
  throw new IOException("Camera unavailable");
 }
 public Bitmap Photo(){return Photo(new CameraChoice());}
 static Bitmap Decode(byte[] b){
  using(var ms=new MemoryStream(b))using(var img=Image.FromStream(ms,true,true))return new Bitmap(img);
 }
 static byte[] Read(Stream s,int len){
  if(len<0||len>12000000)throw new IOException("Invalid packet size");
  byte[] b=new byte[len];int pos=0;
  while(pos<len){int n=s.Read(b,pos,len-pos);if(n==0)throw new EndOfStreamException();pos+=n;}
  return b;
 }
 void Session(int port,Action<SslStream> work){
  if(!System.Text.RegularExpressions.Regex.IsMatch(Serial,"^[A-Za-z0-9]{6,32}$")||Host.Contains(":")||Secret==""||Protect(Secret,false).Length>32)throw new IOException("Check the IP address, serial number and LAN code.");
  using(var tcp=new TcpClient()){
   var connect=tcp.ConnectAsync(Host,port);if(!connect.Wait(4500))throw new TimeoutException();
   tcp.ReceiveTimeout=port==6000?8000:25000;tcp.SendTimeout=5000;
   using(var ssl=new SslStream(tcp.GetStream(),false,(sender,cert,chain,errors)=>{
    if(cert==null)return false;
    string pin=Path.Combine(App.Dir,Serial+"-"+port+".pin");
    string hash=Convert.ToBase64String(SHA256.Create().ComputeHash(cert.GetRawCertData()));
    lock(App.PinLock){
     if(!File.Exists(pin))File.WriteAllText(pin,hash);
     return File.ReadAllText(pin)==hash;
    }
   })){
    ssl.AuthenticateAsClient(Host,null,SslProtocols.Tls12,false);work(ssl);
   }
  }
 }
 Bitmap Jpeg(){
  Bitmap image=null;
  Session(6000,s=>{
   byte[] login=new byte[80];login[0]=64;login[5]=48;
   Encoding.ASCII.GetBytes("bblp").CopyTo(login,16);
   Encoding.ASCII.GetBytes(Protect(Secret,false)).CopyTo(login,48);
   s.Write(login,0,80);
   for(int i=0;i<4;i++){
    int size=BitConverter.ToInt32(Read(s,16),0);var b=Read(s,size);
    if(size>2&&b[0]==255&&b[1]==216){image=Decode(b);break;}
   }
  });
  if(image==null)throw new IOException("No JPEG received");return image;
 }
 static void Field(List<byte> b,string str){
  var bytes=Encoding.UTF8.GetBytes(str);b.Add((byte)(bytes.Length>>8));b.Add((byte)bytes.Length);b.AddRange(bytes);
 }
 static void Send(Stream s,int type,List<byte> b){
  var packet=new List<byte>{(byte)type};int len=b.Count;
  do{int d=len%128;len/=128;packet.Add((byte)(d+(len>0?128:0)));}while(len>0);
  packet.AddRange(b);s.Write(packet.ToArray(),0,packet.Count);
 }
 public void Mqtt(Tracker t,CancellationToken cancel){
  Session(8883,s=>{
   using(cancel.Register(()=>s.Dispose())){
    var b=new List<byte>();Field(b,"MQTT");b.AddRange(new byte[]{4,194,0,45});
    Field(b,"notify"+Guid.NewGuid().ToString("N").Substring(0,14));Field(b,"bblp");Field(b,Protect(Secret,false));Send(s,16,b);
    var ping=Stopwatch.StartNew();
    while(!cancel.IsCancellationRequested){
     int type=s.ReadByte();if(type<0)throw new EndOfStreamException();
     int len=0,m=1,d;
     do{d=s.ReadByte();if(d<0||m>2097152)throw new IOException();len+=(d&127)*m;m*=128;}while(d>=128);
     byte[] p=Read(s,len);
     if(type==32){
      if(p.Length!=2||p[1]!=0)throw new IOException("LAN login rejected");
      b=new List<byte>{0,1};Field(b,"device/"+Serial+"/report");b.Add(0);Send(s,130,b);
     }else if(type==144){
      if(p.Length<3||p[2]==128)throw new IOException("Status access denied");
      b=new List<byte>();Field(b,"device/"+Serial+"/request");
      b.AddRange(Encoding.UTF8.GetBytes(@"{""pushing"":{""sequence_id"":""0"",""command"":""pushall""}}"));Send(s,48,b);
     }else if((type>>4)==3){
      int offset=2+p[0]*256+p[1];
      var json=new JavaScriptSerializer().Deserialize<Map>(Encoding.UTF8.GetString(p,offset,p.Length-offset));
      if(json.ContainsKey("print")){
       var r=(Map)json["print"];string err=Get(r,"print_error");
       if(err=="0")err="";
       t.Update(Get(r,"gcode_state"),Get(r,"subtask_name"),err==""?"":"Error code "+err);
       t.BambuProgress(r);
      }
     }
     if(ping.ElapsedMilliseconds>15000){Send(s,192,new List<byte>());ping.Restart();}
    }
   }
  });
 }
}
public class Tracker {
 public Action<bool,string,string> Alert;
 public volatile int Percent=-1, Minutes=-1;
 public long Seen;
 public static double Number(Map m,string key){
  double value;
  return m!=null&&m.ContainsKey(key)&&m[key]!=null&&double.TryParse(Convert.ToString(m[key],System.Globalization.CultureInfo.InvariantCulture),System.Globalization.NumberStyles.Float,System.Globalization.CultureInfo.InvariantCulture,out value)&&value>=0&&value<100000000?value:-1;
 }
 public bool Printing {get{return Status=="RUNNING"||Status=="PRINTING"||Status=="PAUSE"||Status=="PAUSED";}}
 public void MoonProgress(Map sd,Map stats){
  double part=Number(sd,"progress"),seconds=Number(stats,"print_duration");
  Percent=part>=0&&part<=1?(int)Math.Floor(part*100):-1;
  Minutes=seconds>0&&part>=0.01&&part<=1?(int)Math.Min(10000000,Math.Ceiling(seconds*(1-part)/part/60)):-1;
  Interlocked.Exchange(ref Seen,DateTime.UtcNow.Ticks);
 }
 public void BambuProgress(Map r){
  if(r.ContainsKey("mc_percent")){double v=Number(r,"mc_percent");Percent=v<=100?(int)v:-1;}
  if(r.ContainsKey("mc_remaining_time"))Minutes=(int)Number(r,"mc_remaining_time");
  Interlocked.Exchange(ref Seen,DateTime.UtcNow.Ticks);
 }
 public volatile string Status="Connecting…";
 string job="";
 bool armed, warned;
 internal long Started;
 internal void ResetDevice(){job="";warned=armed=false;Started=0;Percent=Minutes=-1;}
 internal static string Describe(string msg,bool cancelled){
  string text=(msg??"").Trim();
  if(text.StartsWith("Error code ")){
   string v=text.Substring(11).Trim();
   if(v=="50348044"||v=="0300400C"||v=="0x0300400C")return "Print cancelled by user.";
   if(v=="83902478"||v=="0500400E"||v=="0x0500400E")return "Print cancelled.";
   if(v=="0")text="";
  }
  if((cancelled && text=="") || text.Equals("cancelled",StringComparison.OrdinalIgnoreCase) ||
     text.Equals("canceled",StringComparison.OrdinalIgnoreCase) ||
     text.IndexOf("cancelled by user",StringComparison.OrdinalIgnoreCase)>=0 ||
     text.IndexOf("canceled by user",StringComparison.OrdinalIgnoreCase)>=0)
   return "Print cancelled by user.";
  if(cancelled && !text.StartsWith("Print cancelled"))return "Print cancelled. "+text;
  return text==""?"The printer stopped without reporting a reason.":text;
 }
 public void Update(string state,string name,string msg){
  state=(state??"").Trim().ToUpperInvariant();
  msg=(msg??"").Trim();
  if(msg=="Error code 0")msg="";
  bool explicitError=msg.StartsWith("Error code ");
  if(state==""){
   if(!explicitError || !armed)return;
   state=Status;
  }
  Status=state;
  bool running=state=="RUNNING"||state=="PRINTING"||state=="PREPARE";
  bool paused=state=="PAUSE"||state=="PAUSED";
  bool done=state=="COMPLETE"||state=="FINISH"||state=="COMPLETED";
  bool cancelled=state=="CANCELLED"||state=="CANCELED"||state=="CANCELLING"||state=="CANCELING";
  bool failed=cancelled||state=="ERROR"||state=="FAILED"||state=="SHUTDOWN"||state=="FAULT";
  bool idle=state=="IDLE"||state=="STANDBY";
  // A terminal state seen when a monitor first attaches is historical.
  // Arm only on a live job and consume a terminal transition just once.
  if((running||paused) && !armed){
   armed=true;warned=false;job="";Started=DateTime.UtcNow.Ticks;
   Percent=Minutes=-1;
  }
  if(!armed)return;
  if(!String.IsNullOrEmpty(name))job=name;
  if(done||failed||idle){
   armed=false;
   if(Alert!=null){
    if(done)Alert(false,job,"Print complete.");
    else if(failed&&!warned)Alert(true,job,Describe(msg,cancelled));
   }
   job="";
   return;
  }
  if(!warned && (explicitError||(paused&&msg!=""))){
   warned=true;
   if(Alert!=null)Alert(true,job,Describe(msg,false));
  }
 }
}


}