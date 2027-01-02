using System;
using System.IO;
using System.Linq;
using System.Web.Script.Serialization;
using System.Collections.Generic;
using System.Net;
using Map=System.Collections.Generic.Dictionary<string,object>;
namespace OrcaMultiPrinterTabs {
static class Profiles {
 static Map Load(string path){
  string text=File.ReadAllText(path);
  return new JavaScriptSerializer{MaxJsonLength=16000000}.Deserialize<Map>(text.Substring(0,text.LastIndexOf('}')+1));
 }
 static IEnumerable<string> Files(string directory){
  if(!Directory.Exists(directory))return new string[0];
  try{return Directory.GetFiles(directory,"*.json",SearchOption.AllDirectories);}catch{return new string[0];}
 }
 static bool MachineFile(string path){return String.Equals(Path.GetFileName(Path.GetDirectoryName(path)),"machine",StringComparison.OrdinalIgnoreCase);}
 static Map Effective(string name,Dictionary<string,string> paths,HashSet<string> chain){
  string path;var merged=new Map();
  if(chain.Count>=32||!chain.Add(name)||!paths.TryGetValue(name,out path))return merged;
  try{
   var raw=Load(path);string parent=Printer.Get(raw,"inherits");
   if(parent!="")merged=Effective(parent,paths,chain);
   foreach(var kv in raw)merged[kv.Key]=kv.Value;
  }catch{}
  return merged;
 }
 internal static bool HttpAddress(string raw,out Uri uri){
  raw=(raw??"").Trim();
  return Uri.TryCreate(raw.Contains("://")?raw:"http://"+raw,UriKind.Absolute,out uri)&&
   (uri.Scheme=="http"||uri.Scheme=="https")&&uri.Host!=""&&uri.UserInfo==""&&uri.Query==""&&uri.Fragment=="";
 }
 internal static bool Local(string host){
  IPAddress addr;
  if(!IPAddress.TryParse(host.Trim('[',']'),out addr))return host.EndsWith(".local",StringComparison.OrdinalIgnoreCase)||(!host.Contains(".")&&host!="");
  if(IPAddress.IsLoopback(addr))return true;
  if(addr.AddressFamily==System.Net.Sockets.AddressFamily.InterNetworkV6)return addr.IsIPv6LinkLocal||(addr.GetAddressBytes()[0]&0xfe)==0xfc;
  var b=addr.GetAddressBytes();
  return b.Length==4&&(b[0]==10||(b[0]==192&&b[1]==168)||(b[0]==172&&b[1]>=16&&b[1]<=31)||(b[0]==169&&b[1]==254));
 }
 internal static string Address(string host,string port){
  Uri uri;if(!HttpAddress(host,out uri))return "";
  int number;
  if(uri.IsDefaultPort&&Int32.TryParse(port,out number)&&number>0&&number<=65535)uri=new UriBuilder(uri){Port=number}.Uri;
  return uri.AbsoluteUri.TrimEnd('/');
 }
 static string First(params string[] values){return values.FirstOrDefault(v=>!String.IsNullOrWhiteSpace(v))??"";}
 static void AddHttp(List<Printer> result,string name,string model,string raw,string kind,string key,string port="",string webui="",IEnumerable<string> aliases=null){
  var endpoint=Address(raw,port);
  if(endpoint=="")return;
  var u=new Uri(endpoint);
  var web=Address(webui,"");
  // A separate explicitly configured WebUI is a camera discovery hint.
  if(web!=""&&!new Uri(web).Host.Equals(u.Host,StringComparison.OrdinalIgnoreCase)&&!Local(new Uri(web).Host))web="";
  var secret=Printer.Protect(key,true);
  bool octo=kind.IndexOf("octoprint",StringComparison.OrdinalIgnoreCase)>=0;
  bool moon=kind.IndexOf("klipper",StringComparison.OrdinalIgnoreCase)>=0||kind.IndexOf("moonraker",StringComparison.OrdinalIgnoreCase)>=0;
  var existing=result.FirstOrDefault(p=>!p.Bambu&&p.Endpoint==endpoint&&p.SameKey(secret));
  if(existing!=null){
   if(existing.Name!=name&&!existing.Aliases.Contains(name))existing.Aliases.Add(name);
   if(existing.Model!=model&&model!="")existing.Model="";
   foreach(var alias in aliases??new string[0])if(alias!=existing.Name&&!existing.Aliases.Contains(alias))existing.Aliases.Add(alias);
   if(existing.WebEndpoint==""&&web!="")existing.WebEndpoint=web;
   return;
  }
  result.Add(new Printer{Octo=octo,Protocol=octo?"OctoPrint":moon?"Moonraker":"Network",Name=name,Model=model,
   Host=u.Authority,Endpoint=endpoint,WebEndpoint=web,Enabled=true,Secret=secret,Aliases=(aliases??new string[0]).Where(a=>a!=name).Distinct().ToList()});
 }
 public static List<Printer> Read(string root,IEnumerable<Preset> selected,string resources){
  var result=new List<Printer>();var conf=new Map();
  try{conf=Load(Path.Combine(root,"OrcaSlicer.conf"));}catch{}
  var presets=selected.ToArray();
  var paths=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
  foreach(var path in Files(resources).Concat(Files(Path.Combine(root,"system"))).Where(MachineFile))
   paths[Path.GetFileNameWithoutExtension(path)]=path;
  var allUserFiles=Files(Path.Combine(root,"user")).OrderBy(p=>p,StringComparer.OrdinalIgnoreCase).ToArray();
  var userFiles=allUserFiles.Where(MachineFile).ToArray();
  foreach(var path in userFiles)paths[Path.GetFileNameWithoutExtension(path)]=path;
  // The actual Orca preset is authoritative; disk is only used for inherited
  // config and locally protected connection credentials.
  foreach(var preset in presets){
   try{
    var j=Effective(preset.Name,paths,new HashSet<string>(StringComparer.OrdinalIgnoreCase));
    string host=First(preset.Host,Printer.Get(j,"print_host"));
    string key=Printer.Get(j,"printhost_apikey");Uri original,actual;
    // Do not leak an inherited key to a newly configured, different host.
    if(!HttpAddress(Printer.Get(j,"print_host"),out original)||!HttpAddress(host,out actual)||
       original.AbsoluteUri.TrimEnd('/')!=actual.AbsoluteUri.TrimEnd('/'))key="";
    AddHttp(result,preset.Name,preset.Model,host,First(preset.HostType,Printer.Get(j,"host_type")),key,
     First(preset.HostPort,Printer.Get(j,"printhost_port")),First(preset.WebUi,Printer.Get(j,"print_host_webui")));
   }catch{}
  }
  // Existing local physical connections may correspond to a selected SYSTEM
  // model. Match the effective model, not the manufacturer, and never guess
  // between two different endpoints for the same model.
  foreach(var path in userFiles){
   try{
    string name=Path.GetFileNameWithoutExtension(path);
    if(presets.Any(p=>String.Equals(p.Name,name,StringComparison.OrdinalIgnoreCase)))continue;
    var j=Effective(name,paths,new HashSet<string>(StringComparer.OrdinalIgnoreCase));
    string model=Printer.Get(j,"printer_model"),parent=Printer.Get(j,"inherits");
    if(!presets.Any(p=>p.System&&((model!=""&&String.Equals(p.Model,model,StringComparison.OrdinalIgnoreCase))||String.Equals(p.Name,parent,StringComparison.OrdinalIgnoreCase))))continue;
    AddHttp(result,name,model,Printer.Get(j,"print_host"),Printer.Get(j,"host_type"),Printer.Get(j,"printhost_apikey"),Printer.Get(j,"printhost_port"),Printer.Get(j,"print_host_webui"));
   }catch{}
  }
  // Orca may store a Physical Printer separately from its slicing preset.
  // Import only connections explicitly linked to one of the selected presets.
  foreach(var path in allUserFiles.Where(p=>String.Equals(Path.GetFileName(Path.GetDirectoryName(p)),"physical_printer",StringComparison.OrdinalIgnoreCase))){
   try{
    var j=Load(path);object value;
    var names=new List<string>(Printer.Get(j,"preset_name").Split(new[]{';'},StringSplitOptions.RemoveEmptyEntries));
    if(j.TryGetValue("preset_names",out value)){
     if(value is string)names.AddRange(((string)value).Split(new[]{';'},StringSplitOptions.RemoveEmptyEntries));
     else if(value is System.Collections.IEnumerable)foreach(var n in (System.Collections.IEnumerable)value)names.Add(Convert.ToString(n));
    }
    var matches=presets.Where(p=>names.Any(n=>String.Equals(n,p.Name,StringComparison.OrdinalIgnoreCase))).ToArray();
    if(matches.Length==0)continue;
    string name=Path.GetFileNameWithoutExtension(path),model=matches.Select(p=>p.Model).Distinct().Count()==1?matches[0].Model:"";
    AddHttp(result,name,model,Printer.Get(j,"print_host"),Printer.Get(j,"host_type"),Printer.Get(j,"printhost_apikey"),
     Printer.Get(j,"printhost_port"),Printer.Get(j,"print_host_webui"),matches.Select(p=>p.Name));
   }catch{}
  }
  if(conf.ContainsKey("local_machines")&&conf["local_machines"] is Map)
  foreach(var pair in (Map)conf["local_machines"]){
   try{
    var m=(Map)pair.Value;string ip=Printer.Get(m,"dev_ip"),code=Printer.Get(m,"access_code");
    if(!System.Text.RegularExpressions.Regex.IsMatch(pair.Key,"^[A-Za-z0-9]{6,32}$")||!Local(ip)||code.Length!=8)continue;
    var p=new Printer{Bambu=true,Protocol="Bambu LAN",Serial=pair.Key,Name=Printer.Get(m,"dev_name"),Host=ip,
     Model=First(Printer.Get(m,"printer_model"),Printer.Get(m,"dev_model"),Printer.Get(m,"model")),Secret=Printer.Protect(code,true),Enabled=true};
    // These are already linked LAN machines in Orca, available for explicit
    // status-source assignment even if a newer model has no serial mapping.
    if(!result.Any(x=>x.Bambu&&x.Serial==p.Serial))result.Add(p);
   }catch{}
  }
  return result;
 }
}
}
