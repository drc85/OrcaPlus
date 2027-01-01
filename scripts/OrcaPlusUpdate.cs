using System;
using System.IO;
using System.Net;
using System.Diagnostics;
using System.Windows.Forms;
using System.Web.Script.Serialization;
using System.Text.RegularExpressions;

namespace OrcaPlus {
public static class Update {
    // Set to the public GitHub repository URL when Orca PLUS is released.
    const string RepositoryUrl="";
    static string Repository(string url){
        var match=Regex.Match(url.Trim(),@"\Ahttps://github\.com/([A-Za-z0-9-]+/[A-Za-z0-9_.-]+)/?\z",RegexOptions.IgnoreCase);
        return match.Success ? match.Groups[1].Value : "";
    }
    public sealed class Release {public string tag_name {get;set;} public bool draft {get;set;} public bool prerelease {get;set;}}
    static bool Newer(string tag,string current){
        var re=new Regex(@"^(?:plus-|[vV])?(\d+(?:\.\d+){0,3})$");
        var a=re.Match(tag);var b=re.Match(current);
        if(!a.Success || !b.Success)return !String.Equals(tag,current,StringComparison.OrdinalIgnoreCase);
        var x=a.Groups[1].Value.Split('.');var y=b.Groups[1].Value.Split('.');
        for(int i=0;i<4;i++){
            int av=i<x.Length?Int32.Parse(x[i]):0,bv=i<y.Length?Int32.Parse(y[i]):0;
            if(av!=bv)return av>bv;
        }
        return false;
    }
    [STAThread] public static int Main(string[] args){
        if(args.Length==1 && args[0]=="--test")
            return Repository("")=="" && Repository("https://github.com/example/project/")=="example/project" &&
                Repository("https://example.org/a/b")=="" && Newer("plus-100","plus-92") && !Newer("plus-91","plus-92") && Newer("v1.10.0","1.9.9") && !Newer("v2.1","2.1.0") ? 0 : 1;
        if(args.Length!=1 || args[0]!="--check")return 0;
        string title="Orca PLUS";
        string repo=Repository(RepositoryUrl);
        if(repo.Length==0){
            MessageBox.Show("Orca PLUS updates aren't configured yet.",title,MessageBoxButtons.OK,MessageBoxIcon.Information);
            return 0;
        }
        string Api="https://api.github.com/repos/"+repo+"/releases/latest";
        string Page="https://github.com/"+repo+"/releases/latest";
        try{
            ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
            var req=(HttpWebRequest)WebRequest.Create(Api);
            req.UserAgent="Orca-PLUS-Release-Check";req.Timeout=10000;req.ReadWriteTimeout=10000;
            req.Accept="application/vnd.github+json";
            Release latest;
            using(var response=req.GetResponse())
            using(var reader=new StreamReader(response.GetResponseStream()))
                latest=new JavaScriptSerializer().Deserialize<Release>(reader.ReadToEnd());
            if(latest==null || latest.draft || latest.prerelease || String.IsNullOrWhiteSpace(latest.tag_name))throw new InvalidDataException();
            string marker=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,@"resources\orca_plus\release.txt");
            string current=File.Exists(marker)?File.ReadAllText(marker).Trim():"";
            if(current.Length>0 && !Newer(latest.tag_name,current)){
                MessageBox.Show("Orca PLUS is up to date.  "+current,title);return 0;
            }
            if(MessageBox.Show("Latest release: "+latest.tag_name+"\nOpen the GitHub release page?",title,MessageBoxButtons.YesNo,MessageBoxIcon.Information)==DialogResult.Yes)
                Process.Start(new ProcessStartInfo(Page){UseShellExecute=true});
        }catch(WebException e){
            var r=e.Response as HttpWebResponse;
            MessageBox.Show(r!=null && r.StatusCode==HttpStatusCode.NotFound?"No public Orca PLUS release is available yet.":"Could not reach GitHub. Try again later.",title);
        }catch(Exception){MessageBox.Show("Could not read the latest Orca PLUS release.",title);}
        return 0;
    }
}
}
