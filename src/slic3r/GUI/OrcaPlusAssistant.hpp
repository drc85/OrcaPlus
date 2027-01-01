#include <wx/graphics.h>
#include "OrcaPlusTheme.hpp"
#include "Preferences.hpp"
#include "OrcaPlusSounds.hpp"
#include <wx/scrolwin.h>
#include <wx/sound.h>
#include <wx/dcbuffer.h>
#pragma once
#include <wx/textctrl.h>
#include <wx/filedlg.h>
#include <wx/base64.h>
#include <wx/mstream.h>
#include <wx/process.h>
#include <wx/filename.h>
#include <wx/file.h>
#include <wx/wfstream.h>
#include <wx/sstream.h>
#include <nlohmann/json.hpp>
namespace Slic3r::GUI {
inline wxString plusPython(bool needs_tk = false){
    // The portable runtime covers the background helpers. Only Report Bug
    // needs a full local Python distribution with Tcl/Tk.
    auto usable = [needs_tk](const wxString &exe) {
        return wxFileExists(exe) && (!needs_tk || wxFileExists(wxFileName(exe).GetPath() + "/DLLs/_tkinter.pyd"));
    };
    wxString py;
    if(wxGetEnv("ORCA_PLUS_PYTHON",&py) && usable(py))return py;
    wxString home;
    wxGetEnv("USERPROFILE",&home);
    for(auto version:{"313","312","311","314"}){
        py=home+"/AppData/Local/Programs/Python/Python"+version+"/python.exe";
        if(usable(py))return py;
    }
    return {};
}
// One in-memory transcript per PLUS session. Each project keeps its own MCP credentials.
struct PlusConversation {
    struct Line {DWORD mine; wchar_t text[8192];};
    struct State {LONG open,count;Line lines[48];};
    HANDLE mapping=nullptr,guard=nullptr;
    State* state=nullptr;
    LONG seen=0;
    void connect(wxString name){
        if(state||name.empty())return;
        guard=CreateMutexW(nullptr,FALSE,(name+".chat.lock").wc_str());
        mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(State),(name+".chat").wc_str());
        if(mapping && guard)state=(State*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(State));
    }
    bool lock(){if(!state)return false;DWORD r=WaitForSingleObject(guard,50);return r==WAIT_OBJECT_0||r==WAIT_ABANDONED;}
    void unlock(){ReleaseMutex(guard);}
    ~PlusConversation(){if(state)UnmapViewOfFile(state);if(mapping)CloseHandle(mapping);if(guard)CloseHandle(guard);}
};
inline PlusConversation& plusConversation(){static PlusConversation c;return c;}
class PlusAssistant final : public wxPanel {
    HWND selected=nullptr;
    wxStaticText* placeholder=nullptr;
    wxPanel* compose=nullptr;
    void refreshPrompt(){
        if(!placeholder)return;
        placeholder->SetLabel(busy?"Working...":available?"Your message\nhere!":"Open AI Settings");
        placeholder->Show(prompt->IsEmpty() && !prompt->HasFocus());
        if(placeholder->IsShown())placeholder->Raise();
    }
    void syncChat(){
        auto& c=plusConversation();
        if(!c.lock())return;
        std::vector<std::pair<wxString,bool>> lines;
        auto& s=*c.state;
        c.seen=std::max(c.seen,s.count-48);
        while(c.seen<s.count){
            auto& line=s.lines[c.seen++%48];
            lines.emplace_back(wxString(line.text),line.mine!=0);
        }
        c.unlock();
        for(auto& line:lines)message(line.first,line.second);
    }
    void publish(const wxString& text,bool mine=false){
        auto& c=plusConversation();
        if(!c.lock()){message(text,mine);return;}
        auto& s=*c.state;
        for(size_t n=0;n<text.size();n+=8191){
            auto& line=s.lines[s.count++%48];
            line.mine=mine;
            wcsncpy_s(line.text,text.Mid(n,8191).wc_str(),_TRUNCATE);
        }
        c.unlock();syncChat();
    }
    MainFrame* frame;
    wxWindow* logo;
    wxPanel* body=nullptr;
    
    wxButton *sendBtn=nullptr,*attachBtn=nullptr;
    wxTextCtrl *prompt=nullptr;
    wxScrolledWindow* chat=nullptr;
    wxBoxSizer* messages=nullptr;
    bool greeted=false;
    std::vector<wxWindow*> examples;
    void message(const wxString& text,bool mine=false,bool example=false){
        if(mine&&!example){
            for(auto* b:examples){messages->Detach(b);b->Destroy();}
            examples.clear();
        }
        auto* bubble=new wxPanel(chat,wxID_ANY,wxDefaultPosition,wxDefaultSize,wxBORDER_NONE);
        bubble->SetBackgroundStyle(wxBG_STYLE_PAINT);
        auto* measure=new wxStaticText(bubble,wxID_ANY,"");
        measure->Hide();measure->SetFont(Label::Body_14);
        measure->SetLabelText(text);measure->Wrap(FromDIP(164));
        auto wrapped=measure->GetLabelText();
        auto size=measure->GetBestSize();
        bubble->SetMinSize(wxSize(std::max(size.x,FromDIP(60))+FromDIP(20),size.y+FromDIP(example?33:20)));
        bubble->Bind(wxEVT_PAINT,[bubble,wrapped,mine,example](wxPaintEvent&){
            wxAutoBufferedPaintDC dc(bubble);
            auto area=bubble->GetClientRect();
            if(mine){dc.SetBackground(wxBrush(PlusTheme::color(27)));dc.Clear();}
            else dc.GradientFillLinear(area,PlusTheme::color(24),PlusTheme::color(25),wxEAST);
            dc.SetFont(Label::Body_14);dc.SetTextForeground(PlusTheme::color(mine?28:26));
            dc.DrawText(wrapped,bubble->FromDIP(10),bubble->FromDIP(9));
            if(example){
                auto font=Label::Body_12;font.SetPixelSize(wxSize(0,bubble->FromDIP(9)));
                dc.SetFont(font.Bold());dc.DrawText("EXAMPLE",bubble->FromDIP(10),area.height-bubble->FromDIP(17));
            }
        });
        bubble->Bind(wxEVT_SIZE,[bubble](wxSizeEvent& e){
            auto sz=e.GetSize();e.Skip();int r=bubble->FromDIP(18);
            auto mask=CreateRoundRectRgn(0,0,sz.x+1,sz.y+1,r,r);
            if(mask && !::SetWindowRgn((HWND)bubble->GetHandle(),mask,TRUE))::DeleteObject(mask);
        });
        if(example){
            examples.push_back(bubble);
            auto select=[this,text](wxMouseEvent&){
                if(!available || freeMode){
                    wxGetApp().open_preferences(PreferencesTab::General,"mcp_enabled");
                    probe();
                }
                prompt->SetValue(text);prompt->SetInsertionPointEnd();prompt->SetFocus();};
            bubble->Bind(wxEVT_LEFT_UP,select);
            bubble->SetCursor(wxCursor(wxCURSOR_HAND));
        }
        messages->Add(bubble,0,(mine?wxALIGN_RIGHT:wxALIGN_LEFT)|wxALL,FromDIP(5));
        chat->Layout();chat->FitInside();chat->Scroll(0,chat->GetVirtualSize().y);
    }
    wxString imageData;
    bool available=false;
    wxWindow* webEntry=nullptr;
    std::string provider;
    bool freeMode=false;
    void probe(){if(!busy && active)request(R"({"type":"ready"})");}

    wxTimer motion{this},status{this};
    int width=0,fromWidth=0,reserved=0;
    ULONGLONG animationStart=0;
    bool active=false,busy=false,loaded=false;
    wxString root() const {return wxString::FromUTF8(resources_dir())+"/orca_plus/";}
    wxColour framePaper;
    void reserveSpace(int w){
        if(reserved==w)return;
        if(w&&!reserved)framePaper=frame->GetBackgroundColour();
        frame->SetBackgroundColour(w?wxColour(0,0,0):framePaper);
        frame->Refresh(false);
        reserved=w;
        for(auto* item:frame->GetSizer()->GetChildren()){
            if(item->IsSpacer())continue;
            item->SetFlag(w?(item->GetFlag()|wxLEFT):(item->GetFlag()&~wxLEFT));
            item->SetBorder(w);
        }
        frame->Layout();logo->Refresh(false);
    }
    void layout(int w){
        int top=std::max(0,frame->ScreenToClient(logo->ClientToScreen(wxPoint(0,std::max(0,(logo->GetClientSize().y-FromDIP(40))/2)))).y);
        int full=FromDIP(240),height=std::max(1,frame->GetClientSize().y-top);
        width=w;
        if(GetSize()!=wxSize(full,height)){
            SetSize(w-full,top,full,height);
            body->SetSize(0,0,full,height);
            int r=FromDIP(20);
            HRGN mask=CreateRoundRectRgn(0,0,full+1,height+1,r,r);
            HRGN link=CreateRectRgn(full-r,0,full,FromDIP(40));
            CombineRgn(mask,mask,link,RGN_OR);DeleteObject(link);
            if(!SetWindowRgn((HWND)GetHandle(),mask,TRUE))DeleteObject(mask);
        }else Move(w-full,top);
    }
    void context(){if(active)syncChat();}
    void answer(bool ready,const wxString& data) {
        busy=false;
        auto result=nlohmann::json::parse(data.ToStdString(wxConvUTF8),nullptr,false);
        if(!result.is_object() || !result.contains("text") || !result["text"].is_string())
            result={{"ready",false},{"text","Ask Orca unavailable. Check Python and MCP settings."}};
        wxString text=wxString::FromUTF8(result["text"].get<std::string>());
        if(ready) {
            available=result.value("ready",false);
            provider=result.value("provider",std::string());
            freeMode=result.value("free",false);
            compose->Show(!freeMode || available);
            body->Layout();chat->Layout();chat->FitInside();
            if(!examples.empty())chat->Scroll(0,0);
            prompt->SetToolTip(text);
        } else {
            publish(text);
            if(result.value("refresh",false))probe();
            PlusAudio::notify(wxGetApp().app_config,"chat");
        }
        refreshPrompt();
        sendBtn->SetLabel(available?wxString(L"\uE74A"):wxString(L"\uE72C"));sendBtn->Enable();
    }
    void submit() {
        if(busy)return;
        if(!available){if(freeMode)wxLaunchDefaultBrowser("https://gemini.google.com/app");else probe();return;}
        auto text=prompt->GetValue().Trim().Trim(false);
        if(text.empty() && imageData.empty()) return;
        nlohmann::json msg={{"type","chat"},{"text",text.ToStdString(wxConvUTF8)}};
        msg["provider"]=provider;
        if(!imageData.empty()) msg["image"]=imageData.ToStdString();
        publish(text+(imageData.empty()?"":" [image]"),true);
        prompt->Clear();imageData.clear();attachBtn->SetLabel(wxString(L"\uE723"));
        sendBtn->Disable();
        request(wxString::FromUTF8(msg.dump()));
    }
    void attachImage() {
        if(!imageData.empty()){imageData.clear();attachBtn->SetLabel(wxString(L"\uE723"));return;}
        wxFileDialog dlg(this,"Attach image","","","Images|*.jpg;*.jpeg;*.png",wxFD_OPEN|wxFD_FILE_MUST_EXIST);
        if(dlg.ShowModal()!=wxID_OK) return;
        wxImage im;
        if(!im.LoadFile(dlg.GetPath()) || !im.IsOk()) return;
        double scale=std::min(1.0,1200.0/std::max(im.GetWidth(),im.GetHeight()));
        if(scale<1) im.Rescale(std::max(1,int(im.GetWidth()*scale)),std::max(1,int(im.GetHeight()*scale)),wxIMAGE_QUALITY_HIGH);
        wxMemoryOutputStream out;
        im.SetOption(wxIMAGE_OPTION_QUALITY,80);
        if(!im.SaveFile(out,wxBITMAP_TYPE_JPEG) || out.GetSize()>950000) {message("Image too large");return;}
        std::vector<unsigned char> bytes(out.GetSize());
        out.CopyTo(bytes.data(),bytes.size());
        imageData="data:image/jpeg;base64,"+wxBase64Encode(bytes.data(),bytes.size());
        attachBtn->SetLabel(wxString(L"\uE711"));
    }
    class Request final:public wxProcess {
        wxWeakRef<PlusAssistant> host;
        bool ready;
        wxTimer reader{this};
        std::string reply;
        void drain() {
            char buf[4096];
            for(auto* input:{GetInputStream(),GetErrorStream()}) {
                while(input && input->CanRead()) {
                    auto n=input->Read(buf,sizeof buf).LastRead();
                    if(!n) break;
                    if(input==GetInputStream() && reply.size()<512000) reply.append(buf,n);
                }
            }
        }
    public:
        Request(PlusAssistant* owner,bool check):wxProcess(),host(owner),ready(check) {
            Redirect();
            Bind(wxEVT_TIMER,[this](wxTimerEvent&){drain();},reader.GetId());
        }
        void send(const wxString& msg) {
            auto bytes=msg.utf8_str();
            GetOutputStream()->Write(bytes.data(),bytes.length());
            CloseOutput();reader.Start(100);
        }
        void OnTerminate(int,int) override {
            reader.Stop();drain();
            if(host && !host->IsBeingDeleted()) host->answer(ready,wxString::FromUTF8(reply));
            delete this;
        }
    };
    void request(const wxString& msg) {
        if(busy || msg.size()>1400000) return;
        auto obj=nlohmann::json::parse(msg.ToStdString(wxConvUTF8),nullptr,false);
        if(!obj.is_object() || !obj.contains("type")) return;
        bool ready=obj["type"]=="ready";
        if(!ready && obj["type"]!="chat") return;
        wxString py=plusPython(),script=root()+"ask_orca_bridge.py";
        if(!wxFileExists(py) || !wxFileExists(script)) {answer(ready,"{}");return;}
        auto* req=new Request(this,ready);
        busy=true;refreshPrompt();
        const wchar_t* args[]={py.wc_str(),L"-I",script.wc_str(),nullptr};
        if(!wxExecute(args,wxEXEC_ASYNC|wxEXEC_HIDE_CONSOLE,req)) {delete req;answer(ready,"{}");return;}
        obj["plus_profile"]=data_dir();obj["plus_pid"]=GetCurrentProcessId();
        if(selected && selected!=(HWND)frame->GetHandle() && IsWindow(selected)){
            DWORD pid=0;GetWindowThreadProcessId(selected,&pid);
            auto mapping=OpenFileMappingW(FILE_MAP_READ,FALSE,wxString::Format("OrcaPLUS.Profile.%lu",pid).wc_str());
            if(mapping){
                auto* path=(const wchar_t*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,4096*sizeof(wchar_t));
                if(path){
                    if(path[0] && !path[4095]){
                        obj["plus_profile"]=wxString(path).ToStdString(wxConvUTF8);
                        obj["plus_pid"]=pid;
                    }
                    UnmapViewOfFile(path);
                }
                CloseHandle(mapping);
            }
            if(obj["plus_pid"]!=pid){req->send("{}\n");return;}
        }
        req->send(wxString::FromUTF8(obj.dump())+"\n");
    }
    PlusAssistant(MainFrame* owner,wxWindow* logoButton):wxPanel(owner,wxID_ANY,wxDefaultPosition,wxSize(1,1),wxBORDER_NONE|wxCLIP_CHILDREN),frame(owner),logo(logoButton) {
        Hide();SetName("Orca PLUS AI");
        SetBackgroundColour(*wxBLACK);
        body=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(FromDIP(240),FromDIP(500)));
        const wxColour paper("#412D39"),ink("#F8F3F4"),orange("#FF9A80"),dark("#27252C");
        body->SetBackgroundColour(paper);body->SetForegroundColour(ink);
        body->SetBackgroundStyle(wxBG_STYLE_PAINT);
        body->Bind(wxEVT_PAINT,[this](wxPaintEvent&){
            wxAutoBufferedPaintDC dc(body);
            auto r=body->GetClientRect();
            dc.GradientFillLinear(r,wxColour("#FFAB75"),wxColour("#895973"),wxSOUTH);
            
        });
        auto* stack=new wxBoxSizer(wxVERTICAL);body->SetSizer(stack);
        compose=new wxPanel(body,wxID_ANY);compose->SetBackgroundColour(wxColour("#E2DFE1"));
        auto* inputBox=new wxBoxSizer(wxHORIZONTAL);compose->SetSizer(inputBox);
        auto button=[&](const wxString& text,int w) {
            auto* btn=new wxButton(compose,wxID_ANY,text,wxDefaultPosition,wxSize(FromDIP(w),FromDIP(30)),wxBORDER_NONE|wxBU_EXACTFIT);
            btn->SetBackgroundColour(wxColour("#673B49"));btn->SetForegroundColour(ink);btn->SetFont(Label::Body_12);return btn;
        };
        chat=new wxScrolledWindow(body,wxID_ANY,wxDefaultPosition,wxSize(FromDIP(100),FromDIP(80)),wxVSCROLL|wxBORDER_NONE);
        chat->SetScrollRate(0,FromDIP(20));chat->ShowScrollbars(wxSHOW_SB_NEVER,wxSHOW_SB_DEFAULT);
        chat->SetBackgroundColour(wxColour("#27252C"));
        messages=new wxBoxSizer(wxVERTICAL);chat->SetSizer(messages);
        stack->Add(chat,1,wxEXPAND|wxTOP|wxLEFT|wxRIGHT,FromDIP(6));
        stack->AddSpacer(FromDIP(4));
        message("Sign in to Google Gemini for free chat in your browser (talk only).\n\nFor full control of Orca PLUS, set up Codex or Claude in Orca's MCP settings.");
        auto action=[&](const wxString& title,auto handler){
            auto* b=new wxButton(chat,wxID_ANY,title,wxDefaultPosition,FromDIP(wxSize(192,28)),wxBORDER_NONE);
            b->SetBackgroundColour(orange);b->SetForegroundColour(*wxBLACK);
            b->Bind(wxEVT_BUTTON,handler);
            messages->Add(b,0,wxALIGN_CENTER_HORIZONTAL|wxBOTTOM,FromDIP(5));return b;
        };
        webEntry=action("Gemini Login",[](wxCommandEvent&){wxLaunchDefaultBrowser("https://gemini.google.com/app");});
        webEntry->SetToolTip("Open Gemini in your browser. No software control.");
        webEntry->Bind(wxEVT_PAINT,[this](wxPaintEvent&){
            wxPaintDC dc(webEntry);
            dc.SetBackground(wxBrush(wxColour("#27252C")));dc.Clear();
            const auto r=webEntry->GetClientRect();
            const bool hot=webEntry->GetScreenRect().Contains(wxGetMousePosition());
            dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour(hot?"#4A4D62":"#383A4A")));
            dc.DrawRoundedRectangle(r,FromDIP(12));
            dc.SetTextForeground(*wxWHITE);dc.SetFont(Label::Body_12.Bold());
            const wxString title="Gemini Login";
            const int gap=FromDIP(28);
            dc.DrawLabel(title,wxRect(gap,0,r.width-gap,r.height),wxALIGN_CENTER);
            if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::Create(dc))){
                double x=(r.width-dc.GetTextExtent(title).x-gap)*.5+FromDIP(10),y=r.height*.5,h=FromDIP(10);
                auto path=gc->CreatePath();path.MoveToPoint(x,y-h);
                path.AddQuadCurveToPoint(x+h*.12,y-h*.12,x+h,y);
                path.AddQuadCurveToPoint(x+h*.12,y+h*.12,x,y+h);
                path.AddQuadCurveToPoint(x-h*.12,y+h*.12,x-h,y);
                path.AddQuadCurveToPoint(x-h*.12,y-h*.12,x,y-h);
                gc->SetBrush(gc->CreateLinearGradientBrush(x-h,y+h,x+h,y-h,wxColour("#54CAFF"),wxColour("#C89BFF")));
                gc->FillPath(path);
            }
        });
        action("Open MCP Settings",[this](wxCommandEvent&){
            wxGetApp().open_preferences(PreferencesTab::General,"mcp_enabled");probe();
        });
        for(wxString text:{"Optimize print settings","Analyze selected model","Make a 30 x 30 x 50 mm cube and cut a 10 mm diameter hole through the center from the side."}){
            message(text,true,true);
        }
        chat->FitInside();chat->Scroll(0,0);
        prompt=new wxTextCtrl(compose,wxID_ANY,"",wxDefaultPosition,wxSize(FromDIP(100),FromDIP(44)),wxTE_MULTILINE|wxBORDER_NONE);prompt->SetFont(Label::Body_14);
        prompt->SetBackgroundColour(wxColour("#E2DFE1"));prompt->SetForegroundColour(wxColour("#26242A"));prompt->SetMaxLength(1600);
        prompt->Bind(wxEVT_CHAR_HOOK,[this](wxKeyEvent& e){if((e.GetKeyCode()==WXK_RETURN||e.GetKeyCode()==WXK_NUMPAD_ENTER) && !e.ShiftDown()) submit();else e.Skip();});
        attachBtn=button(wxString(L"\uE723"),42);sendBtn=button(wxString(L"\uE74A"),46);
        attachBtn->SetToolTip("Attach or remove image");sendBtn->SetToolTip("Send (Enter)");
        for(auto* b:{attachBtn,sendBtn}){
            wxFont glyph=GetFont();glyph.SetFaceName("Segoe MDL2 Assets");
            glyph.SetWeight(wxFONTWEIGHT_BOLD);glyph.SetPixelSize(wxSize(0,FromDIP(b==sendBtn?26:21)));b->SetFont(glyph);
        }
        sendBtn->SetBackgroundColour(orange);sendBtn->SetForegroundColour(*wxBLACK);sendBtn->Disable();
        attachBtn->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){attachImage();});
        sendBtn->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){submit();});
        for(auto* b:{attachBtn,sendBtn}){
            b->Bind(wxEVT_PAINT,[this,b](wxPaintEvent&){
                wxPaintDC dc(b);bool send=b==sendBtn;
                auto sz=b->GetClientSize();
                dc.SetBackground(wxBrush(wxColour(send?"#FFA27C":"#51404B")));dc.Clear();
                std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));if(!gc)return;
                gc->Translate(sz.x*.5,sz.y*.5);double scale=FromDIP(24)/24.;gc->Scale(scale,scale);
                gc->SetPen(wxPen(*wxBLACK,3));auto path=gc->CreatePath();
                if(send){
                    path.MoveToPoint(-13,0);path.AddLineToPoint(0,-14);path.AddLineToPoint(13,0);
                    path.AddLineToPoint(6,0);path.AddLineToPoint(6,13);path.AddLineToPoint(-6,13);
                    path.AddLineToPoint(-6,0);path.CloseSubpath();
                    gc->SetBrush(*wxBLACK_BRUSH);gc->FillPath(path);
                    return;
                }else if(!imageData.empty()){
                    path.MoveToPoint(-6,-6);path.AddLineToPoint(6,6);path.MoveToPoint(-6,6);path.AddLineToPoint(6,-6);
                }else{
                    gc->SetPen(wxPen(*wxWHITE,2));gc->Scale(.77,.77);
                    path.MoveToPoint(9,-1);path.AddLineToPoint(-1,9);
                    path.AddCurveToPoint(-8,16,-16,6,-9,-1);path.AddLineToPoint(1,-11);
                    path.AddCurveToPoint(6,-16,13,-9,8,-4);path.AddLineToPoint(-3,7);
                    path.AddCurveToPoint(-6,10,-10,6,-7,3);path.AddLineToPoint(3,-7);
                }
                gc->StrokePath(path);
            });
        }
        inputBox->Add(attachBtn,0,wxEXPAND);
        inputBox->Add(prompt,1,wxEXPAND|wxALL,FromDIP(5));
        inputBox->Add(sendBtn,0,wxEXPAND);
        stack->Add(compose,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,FromDIP(6));
        placeholder=new wxStaticText(compose,wxID_ANY,"",FromDIP(wxPoint(40,6)),FromDIP(wxSize(139,53)),wxST_NO_AUTORESIZE);
        placeholder->SetFont(Label::Body_14);
        compose->Bind(wxEVT_SIZE,[this](wxSizeEvent& e){
            e.Skip();compose->Layout();
            auto r=prompt->GetRect();r.Deflate(1,1);
            if(r.width>0&&r.height>0)placeholder->SetSize(r);
        });
        placeholder->SetBackgroundColour(wxColour("#E2DFE1"));placeholder->SetForegroundColour(wxColour("#565059"));
        placeholder->Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent&){prompt->SetFocus();});
        prompt->Bind(wxEVT_SET_FOCUS,[this](wxFocusEvent& e){placeholder->Hide();e.Skip();});
        prompt->Bind(wxEVT_KILL_FOCUS,[this](wxFocusEvent& e){e.Skip();CallAfter([this]{refreshPrompt();});});
        prompt->Bind(wxEVT_TEXT,[this](wxCommandEvent& e){refreshPrompt();::ShowScrollBar((HWND)prompt->GetHandle(),SB_VERT,prompt->GetNumberOfLines()*prompt->GetCharHeight()>prompt->GetClientSize().y);e.Skip();});
        ::ShowScrollBar((HWND)prompt->GetHandle(),SB_VERT,FALSE);
        refreshPrompt();
        for(wxWindow* parent:{static_cast<wxWindow*>(body),static_cast<wxWindow*>(chat)})for(auto* child:parent->GetChildren()){
            child->Bind(wxEVT_SIZE,[child](wxSizeEvent& e){
                e.Skip();auto size=e.GetSize();if(size.x<8 || size.y<8)return;
                int radius=child->FromDIP(12);auto shape=CreateRoundRectRgn(0,0,size.x+1,size.y+1,radius,radius);
                if(shape && !::SetWindowRgn((HWND)child->GetHandle(),shape,TRUE))::DeleteObject(shape);
            });
        }
        loaded=true;
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){
            int goal=active?FromDIP(240):0;
            double t=std::min(1.,double(GetTickCount64()-animationStart)/195.);
            double eased=t*t*(3.-2.*t);
            layout(int(std::lround(fromWidth+(goal-fromWidth)*eased)));
            if(t>=1.){
                motion.Stop();
                if(!active)Hide();
                else probe();
            }
        },motion.GetId());
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){context();},status.GetId());
        frame->Bind(wxEVT_SIZE,&PlusAssistant::resize,this);
    }
    void resize(wxSizeEvent& e) {e.Skip();if(active && !motion.IsRunning()) layout(FromDIP(240));}
    static PlusAssistant* findPanel(wxWindow* owner) {
        for(auto* child:owner->GetChildren()) if(auto* panel=dynamic_cast<PlusAssistant*>(child)) return panel;
        return nullptr;
    }
public:
    static bool opened(wxWindow* owner) {auto* p=findPanel(owner);return p && p->active;}
    static void follow(MainFrame* owner,wxWindow* logo,HWND target,bool pane){
        auto& c=plusConversation();if(!c.state||!logo)return;
        bool wanted=!pane && c.state->open!=0;
        if(wanted!=opened(owner))toggle(owner,logo,false);
        if(auto* p=findPanel(owner);p && wanted){
            if(p->selected!=target){p->selected=target;p->available=false;if(!p->busy)p->request("{\"type\":\"ready\"}");}
            p->syncChat();
        }
    }
    static void toggle(MainFrame* owner,wxWindow* logo,bool share=true) {
        auto* p=findPanel(owner);
        if(!p) p=new PlusAssistant(owner,logo);

        p->active=!p->active;
        if(share)if(auto* s=plusConversation().state)InterlockedExchange(&s->open,p->active?1:0);
        p->motion.Stop();
        p->fromWidth=p->width;
        p->layout(p->width);
        p->reserveSpace(p->active?p->FromDIP(240):0);
        if(p->active){p->Show();p->Raise();p->status.Start(800);p->context();}
        else p->status.Stop();
        p->animationStart=GetTickCount64();
        p->motion.Start(16);logo->Refresh(false);
    }
};
}
