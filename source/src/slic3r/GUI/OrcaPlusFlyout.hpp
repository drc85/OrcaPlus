#pragma once
#include <wx/button.h>
#include "OrcaPlusShadow.hpp"
#include "OrcaPlusPopupState.hpp"
#include <wx/frame.h>
#include <wx/display.h>
#include <wx/dcbuffer.h>
#include <wx/eventfilter.h>
#include <wx/weakref.h>
namespace Slic3r::GUI {
// All PLUS menus use the same outside-click policy. A child menu belongs to
// its chain until pinned, then it can survive its parent's dismissal.
inline wxFont plusBodyFont() {
    wxFont f=Label::Body_13;
    f.SetWeight(wxFONTWEIGHT_SEMIBOLD);
    return f;
}
inline constexpr const char* plusSectionBarColor="#53535B";
inline constexpr const char* plusSectionHoverColor="#72727C";
class PlusFlyout : public wxFrame, public wxEventFilter {
    bool canPin=true,fixedAnchor=false,revealOnly=false;
    wxTimer toolsReveal{this};
    ULONGLONG revealFrom=0;
    bool dragging=false, detached=false;
    wxPoint dragOffset;
    wxWeakRef<PlusFlyout> parentMenu;
    wxWeakRef<PlusFlyout> childMenu;
    wxWeakRef<wxWindow> anchorOwner;
    wxPoint anchorOffset;
    wxSize buttonSize{0,0};
    bool onAnchor() const {
        if(!anchorOwner || !buttonSize.IsFullySpecified()) return false;
        auto at=anchorOwner->ClientToScreen(anchorOffset);
        return wxRect(at.x,at.y-buttonSize.y,buttonSize.x,buttonSize.y).Contains(wxGetMousePosition());
    }
    PlusShadow fx{this};
    wxButton* pinButton=nullptr;
    void setPinned(bool value) {
        pinned=value && canPin;
        pinButton->SetLabel(value?"Unpin":"Pin");
        pinButton->SetBackgroundColour(wxColour(value?"#FF987E":"#303034"));
        pinButton->SetForegroundColour(wxColour(value?"#252833":"#EEEEEE"));
        pinButton->Refresh();
    }
protected:
    void putPinInRow(wxWindow* row){
        if(!row || !row->GetSizer())return;
        pinButton->Reparent(row);
        pinButton->Bind(wxEVT_ENTER_WINDOW,[this](wxMouseEvent& e){
            pinButton->SetBackgroundColour(wxColour(pinned?"#FFB398":plusSectionHoverColor));
            pinButton->Refresh(false);e.Skip();
        });
        pinButton->Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent& e){
            pinButton->SetBackgroundColour(wxColour(pinned?"#FF987E":"#303034"));
            pinButton->Refresh(false);e.Skip();
        });
        pinButton->SetMinSize(wxSize(d(54),d(26)));
        row->GetSizer()->Add(pinButton,0,wxALIGN_CENTER_VERTICAL|wxLEFT|wxRIGHT,d(4));
        row->Layout();
    }
    bool deferShade=false;
    void shadow(){if(!deferShade)fx.shadow();}
    void restoreShape(){fx.shadeSize=wxSize(-1,-1);shadow();}
private:
    bool contains(wxWindow* target) {
        for(auto* w=target;w;w=w->GetParent()) if(w==this) return true;
        return childMenu && childMenu->IsShown() && childMenu->contains(target);
    }
    int FilterEvent(wxEvent& event) override {
        if(!IsShown() || closing || dragging) return Event_Skip;
        auto type=event.GetEventType();
        if(type!=wxEVT_LEFT_DOWN && type!=wxEVT_RIGHT_DOWN && type!=wxEVT_MIDDLE_DOWN && type!=wxEVT_MOUSEWHEEL) return Event_Skip;
        auto* target=dynamic_cast<wxWindow*>(event.GetEventObject());
        if(!target) return Event_Skip;
        if(auto* choice=plusChoiceIn(this)){
            if(type==wxEVT_MOUSEWHEEL && choice->GetScreenRect().Contains(wxGetMousePosition())){
                if(target==choice)return Event_Skip;
                wxMouseEvent forwarded(static_cast<wxMouseEvent&>(event));
                forwarded.SetPosition(choice->ScreenToClient(wxGetMousePosition()));
                forwarded.SetEventObject(choice);
                choice->GetEventHandler()->ProcessEvent(forwarded);
                return Event_Processed;
            }
            return Event_Skip;
        }
        if(type==wxEVT_MOUSEWHEEL) {
            if((contains(target) || GetScreenRect().Contains(wxGetMousePosition())) && wheel(static_cast<wxMouseEvent&>(event))) return Event_Processed;
        } else if(!autoHide() && !pinned && !fixedAnchor && !onAnchor() && !contains(target) && !GetScreenRect().Contains(wxGetMousePosition())) dismiss();
        return Event_Skip;
    }
protected:
    bool pinned=false,closing=false;
    int d(int n) const {return FromDIP(n);}
    virtual bool autoHide() const {return false;}
    virtual bool wheel(wxMouseEvent&) {return false;}
    virtual void onDismiss() {}
    virtual bool persistent() const {return false;}
    void header(wxDC& dc) {
        dc.SetBackground(wxBrush(wxColour(persistent()?"#212121":"#A4A8B2")));dc.Clear();if(persistent())return;
        int w=GetClientSize().x;
        dc.SetFont(GetFont().Bold());dc.SetTextForeground(wxColour("#252833"));
        dc.DrawLabel(GetTitle(),wxRect(d(11),0,w-d(96),d(28)),wxALIGN_CENTER_VERTICAL);
    }
    void closeChild() {
        if(childMenu && !childMenu->pinned) childMenu->dismiss();
        childMenu=nullptr;
    }
    void closeChain() {
        if(pinned) return;
        auto parent=parentMenu;
        dismiss();
        if(parent) parent->closeChain();
    }
    void placeAt(wxPoint pos) {
        int n=wxDisplay::GetFromPoint(pos);
        auto bounds=wxDisplay(n==wxNOT_FOUND?0:n).GetClientArea();
        Move(std::max(bounds.x,std::min(pos.x,bounds.GetRight()-GetSize().x+1)),
             std::max(bounds.y,std::min(pos.y,bounds.GetBottom()-GetSize().y+1)));
    }
public:
    PlusFlyout(wxWindow* owner,const wxString& title)
        :wxFrame(wxGetTopLevelParent(owner),wxID_ANY,title,wxDefaultPosition,wxDefaultSize,wxFRAME_TOOL_WINDOW|wxFRAME_NO_TASKBAR|wxBORDER_NONE|wxCLIP_CHILDREN|wxTAB_TRAVERSAL) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);SetFont(Label::Body_12);
        SetName("Orca PLUS "+title);
        pinButton=new wxButton(this,wxID_ANY,"Pin",wxPoint(0,d(4)),wxSize(d(48),d(20)),wxBORDER_NONE|wxBU_EXACTFIT);
        auto roundPin=[this]{
            auto size=pinButton->GetSize();auto r=CreateRoundRectRgn(0,0,size.x+1,size.y+1,d(10),d(10));
            if(r && !::SetWindowRgn((HWND)pinButton->GetHandle(),r,TRUE))DeleteObject(r);
        };
        pinButton->Bind(wxEVT_SIZE,[roundPin](wxSizeEvent& e){roundPin();e.Skip();});roundPin();
        pinButton->SetFont(GetFont());setPinned(false);
        pinButton->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){setPinned(!pinned);});
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent& e){
            if(pinButton->GetParent()!=this || e.GetY()>=d(28)) {e.Skip();return;}
            if(!canPin || fixedAnchor) return;
            if(e.GetX()>=GetClientSize().x-d(58)) {setPinned(!pinned);return;}
            dragOffset=e.GetPosition();dragging=true;CaptureMouse();
        });
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            if(dragging && e.LeftIsDown()) {
                if(!pinned) setPinned(true);detached=true;fx.join(0);placeAt(ClientToScreen(e.GetPosition())-dragOffset);Refresh(false);
            } else e.Skip();
        });
        Bind(wxEVT_LEFT_UP,[this](wxMouseEvent&){dragging=false;if(HasCapture()) ReleaseMouse();});
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){dragging=false;});
        Bind(wxEVT_CLOSE_WINDOW,[this](wxCloseEvent& e){if(e.CanVeto()){e.Veto();dismiss();}else e.Skip();});
        Bind(wxEVT_CHAR_HOOK,[this](wxKeyEvent& e){if(e.GetKeyCode()==WXK_ESCAPE && !pinned) dismiss();else e.Skip();});
        Bind(wxEVT_SIZE,[this](wxSizeEvent& e){e.Skip();if(pinButton->GetParent()==this)pinButton->Move(GetClientSize().x-d(54),d(4));if(IsShown()) shadow();});
        Bind(wxEVT_MOVE,[this](wxMoveEvent& e){e.Skip();if(IsShown()) shadow();});
        Bind(wxEVT_ACTIVATE,[this](wxActivateEvent& e){e.Skip();if(e.GetActive()) shadow();});
        wxEvtHandler::AddFilter(this);
    }
    ~PlusFlyout() override {wxEvtHandler::RemoveFilter(this);}
    void joinButton(wxSize size) {buttonSize=size;if(!detached) fx.join(size.x);}
    bool allowsPin() const {return canPin;}
    void lockAnchor(bool onlyReveal=false){
        fixedAnchor=!onlyReveal;revealOnly=onlyReveal;
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){
            if(closing || !IsShown()){toolsReveal.Stop();return;}
            double t=std::min(1.,double(GetTickCount64()-revealFrom)/125.);
            if(t>=1.){toolsReveal.Stop();restoreShape();return;}
            auto sz=GetClientSize();
            int h=std::max(1,int(sz.y*t*(2.-t)));
            auto mask=::CreateRoundRectRgn(0,0,sz.x+1,h+1,d(10),d(10));
            if(mask && !::SetWindowRgn((HWND)GetHandle(),mask,TRUE))::DeleteObject(mask);
        },toolsReveal.GetId());
    }
    void disablePin() {canPin=false;pinButton->Hide();}
    bool isPinned() const {return pinned;}
    void dismiss() {
        if(closing || !IsShown()) return;
        closing=true;toolsReveal.Stop();
        if(HasCapture()) ReleaseMouse();
        dragging=false;closeChild();
        fx.hide();
        Hide();onDismiss();setPinned(false);detached=false;
        if(persistent()) closing=false;else Destroy();
    }
    void attach(wxWindow* anchor,wxPoint pos,PlusFlyout* parent=nullptr) {
        if(GetTitle()=="Home" || GetTitle()=="Extras" || (parent && !parent->allowsPin())) disablePin();
        if(parent) {parent->closeChild();parentMenu=parent;parent->childMenu=this;}
        anchorOwner=anchor;anchorOffset=anchor->ScreenToClient(pos);
        // Keep this frame above the editor only, including after canvas focus changes.
        auto editor=(HWND)GetParent()->GetHandle();
        auto hwnd=(HWND)GetHandle();
        if(::GetWindow(hwnd,GW_OWNER)!=editor)
            ::SetWindowLongPtrW(hwnd,GWLP_HWNDPARENT,reinterpret_cast<LONG_PTR>(editor));
        placeAt(pos);if(pinButton->GetParent()==this)pinButton->Move(GetClientSize().x-d(54),d(4));if(autoHide()||fixedAnchor) ShowWithoutActivating();else {Show();Raise();} Layout();if(canPin && pinButton->GetParent()==this){pinButton->Show();pinButton->Raise();}shadow();Refresh(false);
        if(fixedAnchor || revealOnly){revealFrom=GetTickCount64();toolsReveal.Start(15);}
    }
    void follow() {
        auto* root=dynamic_cast<wxTopLevelWindow*>(wxGetTopLevelParent(GetParent()));
        if(root && (root->IsIconized()||!root->IsShown())){fx.hide();if(pinned) ::ShowWindow((HWND)GetHandle(),SW_HIDE);else if(IsShown())dismiss();return;}
        if(pinned && !closing && anchorOwner && anchorOwner->IsShownOnScreen()) {
            auto* host=root;
            if(host && host->IsShown() && !host->IsIconized() && !::IsWindowVisible((HWND)GetHandle())) {
                if(!IsShown()) ShowWithoutActivating();
                else ::ShowWindow((HWND)GetHandle(),SW_SHOWNOACTIVATE);
                shadow();
            }
        }
        if(IsShown() && !detached && anchorOwner && anchorOwner->IsShownOnScreen()) {
            auto pos=anchorOwner->ClientToScreen(anchorOffset);
            if(pos!=GetPosition()) placeAt(pos);
        }
    }
};
}
