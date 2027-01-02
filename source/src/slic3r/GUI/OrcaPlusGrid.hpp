#include "PlusNotice.hpp"
#include "Widgets/Button.hpp"
#include <wx/uri.h>
#include <wx/dialog.h>
#include <wx/textctrl.h>
#pragma once
#include <wx/fileconf.h>
#include <wx/filedlg.h>
#include <wx/choicdlg.h>
#include <wx/filename.h>
namespace Slic3r::GUI {
struct PlusTile {
    wxString label,type,colour;
    std::function<void()> run;
    wxBitmap image;
    wxString iconKey,target;
};
class PlusGrid final : public PlusFlyout {
    std::vector<PlusTile> tiles;
    std::vector<PlusTile> printers;
    bool editing=false;
    int selected=-1,drag=-1;

    wxDialog* form=nullptr;
    int count=0, drop=-1, hotDelete=-1;
    wxPoint press, pointer;
    bool moving=false;
    int endApps() const { return 4+count; }
    int editIndex() const { return endApps()+(editing && count<11 ? 1 : 0); }
    int indexAt(int slot) const {
        if(slot==editIndex())return 15;
        if(slot==endApps() && slot<editIndex())return 16;
        return slot;
    }
    void resizeGrid(){
        SetClientSize(compact(604),compact(248+122*((editIndex()-4)/4)));
        placeAt(GetPosition());Refresh(false);
    }
    wxRect removeBox(int i)const{
        auto r=cell(i);return {r.GetRight()-d(16),r.y,d(16),d(16)};
    }
    wxTextCtrl *nameField=nullptr,*targetField=nullptr;
    wxStaticText* feedback=nullptr;
    using SaveApps=std::function<bool(std::vector<PlusTile>&)>;
    SaveApps saveApps;
    void selectSlot(int i){
        selected=i;
        auto& t=tiles[i];
        nameField->ChangeValue(t.type.empty()?wxString():t.label);targetField->ChangeValue(t.target);
        feedback->SetLabel(t.type.empty()?"Add app":"Edit app");
        Refresh(false);
    }
    bool commit(std::vector<PlusTile> data,int index){
        if(!saveApps(data)){plusNotice("Could not save app list","Orca PLUS",wxOK,this);return false;}
        // Launch callbacks resolve by position, even after moving a tile.
        for(int i=4;i<15;++i)data[i].run=tiles[i].run;
        tiles.swap(data);count=0;
        for(int i=4;i<15;++i)if(!tiles[i].type.empty())++count;
        hot=hotDelete=-1;resizeGrid();return true;
    }
    bool applyEdit(){
        auto name=nameField->GetValue().Trim().Trim(false);
        auto target=targetField->GetValue().Trim().Trim(false);
        if(selected<4 || selected>=15)return false;
        auto& original=tiles[selected];
        if(!original.type.empty() && name==original.label && target==original.target){form->EndModal(wxID_OK);return true;}
        if(name.empty()){feedback->SetLabel("Enter an app name");return false;}
        if(target.empty()){feedback->SetLabel("Choose a program or enter a URL");return false;}
        wxFileName local(target);
        bool exe=local.IsAbsolute()&&local.GetExt().CmpNoCase("exe")==0&&local.FileExists();
        if(!exe){
                wxURI uri(target);
                if((uri.GetScheme()!="https" && uri.GetScheme()!="http") || uri.GetServer().empty() || !uri.GetUserInfo().empty()){
                    feedback->SetLabel("Enter a valid http or https address");return false;
                }
        }
        auto data=tiles;auto& slot=data[selected];slot.label=name;slot.target=target;if(slot.colour.empty())slot.colour="#FFA17A";
        slot.type=exe?"EXTERNAL":"WEB";
        if(!commit(std::move(data),selected))return false;
        form->EndModal(wxID_OK);return true;
    }
    void createForm(){
        form=new wxDialog(this,wxID_ANY,"App settings",wxDefaultPosition,wxDefaultSize,wxCAPTION|wxCLOSE_BOX);
        form->SetClientSize(d(362),d(153));
        form->SetBackgroundColour(wxColour("#292A2E"));
        auto button=[this](const wxString& label,int x,int y,int w,bool primary=false){
            auto* b=new Button(form,label);
            b->SetStyle(primary?ButtonStyle::Confirm:ButtonStyle::Regular,ButtonType::Compact);
            if(primary){b->SetCornerRadius(d(8));b->SetBorderWidth(0);}
            b->SetSize(d(x),d(y),d(w),d(28));
            return b;
        };
        auto field=[this](int y,int width){
            auto* f=new wxTextCtrl(form,wxID_ANY,"",FromDIP(wxPoint(11,y)),FromDIP(wxSize(width,27)),wxBORDER_SIMPLE|wxTE_PROCESS_ENTER);
            f->SetBackgroundColour(wxColour("#1D1E21"));f->SetForegroundColour(*wxWHITE);
            f->Bind(wxEVT_TEXT_ENTER,[this](wxCommandEvent&){applyEdit();});return f;
        };
        feedback=new wxStaticText(form,wxID_ANY,"",FromDIP(wxPoint(11,7)),FromDIP(wxSize(340,20)),wxST_NO_AUTORESIZE);
        feedback->SetForegroundColour(wxColour("#FFAC90"));
        nameField=field(32,212);nameField->SetHint("Name");
        targetField=field(68,340);targetField->SetHint("https://... or local .exe path");
        button("External EXE",230,32,121)->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){
            wxFileDialog pick(form,"Choose external program","","","Programs (*.exe)|*.exe",wxFD_OPEN|wxFD_FILE_MUST_EXIST);
            if(pick.ShowModal()!=wxID_OK)return;
            targetField->ChangeValue(pick.GetPath());
            if(nameField->IsEmpty())nameField->ChangeValue(wxFileName(pick.GetPath()).GetName());
            feedback->SetLabel("Opens outside Orca PLUS");
        });
        button("Cancel",271,111,80)->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){form->EndModal(wxID_CANCEL);});
        auto* save=button("Save",169,111,96,true);
        save->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){applyEdit();});
    }
    void editSlot(int i){
        hoverTimer.Stop();if(preview)preview(-1,{});
        if(i==15){
            editing=!editing;selected=-1;tiles[15].label=editing?"Done":"Edit List";
            hot=hotDelete=-1;resizeGrid();return;
        }
        if(i==16)i=endApps();
        if(i<4||i>=15)return;
        createForm();selectSlot(i);pinned=true;
        form->CentreOnParent();form->ShowModal();form->Destroy();form=nullptr;
        pinned=false;selected=-1;Refresh(false);
    }
    // Use the same dimensions for layout, painting and pointer hit tests.
    int compact(int v) const {return FromDIP((v*3+2)/5);}
    int hot=-1;
    wxTimer hoverTimer{this};
    std::function<void(int,wxPoint)> preview;
    wxRect cell(int i) const {
        if(i==15)i=editIndex();else if(i==16)i=endApps();
        if(i<4 && i>=int(printers.size()))return {};
        if(i<4)return {compact(231+(2*i-int(printers.size())+1)*75),compact(12),compact(143),compact(103)};
        return {compact(30+133*((i-4)%4)),compact(136+122*((i-4)/4)),compact(131),compact(94)};
    }
    int hit(wxPoint p) const {
        for(int n=0;n<=editIndex();++n)if(cell(indexAt(n)).Contains(p))return indexAt(n);
        return -1;
    }
    void render(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(wxColour("#222326")));dc.Clear();
        dc.SetBrush(wxBrush(wxColour("#303134")));dc.SetPen(wxPen(wxColour("#48494C"),compact(2)));
        dc.DrawRoundedRectangle(compact(9),compact(8),compact(586),compact(110),compact(14));
        auto text=[&](wxString s,wxRect r,int px,wxString col,bool bold=false) {
            auto f=GetFont();f.SetPixelSize({0,FromDIP(std::max(10,(px*8+5)/10))});if(bold)f.MakeBold();
            dc.SetFont(f);dc.SetTextForeground(wxColour(col));
            dc.DrawLabel(wxControl::Ellipsize(s,dc,wxELLIPSIZE_END,r.width),r,wxALIGN_CENTER);
        };
        for(int n=0;n<=editIndex();++n){
            int i=indexAt(n);
            if(i==16){
                auto r=cell(i);
                text("+",r,27,hot==i?"#FF987E":"#DDDDDD",true);continue;
            }
            if(moving && drag==i)continue;
            if(i<4 && i>=int(printers.size()))continue;
            auto& t=tiles[i];auto r=cell(i);int x=r.x+r.width/2,y=r.y+compact(i<4?5:3);
            if((i==hot && t.run) || i==selected) {
                dc.SetPen(i==selected || (drag>=4 && i==hot)?wxPen(wxColour("#FF987E"),d(2)):*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour(i==selected?"#574039":"#414245")));
                dc.DrawRoundedRectangle(r,compact(10));
            }
            if(t.image.IsOk()){
                dc.DrawBitmap(t.image,x-t.image.GetWidth()/2,y+(compact(i<4?49:37)-t.image.GetHeight())/2,true);
            } else if(i==15){
                dc.SetPen(wxPen(wxColour("#FFA17A"),FromDIP(2)));
                for(int line=0;line<3;++line){
                    int q=y+FromDIP(5+6*line);
                    dc.DrawLine(x-FromDIP(10),q,x-FromDIP(7),q);
                    dc.DrawLine(x-FromDIP(5),q,x+FromDIP(10),q);
                }
            } else if(i<4) {
                dc.SetBrush(*wxTRANSPARENT_BRUSH);dc.SetPen(wxPen(wxColour(t.run?"#DDDDDD":"#707070"),compact(2)));
                dc.DrawRoundedRectangle(x-compact(19),y,compact(38),compact(45),compact(5));
                dc.SetPen(wxPen(wxColour("#AAAAAA")));dc.DrawRectangle(x-compact(13),y+compact(9),compact(26),compact(27));
                dc.DrawLine(x,y+compact(9),x,y+compact(19));dc.DrawLine(x-compact(13),y+compact(26),x+compact(13),y+compact(26));
            } else {
                int w=compact(40),h=compact(37);
                wxRect b(x-w/2,y,w,h);
                dc.SetPen(wxPen(wxColour("#595A5D")));dc.SetBrush(wxBrush(wxColour("#393A3D")));
                dc.DrawRoundedRectangle(b,compact(8));
                text(t.label.Left(1),b,22,t.colour,true);
            }
            // Long names use the secondary line instead of truncating the site name.
            auto labelFont=GetFont();
            labelFont.SetPixelSize({0,FromDIP(11)});
            dc.SetFont(labelFont);
            const bool twoLines=i>=4 && t.type=="WEB" && t.label.Contains(" ") && dc.GetTextExtent(t.label).x>r.width;
            text(twoLines?t.label.BeforeFirst(' '):t.label,{r.x,y+compact(i<4?55:41),r.width,compact(20)},14,t.run?"#EEEEEE":"#999999");
            if(twoLines)text(t.label.AfterFirst(' '),{r.x,y+compact(61),r.width,compact(20)},14,"#EEEEEE");
            else text(t.type,{r.x,y+compact(i<4?82:70),r.width,compact(15)},11,"#A0A0A0");
            if(editing && i>=4 && i<15){
                auto b=removeBox(i);wxPoint c(b.x+b.width/2,b.y+b.height/2);int q=d(3);
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(wxColour(hotDelete==i?"#E34C53":"#515159")));
                dc.DrawCircle(c,d(8));dc.SetPen(wxPen(*wxWHITE,d(1)));
                dc.DrawLine(c.x-q,c.y-q,c.x+q,c.y+q);dc.DrawLine(c.x-q,c.y+q,c.x+q,c.y-q);
            }
        }
        if(moving && drag>=4){
            if(drop>=4){
                dc.SetPen(wxPen(wxColour("#FF987E"),d(2)));dc.SetBrush(*wxTRANSPARENT_BRUSH);
                dc.DrawRoundedRectangle(cell(drop),d(6));
            }
            auto r=cell(drag);r.Offset(pointer-press);
            dc.SetBrush(wxBrush(wxColour("#49454B")));dc.SetPen(wxPen(wxColour("#FF987E")));
            dc.DrawRoundedRectangle(r,d(6));
            auto& t=tiles[drag];
            if(t.image.IsOk())dc.DrawBitmap(t.image,r.x+(r.width-t.image.GetWidth())/2,r.y+d(4),true);
            else text(t.label.Left(1),{r.x,r.y,r.width,d(26)},20,t.colour,true);
            text(t.label,{r.x,r.y+d(27),r.width,d(22)},14,"#FFFFFF");
        }
    }
public:
    void setPreview(std::function<void(int,wxPoint)> fn){preview=std::move(fn);}
    void setIcon(const wxString& key,const wxBitmap& icon){
        for(auto& t:tiles)if(t.iconKey==key)t.image=icon;
        Refresh(false);
    }
    PlusGrid(wxWindow* host,wxPoint pos,std::vector<PlusTile> items,wxSize anchor,std::vector<PlusTile> profiles,SaveApps edit):
        PlusFlyout(host,"New Tab"),tiles(std::move(items)),printers(std::move(profiles)),saveApps(std::move(edit)) {
        disablePin();for(int i=4;i<15;++i)if(!tiles[i].type.empty())++count;
        SetClientSize(compact(604),compact(248+122*((editIndex()-4)/4)));
        Bind(wxEVT_PAINT,&PlusGrid::render,this);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){
            if(!editing && preview && IsShown() && hot>=0 && hot<15 && hit(ScreenToClient(wxGetMousePosition()))==hot)
                preview(hot,ClientToScreen(wxPoint(GetClientSize().x+FromDIP(5),cell(hot).y)));
        },hoverTimer.GetId());
        auto clear=[this]{hoverTimer.Stop();hot=-1;if(preview)preview(-1,{});Refresh(false);};
        Bind(wxEVT_LEAVE_WINDOW,[clear](wxMouseEvent& e){clear();e.Skip();});
        Bind(wxEVT_SHOW,[clear](wxShowEvent& e){if(!e.IsShown())clear();e.Skip();});
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            pointer=e.GetPosition();int i=hit(pointer);
            if(drag>=4){
                if(std::abs(pointer.x-press.x)+std::abs(pointer.y-press.y)>d(5))moving=true;
                drop=i>=4 && i<15?i:-1;
                if(i==15 || i==16)drop=endApps()-1;
                Refresh(false);return;
            }
            int remove=editing && i>=4 && i<15 && removeBox(i).Contains(pointer)?i:-1;
            if(hot!=i || hotDelete!=remove){
                hotDelete=remove;hot=i;if(preview)preview(-1,{});
                hoverTimer.StartOnce(420);Refresh(false);
            }
        });
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent& e){
            int i=hit(e.GetPosition());if(i<0)return;
            if(i>=15){editSlot(i);return;}
            if(i<4){if(!editing && tiles[i].run){auto fn=tiles[i].run;dismiss();fn();}return;}
            if(editing && removeBox(i).Contains(e.GetPosition())){
                auto data=tiles;
                for(int j=i;j<14;++j)data[j]=data[j+1];
                data[14]=PlusTile{};commit(std::move(data),-1);return;
            }
            hoverTimer.Stop();if(preview)preview(-1,{});
            press=pointer=e.GetPosition();drag=i;drop=-1;moving=false;
            CaptureMouse();SetCursor(wxCursor(wxCURSOR_HAND));
        });
        Bind(wxEVT_LEFT_UP,[this](wxMouseEvent& e){
            if(drag<4){e.Skip();return;}
            int from=drag,to=moving?drop:hit(e.GetPosition());
            bool moved=moving;drag=drop=-1;moving=false;
            if(HasCapture())ReleaseMouse();SetCursor(wxNullCursor);Refresh(false);
            if(to<4 || to>=15)return;
            if(!moved){
                if(from!=to)return;
                auto& tile=tiles[from];
                if(editing||tile.target.empty()){editSlot(from);return;}
                auto run=tile.run;dismiss();if(run)run();return;
            }
            if(from==to)return;
            auto data=tiles;
            if(from<to)std::rotate(data.begin()+from,data.begin()+from+1,data.begin()+to+1);
            else std::rotate(data.begin()+to,data.begin()+from,data.begin()+from+1);
            commit(std::move(data),to);
        });
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){moving=false;drag=drop=-1;SetCursor(wxNullCursor);Refresh(false);});
        Bind(wxEVT_RIGHT_DOWN,[this](wxMouseEvent& e){int i=hit(e.GetPosition());if(i>=4)editSlot(i);});
        attach(host,pos);SetFocus();
    }
};
}
