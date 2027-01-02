#include "Widgets/SwitchButton.hpp"
#include "wxExtensions.hpp"
#include "DeviceCore/DevManager.h"
#include "DeviceManager.hpp"
#include "OrcaPlusSignal.hpp"
#include <wx/statbmp.h>
#include <wx/tglbtn.h>
#pragma once
#include "Widgets/StaticBox.hpp"
#include "OrcaPlusFlyout.hpp"
#include "PlusExtensions.hpp"
namespace Slic3r::GUI {
// Each section keeps the native widgets and their Orca event bindings.
// Reuse the three windows so pinning one never replaces another's contents.
class PlusSection final : public PlusFlyout {
    wxPanel* content;
    int kind;
    wxButton* plusScrollUp=nullptr;
    wxWeakRef<wxScrolledWindow> filamentPage;
    wxWeakRef<wxButton> filamentUp,filamentDown;
    void syncFilamentArrows() {
        auto* page=filamentPage.get();
        if(!page || !filamentUp || !filamentDown) return;
        int count=0;
        for(auto* child:page->GetChildren())
            if(child->GetName()=="PlusFilamentMenu" && !child->IsBeingDeleted() && child->IsShown()) ++count;
        const bool show=page->IsShown() && count>=11;
        if(show==filamentUp->IsShown() && show==filamentDown->IsShown())return;
        if(!show)scrollTimer.Stop();
        filamentUp->Show(show); filamentDown->Show(show);
        page->GetParent()->Layout();
        content->Layout();
    }
    void setupFilamentArrows() {
        auto* page=dynamic_cast<wxScrolledWindow*>(wxWindow::FindWindowByName("PlusFilamentRows",content));
        if(!page || !page->GetContainingSizer())return;
        filamentPage=page;
        auto* sizer=page->GetContainingSizer();
        auto* owner=page->GetParent();
        auto make=[&](bool up) {
            auto* b=new wxButton(owner,wxID_ANY,up?wxString(L"\u25B2"):wxString(L"\u25BC"),
                                 wxDefaultPosition,wxSize(-1,d(21)),wxBORDER_NONE|wxBU_EXACTFIT);
            b->SetName(up?"Filament scroll up":"Filament scroll down");
            b->SetBackgroundColour(wxColour("#303034")); b->SetForegroundColour(wxColour("#FF987E"));
            roundOuterEdge(b); b->Hide();
            sizer->Insert(up?0:2,b,0,wxEXPAND|(up?wxBOTTOM:wxTOP),d(3));
            b->Bind(wxEVT_BUTTON,[this,up](wxCommandEvent&){scrollFilament(up?-1:1);});
            b->Bind(wxEVT_ENTER_WINDOW,[this](wxMouseEvent& e){scrollTimer.Start(100);e.Skip();});
            b->Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent& e){scrollTimer.Stop();e.Skip();});
            return b;
        };
        filamentUp=make(true); filamentDown=make(false);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){
            const auto mouse=wxGetMousePosition();
            if(filamentUp && filamentUp->IsShownOnScreen() && filamentUp->GetScreenRect().Contains(mouse))scrollFilament(-1);
            else if(filamentDown && filamentDown->IsShownOnScreen() && filamentDown->GetScreenRect().Contains(mouse))scrollFilament(1);
            else scrollTimer.Stop();
        },scrollTimer.GetId());
        syncFilamentArrows();
    }
    void scrollFilament(int delta) {
        auto* page=filamentPage.get();
        if(!page || !page->IsShownOnScreen())return;
        int x=0,y=0;
        page->GetViewStart(&x,&y);
        page->Scroll(0,std::max(0,y+delta));
    }
    wxWeakRef<wxButton> pluginTabs;
    wxTimer scrollTimer{this},revealTimer{this};
    ULONGLONG revealStart=0;
    void reveal(){
        auto size=GetClientSize();
        double t=std::min(1.,double(GetTickCount64()-revealStart)/140.);
        if(t>=1.){revealTimer.Stop();restoreShape();return;}
        int h=std::max(1,int(size.y*(1.-(1.-t)*(1.-t))));
        auto mask=CreateRoundRectRgn(0,0,size.x+1,h+1,d(12),d(12));
        if(mask && !::SetWindowRgn((HWND)GetHandle(),mask,TRUE))::DeleteObject(mask);
    }
    std::map<wxWindow*,int> rememberedY;
    void onDismiss()override{
        revealTimer.Stop();scrollTimer.Stop();
        if(kind==2)if(auto* p=wxGetApp().params_panel())if(auto* page=p->get_paged_view()){int x,y;page->GetViewStart(&x,&y);rememberedY[page]=y;}
    }
    bool autoHide() const override {return kind==2;}
    wxWeakRef<wxWindow> topRow;
    wxWeakRef<ScalableButton> connection;
    void updateSignal(){
        if(!connection)return;
        auto& app=wxGetApp();
        auto* dm=app.getDeviceManager();
        MachineObject* printer=nullptr;
        if(dm && app.preset_bundle && !app.preset_bundle->printers.get_presets().empty()){
            const auto& preset=app.preset_bundle->printers.get_selected_preset();
            auto model=wxString::FromUTF8(preset.config.has("printer_model")?preset.config.opt_string("printer_model"):preset.name);
            auto matches=[&](MachineObject* m){
                if(!m)return false;
                wxString name=m->get_printer_type_display_str();
                return !name.empty() && (model.CmpNoCase(name)==0 || model.Lower().EndsWith(" "+name.Lower()));
            };
            auto* selected=dm->get_selected_machine();
            // The Device tab can control a different Bambu model than the slicing preset.
            // In particular, an H3C may be used with an H2C profile.
            if(app.preset_bundle->is_bbl_vendor())printer=selected;
            else if(matches(selected))printer=selected;
            else for(const auto& entry:dm->get_my_machine_list())if(matches(entry.second)){
                if(printer){printer=nullptr;break;}
                printer=entry.second;
            }
        }
        auto level=plusSignal(printer);
        const char* icon="monitor_signal_no";
        switch(level){
        case PlusSignal::Wired:icon="monitor_network_wired";break;
        case PlusSignal::Weak:icon="monitor_signal_weak";break;
        case PlusSignal::Middle:icon="monitor_signal_middle";break;
        case PlusSignal::Strong:icon="monitor_signal_strong";break;
        default:break;
        }
        connection->SetBitmap_(std::string(icon));
        wxString tip=_L("Connection");
        if(printer && !printer->get_dev_name().empty())
            tip+=" - "+wxString::FromUTF8(printer->get_dev_name());
        if(level!=PlusSignal::Offline && level!=PlusSignal::Wired && printer && !printer->wifi_signal.empty())
            tip+="  "+wxString::FromUTF8(printer->wifi_signal);
        if(connection->GetToolTipText()!=tip)connection->SetToolTip(tip);
    }
    void headerColors(){
        if(!topRow)return;
        const wxColour bar(plusSectionBarColor);
        auto paint=[&](wxWindow* w){
            if(auto* action=dynamic_cast<Button*>(w)){
                if(kind==1)action->SetTextColor(StateColor(wxColour("#F6F6F8")));
            }
            if(auto* btn=dynamic_cast<wxButton*>(w)){
                if(dynamic_cast<ScalableButton*>(btn)){
                    btn->SetBackgroundColour(wxColour("#303034"));
                    btn->SetMinSize(wxSize(d(kind==2?28:36),d(26)));
                }
                return;
            }
            w->SetBackgroundColour(bar);w->SetForegroundColour(*wxWHITE);
            if(auto* box=dynamic_cast<StaticBox*>(w))box->SetBackgroundColorNormal(bar);
            if(auto* text=dynamic_cast<wxStaticText*>(w))text->SetFont(GetFont().Bold());
            w->Refresh(false);
        };
        paint(topRow.get());
        for(auto* c:topRow->GetChildren())if(!c->IsTopLevel())paint(c);
    }
    static void roundOuterEdge(wxWindow* item, bool both=false){
        auto shape=[item,both]{
            const auto size=item->GetClientSize();
            if(size.x<4||size.y<4)return;
            int diameter=item->FromDIP(16);
            auto region=::CreateRoundRectRgn(both?0:-diameter,0,size.x+1,size.y+1,diameter,diameter);
            if(region&&!::SetWindowRgn((HWND)item->GetHandle(),region,TRUE))::DeleteObject(region);
        };
        item->Bind(wxEVT_SIZE,[shape](wxSizeEvent& evt){shape();evt.Skip();});
        shape();
    }
    void setupRow(wxWindow* row){
        roundOuterEdge(row,kind<2);
        topRow=row;
        auto* bar=row->GetSizer();
        if(!bar)return;
        // First two controls are the original sidebar section icon and title.
        for(size_t i=kind<2?1:0;i<2 && i<bar->GetItemCount();++i)
            if(auto* w=bar->GetItem(i)->GetWindow())w->Hide();
        if(kind<2){
            // Keep the native bitmap source for DPI and filament/pellet changes.
            if(auto* source=dynamic_cast<ScalableButton*>(bar->GetItem(size_t(0))->GetWindow())){
                auto* symbol=new wxWindow(row,wxID_ANY,wxDefaultPosition,wxDefaultSize,wxBORDER_NONE);
                symbol->SetCanFocus(false);
                source->Hide();
                bar->Replace(source,symbol);
                symbol->SetMinSize(wxSize(d(36),d(26)));
                symbol->Bind(wxEVT_PAINT,[source,symbol](wxPaintEvent&){
                    wxPaintDC dc(symbol);
                    dc.SetBackground(wxBrush(symbol->GetBackgroundColour()));
                    dc.Clear();
                    const auto bmp=source->GetBitmap();
                    if(bmp.IsOk()){
                        auto size=symbol->GetClientSize();
                        dc.DrawBitmap(bmp,(size.x-bmp.GetWidth())/2,(size.y-bmp.GetHeight())/2,true);
                    }
                });
            }
            for(auto* child:row->GetChildren())if(auto* label=dynamic_cast<wxStaticText*>(child)){
                if(label->GetLabel().CmpNoCase(kind?"Filament":"Printer")==0 || (!kind && label->GetLabel()==_L("Printer")))label->Hide();
            }
            auto* title=new wxStaticText(row,wxID_ANY,kind?"FILAMENT":"PRINTER");
            title->SetFont(GetFont().Bold());title->SetForegroundColour(*wxWHITE);
            if(kind==1){
                wxWindow *add=nullptr,*remove=nullptr;
                for(auto* child:row->GetChildren()){
                    if(child->GetToolTipText()==_L("Add one filament"))add=child;
                    if(child->GetToolTipText()==_L("Remove last filament"))remove=child;
                }
                if(add && remove && bar->GetItem(add) && bar->GetItem(remove)){
                    bar->Detach(add);
                    for(size_t n=0;n<bar->GetItemCount();++n)if(bar->GetItem(n)->GetWindow()==remove){
                        bar->Insert(n,add,0,wxALIGN_CENTER_VERTICAL|wxLEFT,d(5));break;
                    }
                }
            }
            bar->Insert(1,title,0,wxALIGN_CENTER_VERTICAL|wxLEFT,d(6));
            if(kind==0){
                bar->InsertStretchSpacer(2);
                for(size_t j=3;j<bar->GetItemCount();++j){
                    auto* item=bar->GetItem(j);
                    if(auto* btn=dynamic_cast<ScalableButton*>(item->GetWindow())){
                        if(!connection){connection=btn;btn->Show();}
                        item->SetFlag(wxALIGN_CENTER_VERTICAL|wxRIGHT);
                        item->SetBorder(d(5));
                    }
                }
            }
            row->Bind(wxEVT_LEFT_DOWN,[](wxMouseEvent&){});
            row->Bind(wxEVT_LEFT_DCLICK,[](wxMouseEvent&){});
        }
        row->SetMinSize(wxSize(row->GetMinSize().x,std::max(row->GetMinSize().y,d(34))));
        auto* pluginButton=new wxButton(row,wxID_ANY,"+",wxDefaultPosition,wxSize(d(30),d(26)),wxBORDER_NONE|wxBU_EXACTFIT);
        pluginTabs=pluginButton;
        pluginButton->SetToolTip("Plugin settings");
        pluginButton->Bind(wxEVT_BUTTON,[k=kind](wxCommandEvent&){
            PlusExtensions::edit(wxGetApp().mainframe,PlusExtensions::tabs[k],
                k==2?"Process plugins":k==1?"Filament plugins":"Printer plugins");
        });
        bar->Add(pluginButton,0,wxALIGN_CENTER_VERTICAL);
        pluginButton->Show(!PlusExtensions::tabs[kind].empty());
        putPinInRow(row);
        if(kind==2){
            for(size_t n=0;n<bar->GetItemCount();++n){
                auto* item=bar->GetItem(n);
                if(item->IsSpacer() && !item->GetProportion())item->SetMinSize(wxSize(0,0));
                if(item->GetFlag()&(wxLEFT|wxRIGHT))item->SetBorder(d(3));
            }
            auto* pin=bar->GetItem(bar->GetItemCount()-1)->GetWindow();
            if(pin)pin->SetMinSize(wxSize(d(46),d(26)));
        }
        headerColors();
        row->Layout();
    }
    bool persistent() const override {return true;}
    bool wheel(wxMouseEvent& e) override {
        if(e.GetWheelAxis()!=wxMOUSE_WHEEL_VERTICAL || e.ControlDown()) return false;
        if(kind==1 && filamentPage && filamentPage->IsShownOnScreen()) {
            const auto point=wxGetMousePosition();
            if(!filamentPage->GetScreenRect().Contains(point) &&
               !(filamentUp && filamentUp->IsShownOnScreen() && filamentUp->GetScreenRect().Contains(point)) &&
               !(filamentDown && filamentDown->IsShownOnScreen() && filamentDown->GetScreenRect().Contains(point)))return false;
            const int delta=e.GetWheelRotation();
            if(delta)scrollFilament((delta>0?-1:1)*std::max(1,std::abs(delta)/std::max(1,e.GetWheelDelta())));
            return true;
        }
        if(kind!=2)return false;
        auto* panel=wxGetApp().params_panel();
        auto* page=panel?panel->get_paged_view():nullptr;
        if(!page || !page->IsShownOnScreen()) return false;
        int x=0,y=0,px=0,py=0;
        page->GetViewStart(&x,&y);page->GetScrollPixelsPerUnit(&px,&py);
        if(!py) return false;
        int steps=e.GetWheelRotation()/std::max(1,e.GetWheelDelta());
        if(!steps) steps=e.GetWheelRotation()>0?1:-1;
        page->Scroll(0,std::max(0,y-steps*std::max(1,d(55)/py)));
        return true;
    }
public:
    PlusSection(wxWindow* owner,int n,const wxString& title):PlusFlyout(owner,title),kind(n) {
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){reveal();},revealTimer.GetId());
        content=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxDefaultSize,wxCLIP_CHILDREN|wxTAB_TRAVERSAL);
        if(kind==2)content->SetName("PlusProcessSurface");
        content->SetBackgroundColour(wxColour("#212121"));
        content->SetSizer(new wxBoxSizer(wxVERTICAL));
        auto* layout=new wxBoxSizer(wxVERTICAL);layout->AddSpacer(d(3));
        layout->Add(content,1,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,kind==2?d(5):d(4));SetSizer(layout);
        if(kind==2){
            auto* down=new wxButton(this,wxID_ANY,wxString::FromUTF8("\xE2\x96\xBC"),wxDefaultPosition,wxSize(-1,d(21)),wxBORDER_NONE|wxBU_EXACTFIT);
            down->SetBackgroundColour(wxColour("#303034"));down->SetForegroundColour(wxColour("#FF987E"));
            roundOuterEdge(down);
            layout->Add(down,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,d(5));
            auto* up=new wxButton(this,wxID_ANY,wxString(L"\u25B2"),wxDefaultPosition,wxSize(-1,d(21)),wxBORDER_NONE|wxBU_EXACTFIT);
            up->SetBackgroundColour(wxColour("#303034"));up->SetForegroundColour(wxColour("#FF987E"));roundOuterEdge(up);
            plusScrollUp=up;layout->Insert(1,up,0,wxEXPAND|wxLEFT|wxRIGHT|wxTOP,d(5));
            auto step=[up](){
                if(auto* panel=wxGetApp().params_panel())if(auto* page=panel->get_paged_view()){
                    int x,y;page->GetViewStart(&x,&y);page->Scroll(0,up->GetScreenRect().Contains(wxGetMousePosition())?std::max(0,y-1):y+1);
                }
            };
            up->Bind(wxEVT_BUTTON,[step](wxCommandEvent&){step();});
            up->Bind(wxEVT_ENTER_WINDOW,[this](wxMouseEvent& e){scrollTimer.Start(85);e.Skip();});
            up->Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent& e){scrollTimer.Stop();e.Skip();});
            down->Bind(wxEVT_BUTTON,[step](wxCommandEvent&){step();});
            down->Bind(wxEVT_ENTER_WINDOW,[this](wxMouseEvent& e){scrollTimer.Start(100);e.Skip();});
            down->Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent& e){scrollTimer.Stop();e.Skip();});
            Bind(wxEVT_TIMER,[this,step,down,up](wxTimerEvent&){if(up->GetScreenRect().Contains(wxGetMousePosition())||down->GetScreenRect().Contains(wxGetMousePosition()))step();else scrollTimer.Stop();},scrollTimer.GetId());
        }
        Bind(wxEVT_PAINT,[this](wxPaintEvent&){wxAutoBufferedPaintDC dc(this);header(dc);});
    }
    // Paint the original sidebar containers in the same grey as their anchor.
    // Keep editors and colour swatches on their native drawing paths.
    wxWeakRef<wxWindow> mixedAction;
    void styleMixed(wxWindow* button) {
        mixedAction=button;
        button->SetMinSize(wxSize(-1,d(32)));
        auto round=[button]{
            const auto size=button->GetClientSize();
            if(size.x<2 || size.y<2)return;
            int curve=button->FromDIP(12);
            auto region=::CreateRoundRectRgn(0,0,size.x+1,size.y+1,curve,curve);
            if(region && !::SetWindowRgn((HWND)button->GetHandle(),region,TRUE))::DeleteObject(region);
        };
        button->Bind(wxEVT_SIZE,[round](wxSizeEvent& e){round();e.Skip();});
        round();
        auto paint=[button](bool hot){
            wxColour bg(hot?"#53535B":"#303034");
            button->SetBackgroundColour(bg);
            for(auto* c:button->GetChildren())c->SetBackgroundColour(bg);
            button->Refresh(false);
        };
        auto bindHover=[button,paint](wxWindow* target){
            target->Bind(wxEVT_ENTER_WINDOW,[paint](wxMouseEvent& e){paint(true);e.Skip();});
            target->Bind(wxEVT_LEAVE_WINDOW,[button,paint](wxMouseEvent& e){
                if(!button->GetScreenRect().Contains(wxGetMousePosition()))paint(false);
                e.Skip();
            });
        };
        bindHover(button);
        for(auto* child:button->GetChildren()){
            child->SetForegroundColour(wxColour("#F2F2F5"));
            child->SetFont(GetFont().Bold());
            bindHover(child);
        }
        paint(false);
        button->Layout();
    }
    void styleSurface(wxWindow* w,bool root=false) {
        if(w==mixedAction.get()){
            w->SetBackgroundColour(wxColour("#303034"));
            for(auto* child:w->GetChildren())child->SetBackgroundColour(w->GetBackgroundColour());
            return;
        }
        const wxColour paper("#212121"),ink("#EEEEEE");
        if(auto* box=dynamic_cast<StaticBox*>(w)) {
            box->SetCornerRadius(d(6)); if(!root) return;
            box->SetBackgroundColorNormal(paper);
            box->SetBackgroundColour(paper);
            box->SetForegroundColour(ink);
        } else if(dynamic_cast<wxPanel*>(w) || dynamic_cast<wxStaticText*>(w) || root) {
            w->SetBackgroundColour(paper);
            w->SetForegroundColour(ink);
        } else return;
        for(auto* child:w->GetChildren()) if(!child->IsTopLevel()) styleSurface(child);
    }
    int filamentWidth() const {
        auto* title=content->GetSizer()->GetItem(size_t(0))->GetWindow();
        const int row=title && title->GetSizer()?title->GetSizer()->CalcMin().x:0;
        return std::max({d(470),row+d(26),content->GetSizer()->GetMinSize().x+d(12)});
    }
    void roundIcons(wxWindow* parent) {
        if(kind==1){
            for(auto* child:parent->GetChildren()){
                if(dynamic_cast<wxStaticText*>(child) && child->GetLabel()==_L("Add Mixed Filament")){
                    styleMixed(parent);
                    return;
                }
            }
        }
        for(auto* child:parent->GetChildren()) {
            if(child->IsTopLevel()) continue;
            if(kind==1 && child->GetName()=="PlusFilamentMenu") continue;
            if(kind==2 && dynamic_cast<wxBitmapToggleButton*>(child))continue;
            if(child->GetName()=="PlusReset"){child->SetBackgroundColour(wxColour("#212121"));continue;}
            if(dynamic_cast<ScalableButton*>(child) || (kind==2 ? (dynamic_cast<wxButton*>(child)!=nullptr || dynamic_cast<Button*>(child)!=nullptr) : dynamic_cast<wxStaticBitmap*>(child)!=nullptr)) {
                auto round=[](wxWindow* w){
                    auto size=w->GetSize();
                    if(size.x<2 || size.y<2)return;
                    int radius=w->FromDIP(10);
                    HRGN shape=::CreateRoundRectRgn(0,0,size.x+1,size.y+1,radius,radius);
                    if(shape && !::SetWindowRgn((HWND)w->GetHandle(),shape,TRUE))::DeleteObject(shape);
                };
                child->SetBackgroundColour(wxColour("#303034"));
                if(kind==1)child->SetMinSize(wxSize(std::max(d(26),child->GetBestSize().x),std::max(d(24),child->GetBestSize().y)));
                child->Bind(wxEVT_ENTER_WINDOW,[this,child](wxMouseEvent& e){
                    child->SetBackgroundColour(wxColour(child->GetParent()==topRow.get()?plusSectionHoverColor:"#53535A"));
                    child->Refresh(false);e.Skip();
                });
                child->Bind(wxEVT_LEAVE_WINDOW,[child](wxMouseEvent& e){child->SetBackgroundColour(wxColour("#303034"));child->Refresh();e.Skip();});
                round(child);
                child->Bind(wxEVT_SIZE,[child,round](wxSizeEvent& e){e.Skip();round(child);});
            } else if(dynamic_cast<wxPanel*>(child) || kind==2) roundIcons(child);
        }
    }
    void take(wxSizer* old,wxWindow* child,int grow=0) {
        old->Detach(child);child->Reparent(content);styleSurface(child,true);
        content->GetSizer()->Add(child,grow,wxEXPAND);
        roundIcons(child);
    }
    static bool split(Plater* pl,wxWeakRef<PlusSection>* groups) {
        auto* panel=wxGetApp().params_panel();
        if(!panel || !panel->GetParent()) return false;
        auto* old=panel->GetParent()->GetSizer();
        if(!old || old->GetItemCount()<11 || old->GetItem(size_t(7))->GetWindow()!=panel->get_top_panel() ||
            old->GetItem(size_t(10))->GetWindow()!=panel || !old->GetItem(size_t(9))->IsSizer()) return false;
        wxWindow* nodes[9];
        for(size_t i=0;i<9;++i) {
            nodes[i]=old->GetItem(i)->GetWindow();
            if(!nodes[i]) return false;
        }
        auto* tree=old->GetItem(size_t(9))->GetSizer();
        if(tree->GetItemCount()<2 || !tree->GetItem(size_t(0))->IsWindow() || !tree->GetItem(size_t(1))->IsWindow()) return false;
        // Keep the entire process subtree intact. Orca's mode switch lays out
        // search, object properties, layer overrides and the active settings page here.
        auto* process=panel->GetParent();
        auto* enclosing=process->GetContainingSizer();
        if(!enclosing) return false;
        const char* names[]={"Printer","Filaments","Process"};
        for(int i=0;i<3;i++) groups[i]=new PlusSection(pl,i,names[i]);
        for(int i=0;i<6;i++) groups[i/3]->take(old,nodes[i],i==5?1:0);
        groups[2]->take(enclosing,process,1);
        groups[0]->setupRow(nodes[0]);
        groups[1]->setupRow(nodes[3]);
        groups[1]->setupFilamentArrows();
        groups[2]->setupRow(panel->get_top_panel());
        for(auto* child:panel->get_top_panel()->GetChildren()){
            if(!dynamic_cast<SwitchButton*>(child))continue;
            auto guard=[section=groups[2]](wxMouseEvent& event){
                if(!section||!section->IsShown()||GetTickCount64()-section->revealStart>=1000)event.Skip();
            };
            child->Bind(wxEVT_LEFT_DOWN,guard);
            child->Bind(wxEVT_LEFT_UP,guard);
            child->Bind(wxEVT_LEFT_DCLICK,guard);
        }
        if(auto* page=panel->get_paged_view()){
            auto* up=groups[2]->plusScrollUp;
            auto* target=page->GetContainingSizer();
            if(up && target && page->GetParent()){
                for(size_t k=0;k<target->GetItemCount();++k)if(target->GetItem(k)->GetWindow()==page){
                    up->GetContainingSizer()->Detach(up);
                    up->Reparent(page->GetParent());
                    target->Insert(k,up,0,wxEXPAND|wxBOTTOM,up->FromDIP(4));
                    break;
                }
            }
        }
        panel->switch_to_global();
        // The original sidebar owns the preset and bed-selection event handlers.
        for(int i=0;i<2;i++)groups[i]->Bind(wxEVT_COMBOBOX,[pl](wxCommandEvent& e){
            wxCommandEvent forwarded(e);
            pl->sidebar().GetEventHandler()->ProcessEvent(forwarded);
        });
        process->Show();
        process->Layout();
        return true;
    }
    void sync() {
        follow();
        if(kind==2 && IsShown()){
            auto* pl=wxGetApp().plater();
            auto* canvas=pl?pl->get_current_canvas3D():nullptr;
            if(canvas && canvas->get_wxglcanvas()->IsShownOnScreen()){
                auto pos=canvas->get_wxglcanvas()->ClientToScreen(wxPoint(0,d(32)));
                if(pos!=GetPosition())Move(pos);
            }
        }
        if(!IsShown()) return;
        if(pluginTabs&&pluginTabs->IsShown()==PlusExtensions::tabs[kind].empty()){
            pluginTabs->Show(!PlusExtensions::tabs[kind].empty());
            if(topRow)topRow->Layout();
        }
        if(connection)updateSignal();
        if(connection && !connection->IsShown()){
            connection->Show();topRow->Layout();
        }
        if(kind==1)syncFilamentArrows();
        if(kind<=1) {
            int height=std::clamp(content->GetSizer()->GetMinSize().y+d(7),d(64),d(620));
            int width=GetClientSize().x;
            if(kind==1) {
                int screen=wxDisplay::GetFromWindow(this);
                auto bounds=wxDisplay(screen==wxNOT_FOUND?0:screen).GetClientArea();
                width=std::min(filamentWidth(),bounds.width);
            }
            if(height!=GetClientSize().y || width!=GetClientSize().x) {SetClientSize(width,height);Layout();content->Layout();}
        }
    }
    void toggle(wxWindow* source,wxPoint pos) {
        if(IsShown()) {dismiss();return;}
        auto* panel=wxGetApp().params_panel();
        int screen=wxDisplay::GetFromPoint(pos);
        auto bounds=wxDisplay(screen==wxNOT_FOUND?0:screen).GetClientArea();
        const int bottom=std::min(bounds.GetBottom(),wxGetTopLevelParent(source)->GetScreenRect().GetBottom());
        if(kind==2){
            revealStart=GetTickCount64();
            if(auto* canvas=wxGetApp().plater()->get_current_canvas3D()){
                source=canvas->get_wxglcanvas();
                pos=source->ClientToScreen(wxPoint(0,d(32)));
            }
        }
        if(kind==1)syncFilamentArrows();
        int h=kind==2?std::max(d(145),bottom-pos.y-std::max(d(154),(bottom-pos.y)/3)):std::max(d(64),content->GetSizer()->GetMinSize().y+d(7));
        int width=kind==1?filamentWidth():kind==2?std::max(d(282),panel->get_top_panel()->GetSizer()->CalcMin().x+d(10)):std::max(d(408),40*wxGetApp().em_unit()+d(14));
        SetClientSize(std::min(width,bounds.width),std::min(h,std::max(d(145),bounds.GetBottom()-pos.y-d(8))));
        if(kind!=2)for(auto* child:content->GetChildren()) styleSurface(child,true);
        headerColors();
        Layout();content->Layout();if(topRow)topRow->Layout();
        deferShade=true;

        if(kind==2) {
            if(auto* page=panel->get_paged_view()) {
                if(auto* s=page->GetContainingSizer())if(auto* it=s->GetItem(page)){
                    it->SetFlag(it->GetFlag()|wxRIGHT);it->SetBorder(d(2));s->Layout();
                }
                page->ShowScrollbars(wxSHOW_SB_NEVER,wxSHOW_SB_DEFAULT);
                page->SetScrollRate(0,d(20));
                auto saved=rememberedY.find(page);
                if(saved!=rememberedY.end()){
                    int y=saved->second;
                    page->Scroll(0,y);
                }
                auto hwnd=(HWND)page->GetHandle();
                auto ex=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
                if(ex&WS_EX_LEFTSCROLLBAR){
                SetWindowLongPtrW(hwnd,GWL_EXSTYLE,ex&~WS_EX_LEFTSCROLLBAR);
                SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_FRAMECHANGED);
                }
            }
            panel->GetParent()->Layout();panel->Layout();
        }
        if(kind==2)Freeze();
        attach(source,pos);sync();
        if(kind==2)Thaw();
        ::RedrawWindow((HWND)GetHandle(),nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        deferShade=false;shadow();
    }
};
}
