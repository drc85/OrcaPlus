#include "PlusNotice.hpp"
// Shared by context menus, toolbar and ImGui tools. Included once by GUI_Factories.cpp.
#include "PlusSvgStyles.hpp"
#include "TextureLibrary.hpp"
#include "PlusTexturePicker.hpp"
#include <wx/dcbuffer.h>
#include <wx/glcanvas.h>
#include <wx/menu.h>
#include <wx/weakref.h>
#include "libslic3r/Format/OBJ.hpp"
#include <wx/graphics.h>
#include <wx/mstream.h>
#include <wx/scrolbar.h>
#include <wx/filedlg.h>
#include <wx/display.h>
#include <wx/timer.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/textctrl.h>
#include "nanosvg/nanosvg.h"
#include "nanosvg/nanosvgrast.h"
#include <miniz.h>
#include <filesystem>
#include <fstream>
#include <future>
#include <deque>
#include <map>
#include <set>

namespace Slic3r::GUI::PlusSvgLibrary {
#ifdef __WXMSW__
void folderDropdown(wxWindow*,wxPoint,const std::vector<wxString>&,int,std::function<void(int)>);
#endif
namespace {
namespace disk=std::filesystem;
using Path=disk::path;
using Files=std::vector<Path>;
wxString display(const Path& p){return wxString::FromUTF8(p.u8string());}
std::string option(const char* key){return wxGetApp().app_config->get("toolbar",key);}
int number(const char* key,int fallback,int lo,int hi){
    long n;
    return wxString::FromUTF8(option(key)).ToLong(&n)&&n>=lo&&n<=hi?int(n):fallback;
}
Path folder(bool svg){return disk::u8path(option(svg?"svg_library":"plus_library"));}
bool ready(const Path& path){
    std::error_code ec;
    return !path.empty()&&path.is_absolute()&&disk::is_directory(path,ec);
}
Path heightFolder(){return disk::u8path(option("height_library"));}
int fileMode(const Path& path){
    auto ext=display(path.extension()).Lower();
    if(ext==".png"||ext==".jpg"||ext==".jpeg"||ext==".bmp")return 3;
    if(ext==".svg")return 1;
    return ext==".stl"||ext==".obj"||ext==".3mf"?2:0;
}
bool allows(Filter kind,int type){
    return (kind==Filter::All&&type!=3)||(kind==Filter::Stamp&&type!=2)||(kind==Filter::Height&&type==3)||
           (kind==Filter::Svg&&type==1)||(kind==Filter::Connector&&type==2);
}
Files scan(Filter kind,Path models,Path vectors,Path heights){
    Files files;
    for(int type:{1,2,3}){
        auto root=type==1?vectors:type==2?models:heights;
        if(!allows(kind,type)||!ready(root))continue;
        std::error_code ec;
        for(disk::recursive_directory_iterator it(root,disk::directory_options::skip_permission_denied,ec),end;
            !ec && it!=end;it.increment(ec)){
#ifdef _WIN32
            if(GetFileAttributesW(it->path().c_str())&FILE_ATTRIBUTE_REPARSE_POINT){
                it.disable_recursion_pending();
                if(it->is_directory(ec))continue;
            }
#endif
            if(fileMode(it->path())==type && (kind!=Filter::Connector||display(it->path().extension()).Lower()==".stl") && it->is_regular_file(ec))files.push_back(it->path());
        }
    }
    std::sort(files.begin(),files.end());
    return files;
}
bool identical(const Path& a,const Path& b){
    if(disk::equivalent(a,b))return true;
    if(disk::file_size(a)!=disk::file_size(b))return false;
    std::ifstream x(a,std::ios::binary),y(b,std::ios::binary);
    char first[16384],second[16384];
    while(x&&y){
        x.read(first,sizeof(first));y.read(second,sizeof(second));
        if(x.gcount()!=y.gcount()||memcmp(first,second,size_t(x.gcount())))return false;
    }
    return x.eof()&&y.eof()&&!x.bad()&&!y.bad();
}
Path importFile(const Path& source,const Path& root){
    auto rel=disk::relative(source,root);
    if(!rel.empty() && !rel.is_absolute() && *rel.begin()!="..")return source;
    auto dest=root/source.filename();
    for(int n=2;disk::exists(dest);++n){
        if(disk::is_regular_file(dest)&&identical(source,dest))return dest;
        dest=root/(source.stem().wstring()+L" ("+std::to_wstring(n)+L")"+source.extension().wstring());
    }
    // copy_file fails if a concurrent import has claimed the name.
    disk::copy_file(source,dest);
    return dest;
}
// The worker owns only paths and pixel buffers. No windows or GL resources.
struct Preview {
    static constexpr int side=192;
    std::vector<unsigned char> png,pixels;
    void project(const Path& path){
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        if(!in||in.tellg()<=0)return;
        mz_zip_archive zip{};
        zip.m_pIO_opaque=&in;
        zip.m_pRead=[](void* data,mz_uint64 pos,void* buf,size_t size)->size_t{
            auto& stream=*static_cast<std::ifstream*>(data);
            stream.clear();stream.seekg(std::streamoff(pos));stream.read((char*)buf,size);
            return size_t(stream.gcount());
        };
        if(!mz_zip_reader_init(&zip,mz_uint64(in.tellg()),0))return;
        struct Guard{mz_zip_archive* ptr;~Guard(){mz_zip_reader_end(ptr);}} guard{&zip};
        for(auto name:{"Metadata/thumbnail.png","Metadata/plate_1.png","Metadata/bbl_thumbnail.png","Metadata/plate_1_small.png","Thumbnails/thumbnail.png"}){
            int id=mz_zip_reader_locate_file(&zip,name,nullptr,0);
            mz_zip_archive_file_stat meta{};
            if(id<0||!mz_zip_reader_file_stat(&zip,id,&meta)||meta.m_uncomp_size>8388608||meta.m_uncomp_size<24)continue;
            png.resize(size_t(meta.m_uncomp_size));
            if(mz_zip_reader_extract_to_mem(&zip,id,png.data(),png.size(),0)){
                auto dim=[&](int i){return (unsigned(png[i])<<24)|(png[i+1]<<16)|(png[i+2]<<8)|png[i+3];};
                if(dim(16)<=4096&&dim(20)<=4096)return;
            }
            png.clear();
        }
    }
    void load(const Path& path,int svgSize=side){
        auto ext=display(path.extension()).Lower();
        if(ext==".3mf"){project(path);return;}
        auto length=disk::file_size(path);
        if(!length)return;
        if(fileMode(path)==3){
            if(length>32000000)return;
            std::ifstream in(path,std::ios::binary);
            png.resize(size_t(length));if(!in.read((char*)png.data(),length))png.clear();return;
        }
        constexpr int N=side;
        if(ext==".svg"){
            const int N=svgSize;
            if(length>12000000)return;
            std::string xml(size_t(length),'\0');
            std::ifstream input(path,std::ios::binary);
            if(!input.read(xml.data(),length))return;
            plusVaseInlineStyles(xml);
            std::unique_ptr<NSVGimage,decltype(&nsvgDelete)> svg(nsvgParse(xml.data(),"px",96.f),nsvgDelete);
            if(!svg||!svg->shapes||!(svg->width>0&&svg->height>0))return;
            float scale=(N-8)/std::max(svg->width,svg->height);
            if(!std::isfinite(scale)||scale<=0)return;
            auto* raster=nsvgCreateRasterizer();if(!raster)return;
            pixels.resize(N*N*4);
            nsvgRasterize(raster,svg.get(),(N-svg->width*scale)/2,(N-svg->height*scale)/2,scale,pixels.data(),N,N,N*4);
            nsvgDeleteRasterizer(raster);return;
        }
        TriangleMesh mesh;
        if(length>100000000)return;
        if(ext==".obj"){
            ObjInfo info;std::string message;
            if(!load_obj(path.u8string().c_str(),&mesh,info,message))return;
        }else if(!mesh.ReadSTLFile(path.u8string().c_str()))return;
        if(mesh.empty())return;
        auto box=mesh.bounding_box();
        double span=box.size().norm();if(!(span>0))return;
        pixels.resize(N*N*4);
        std::vector<float> depth(N*N,-std::numeric_limits<float>::infinity());
        auto projectPoint=[&](int i){
            Vec3d v=(mesh.its.vertices[i].cast<double>()-box.center())*((N-6)/span);
            return Vec3d(N*.5+.707*(v.x()-v.y()),N*.5+.408*(v.x()+v.y())-.816*v.z(),-v.sum());
        };
        for(auto& face:mesh.its.indices){
            auto a=projectPoint(face.x()),b=projectPoint(face.y()),c=projectPoint(face.z());
            Vec3d u=b-a,v=c-a,n=u.cross(v);
            if(!n.allFinite()||std::abs(n.z())<1.e-9)continue;
            int shade=75+int(145*std::abs(n.normalized().dot(Vec3d(.35,.47,.8))));
            for(int y=std::max(0,int(std::min({a.y(),b.y(),c.y()})));y<N&&y<=std::max({a.y(),b.y(),c.y()});++y)
            for(int x=std::max(0,int(std::min({a.x(),b.x(),c.x()})));x<N&&x<=std::max({a.x(),b.x(),c.x()});++x){
                double dx=x+.5-a.x(),dy=y+.5-a.y();
                double s=(dx*v.y()-dy*v.x())/n.z(),t=(dy*u.x()-dx*u.y())/n.z();
                if(s<0||t<0||s+t>1)continue;
                int idx=y*N+x;float z=float(a.z()+s*u.z()+t*v.z());
                if(z<=depth[idx])continue;
                depth[idx]=z;auto* p=pixels.data()+4*idx;
                p[0]=shade+22;p[1]=shade;p[2]=shade-12;p[3]=255;
            }
        }
    }
    wxBitmap bitmap(){
        wxLogNull silence;
        if(!png.empty()){
            wxMemoryInputStream stream(png.data(),png.size());wxImage image(stream,wxBITMAP_TYPE_ANY);
            if(image.IsOk()){
                double scale=double(side)/std::max(image.GetWidth(),image.GetHeight());
                return wxBitmap(image.Scale(std::max(1,int(scale*image.GetWidth())),std::max(1,int(scale*image.GetHeight())),wxIMAGE_QUALITY_HIGH));
            }
        }
        if(pixels.empty())return {};
        wxImage out(side,side);out.InitAlpha();
        for(int i=0;i<side*side;++i){
            memcpy(out.GetData()+3*i,pixels.data()+4*i,3);out.GetAlpha()[i]=pixels[4*i+3];
        }
        return wxBitmap(out);
    }
};
struct Cached {disk::file_time_type stamp;wxBitmap bitmap;};
using Cache=std::map<Path,Cached>;
Cache& cache(){static Cache entries;return entries;}
struct Drop {
    int plate=-1;
    Vec2d pixel=Vec2d::Zero();
    Vec3d world=Vec3d::Zero();
};
bool onBed(const Pointfs& shape,const Vec3d& point){
    if(shape.size()<3||!point.allFinite())return false;
    bool inside=false;
    for(size_t i=0,j=shape.size()-1;i<shape.size();j=i++){
        const auto& a=shape[i];const auto& b=shape[j];
        if((a.y()>point.y())!=(b.y()>point.y()) &&
           point.x()<a.x()+(b.x()-a.x())*(point.y()-a.y())/(b.y()-a.y()))inside=!inside;
    }
    return inside;
}
Drop bedTarget(wxPoint screen){
    Drop drop;
    auto* pl=wxGetApp().plater();
    auto* canvas=pl?pl->get_view3D_canvas3D():nullptr;
    auto* view=canvas?canvas->get_wxglcanvas():nullptr;
    if(!view||!view->IsShownOnScreen()||!view->GetScreenRect().Contains(screen))return drop;
    auto point=view->ScreenToClient(screen);
    drop.pixel=Vec2d(point.x,point.y);canvas->apply_retina_scale(drop.pixel);
    auto ray=canvas->mouse_ray(Point(coord_t(drop.pixel.x()),coord_t(drop.pixel.y())));
    if(std::abs(ray.b.z()-ray.a.z())<1.e-9)return drop;
    drop.world=ray.intersect_plane(0.);
    auto& plates=pl->get_partplate_list();
    for(int i=0;i<plates.get_plate_count();++i){
        auto* plate=plates.get_plate(i);
        if(!plate||plate->is_locked()||!onBed(plate->get_shape(),drop.world))continue;
        for(const auto& excluded:plate->get_exclude_areas())
            if(excluded.contains(drop.world))return drop;
        drop.plate=i;break;
    }
    return drop;
}
class Browser final:public wxDialog {
    Filter kind;
    Path category;
    Files all,visible;
    wxTimer timer{this};

    wxScrollBar* scroll;
    wxRect bounds;
    int cols,rows,cell,top,width,height,first=0,mode=0,hot=-1,delay=0,ticks=0;
    bool loading=true,draggingFile=false;
    wxPoint pressAt;
    Path pressed,selectedPath;
    bool placing=false;
    wxCursor dragCursor;
    int dragState=-1;
    std::future<Files> index;
    std::future<Preview> rendering;
    Path pending;
    disk::file_time_type stamp;
    std::set<Path> checked;
    enum Action {Choose,Prev,Next,Close,All,Vectors,Models,Auto,Heights,Textures,Tile};
    bool textures=false;
    std::weak_ptr<wxString> textureOwner;
    bool watchOwner=false;
    std::map<Path,wxString> packNames;
    bool supportsTextures()const{return kind==Filter::Stamp||kind==Filter::Height;}
    std::vector<wxRect> actions;
    int d(int n)const{return FromDIP(n);}
    int count()const{return int(visible.size());}
    int limit()const{return std::max(0,(count()+cols-1)/cols-rows);}
    int last()const{return std::min(count(),(first+rows)*cols);}
    wxRect tile(int i)const{return {(width-cols*cell-d(12))/2+(i%cols)*cell,top+(i/cols-first)*cell,cell-d(5),cell-d(5)};}
    void moveTo(int row){
        first=std::clamp(row,0,limit());
        scroll->SetScrollbar(first,rows,limit()+rows,rows);
        scroll->Enable(limit()>0);
        hot=-1;delay=0;Refresh(false);
    }
    std::set<Path> folderTiles;
    std::vector<Path> parents;
    void filter(){
        selectedPath.clear();visible.clear();folderTiles.clear();

        if(textures){
            packNames.clear();
            const Path packs("Plugins");
            std::map<std::string,int> ids;
            for(const auto& tex:texture_library()){
                if(tex.source==TextureSource::Plugin){
                    const auto id=ids.emplace(tex.pack_name,int(ids.size())).first->second;
                    const Path pack=packs/std::to_string(id);
                    packNames[pack]=wxString::FromUTF8(tex.pack_name);
                    if(category.empty())folderTiles.insert(packs);
                    else if(category==packs)folderTiles.insert(pack);
                    else if(category==pack)visible.push_back(disk::u8path(tex.path));
                }else if(category.empty())visible.push_back(disk::u8path(tex.path));
            }
            visible.insert(visible.begin(),folderTiles.begin(),folderTiles.end());
            if(!parents.empty())visible.insert(visible.begin(),Path{});
            hot=-1;delay=ticks=0;moveTo(0);return;
        }
        for(const auto& path:all){
            const int type=fileMode(path);
            if(mode&&mode!=type)continue;
            Path root=type==3?heightFolder():folder(type==1);
            if(!category.empty()){
                auto rel=path.lexically_relative(category);
                if(rel.empty()||*rel.begin()=="..")continue;
                root=category;
            }
            if(path.parent_path()==root)visible.push_back(path);
            else{
                auto rel=path.lexically_relative(root);
                if(!rel.empty()&&*rel.begin()!="..")folderTiles.insert(root/(*rel.begin()));
            }
        }
        visible.insert(visible.begin(),folderTiles.begin(),folderTiles.end());
        if(!parents.empty())visible.insert(visible.begin(),Path{});
        hot=-1;delay=ticks=0;moveTo(0);
    }
    bool navigation(const Path& p)const{return p.empty()||folderTiles.count(p)>0;}
    void finish(const Path& file){
        if(!wxFileExists(display(file))){plusNotice("This file is no longer available.","Library",wxOK,this);return;}
        if(kind==Filter::All&&fileMode(file)==3){plusNotice("Use a heightmap in Stamp or Creator.","Library",wxOK,this);return;}
        if(placing)return;
        if(watchOwner&&fileMode(file)==1){
            try{
                Preview svg;constexpr int n=1024;svg.load(file,n);
                if(svg.pixels.empty()){plusNotice("Cannot read SVG.","Library",wxOK,this);return;}
                wxImage gray(n,n);
                int peak=0;
                for(int i=0;i<n*n;++i)if(svg.pixels[i*4+3])peak=std::max(peak,int(svg.pixels[i*4])+svg.pixels[i*4+1]+svg.pixels[i*4+2]);
                for(int i=0;i<n*n;++i){
                    auto* rgba=&svg.pixels[i*4];
                    int value=(rgba[0]*299+rgba[1]*587+rgba[2]*114)/1000;
                    memset(gray.GetData()+i*3,peak?value*rgba[3]/255:rgba[3],3);
                }
                auto tmp=wxFileName::CreateTempFileName("OrcaPlusTexture");
                if(tmp.empty())return;
                struct Cleanup{wxString name;~Cleanup(){wxRemoveFile(name);}} cleanup{tmp};
                if(!gray.SaveFile(tmp,wxBITMAP_TYPE_PNG))return;
                std::string err;
                auto entry=import_texture_to_library(disk::path(tmp.ToStdWstring()).u8string(),err);
                if(!entry){plusNotice(wxString::FromUTF8(err),"Library",wxOK,this);return;}
                finish(disk::u8path(entry->path));return;
            }catch(...){plusNotice("Cannot convert SVG to texture.","Library",wxOK,this);return;}
        }
        placing=true;timer.Stop();
        result=display(file);
        if(IsModal()){EndModal(wxID_OK);return;}
        auto cb=std::move(onPick);Hide();Destroy();
        if(cb)wxGetApp().CallAfter([cb,file,where=drop]{cb(display(file),where);});
    }
    void browse(){
        ticks=0;hot=-1;Refresh(false);
        wxFileDialog dlg(this,"Choose file","","",kind==Filter::Svg||(!textures&&mode==1)?"SVG|*.svg":kind==Filter::Connector?"STL|*.stl":
            textures||kind==Filter::Height||mode==3?"Images|*.png;*.jpg;*.jpeg;*.bmp":mode==2?"Models|*.stl;*.obj;*.3mf":
            kind==Filter::Stamp?"Masks|*.svg;*.png;*.jpg;*.jpeg;*.bmp":"Library|*.stl;*.obj;*.3mf;*.svg",wxFD_OPEN|wxFD_FILE_MUST_EXIST);
        if(dlg.ShowModal()!=wxID_OK)return;
        try{
        Path source(dlg.GetPath().ToStdWstring());
        if(textures){
            std::string err;
            auto imported=import_texture_to_library(source.u8string(),err);
            if(!imported){plusNotice(wxString::FromUTF8(err),"Library",wxOK|wxICON_WARNING,this);return;}
            finish(disk::u8path(imported->path));return;
        }
        int type=fileMode(source);
        if(!type||!allows(kind,type)||(mode&&mode!=type)||(kind==Filter::Connector&&!dlg.GetPath().Lower().EndsWith(".stl")))return;
        bool svg=type==1;
        auto root=type==3?heightFolder():folder(svg);
        if(!ready(root)){
                plusNotice(type==3?"Choose a Heightmap / Image folder in Library settings first.":svg?"Choose an SVG folder in Preferences > ORCA PLUS > Library first.":"Choose an STL / OBJ / 3MF folder in Preferences > ORCA PLUS > Library first.","Library",wxOK,this);return;
            }
            finish(importFile(source,root));
        }catch(const std::exception&){plusNotice("Could not copy this file. Check the library folder, permissions and free space.","Library",wxOK|wxICON_WARNING,this);}
    }
    int hit(wxPoint p)const{
        for(int i=0;i<Tile;++i)if(actions[i].Contains(p))return i;
        for(int i=first*cols;i<last();++i)if(tile(i).Contains(p))return Tile+i;
        return -1;
    }
    void cancelFileDrag(){
        pressed.clear();draggingFile=false;dragState=-1;
        if(HasCapture())ReleaseMouse();
        SetCursor(wxNullCursor);
    }
    void startPress(wxMouseEvent& e){
        const auto point=e.GetPosition();
#ifdef __WXMSW__
        if(wxRect(d(6),d(6),width-d(12),d(32)).Contains(point)&&!actions[Close].Contains(point)&&!actions[Textures].Contains(point)){
            auto screen=ClientToScreen(point);
            ::SendMessageW((HWND)GetHandle(),WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(screen.x,screen.y));
            return;
        }
#endif
        int item=hit(point)-Tile;
        if(kind!=Filter::All||item<0||navigation(visible[item])||fileMode(visible[item])==3){e.Skip();return;}
        pressed=visible[item];pressAt=point;
        CaptureMouse();
    }
    void dragFile(wxMouseEvent& e){
        auto pos=e.GetPosition();
        if(!draggingFile){
            if(std::abs(pos.x-pressAt.x)<d(5)&&std::abs(pos.y-pressAt.y)<d(5))return;
            draggingFile=true;hot=-1;Refresh(false);
            dragCursor=wxCursor(wxCURSOR_HAND);
            auto it=cache().find(pressed);
            if(it!=cache().end()&&it->second.bitmap.IsOk()){
                auto image=it->second.bitmap.ConvertToImage();
                image.Rescale(32,32,wxIMAGE_QUALITY_HIGH);
                image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X,16);
                image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y,16);
                dragCursor=wxCursor(image);
            }
        }
        int state=GetClientRect().Contains(pos)?0:bedTarget(ClientToScreen(pos)).plate>=0?1:2;
        if(state!=dragState){
            dragState=state;
            SetCursor(state==2?wxCursor(wxCURSOR_NO_ENTRY):dragCursor);
        }
    }
    void activate(wxMouseEvent& event){
        if(!pressed.empty()){
            Path path=pressed;
            const auto pos=event.GetPosition();
            bool dragged=draggingFile||std::abs(pos.x-pressAt.x)>=d(5)||std::abs(pos.y-pressAt.y)>=d(5);
            cancelFileDrag();
            if(dragged){
                if(GetClientRect().Contains(pos))return;
                drop=bedTarget(ClientToScreen(pos));
                if(drop.plate>=0)finish(path);
            }else if(hit(pos)==hit(pressAt)){selectedPath=path;Refresh(false);}
            return;
        }
        auto pos=event.GetPosition();int action=hit(pos);
        switch(action){
        case Choose:browse();return;
        case Prev:if(first>0){moveTo(first-1);hot=Prev;ticks=0;}return;
        case Next:moveTo(first+rows);return;
        case Close:CloseBrowser();return;
        case Textures:
            textures=true;category.clear();parents.clear();filter();return;
        case Heights:case All:case Vectors:case Models:
            if(textures){textures=false;mode=0;}
            {int next=action==Heights?3:action-All;mode=next;category.clear();parents.clear();filter();}return;
        case Auto:if(first<limit()){moveTo(first+1);hot=Auto;ticks=0;}return;
        default:break;
        }
        if(action<Tile)return;
        auto path=visible[action-Tile];
        if(navigation(path)){
            if(path.empty()){
                if(parents.empty())return;
                category=parents.back();parents.pop_back();
            }else{parents.push_back(category);category=path;}
            filter();return;
        }
        if(kind!=Filter::All)finish(path);
    }
    template<class T> static bool done(std::future<T>& f){
        return f.valid()&&f.wait_for(std::chrono::milliseconds(0))==std::future_status::ready;
    }
    void tick(wxTimerEvent&){
        if(watchOwner&&textureOwner.expired()){timer.Stop();CloseBrowser();return;}
        if(done(index)){
            try{all=index.get();}catch(...){all.clear();}
            loading=false;filter();
        }
        if(hot>=Tile&&++delay==3)Refresh(false);
        if((hot==Auto||hot==Prev)&&pressed.empty()&&(hot==Prev?first>0:first<limit())&&actions[hot].Contains(ScreenToClient(wxGetMousePosition()))){
            if(++ticks>=8){int id=hot;moveTo(first+(id==Prev?-1:1));hot=id;ticks=4;}
        }else ticks=0;
        auto& store=cache();
        if(done(rendering)){
            wxBitmap bitmap;
            try{bitmap=rendering.get().bitmap();}catch(...){}
            if(store.size()>=256){
                for(auto it=store.begin();it!=store.end();++it){
                    if(std::find(visible.begin()+first*cols,visible.begin()+last(),it->first)==visible.begin()+last()){
                        store.erase(it);break;
                    }
                }
            }
            store[pending]={stamp,bitmap};Refresh(false);
        }
        if(rendering.valid())return;
        for(int i=first*cols;i<last();++i){
            auto& p=visible[i];if(navigation(p))continue;
            auto old=store.find(p);
            if(old!=store.end()&&checked.count(p))continue;
            std::error_code ec;
            stamp=disk::last_write_time(p,ec);
            checked.insert(p);
            if(old!=store.end()&&old->second.stamp==stamp)continue;
            pending=p;
            rendering=std::async(std::launch::async,[p]{
                Preview preview;preview.load(p);return preview;
            });
            break;
        }
    }
    void paint(wxPaintEvent&){
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(wxColour("#29292E")));dc.Clear();
        std::unique_ptr<wxGraphicsContext> g(wxGraphicsContext::Create(dc));
        if(!g)return;
        g->SetPen(*wxTRANSPARENT_PEN);
        auto box=[&](wxRect r,const char* color,int radius=6){
            g->SetBrush(wxBrush(wxColour(color)));g->DrawRoundedRectangle(r.x,r.y,r.width,r.height,d(radius));
        };
        auto text=[&](wxRect r,wxString s,const char* color="#F1F1F4",bool bold=false){
            wxFont font=bold?GetFont().Bold():GetFont();
            g->SetFont(font,wxColour(color));
            double w,h;g->GetTextExtent(s,&w,&h);
            if(w>r.width){
                dc.SetFont(font);s=wxControl::Ellipsize(s,dc,wxELLIPSIZE_MIDDLE,r.width);
                g->GetTextExtent(s,&w,&h);
            }
            g->DrawText(s,r.x+(r.width-w)*.5,r.y+(r.height-h)*.5);
        };
        box({d(6),d(6),width-d(12),d(32)},"#53535D",9);
        g->SetPen(wxPen(wxColour("#EEEEF2"),d(1)));g->SetBrush(*wxTRANSPARENT_BRUSH);
        g->DrawRoundedRectangle(d(16),d(15),d(22),d(15),d(3));
        g->StrokeLine(d(17),d(13),d(25),d(13));
        auto star=g->CreatePath();
        for(int i=0;i<10;i++){
            double a=i*.62831853-1.5707963,r=i%2?d(3):d(7);
            double x=d(27)+r*cos(a),y=d(23)+r*sin(a);
            if(i)star.AddLineToPoint(x,y);else star.MoveToPoint(x,y);
        }
        star.CloseSubpath();g->SetPen(*wxTRANSPARENT_PEN);
        g->SetBrush(g->CreateLinearGradientBrush(d(20),0,d(34),0,wxColour("#FFAF4F"),wxColour("#FF6996")));g->FillPath(star);
        const wxString formats=textures?"Textures":kind==Filter::All?"SVG / Models":kind==Filter::Stamp?"SVG / Image":kind==Filter::Svg?"SVG":kind==Filter::Height?"Image":"Models";
        text({d(41),d(6),width-d(81),d(32)},"Library - "+formats,"#FFFFFF",true);
        auto button=[&](int a,wxString label,bool enabled=true,bool selected=false){
            bool over=hot==a&&enabled;
            box(actions[a],over?(a==Choose?"#FF996D":a==Close?"#C64854":"#5A5A63"):selected?"#51413F":"#37373E");
            text(actions[a],label,!enabled?"#888891":over&&a==Choose?"#222226":selected?"#FFAF85":"#F5F5F8");
        };
        button(Close,"X");button(Choose,"Import");
        if(allows(kind,1))button(Vectors,"SVG",true,!textures&&mode==1);
        if(allows(kind,3))button(Heights,"Images",true,!textures&&mode==3);
        if(supportsTextures())button(Textures,"T.Disp.",true,textures);
        if(allows(kind,2))button(Models,"Models",true,mode==2);
        for(int id:{Prev,Auto}){
            auto r=actions[id];bool enabled=id==Prev?first>0:first<limit();
            box(r,hot==id&&enabled?"#54545E":"#35363C",5);
            auto c=r.GetPosition()+wxPoint(r.width/2,r.height/2);
            int h=id==Prev?-d(3):d(3);
            g->SetPen(wxPen(wxColour(enabled?"#FFAA82":"#787880"),d(2)));
            g->StrokeLine(c.x-d(7),c.y-h,c.x,c.y+h);g->StrokeLine(c.x,c.y+h,c.x+d(7),c.y-h);
            g->SetPen(*wxTRANSPARENT_PEN);
        }
        if(!count()){
            text({0,top,width-d(17),rows*cell},loading?"Loading...":textures?"No textures":all.empty()?"No files. Check ORCA PLUS > Library.":"No matches","#C3C3CD");
        }
        auto image=[&](wxRect r,const Path& path){
            auto found=cache().find(path);
            bool svg=display(path.extension()).Lower()==".svg";
            if(found==cache().end()||!found->second.bitmap.IsOk()){
                text(r,display(path.extension()).Mid(1).Upper(),"#FFAB85",true);return;
            }
            if(svg){
                const int step=std::max(d(6),r.width/12);
                g->SetPen(*wxTRANSPARENT_PEN);
                for(int y=0;y<r.height;y+=step)for(int x=0;x<r.width;x+=step){
                    g->SetBrush(wxBrush(wxColour(((x/step+y/step)&1)?"#77777F":"#B4B4BB")));
                    g->DrawRectangle(r.x+x,r.y+y,std::min(step,r.width-x),std::min(step,r.height-y));
                }
            }
            auto& bmp=found->second.bitmap;
            double scale=double(std::min(r.width,r.height)-d(4))/std::max(bmp.GetWidth(),bmp.GetHeight());
            double w=bmp.GetWidth()*scale,h=bmp.GetHeight()*scale;
            g->DrawBitmap(bmp,r.x+(r.width-w)/2,r.y+(r.height-h)/2,w,h);
        };
        for(int i=first*cols;i<last();++i){
            auto r=tile(i);auto& path=visible[i];
            box(r,path==selectedPath&&!path.empty()?"#975842":i+Tile==hot?"#53535D":"#35353B");
            int size=r.height-d(25);
            if(navigation(path)){
                const int cx=r.x+r.width/2,cy=r.y+size/2;
                box({cx-size/3,cy-size/5,size/3,size/5},"#FFAC72",3);
                box({cx-size/3,cy-size/8,2*size/3,size/2},"#E99162",4);
                text({cx-size/3,cy-size/8,2*size/3,size/2},path.empty()?wxString(L"\u2191"):wxString(L"\u2193"),"#28282D",true);
                text({r.x+d(3),r.GetBottom()-d(21),r.width-d(6),d(20)},path.empty()?wxString("Up"):packNames.count(path)?packNames.at(path):display(path.filename()),"#FFD3A3");
                continue;
            }
            image({r.x+(r.width-size)/2,r.y+d(3),size,size},path);
            text({r.x+d(3),r.GetBottom()-d(21),r.width-d(6),d(20)},display(path.filename()));
        }
        if(hot>=Tile&&hot<Tile+count()&&!navigation(visible[hot-Tile])&&delay>=3){
            auto& path=visible[hot-Tile];auto r=tile(hot-Tile);
            int size=std::min({d(265),width-d(45),height-top-d(60)});
            int x=std::clamp(r.GetRight()+size<width-d(32)?r.GetRight()+2:r.x-size-d(12),d(4),width-size-d(32));
            int y=std::clamp(r.y,top,height-size-d(56));
            box({x,y,size+d(12),size+d(49)},"#1C1C20",10);
            image({x+d(6),y+d(6),size,size},path);
            text({x,y+size+d(8),size+d(12),d(20)},display(path.filename()));
            text({x,y+size+d(27),size+d(12),d(18)},display(path.parent_path().filename()),"#FFAA85");
        }
    }
public:
    Drop drop;
    wxString result;
    std::function<void(wxString,Drop)> onPick;
    void CloseBrowser(){if(IsModal())EndModal(wxID_CANCEL);else{Hide();Destroy();}}
    Browser(wxWindow* parent,Filter f,Anchor anchor,wxRect button):
        wxDialog(parent,wxID_ANY,"Library",wxDefaultPosition,wxDefaultSize,wxBORDER_NONE|wxCLIP_CHILDREN),kind(f){
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        bounds=parent->GetScreenRect();
        int screen=wxDisplay::GetFromPoint(button.GetPosition());
        if(screen!=wxNOT_FOUND)bounds.Intersect(wxDisplay(screen).GetClientArea());
        cols=number("library_columns",4,2,8);rows=number("library_rows",4,2,8);
        top=d(108);
        cell=std::min({d(number("library_size",88,48,160)+30),(bounds.width-d(36))/cols,(bounds.height-top-d(48))/rows});
        cell=std::max(cell,d(55));
        width=std::max(std::min(d(kind==Filter::All?286:supportsTextures()?310:212),bounds.width),cell*cols+d(32));height=top+cell*rows+d(38);
        SetClientSize(width,height);
        auto p=button.GetPosition();
        if(anchor==Anchor::Toolbar)p={bounds.GetRight()-width-d(10),bounds.y+d(10)};
        if(anchor==Anchor::Left)p.x-=width+d(7);
        if(anchor==Anchor::Right)p.x+=button.width+d(7);
        p.x=std::max(bounds.x,std::min(p.x,bounds.GetRight()-width));
        p.y=std::max(bounds.y,std::min(p.y,bounds.GetBottom()-height));
        Move(p);
        actions.resize(Tile);
        
        actions[Close]={width-d(37),d(9),d(26),d(26)};
        actions[Prev]={d(8),d(79),width-d(16),d(23)};
        actions[Auto]={d(8),height-d(32),width-d(16),d(24)};
        std::vector<std::pair<int,int>> buttons={{Choose,74}};
        if(allows(kind,1))buttons.push_back({Vectors,52});
        if(allows(kind,3))buttons.push_back({Heights,76});
        if(supportsTextures())buttons.push_back({Textures,70});
        if(allows(kind,2))buttons.push_back({Models,74});
        int units=0;for(auto item:buttons)units+=item.second;
        int x=d(8),freeWidth=width-d(16)-int(buttons.size()-1)*d(4);
        for(auto item:buttons){
            int w=freeWidth*item.second/units;
            actions[item.first]={x,d(44),w,d(30)};x+=w+d(4);
        }
        if(kind==Filter::Svg)mode=1;
        if(kind==Filter::Connector)mode=2;
        if(kind==Filter::Height)mode=3;

        scroll=new wxScrollBar(this,wxID_ANY,{width-d(21),top},{d(16),rows*cell},wxSB_VERTICAL);
        // A dialog with a single native child otherwise expands it over the custom-painted grid.
        auto* layout=new wxBoxSizer(wxHORIZONTAL);
        layout->AddSpacer(width-d(21));
        auto* rail=new wxBoxSizer(wxVERTICAL);
        rail->AddSpacer(top);
        scroll->SetMinSize(wxSize(d(16),rows*cell));
        rail->Add(scroll,0);
        layout->Add(rail,0);
        SetSizer(layout);
        Layout();
        auto handle=[this](wxScrollEvent& e){moveTo(e.GetPosition());};
        scroll->Bind(wxEVT_SCROLL_THUMBTRACK,handle);scroll->Bind(wxEVT_SCROLL_THUMBRELEASE,handle);
        scroll->Bind(wxEVT_SCROLL_LINEUP,handle);scroll->Bind(wxEVT_SCROLL_LINEDOWN,handle);
        scroll->Bind(wxEVT_SCROLL_PAGEUP,handle);scroll->Bind(wxEVT_SCROLL_PAGEDOWN,handle);
        Bind(wxEVT_PAINT,&Browser::paint,this);Bind(wxEVT_LEFT_UP,&Browser::activate,this);
        Bind(wxEVT_LEFT_DOWN,&Browser::startPress,this);
        Bind(wxEVT_LEFT_DCLICK,[this](wxMouseEvent& e){
            int i=hit(e.GetPosition())-Tile;
            if(i<0||i>=count()||navigation(visible[i]))return;
            if(kind==Filter::All&&selectedPath==visible[i])finish(visible[i]);
        });
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){cancelFileDrag();});
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            if(!pressed.empty()){if(e.LeftIsDown())dragFile(e);else cancelFileDrag();return;}
            int next=hit(e.GetPosition());if(next!=hot){hot=next;delay=0;Refresh(false);}
        });
        Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent&){hot=-1;Refresh(false);});
        Bind(wxEVT_MOUSEWHEEL,[this](wxMouseEvent& e){moveTo(first+(e.GetWheelRotation()>0?-1:1));});
        Bind(wxEVT_CHAR_HOOK,[this](wxKeyEvent& e){
            if(e.GetKeyCode()==WXK_ESCAPE){if(!pressed.empty())cancelFileDrag();else CloseBrowser();}
            else if(e.GetKeyCode()==WXK_RETURN&&!selectedPath.empty())finish(selectedPath);
            else if(e.GetKeyCode()==WXK_PAGEDOWN)moveTo(first+rows);
            else if(e.GetKeyCode()==WXK_PAGEUP)moveTo(first-rows);
            else e.Skip();
        });
        Bind(wxEVT_CLOSE_WINDOW,[this](wxCloseEvent&){CloseBrowser();});
        Bind(wxEVT_TIMER,&Browser::tick,this,timer.GetId());
        index=std::async(std::launch::async,scan,kind,folder(false),folder(true),heightFolder());
        moveTo(0);timer.Start(32);
    }
    void startTextures(std::weak_ptr<wxString> owner){textureOwner=owner;watchOwner=true;textures=true;filter();}
    ~Browser(){timer.Stop();if(HasCapture())ReleaseMouse();}
};
wxString openAt(Filter f,Anchor anchor,wxRect rect,Drop* target=nullptr){
    auto* pl=wxGetApp().plater();if(!pl)return {};
    auto* canvas=pl->get_view3D_canvas3D();if(!canvas)return {};
    Browser browser(canvas->get_wxglcanvas(),f,anchor,rect);
    if(browser.ShowModal()!=wxID_OK)return {};
    if(target)*target=browser.drop;
    return browser.result;
}
}
wxString picker(Filter f,Anchor anchor){
    return openAt(f,anchor,wxRect(wxGetMousePosition(),wxSize(1,1)));
}
static void showBrowser(Filter f,Anchor anchor,wxRect rect,std::function<void(wxString,Drop)> cb,std::weak_ptr<wxString> textureOwner={}){
    static wxWeakRef<Browser> current;
    auto* pl=wxGetApp().plater();if(!pl||!pl->get_view3D_canvas3D())return;
    if(current&&current->IsShown())current->CloseBrowser();
    auto* win=new Browser(pl->get_view3D_canvas3D()->get_wxglcanvas(),f,anchor,rect);
    if(!textureOwner.expired())win->startTextures(textureOwner);
    current=win;win->onPick=std::move(cb);win->Show();win->Raise();
}
void openTextures(std::weak_ptr<wxString> result){
    wxRect rect(wxGetMousePosition(),wxSize(1,1));
    wxGetApp().CallAfter([rect,result]{
        if(result.expired())return;
        showBrowser(Filter::Stamp,Anchor::Left,rect,[result](wxString path,Drop){
            if(auto dest=result.lock())*dest=path;
            if(auto* pl=wxGetApp().plater())if(auto* c=pl->get_view3D_canvas3D()){c->set_as_dirty();c->request_extra_frame();}
        },result);
    });
}
void addToPlate(Anchor anchor){
    showBrowser(Filter::All,anchor,wxRect(wxGetMousePosition(),wxSize(1,1)),[](wxString file,Drop drop){
    auto* pl=wxGetApp().plater();
    if(file.empty()||!pl||!pl->can_add_model())return;
    if(file.Lower().EndsWith(".svg")){
        auto* canvas=pl->get_view3D_canvas3D();
        if(canvas){
            auto* svg=dynamic_cast<GLGizmoSVG*>(canvas->get_gizmos_manager().get_gizmo(GLGizmosManager::Svg));
            if(svg){
                if(drop.plate>=0)svg->create_volume(file.ToStdString(wxConvUTF8),drop.pixel);
                else svg->create_volume(file.ToStdString(wxConvUTF8));
            }
        }
    }else{
        const size_t before=pl->model().objects.size();
        if(!pl->add_model(false,file.ToStdString(wxConvUTF8))||drop.plate<0)return;
        // Only move the new objects, keeping the arrangement inside multipart 3MFs.
        std::vector<int> added;
        for(size_t i=before;i<pl->model().objects.size();++i)added.push_back(int(i));
        auto* canvas=pl->get_view3D_canvas3D();
        if(!canvas||added.empty())return;
        auto& selection=canvas->get_selection();
        selection.add_object_from_idx(added);
        if(selection.is_empty())return;
        Vec3d shift=drop.world-selection.get_bounding_box().center();
        shift.z()=0;
        if(!shift.allFinite())return;
        selection.setup_cache();
        TransformationType relative;
        relative.set_relative();
        selection.translate(shift,relative);
        canvas->do_move("");
        canvas->set_as_dirty();
    }
    });
}
wxString choose(Filter f){
    static std::map<ImGuiID,wxString> results;
    ImGui::PushID(int(f));
    auto id=ImGui::GetID("##plus_library");
    bool clicked=ImGui::Button(f==Filter::Connector?"     STL Library":f==Filter::Svg?"     SVG Library":"     Library");
    auto pos=ImGui::GetItemRectMin();auto size=ImGui::GetItemRectSize();
    auto* dl=ImGui::GetWindowDrawList();
    float x=pos.x+4,y=pos.y+size.y*.32f,w=size.y*.65f;

    dl->AddRect({x,y},{x+w,y+w*.75f},IM_COL32_WHITE,2,0,1.3f);
    dl->AddLine({x+1,y-2},{x+w*.43f,y-2},IM_COL32_WHITE,2);
    ImVec2 center(x+w*.5f,y+w*.39f);
    for(int i=0;i<10;i++){
        auto tip=[&](int k){float a=k*.62831853f-1.570796f,r=w*(k%2?.15f:.32f);return ImVec2(center.x+r*cosf(a),center.y+r*sinf(a));};
        dl->AddTriangleFilled(center,tip(i),tip(i+1),IM_COL32(255,154-9*i,83+9*i,255));
    }
    ImGui::PopID();
    if(clicked){
        auto* view=wxGetApp().plater()->get_view3D_canvas3D()->get_wxglcanvas();
        wxRect rect(view->ClientToScreen(wxPoint(int(pos.x),int(pos.y))),wxSize(int(size.x),int(size.y)));
        wxGetApp().CallAfter([id,f,rect]{
            showBrowser(f,Anchor::Left,rect,[id](wxString path,Drop){
                if(!path.empty())results[id]=path;
                if(auto* pl=wxGetApp().plater())if(auto* c=pl->get_view3D_canvas3D()){c->set_as_dirty();c->request_extra_frame();}
            });
        });
    }
    auto it=results.find(id);if(it==results.end())return {};
    auto path=it->second;results.erase(it);return path;
}
}
