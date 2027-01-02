#pragma once
#include "OrcaPlusTheme.hpp"
#include <wx/evtloop.h>
#include "BitmapCache.hpp"
#include "slic3r/Utils/NetworkAgent.hpp"
#include "slic3r/Utils/Http.hpp"
#include <wx/mstream.h>
#include "OrcaPlusFlyout.hpp"
#include "OrcaPlusToolOrder.hpp"
namespace Slic3r::GUI {
struct PlusChoice {
    wxString label;
    std::function<void()> run;
    wxColour colour;
    bool current=false;
    wxString shortcut;
    std::function<std::vector<PlusChoice>()> submenu;
    std::string provider;
    bool logged=false;
    std::string avatarUrl;
    wxBitmap avatar;
    bool divider=false;
    wxString glyph;bool plugin=false,bambu=false;std::function<void()> web;wxBitmap brand;std::function<bool()> checked;
};
class PlusDropdown final : public PlusFlyout {
    std::vector<PlusChoice> rows;
    wxWeakRef<wxWindow> owner;
    int cols,visible,offset=0,hot=-1,expanded=-1;
    wxTimer hoverTimer{this},footerTimer{this};
    wxTimer accountTimer{this};
    std::shared_ptr<int> alive=std::make_shared<int>(0);
    void updateAccounts() {
        auto& app=wxGetApp();
        for(auto& row:rows) {
            if(row.provider.empty()) continue;
            bool logged=app.is_user_login(row.provider);
            if(row.logged!=logged) {row.logged=logged;Refresh(false);}
            auto url=logged && app.getAgent()?app.getAgent()->get_user_avatar(row.provider):std::string();
            if(row.avatarUrl==url) continue;
            row.avatarUrl=url;row.avatar=wxNullBitmap;Refresh(false);
            if(url.compare(0,8,"https://")!=0) continue;
            auto id=row.provider;
            auto life=std::weak_ptr<int>(alive);
            Slic3r::Http::get(url).size_limit(2*1024*1024).on_complete(
                [this,id,url,life](std::string body,unsigned status) {
                    if(status!=200 || life.expired() || !wxTheApp) return;
                    wxTheApp->CallAfter([this,id,url,life,body=std::move(body)]{
                        if(life.expired()) return;
                        for(auto& item:rows) if(item.provider==id && item.avatarUrl==url && item.logged) {
                            wxMemoryInputStream stream(body.data(),body.size());
                            wxImage im;
                            if(!im.LoadFile(stream,wxBITMAP_TYPE_ANY) || !im.IsOk()) return;
                            int n=d(24);
                            im.Rescale(n,n,wxIMAGE_QUALITY_HIGH);
                            if(!im.HasAlpha()) im.InitAlpha();
                            for(int y=0;y<n;y++) for(int x=0;x<n;x++)
                                if((2*x+1-n)*(2*x+1-n)+(2*y+1-n)*(2*y+1-n)>n*n) im.SetAlpha(x,y,0);
                            item.avatar=wxBitmap(im);Refresh(false);return;
                        }
                    });
                }).perform();
        }
    }
    struct ContextSession {
        wxGUIEventLoop loop;
        std::function<void()> action;
    };
    std::shared_ptr<ContextSession> session;
    bool contextRoot=false;
    int hoverDirection=0;
    void onDismiss() override {
        footerTimer.Stop();
        hoverTimer.Stop();
        if(contextRoot && session->loop.IsRunning()) session->loop.ScheduleExit(0);
    }
    int thumbGrab=-1;
    int contextArrowHeight() const { return d(21); } // Match the Process panel.
    int contextArrowSpace() const { return contextArrowHeight() + d(4); }
    int arrowHeight() const { return session && gutter() ? contextArrowSpace() : 0; }
    wxRect contextArrow(int dir) const {
        const int h=contextArrowHeight();
        return {d(8),dir<0?d(6):GetClientSize().y-d(6)-h,GetClientSize().x-d(16),h};
    }
    int directionAt(wxPoint p) const {
        if(!session || !gutter()) return 0;
        return contextArrow(-1).Contains(p)?-1:contextArrow(1).Contains(p)?1:0;
    }
    int gutter() const {return lines()>visible?d(14):0;}
    int colWidth() const {return (GetClientSize().x-d(10)-gutter())/cols;}
    wxRect track() const {
        int y=d(home?9:29)+arrowHeight();
        return {GetClientSize().x-d(15),y,d(11),std::max(1,GetClientSize().y-y-(session?arrowHeight()+d(6):d(26)))};
    }
    wxRect thumb() const {
        auto r=track();
        int h=std::min(r.height,std::max(d(22),r.height*visible/std::max(1,lines())));
        return {r.x,r.y+offset*(r.height-h)/std::max(1,lines()-visible),r.width,h};
    }
    wxRect footerRect() const {
        return {d(5),GetClientSize().y-d(24),GetClientSize().x-d(10),d(21)};
    }
    void scrollTo(int n){
        hoverTimer.Stop();closeChild();expanded=hot=-1;UnsetToolTip();
        offset=std::clamp(n,0,std::max(0,lines()-visible));
        Refresh(false);
    }
    bool wheel(wxMouseEvent& e) override {
        if(!gutter() || !GetScreenRect().Contains(wxGetMousePosition()) || e.GetWheelAxis()!=wxMOUSE_WHEEL_VERTICAL)return false;
        if(e.GetWheelRotation())scrollTo(offset+(e.GetWheelRotation()>0?-2:2));
        return true;
    }
    int count() const {return int(rows.size());}
    int lines() const {return (count()+cols-1)/cols;}
    bool home=false,stayForChecks=false;
    int pitch=0,gap=0;
    wxRect rowRect(int i) const {
        if(!home) return {d(5)+(i%cols)*colWidth(),d(29)+(i/cols-offset)*d(34),colWidth()-d(1),d(31)};
        int y=d(9)+arrowHeight()+(i-offset)*pitch;
        for(int k=offset;k<i;k++) if(rows[k].divider) y+=gap;
        return {d(9),y,GetClientSize().x-d(18)-gutter(),pitch-d(session?1:4)};
    }
    int hit(wxPoint p) const {
        for(int i=offset*cols;i<std::min(count(),(offset+visible)*cols);i++) if(rowRect(i).Contains(p)) return i;
        return -1;
    }
    void choose(int i) {
        hoverTimer.Stop();
        if(i<0 || i>=count() || closing || !owner) return;
        auto& row=rows[i];
        if(!row.provider.empty()) {
            auto provider=row.provider;
            if(wxGetApp().is_user_login(provider)!=row.logged) {updateAccounts();return;}
            bool logout=row.logged;
            closeChain();
            if(logout) wxGetApp().request_user_logout(provider,true);
            else wxGetApp().request_login(true,provider);
            return;
        }
        if(row.submenu) {
            auto sub=row.submenu();
            if(sub.empty()) return;
            expanded=i;
            auto at=ClientToScreen(wxPoint(GetClientSize().x-d(5),rowRect(i).y));
            int n=wxDisplay::GetFromPoint(at);
            if(n!=wxNOT_FOUND && at.x+d(268)>wxDisplay(n).GetClientArea().GetRight()) at.x=GetPosition().x-d(263);
            new PlusDropdown(owner.get(),at,row.label,std::move(sub),268,1,this);
            Refresh();return;
        }
        if(session && row.run){session->action=row.run;closeChain();return;}
        if(row.run&&row.checked){
            stayForChecks=true;auto run=row.run;wxWeakRef<PlusDropdown> keep(this);
            run();if(keep)keep->Refresh(false);return;
        }
        if(row.run) {auto run=row.run;closeChain();wxGetApp().CallAfter(run);}
    }
    void paint(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);if(home){ dc.SetBackground(wxBrush(wxColour("#212121")));dc.Clear(); }
        else header(dc);
        dc.SetFont(home && !session?GetFont().Bold():GetFont());
        for(int i=offset*cols;i<std::min(count(),(offset+visible)*cols);++i) {
            auto& item=rows[i];bool active=i==hot || (hot<0 && expanded==i);
            auto r=rowRect(i);
            dc.SetPen(*wxTRANSPARENT_PEN);
            if(session && item.divider && i>offset){
                dc.SetPen(wxPen(wxColour("#686870"),d(1)));
                dc.DrawLine(r.x+d(26),r.y-1,r.GetRight(),r.y-1);
                dc.SetPen(*wxTRANSPARENT_PEN);
            }
            if(session){
                if(active && (item.run || item.submenu)){
                    dc.SetBrush(wxBrush(wxColour("#424242")));
                    dc.DrawRectangle(r);
                }
            }else{
                dc.SetBrush(wxBrush(active?PlusTheme::color(3):item.current&&!item.checked?wxColour("#654751"):PlusTheme::color(5)));
                dc.DrawRoundedRectangle(r,d(6));
                if(active){
                    wxRect fill=r;fill.Deflate(d(2),d(2));
                    dc.GradientFillLinear(fill,PlusTheme::color(3),PlusTheme::color(4),wxEAST);
                }
            }
            r.Deflate(d(session?5:10),0);
            dc.SetTextForeground(wxColour(!item.run && !item.submenu && item.provider.empty()?"#92969E":active && !session?"#101010":"#F1F2F4"));
            if(!item.glyph.empty() && !item.plugin && !(item.bambu&&item.brand.IsOk())){
                auto savedFont=dc.GetFont();
                auto icon=savedFont;icon.SetFaceName(home && GetTitle()!="Tools" && GetTitle()!="Extras"?"Segoe MDL2 Assets":"Segoe UI Symbol");
                icon.SetWeight(wxFONTWEIGHT_NORMAL);icon.SetPixelSize(wxSize(0,d(15)));dc.SetFont(icon);
                if(session)dc.SetTextForeground(*wxWHITE);
                dc.DrawLabel(item.glyph,wxRect(r.x,r.y,d(18),r.height),wxALIGN_CENTER);
                if(session && !item.run && !item.submenu)dc.SetTextForeground(wxColour("#92969E"));
                dc.SetFont(savedFont);if(!session){r.x+=d(24);r.width-=d(24);}
            }
            if(item.brand.IsOk()){
                dc.DrawBitmap(item.brand,r.x,r.y+(r.height-item.brand.GetHeight())/2,true);
                if(!session){r.x+=d(26);r.width-=d(26);}
            }
            if(session){r.x+=d(22);r.width-=d(22);}
            if(item.plugin){
                auto f=dc.GetFont();auto col=dc.GetTextForeground();dc.SetFont(f.Smaller().Bold());dc.SetTextForeground(wxColour(active?"#005733":"#57EB95"));
                dc.DrawLabel("PLUGIN",wxRect(r.x,r.y,d(52),r.height),wxALIGN_CENTER);
                dc.SetFont(f);dc.SetTextForeground(col);r.x+=d(55);r.width-=d(55);
            }
            if(!item.provider.empty()) {
                int cx=r.GetRight()-d(12),cy=r.y+r.height/2;
                if(item.avatar.IsOk()) dc.DrawBitmap(item.avatar,cx-d(12),cy-d(12),true);
                else {
                    dc.SetBrush(wxBrush(wxColour("#E6EBEA")));dc.DrawCircle(cx,cy,d(12));
                    dc.SetBrush(wxBrush(wxColour("#97A3A2")));dc.DrawCircle(cx,cy-d(3),d(4));
                    dc.DrawEllipse(cx-d(8),cy+d(2),d(16),d(9));
                }
                wxRect action(r.GetRight()-d(82),cy-d(11),d(57),d(22));

                dc.SetTextForeground(wxColour(item.logged?"#FA4857":"#26BD78"));
                dc.DrawLabel(item.logged?"Logout":"Login",action,wxALIGN_CENTER);
                r.width-=d(88);
                dc.SetTextForeground(wxColour(active?"#101010":"#F1F2F4"));
            }
            if(item.colour.IsOk()) {
                dc.SetBrush(wxBrush(item.colour));dc.DrawRoundedRectangle(r.x,r.y+d(8),d(15),d(15),d(3));
                r.x+=d(21);r.width-=d(21);
            }
            if(item.label=="Close Instance" || item.label=="Close Orca PLUS"){
                int x=r.GetRight()-d(12),y=r.y+r.height/2;
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(wxColour(active?(wxGetMouseState().LeftIsDown()?"#B82734":"#F64450"):"#34353A")));
                dc.DrawRoundedRectangle(x-d(10),y-d(10),d(20),d(20),d(5));
                dc.SetPen(wxPen(*wxWHITE,d(1)));
                dc.DrawLine(x-d(4),y-d(4),x+d(4),y+d(4));dc.DrawLine(x+d(4),y-d(4),x-d(4),y+d(4));
                r.width-=d(28);
            }
            if(item.checked){
                int x=r.GetRight()-d(15),y=r.y+(r.height-d(15))/2;
                dc.SetBrush(wxBrush(wxColour("#303034")));dc.SetPen(wxPen(wxColour("#939399")));
                dc.DrawRoundedRectangle(x,y,d(15),d(15),d(3));
                if(item.checked()){
                    dc.SetPen(wxPen(wxColour("#FFA064"),d(2)));
                    dc.DrawLine(x+d(3),y+d(8),x+d(6),y+d(11));dc.DrawLine(x+d(6),y+d(11),x+d(12),y+d(4));
                }
                r.width-=d(24);
            }
            wxString tail=item.submenu?wxString::FromUTF8("\xE2\x80\xBA"):item.shortcut;
            if(!tail.empty()) {
                wxDCFontChanger bold(dc,session?GetFont():dc.GetFont().Bold());
                wxDCTextColourChanger blue(dc,wxColour(session?"#C5C5C5":active?"#143567":"#6DBEFF"));
                tail.MakeUpper();
                dc.DrawLabel(tail,r,wxALIGN_RIGHT|wxALIGN_CENTER_VERTICAL);
                r.width=std::max(1,r.width-dc.GetTextExtent(tail).x-d(10));
            }
            dc.DrawLabel(wxControl::Ellipsize(item.label,dc,wxELLIPSIZE_END,r.width),r,wxALIGN_CENTER_VERTICAL);
        }
        if(gutter()){
            dc.SetPen(*wxTRANSPARENT_PEN);
            // Keep the full track as the drag and page-click target.
            auto drawBar=[this,&dc](wxRect rect){
                if(session){
                    rect.x+=(rect.width-d(6))/2;
                    rect.width=d(6);
                }
                dc.DrawRoundedRectangle(rect,d(session?3:5));
            };
            dc.SetBrush(wxBrush(wxColour("#303036")));
            drawBar(track());
            dc.SetBrush(wxBrush(wxColour(thumbGrab>=0?"#FF7896":"#FFA17D")));
            drawBar(thumb());
            if(session){
                for(int dir : {-1,1}){
                    const bool enabled=dir<0?offset>0:offset+visible<lines();
                    const auto area=contextArrow(dir);
                    auto bg=PlusTheme::color(5);
                    dc.SetBrush(wxBrush(enabled && dir==hoverDirection?bg.ChangeLightness(115):bg));
                    dc.DrawRoundedRectangle(area,d(6));
                    const int x=area.x+area.width/2,y=area.y+area.height/2;
                    wxPoint tri[]={{x-d(6),y-dir*d(3)},{x+d(6),y-dir*d(3)},{x,y+dir*d(4)}};
                    dc.SetBrush(wxBrush(enabled?PlusTheme::color(3):wxColour("#84848C")));
                    dc.DrawPolygon(3,tri);
                }
                return;
            }
            auto r=footerRect();
            const bool more=offset+visible<lines();
            dc.SetBrush(wxBrush(wxColour("#35363C")));
            dc.DrawRoundedRectangle(r,d(5));
            int x=r.x+r.width/2,y=r.y+r.height/2,dy=more?d(3):-d(3);
            dc.SetPen(wxPen(wxColour("#FFAA82"),d(2)));
            dc.DrawLine(x-d(7),y-dy,x,y+dy);
            dc.DrawLine(x,y+dy,x+d(7),y-dy);
        }
    }
public:
    using Choices=std::vector<PlusChoice>;
    // Keep the caller's menu and the original plate click alive until dispatch.
    static bool showObjectMenu(wxWindow& host,wxMenu& menu,wxPoint pos){
        auto rows=fromMenu(&host,&menu,true);
        if(rows.empty())return false;
        auto state=std::make_shared<ContextSession>();
        wxWeakRef<wxWindow> owner(&host);
        auto at=pos==wxDefaultPosition?wxGetMousePosition():host.ClientToScreen(pos);
        wxWeakRef<PlusDropdown> popup(new PlusDropdown(&host,at,"Object",std::move(rows),308,1,nullptr,state));
        if(popup && popup->IsShown())state->loop.Run();
        if(popup && popup->IsShown())popup->dismiss();
        if(owner && !owner->IsBeingDeleted() && state->action)state->action();
        return true;
    }
    static Choices fromMenu(wxWindow* win,wxMenu* menu,bool context=false) {
        Choices list;
        if(!menu) return list;
        wxMenuInvokingWindowSetter invoking(*menu,win);
        menu->UpdateUI(win);
        bool divider=false;
        for(auto* item:menu->GetMenuItems()) {
            if(item->IsSeparator()){divider=context && !list.empty();continue;}
            auto id=item->GetId();
            PlusChoice row{item->GetItemLabelText(),{},wxNullColour,item->IsCheckable() && item->IsChecked()};
            row.divider=divider;divider=false;
            if(context){
                if(row.label==_L("Clone") || row.label==_L("Copy"))row.glyph=L"\uE8C8";
                else if(row.label==_L("Paste"))row.glyph=L"\uE77F";
                else if(row.label==_L("Center"))row.glyph=L"\uE81D";
                else if(row.label==_L("Drop"))row.glyph=L"\uE74B";
                else if(row.label==_L("Transform"))row.glyph=L"\uE7C2";
                else if(row.label==_L("Align/Distribute"))row.glyph=L"\uE8E3";
                else if(row.label==_L("Modify"))row.glyph=L"\uE70F";
                else if(row.label==_L("Delete"))row.glyph=L"\uE74D";
                else if(row.label==_L("Select All") || row.label==_L("Select All Plates"))row.glyph=L"\uE8B3";
                else if(row.label==_L("Delete All") || row.label==_L("Delete Plate"))row.glyph=L"\uE74D";
                else if(row.label==_L("Arrange"))row.glyph=L"\uE80A";
                else if(row.label==_L("Auto Rotate"))row.glyph=L"\uE7AD";
                else if(row.label==_L("Order By"))row.glyph=L"\uE8CB";
                else if(row.label==_L("Edit Plate Name"))row.glyph=L"\uE8AC";
                else if(row.label==_L("Lock"))row.glyph=L"\uE72E";
                else if(row.label==_L("Unlock"))row.glyph=L"\uE785";
                else if(row.label==_L("Reload All"))row.glyph=L"\uE72C";
                else if(row.label.StartsWith(_L("Replace all with 3D files")))row.glyph=L"\uE8AB";
                else if(row.label==_L("Show Labels"))row.glyph=L"\uE8EC";
                else if(row.label==_L("Add instance") || row.label==_L("Remove instance")){
                    static BitmapCache icons;
                    int size=win->FromDIP(16);
                    if(auto* bmp=icons.load_svg(row.label==_L("Add instance")?"instance_add_dark":"instance_remove_dark",size,size))
                        row.brand=*bmp;
                }else if(row.label!=_L("Instances") && item->GetBitmap().IsOk()){
                    auto img=item->GetBitmap().ConvertToImage();
                    if(img.IsOk())row.brand=wxBitmap(img.Rescale(win->FromDIP(16),win->FromDIP(16),wxIMAGE_QUALITY_HIGH));
                }
            }
            if(item->IsCheckable())row.checked=[menu,id]{auto* entry=menu->FindItem(id);return entry && entry->IsChecked();};
            row.shortcut=item->GetItemLabel().AfterFirst('\t');
            // The PLUS View flyout owns this action. Do not redispatch a
            // temporary submenu id after closing the popup hierarchy.
            if(row.label==_L("Customize Toolbar...")){
                row.run=[win]{if(win && !win->IsBeingDeleted())plusCustomizeToolbar(win);};
            }else if(item->IsEnabled()) {
                if(item->GetSubMenu()) row.submenu=[win,menu,id,context]{
                    auto* current=menu->FindItem(id);
                    return current?fromMenu(win,current->GetSubMenu(),context):Choices{};
                };
                else row.run=[win,menu,id]{
                    wxMenuInvokingWindowSetter invoking(*menu,win);
                    menu->UpdateUI(win);
                    auto* current=menu->FindItem(id);
                    if(!current || !current->IsEnabled()) return;
                    if(current->IsCheckable()) current->Check(current->GetKind()==wxITEM_RADIO || !current->IsChecked());
                    menu->SendEvent(id,current->IsCheckable()?int(current->IsChecked()):-1);
                };
            }
            list.push_back(std::move(row));
        }
        return list;
    }
    PlusDropdown(wxWindow* host,wxPoint pos,const wxString& heading,Choices items,int width,int columns=1,PlusFlyout* parent=nullptr,std::shared_ptr<ContextSession> context={})
        :PlusFlyout(host,heading),rows(std::move(items)),owner(host),cols(columns) {
        session=parent?static_cast<PlusDropdown*>(parent)->session:context;
        contextRoot=session && !parent;
        SetSizer(new wxBoxSizer(wxVERTICAL));
        for(auto& row:rows)if(row.bambu||row.web){
            wxImage logo(wxString::FromUTF8(resources_dir())+((row.bambu||row.provider==BBL_CLOUD_PROVIDER)?"/orca_plus/brands/bbl.png":"/images/OrcaSlicer_32px.png"),wxBITMAP_TYPE_PNG);
            if(logo.IsOk())row.brand=wxBitmap(logo.Rescale(d(20),d(20),wxIMAGE_QUALITY_HIGH));
        }
        if(std::any_of(rows.begin(),rows.end(),[](const PlusChoice& r){return !r.provider.empty();})) {
            updateAccounts();
            Bind(wxEVT_TIMER,[this](wxTimerEvent&){updateAccounts();},accountTimer.GetId());
            accountTimer.Start(1500);
        }
        int display=wxDisplay::GetFromPoint(pos);
        auto bounds=wxDisplay(display==wxNOT_FOUND?0:display).GetClientArea();
        visible=std::min(lines(),std::clamp((bounds.GetBottom()-pos.y-d(35))/d(34),3,20));
        home=heading.empty() || heading=="Folders" || heading=="Home" || heading=="Tools" || heading=="Extras" || (parent && static_cast<PlusDropdown*>(parent)->home);
        if(session){
            home=true;
            disablePin();
            // Use the Windows menu metrics for Orca's compact rows while keeping
            // the two hover-scroll controls outside the item area.
            NONCLIENTMETRICSW metrics{};
            metrics.cbSize=sizeof(metrics);
            wxFont menuFont=GetFont();
            if(::SystemParametersInfoW(SPI_GETNONCLIENTMETRICS,sizeof(metrics),&metrics,0)){
                menuFont.SetFaceName(wxString(metrics.lfMenuFont.lfFaceName));
                menuFont.SetWeight(wxFONTWEIGHT_NORMAL);
                menuFont.SetPixelSize(wxSize(0,std::clamp(int(std::abs(metrics.lfMenuFont.lfHeight))-d(1),d(10),d(12))));
            }
            SetFont(menuFont);
            gap=0; // Separators sit on the shared row edge.
            pitch=std::max(d(20),GetCharHeight()+d(5));
            int menuWidth=d(174);
            for(const auto& item:rows){
                const int tail=item.submenu?d(12):GetTextExtent(item.shortcut).x;
                menuWidth=std::max(menuWidth,GetTextExtent(item.label).x+tail+d(66));
            }
            const int limit=std::min(d(390),bounds.height-d(48));
            int divs=int(std::count_if(rows.begin(),rows.end(),[](const auto& r){return r.divider;}));
            visible=lines();
            if(d(14)+visible*pitch+divs*gap>limit)
                visible=std::max(1,(limit-d(14)-2*contextArrowSpace()-divs*gap)/pitch);
            SetClientSize(std::min(d(width),menuWidth+gutter()),d(14)+visible*pitch+divs*gap+2*arrowHeight());
            if(parent && pos.x<parent->GetPosition().x)
                pos.x=parent->GetPosition().x-GetSize().x+d(5);
            pos.y=std::max(bounds.y+d(12),std::min(pos.y,bounds.GetBottom()-GetSize().y-d(26)));
        }else if(home) {
            disablePin();
            int room=bounds.GetBottom()-pos.y-d(22);
            int divs=int(std::count_if(rows.begin(),rows.end(),[](auto& r){return r.divider;}));
            gap=d(7);
            pitch=std::clamp((room-divs*gap)/std::max(1,count()),d(30),d(33));
            visible=std::clamp((room-divs*gap)/pitch,1,std::max(1,count()));
            if(visible<lines())visible=std::max(1,(room-divs*gap-d(24))/pitch);
            SetClientSize(d(width),d(14)+visible*pitch+divs*gap+(visible<lines()?d(24):0));
        } else {
            if(visible<lines())visible=std::clamp((bounds.GetBottom()-pos.y-d(59))/d(34),3,20);
            SetClientSize(d(width),d(33)+visible*d(34)+(visible<lines()?d(24):0));
        }
        Bind(wxEVT_PAINT,&PlusDropdown::paint,this);
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent& e){
            if(!home && e.GetY()<d(28)) {e.Skip();return;}
            if(gutter()){
                auto pt=e.GetPosition();
                if(int dir=directionAt(pt)){scrollTo(offset+dir);return;}
                if(!session && footerRect().Contains(pt)){
                    scrollTo(offset+(offset+visible<lines()?1:-1));return;
                }
                if(track().Contains(pt)){
                    auto bar=thumb();
                    if(bar.Contains(pt)){
                        hoverTimer.Stop();thumbGrab=pt.y-bar.y;CaptureMouse();Refresh(false);
                    }else scrollTo(offset+(pt.y<bar.y?-visible:visible));
                    return;
                }
            }
            int i=hit(e.GetPosition());
            if(i>=0 && !rows[i].provider.empty()) {
                auto rect=rowRect(i);int edge=rect.GetRight()-d(10);
                if(rows[i].web && rows[i].brand.IsOk() && e.GetX()<=rect.x+d(36)){auto web=rows[i].web;closeChain();wxGetApp().CallAfter(web);return;}
                wxRect button(edge-d(82),rect.y+rect.height/2-d(11),d(57),d(22));
                if(!button.Contains(e.GetPosition())) return;
            }
            choose(i);
        });
        Bind(wxEVT_LEFT_UP,[this](wxMouseEvent& e){
            if(thumbGrab<0){e.Skip();return;}
            thumbGrab=-1;if(HasCapture())ReleaseMouse();Refresh(false);
        });
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent& e){thumbGrab=-1;Refresh(false);e.Skip();});
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            if(thumbGrab>=0){
                auto r=track();int travel=std::max(1,r.height-thumb().height);
                int y=std::clamp(e.GetY()-thumbGrab-r.y,0,travel);
                scrollTo((y*(lines()-visible)+travel/2)/travel);return;
            }
            if(session){
                int dir=directionAt(e.GetPosition());
                if(dir!=hoverDirection){
                    hoverDirection=dir;footerTimer.Stop();
                    if(dir){closeChild();expanded=-1;footerTimer.Start(125);}
                    Refresh(false);
                }
            }
            e.Skip();int next=hit(e.GetPosition());if(next==hot) return;
            hot=next;Refresh(false);hoverTimer.Stop();
            if(hot>=0) {
                SetToolTip(rows[hot].label);
                if(rows[hot].submenu) hoverTimer.StartOnce(220);
                else {closeChild();expanded=-1;}
            } else UnsetToolTip();
        });
        Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent& e){if(session){footerTimer.Stop();hoverDirection=0;}e.Skip();hot=-1;Refresh(false);if(stayForChecks && !closing && !GetScreenRect().Contains(wxGetMousePosition()))closeChain();});
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){
            if(session){
                int dir=directionAt(ScreenToClient(wxGetMousePosition()));
                if(!IsShown() || thumbGrab>=0 || !dir || dir!=hoverDirection ||
                   (dir<0?offset==0:offset+visible>=lines())){footerTimer.Stop();return;}
                scrollTo(offset+dir);return;
            }
            if(IsShown() && thumbGrab<0 && offset+visible<lines() && footerRect().Contains(ScreenToClient(wxGetMousePosition())))scrollTo(offset+1);
        },footerTimer.GetId());
        if(!session && visible<lines())footerTimer.Start(150);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){if(IsShown() && hot>=0 && rows[hot].submenu) choose(hot);},hoverTimer.GetId());
        Bind(wxEVT_MOUSEWHEEL,[this](wxMouseEvent& e){
            if(!wheel(e))e.Skip();
        });
        Bind(wxEVT_CHAR_HOOK,[this](wxKeyEvent& e){
            int k=e.GetKeyCode();
            if(k==WXK_RETURN) {choose(hot);return;}
            if(k!=WXK_UP && k!=WXK_DOWN && k!=WXK_LEFT && k!=WXK_RIGHT) {e.Skip();return;}
            if(!count()) return;
            hot=hot<0?0:std::clamp(hot+(k==WXK_UP?-cols:k==WXK_DOWN?cols:k==WXK_LEFT?-1:1),0,count()-1);
            offset=std::clamp(offset,hot/cols-visible+1,hot/cols);Refresh(false);
        });
        if(heading=="Extras" && !parent)lockAnchor(true);
        attach(host,pos,parent);SetFocus();
    }
};
}
