using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Diagnostics;
using System.Linq;
using System.Web.Script.Serialization;
using System.Collections.Generic;
using System.Media;
using Timer=System.Windows.Forms.Timer;

namespace OrcaMultiPrinterTabs {
public class CameraChoice {
 public int Mode=0;
 public string Url="";
 [System.Web.Script.Serialization.ScriptIgnore] public bool Custom {get{return Mode==3;}}
 // Older versions used 1/2 for protocol-specific automatic modes and 4 for Disabled.
 internal void Normalize(){Mode=Mode==3?3:0;Url=Url??"";}
 internal string Address(){
  var v=(Url??"").Trim();
  return v.Contains("://")?v:"http://"+v;
 }
 public bool Valid(){
  Uri uri;
  return !Custom||(Uri.TryCreate(Address(),UriKind.Absolute,out uri)&&uri.Host!=""&&uri.Port>0&&uri.Fragment==""&&
   (uri.Scheme=="http"||uri.Scheme=="https")&&uri.UserInfo=="");
 }
}
public class Preset {
 public string Name="", Model="", Host="", HostType="", HostPort="", WebUi="";
 public bool System;
 public string Key {get{return (System?"system:":"user:")+Name;}}
 public override string ToString(){return (System?"System   /   ":"User   /   ")+Name;}
 public bool IsBambu {get{
  return global::System.Text.RegularExpressions.Regex.IsMatch((Model+" "+Name),@"(?i)\b(bambu(?:\s*lab)?|bbl|h[23][a-z]|a1|p[12][ps]|x1[ce]?)\b");
 }}
 public bool Matches(Printer p){
  if(!p.Enabled)return false;
  if(String.Equals(p.Name,Name,StringComparison.OrdinalIgnoreCase)||p.Aliases.Any(a=>String.Equals(a,Name,StringComparison.OrdinalIgnoreCase)))return true;
  if(!String.IsNullOrWhiteSpace(Model)&&!String.IsNullOrWhiteSpace(p.Model)&&
     String.Equals(Model.Trim(),p.Model.Trim(),StringComparison.OrdinalIgnoreCase))return true;
  if(!p.Bambu){
   // Legacy Snapmaker/PAXX aliases remain valid as a fallback.
   return (Model+" "+Name).IndexOf("snapmaker u1",StringComparison.OrdinalIgnoreCase)>=0&&
     (p.Name.IndexOf("snapmaker u1",StringComparison.OrdinalIgnoreCase)>=0||p.Name.IndexOf("paxx",StringComparison.OrdinalIgnoreCase)>=0);
  }
  // Known legacy serial families are a fallback, never an allowlist.
  string family=p.Serial.StartsWith("030")?"a1 mini":p.Serial.StartsWith("039")?"a1":p.Serial.StartsWith("01P")?"p1s":p.Serial.StartsWith("01S")?"p1p":"";
  string model=(Model+" "+Name).ToLowerInvariant();
  return family!=""&&global::System.Text.RegularExpressions.Regex.IsMatch(model,@"\b"+family+@"\b")&&!(family=="a1"&&model.Contains("a1 mini"));
 }
}
public class PresetList {
 public string Active="";
 public List<Preset> Items=new List<Preset>();
 public Printer Resolve(Preset item,Printer[] printers){
  string endpoint=Profiles.Address(item.Host,item.HostPort);
  if(endpoint!=""){
   var direct=printers.Where(p=>p.Enabled&&!p.Bambu&&String.Equals(p.Endpoint,endpoint,StringComparison.OrdinalIgnoreCase)&&item.Matches(p)).ToArray();
   if(direct.Length==1)return direct[0];
  }
  var exact=printers.Where(p=>p.Enabled&&(String.Equals(p.Name,item.Name,StringComparison.OrdinalIgnoreCase)||p.Aliases.Any(a=>String.Equals(a,item.Name,StringComparison.OrdinalIgnoreCase)))).ToArray();
  if(exact.Length>0)return exact.Length==1?exact[0]:null;
  var matches=printers.Where(item.Matches).ToArray();
  return matches.Length==1?matches[0]:null;
 }
 public CameraChoice Choice(Printer p,Config config){
  var linked=Items.Where(x=>Resolve(x,config.Printers)==p)
   .OrderByDescending(x=>x.Name==Active).ThenByDescending(x=>x.Name==p.Name).ThenBy(x=>x.System);
  foreach(var item in linked){
   if(item.Name!=Active&&item.Name!=p.Name&&!item.System&&!p.Aliases.Contains(item.Name))continue;
   CameraChoice choice;
   if(config.Cameras.TryGetValue(item.Key,out choice))return choice;
  }
  return new CameraChoice();
 }
}
public class Config {
 [System.Web.Script.Serialization.ScriptIgnore] public Printer[] Printers=Enumerable.Range(0,4).Select(x=>new Printer()).ToArray();
 public Dictionary<string,CameraChoice> Cameras=new Dictionary<string,CameraChoice>();
 public Dictionary<string,Rule> Rules=new Dictionary<string,Rule>();
 public string[] Sounds={"",""};
}
public partial class App {
 public static readonly string Dir=Path.Combine(Environment.GetEnvironmentVariable("LOCALAPPDATA") ?? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"OrcaPLUS","Local"),"OrcaNotify");
 public static readonly object PinLock=new object();
 static string file=Path.Combine(Dir,"tabs-settings.json");
 static Color green=Color.FromArgb(32,191,126),red=Color.FromArgb(242,100,98),panel=Color.FromArgb(43,46,51),muted=Color.FromArgb(183,192,201);
 Config cfg;

 [DllImport("user32.dll")]static extern bool SetForegroundWindow(IntPtr window);
 [DllImport("user32.dll")]static extern bool FlashWindow(IntPtr window,bool invert);
 [DllImport("user32.dll")]static extern bool DestroyIcon(IntPtr icon);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)]static extern int RegisterWindowMessage(string message);
 [DllImport("user32.dll")]static extern bool SetProcessDPIAware();
 [DllImport("winmm.dll",CharSet=CharSet.Unicode)]static extern int mciSendString(string cmd,string output,int len,IntPtr callback);
 // ITaskbarList3 inherits the six ITaskbarList / ITaskbarList2 methods in this order.
 [ComImport,Guid("56FDF344-FD6D-11D0-958A-006097C9A090")]
 class TaskbarList {}
 [ComImport,Guid("EA1AFB91-9E28-4B86-90E9-9E9F8A5EEFAF"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface ITaskbarList3 {
  void HrInit();
  void AddTab(IntPtr window);
  void DeleteTab(IntPtr window);
  void ActivateTab(IntPtr window);
  void SetActiveAlt(IntPtr window);
  void MarkFullscreenWindow(IntPtr window,[MarshalAs(UnmanagedType.Bool)] bool fullscreen);
  void SetProgressValue(IntPtr window,ulong completed,ulong total);
  void SetProgressState(IntPtr window,uint state);
 }
 static Icon StatusIcon(bool bad,int size){
  using(var bitmap=new Bitmap(size,size,System.Drawing.Imaging.PixelFormat.Format32bppArgb)){
   using(var g=Graphics.FromImage(bitmap))
   using(var fill=new SolidBrush(Color.FromArgb(29,31,35)))
   using(var rim=new Pen(bad?red:green,1.8f))
   using(var pen=new Pen(bad?red:green,4.2f)){
    g.Clear(Color.Transparent);
    g.SmoothingMode=SmoothingMode.AntiAlias;
    g.PixelOffsetMode=PixelOffsetMode.HighQuality;
    g.ScaleTransform(size/32f,size/32f);
    g.FillEllipse(fill,1,1,30,30);
    g.DrawEllipse(rim,1,1,30,30);
    pen.StartCap=pen.EndCap=LineCap.Round;
    pen.LineJoin=LineJoin.Round;
    if(bad){
     g.DrawLine(pen,10,10,22,22);
     g.DrawLine(pen,10,22,22,10);
    }else g.DrawLines(pen,new[]{new Point(8,16),new Point(14,22),new Point(24,10)});
   }
   // FromHandle borrows the HICON. Keep a managed copy and free the GDI handle here.
   IntPtr handle=bitmap.GetHicon();
   try{using(var borrowed=Icon.FromHandle(handle))return (Icon)borrowed.Clone();}
   finally{DestroyIcon(handle);}
  }
 }
 sealed class AlertWindow:Form {
  const int WM_SETICON=0x80;
  const uint NoProgress=0,Normal=2,Error=4;
  static readonly int TaskbarButtonCreated=RegisterWindowMessage("TaskbarButtonCreated");
  readonly bool bad;
  readonly Icon large,small;
  ITaskbarList3 taskbar;
  internal AlertWindow(bool failed){
   bad=failed;
   large=StatusIcon(bad,Math.Max(32,SystemInformation.IconSize.Width));
   small=StatusIcon(bad,Math.Max(16,SystemInformation.SmallIconSize.Width));
   Icon=large;
   ShowIcon=true;
   ShowInTaskbar=true;
  }
  void ApplyIcons(){
   // Borderless forms may omit the native window icons even with Form.Icon set.
   SendMessage(Handle,WM_SETICON,(IntPtr)1,large.Handle);
   SendMessage(Handle,WM_SETICON,IntPtr.Zero,small.Handle);
  }
  protected override void OnHandleCreated(EventArgs e){
   base.OnHandleCreated(e);
   ApplyIcons();
  }
  internal bool Highlight(){
   if(!IsHandleCreated||IsDisposed)return false;
   ApplyIcons();
   try{
    if(taskbar==null){
     taskbar=(ITaskbarList3)new TaskbarList();
     taskbar.HrInit();
    }
    taskbar.SetProgressValue(Handle,1,1);
    taskbar.SetProgressState(Handle,bad?Error:Normal);
    return true;
   }catch(COMException){}catch(InvalidCastException){}
   ReleaseTaskbar();
   return false;
  }
  void ReleaseTaskbar(){
   if(taskbar==null)return;
   try{if(IsHandleCreated)taskbar.SetProgressState(Handle,NoProgress);}
   catch(COMException){}
   finally{Marshal.ReleaseComObject(taskbar);taskbar=null;}
  }
  protected override void WndProc(ref Message m){
   base.WndProc(ref m);
   // Explorer can create the button asynchronously or recreate it after a restart.
   if(TaskbarButtonCreated!=0&&m.Msg==TaskbarButtonCreated&&Visible){
    ReleaseTaskbar();
    Highlight();
   }
  }
  protected override void OnHandleDestroyed(EventArgs e){
   ReleaseTaskbar();
   base.OnHandleDestroyed(e);
  }
  protected override void Dispose(bool disposing){
   if(disposing)ReleaseTaskbar();
   base.Dispose(disposing);
   if(disposing){
    if(small!=null)small.Dispose();
    if(large!=null)large.Dispose();
   }
  }
 }
 static void Front(Form f){
  f.WindowState=FormWindowState.Normal;f.TopMost=true;f.Show();f.BringToFront();f.Activate();
  var alert=f as AlertWindow;
  bool highlighted=alert!=null&&alert.Highlight();
  if(!SetForegroundWindow(f.Handle)&&!highlighted)FlashWindow(f.Handle,true);
 }
 static Label L(Control f,string text,int x,int y,int w,int h=26,float size=10){
  var l=new Label{Text=text,AutoEllipsis=true,UseMnemonic=false,Font=new Font("Segoe UI",size,size>11?FontStyle.Bold:FontStyle.Regular),TextAlign=ContentAlignment.MiddleLeft};
  l.SetBounds(x,y,w,h);f.Controls.Add(l);return l;
 }
 static Button B(Control f,string text,int x,int y,int w,Action action,bool accent=false){
  var b=new Button{Text=text,FlatStyle=FlatStyle.Flat,BackColor=accent?green:panel,ForeColor=accent?Color.Black:Color.White,Cursor=Cursors.Hand};
  b.FlatAppearance.BorderSize=0;b.SetBounds(x,y,w,34);b.Click+=(s,e)=>action();f.Controls.Add(b);return b;
 }
 static void Sound(string path,bool bad){
  mciSendString("close notifyTone",null,0,IntPtr.Zero);
  if(path!=""&&File.Exists(path)&&mciSendString("open \""+path+"\" alias notifyTone",null,0,IntPtr.Zero)==0&&mciSendString("play notifyTone from 0",null,0,IntPtr.Zero)==0)return;
  if(bad)SystemSounds.Hand.Play();else SystemSounds.Asterisk.Play();
 }
 [DllImport("user32.dll")]static extern bool ReleaseCapture();
 [DllImport("user32.dll")]static extern IntPtr SendMessage(IntPtr h,int m,IntPtr w,IntPtr l);
 static void CloseStyle(Button b,bool bad){
  Color hover=bad?Color.FromArgb(153,28,40):Color.FromArgb(207,45,58);
  Color normal=b.ForeColor;
  b.FlatAppearance.MouseOverBackColor=hover;
  b.FlatAppearance.MouseDownBackColor=Color.FromArgb(124,19,30);
  b.MouseEnter+=(s,e)=>b.ForeColor=Color.White;
  b.MouseLeave+=(s,e)=>b.ForeColor=normal;
  Round(b,9);
 }
 internal static void Round(Control b,int radius){
  using(var path=new System.Drawing.Drawing2D.GraphicsPath()){
   int d=radius*2,w=b.Width,h=b.Height;
   path.AddArc(0,0,d,d,180,90);path.AddArc(w-d,0,d,d,270,90);
   path.AddArc(w-d,h-d,d,d,0,90);path.AddArc(0,h-d,d,d,90,90);
   path.CloseFigure();b.Region=new Region(path);
  }
 }
 internal static Form Header(bool bad,bool cancelled=false){
  string title=cancelled?"Print cancelled":bad?"Print error":"Print complete";
  var f=new AlertWindow(bad){Text="Orca PLUS  |  "+title,Font=new Font("Segoe UI",10),ForeColor=Color.White,FormBorderStyle=FormBorderStyle.None,MaximizeBox=false,AutoScaleMode=AutoScaleMode.None};
  f.ClientSize=new Size(584,bad?548:494);
  f.StartPosition=FormStartPosition.Manual;
  var area=Screen.FromPoint(Cursor.Position).WorkingArea;
  f.Location=new Point(area.Left+(area.Width-f.Width)/2,area.Top+(area.Height-f.Height)/2);
  Round(f,18);
  f.BackColor=Color.FromArgb(43,43,48);
  var bar=new Panel{Bounds=new Rectangle(8,6,568,48),BackColor=Color.FromArgb(81,81,91),ForeColor=Color.White};
  Round(bar,10);
  f.Controls.Add(bar);
  var titleLabel=L(bar,title,14,0,335,48,15);titleLabel.ForeColor=bad?red:Color.FromArgb(255,169,116);
  var time=L(bar,DateTime.Now.ToString("HH:mm:ss"),373,0,134,48,12);time.TextAlign=ContentAlignment.MiddleRight;
  foreach(Control c in new Control[]{bar,titleLabel,time})c.MouseDown+=(o,e)=>{if(e.Button==MouseButtons.Left){ReleaseCapture();SendMessage(f.Handle,161,(IntPtr)2,IntPtr.Zero);}};
  var x=B(bar,"×",520,6,40,()=>f.Close());x.BackColor=bar.BackColor;x.Font=new Font("Segoe UI",15);x.TabStop=false;CloseStyle(x,bad);
  var close=B(f,"Close",422,f.ClientSize.Height-50,140,()=>f.Close(),true);CloseStyle(close,bad);
  close.BackColor=Color.FromArgb(208,63,76);close.ForeColor=Color.White;close.Name="CloseAction";
  return f;
 }
 async void Popup(Printer p,bool bad,string job,string msg,string sound,CameraChoice choice){
  bool cancelled=(msg??"").Trim().StartsWith("Print cancelled",StringComparison.OrdinalIgnoreCase);
  bad=bad||cancelled;
  var f=Header(bad,cancelled);
  L(f,p.Title+"   /   "+(job==""?"Print job":job),22,57,540,31,11);
  var image=new PictureBox{BackColor=Color.Black,SizeMode=PictureBoxSizeMode.Zoom};
  image.SetBounds(22,90,540,304);f.Controls.Add(image);
  var note=L(image,"Loading camera image…",12,105,516,90,11);note.TextAlign=ContentAlignment.MiddleCenter;
  if(bad){
   string reason=String.IsNullOrWhiteSpace(msg)?"The printer did not provide an error description.":msg.Trim();
   var details=new TextBox{ReadOnly=true,Multiline=true,WordWrap=true,TabStop=false,BorderStyle=BorderStyle.None,
    BackColor=f.BackColor,ForeColor=Color.FromArgb(255,176,168),Font=new Font("Segoe UI",11),Text=reason};
   details.SetBounds(22,405,540,84);
   if(TextRenderer.MeasureText(reason,details.Font,new Size(details.Width,Int32.MaxValue),TextFormatFlags.NoPrefix|TextFormatFlags.WordBreak|TextFormatFlags.TextBoxControl).Height>details.Height)
    details.ScrollBars=ScrollBars.Vertical;
   f.Controls.Add(details);
  }else L(f,msg,22,400,540,38).ForeColor=muted;
  var close=(Button)f.Controls["CloseAction"];close.Enabled=false;
  var delay=new Timer{Interval=1400};delay.Tick+=(s,e)=>{delay.Stop();close.Enabled=true;};delay.Start();
  f.FormClosed+=(s,e)=>{delay.Dispose();if(image.Image!=null)image.Image.Dispose();mciSendString("close notifyTone",null,0,IntPtr.Zero);};
  Front(f);f.Focus();
  if(sound!=null)Sound(sound,bad);
  try{
   var photo=await Task.Run(()=>{
    if(p.Bambu&&!choice.Custom){
     var cached=DeviceReader.LastCamera(p,true);
     if(cached!=null)return cached;
    }
    return p.Photo(choice);
   });
   if(f.IsDisposed){photo.Dispose();return;}
   image.Image=photo;
   if(photo.Tag is string){
    note.SetBounds(0,image.Height-28,image.Width,28);
    note.BackColor=Color.FromArgb(29,31,35);note.Text=(string)photo.Tag;
   }else note.Hide();
  }catch(Exception){if(!f.IsDisposed)note.Text="Camera unavailable";}
 }
 static ComboBox Drop(Form f,int x,int y,int width){
  var c=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList,FlatStyle=FlatStyle.Flat,
   BackColor=panel,ForeColor=Color.White,MaxDropDownItems=12,IntegralHeight=false,DropDownHeight=265};
  c.DrawMode=DrawMode.OwnerDrawFixed;c.ItemHeight=25;
  c.DrawItem+=(sender,e)=>{
   bool active=(e.State&DrawItemState.Selected)!=0&&(e.State&DrawItemState.ComboBoxEdit)==0;
   Color bg=active?Color.FromArgb(17,107,81):panel;
   using(var fill=new SolidBrush(bg))e.Graphics.FillRectangle(fill,e.Bounds);
   if(e.Index>=0)TextRenderer.DrawText(e.Graphics,c.Items[e.Index].ToString(),c.Font,
    new Rectangle(e.Bounds.X+6,e.Bounds.Y,e.Bounds.Width-10,e.Bounds.Height),Color.White,bg,
    TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
  };
  c.SetBounds(x,y,width,30);f.Controls.Add(c);return c;
 }

}
}
