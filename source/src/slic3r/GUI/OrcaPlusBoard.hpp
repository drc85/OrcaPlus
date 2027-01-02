#pragma once
#include "PlusU1Preview.hpp"
namespace Slic3r::GUI {
struct PlusFeed{
    HWND window=nullptr;
    wxString label,job;
    int percent=-1,minutes=-1;
    wxBitmap image;
};
// Three movable seams form a binary partition. Each branch can change axis.
class PlusBoard final:public wxPanel {
    std::vector<PlusFeed> feeds;
    wxRect boxes[4],edges[3];
    bool vertical[3]={true,false,false};
    double ratios[3]={.5,.5,.5};
    wxRect parents[3];
    int drag=-1,moving=-1;
    wxTimer timer{this};
    std::vector<HWND> order;
    void partition(wxRect area,int first,int count,int branch){
        if(count==1){boxes[first]=area;return;}
        parents[branch]=area;
        int gap=FromDIP(8);
        bool v=vertical[branch];
        int length=v?area.width:area.height;
        int a=std::max(1,int((length-gap)*ratios[branch]));
        wxRect left=area,right=area,seam=area;
        if(v){left.width=a;right.x+=a+gap;right.width-=a+gap;seam.x+=a;seam.width=gap;}
        else{left.height=a;right.y+=a+gap;right.height-=a+gap;seam.y+=a;seam.height=gap;}
        edges[branch]=seam;
        int mid=count/2;
        partition(left,first,mid,1);partition(right,first+mid,count-mid,2);
    }
    void layout(){
        for(auto& e:edges)e=wxRect();
        if(!feeds.empty())partition(GetClientRect(),0,int(feeds.size()),0);
        Refresh(false);
    }
    int seam(wxPoint p)const{for(int j=0;j<3;j++)if(edges[j].Contains(p))return j;return -1;}
    int tile(wxPoint p)const{for(int j=0;j<int(feeds.size());j++)if(boxes[j].Contains(p))return j;return -1;}
    void paint(wxPaintEvent&){
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(wxColour("#F58D72")));dc.Clear();
        dc.SetPen(*wxTRANSPARENT_PEN);
        for(int i=0;i<int(feeds.size());++i){
            auto& f=feeds[i];auto r=boxes[i];if(r.width<10 || r.height<10)continue;
            wxDCClipper clip(dc,r);
            dc.SetBrush(wxBrush(wxColour("#17171B")));dc.DrawRectangle(r);
            dc.SetTextForeground(wxColour("#B1B1BB"));dc.SetFont(plusBodyFont());
            if(f.image.IsOk())dc.DrawBitmap(f.image,r.x+(r.width-f.image.GetWidth())/2,r.y+(r.height-f.image.GetHeight())/2,true);
            else dc.DrawLabel("No signal",r,wxALIGN_CENTER);
            wxRect badge(r.x+FromDIP(10),r.y+FromDIP(10),std::min(r.width-FromDIP(20),FromDIP(252)),FromDIP(64));
            if(badge.width<FromDIP(40))continue;
            dc.SetBrush(wxBrush(wxColour("#292930")));dc.DrawRoundedRectangle(badge,FromDIP(8));
            badge.Deflate(FromDIP(9),FromDIP(5));dc.SetTextForeground(*wxWHITE);
            dc.DrawText(wxControl::Ellipsize(f.label,dc,wxELLIPSIZE_END,badge.width),badge.x,badge.y);
            wxString detail=f.percent<0?wxString("Idle"):wxString::Format("%d%%",f.percent);
            if(f.percent>=0 && f.minutes>=0)detail+=wxString::Format("   %dh %02dm",f.minutes/60,f.minutes%60);
            if(!f.job.empty())detail+="   "+f.job;
            dc.SetTextForeground(wxColour("#FFC199"));
            dc.DrawText(wxControl::Ellipsize(detail,dc,wxELLIPSIZE_END,badge.width),badge.x,badge.y+FromDIP(22));
            if(f.percent>=0){
                dc.SetBrush(wxBrush(wxColour("#44444B")));dc.DrawRectangle(badge.x,badge.GetBottom()-FromDIP(4),badge.width,FromDIP(4));
                dc.SetBrush(wxBrush(wxColour("#4EC988")));dc.DrawRectangle(badge.x,badge.GetBottom()-FromDIP(4),badge.width*f.percent/100,FromDIP(4));
            }
        }
    }
public:
    std::function<std::vector<PlusFeed>()> collect;
    void update(){
        if(!IsShownOnScreen() || !collect)return;
        auto next=collect();if(next.size()>4)next.resize(4);
        std::stable_sort(next.begin(),next.end(),[this](auto& a,auto& b){
            return std::find(order.begin(),order.end(),a.window)<std::find(order.begin(),order.end(),b.window);
        });
        feeds=std::move(next);layout();
        for(size_t i=0;i<feeds.size();++i)if(boxes[i].width>1 && boxes[i].height>1)
            feeds[i].image=PlusU1Preview::frame(feeds[i].window,boxes[i].width,boxes[i].height);
    }
    explicit PlusBoard(wxWindow* parent):wxPanel(parent,wxID_ANY){
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT,&PlusBoard::paint,this);
        Bind(wxEVT_SIZE,[this](wxSizeEvent& e){layout();e.Skip();});
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){update();},timer.GetId());timer.Start(1350);
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent& e){drag=seam(e.GetPosition());moving=tile(e.GetPosition());CaptureMouse();});
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){drag=moving=-1;});
        Bind(wxEVT_LEFT_UP,[this](wxMouseEvent& e){
            int j=tile(e.GetPosition());
            if(j>=0 && moving>=0 && moving<int(feeds.size()) && j!=moving){
                std::swap(feeds[j],feeds[moving]);order.clear();for(auto& f:feeds)order.push_back(f.window);
            }
            if(HasCapture())ReleaseMouse();drag=moving=-1;update();
        });
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            auto p=e.GetPosition();int j=seam(p);
            SetCursor(wxCursor(j<0?wxCURSOR_ARROW:vertical[j]?wxCURSOR_SIZEWE:wxCURSOR_SIZENS));
            if(drag<0)return;
            auto r=parents[drag];
            ratios[drag]=std::clamp(vertical[drag]?double(p.x-r.x)/std::max(1,r.width):double(p.y-r.y)/std::max(1,r.height),.14,.86);layout();
        });
        Bind(wxEVT_RIGHT_UP,[this](wxMouseEvent& e){
            int j=seam(e.GetPosition());if(j<0)return;
            wxMenu menu;menu.Append(901,"Horizontal");menu.Append(902,"Vertical");
            int choice=GetPopupMenuSelectionFromUser(menu);
            if(choice>0){vertical[j]=choice==902;layout();update();}
        });
    }
};
}
