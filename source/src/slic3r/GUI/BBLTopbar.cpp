#include "slic3r/plugin/host/PluginPages.hpp"
#include "BBLTopbar.hpp"
#include "wx/artprov.h"
#include "wx/aui/framemanager.h"
#include "wx/display.h"
#include <wx/bmpbndl.h>
#include <wx/gdicmn.h>
#include <wx/event.h>
#include <wx/dcbuffer.h>
#include <wx/dc.h>
#include <wx/aui/auibar.h>
#include "slic3r/GUI/Widgets/StateColor.hpp"
#include <wx/settings.h>
#include "slic3r/GUI/Widgets/Label.hpp"
#include <wx/image.h>
#include <wx/string.h>
#include <cstddef>
#include <wx/utils.h>
#include <wx/window.h>
#include "I18N.hpp"
#include "GUI_App.hpp"
#include "GUI.hpp"
#ifdef __WXGTK__
#include "LinuxDisplayBackend.hpp"
#endif
#include "wxExtensions.hpp"
#include "Plater.hpp"
#include "MainFrame.hpp"
#include "SyntheticInput.hpp"
#ifdef SLIC3R_CAD
#include "CAD/DesignPanel.hpp"
#endif
#include "WebViewDialog.hpp"
#include "PartPlate.hpp"

#include <boost/log/trivial.hpp>
#include "libslic3r/AppConfig.hpp"

#ifdef __WXGTK__
#include <gtk/gtk.h>
#endif

#define TOPBAR_ICON_SIZE  18
#define TOPBAR_TITLE_WIDTH  300

using namespace Slic3r;
using namespace Slic3r::GUI;

enum CUSTOM_ID
{
    ID_TOP_MENU_TOOL = 3100,
    ID_LOGO,
    ID_TOP_FILE_MENU,
    ID_TOP_DROPDOWN_MENU,
    ID_TITLE,
    ID_MODEL_STORE,
    ID_CALIB,
    ID_REPORT_BUG,
    ID_TOOL_BAR = 3200,
    ID_AMS_NOTEBOOK,
};

CenteredTitle::CenteredTitle(wxWindow* parent)
    : wxControl()
{
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Create(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);
    Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
        wxBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(StateColor::darkModeColorFor(wxColour("#3B4446"))));
        dc.Clear();

        dc.SetTextForeground(*wxWHITE);

        wxFontMetrics fm = dc.GetFontMetrics();
        int textHeight = fm.ascent + fm.descent;

        wxRect   rect       = GetClientRect();
        wxString ellipsized = wxControl::Ellipsize(m_title, dc, wxELLIPSIZE_END, wxMax(0, rect.GetWidth() - FromDIP(8)));

        int y = rect.y + (rect.height - textHeight) / 2 + 1;
        int x = rect.x + ((ellipsized != m_title)                      // is ellipsized
            ? FromDIP(4)                                               // align to left when clipped
            : (rect.width - dc.GetTextExtent(m_title).GetWidth()) / 2); // centered when has available space

        dc.DrawText(ellipsized, x, y);
    });

    // repaint for Ellipsize
    Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {
        Refresh();
        e.Skip();
    });

    auto forwardMouseEvent = [this](wxMouseEvent& e) {
        if (e.LeftDown() && e.GetClickCount() > 1) return; // prevent duplicate event
        e.SetPosition(GetParent()->ScreenToClient(ClientToScreen(e.GetPosition())));
        GetParent()->GetEventHandler()->ProcessEvent(e);
    };

    Bind(wxEVT_LEFT_DOWN,   forwardMouseEvent);
    Bind(wxEVT_LEFT_DCLICK, forwardMouseEvent);
}

void CenteredTitle::SetTitle(const wxString& title) {
    m_title = title;
    Refresh();
}

// required for proper height
wxSize CenteredTitle::DoGetBestSize() const
{
    return wxSize(10, FromDIP(50));
}


#ifdef __WXMSW__
#include "OrcaPlusAssistant.hpp"
namespace ImGui { extern float PlusWheelStep; }
#include "OrcaPlusTabs.hpp"
namespace Slic3r::GUI {
bool showPlusObjectMenu(wxWindow& host,wxMenu& menu,const wxPoint& pos)
{
    return PlusDropdown::showObjectMenu(host,menu,pos);
}
}
#endif

class BBLTopbarArt : public wxAuiDefaultToolBarArt
{
public:
    wxSize GetToolSize(wxReadOnlyDC&, wxWindow* wnd, const wxAuiToolBarItem&) override {
        return wnd->FromDIP(wxSize(40, 40));
    }
    virtual void DrawBackground(wxDC& dc, wxWindow* wnd, const wxRect& rect) wxOVERRIDE;
    virtual void DrawButton(wxDC& dc, wxWindow* wnd, const wxAuiToolBarItem& item, const wxRect& rect) wxOVERRIDE;
};

void BBLTopbarArt::DrawBackground(wxDC& dc, wxWindow* wnd, const wxRect& rect)
{
    dc.SetPen(*wxTRANSPARENT_PEN);
#ifdef __WXMSW__
    dc.SetBrush(wxBrush(Slic3r::GUI::PlusTheme::color(8)));
#else
    dc.SetBrush(wxBrush(wxColour("#000000")));
#endif
    dc.DrawRectangle(rect);
}

void BBLTopbarArt::DrawButton(wxDC& dc, wxWindow* wnd, const wxAuiToolBarItem& item, const wxRect& rect)
{
    int textWidth = 0, textHeight = 0;
    wxFontMetrics fm;

    if (m_flags & wxAUI_TB_TEXT)
    {
        dc.SetFont(m_font);
        fm = dc.GetFontMetrics();
        textHeight = fm.ascent + fm.descent;
        dc.GetTextExtent(item.GetLabel(), &textWidth, nullptr);
    }

    int bmpX = 0, bmpY = 0;
    int textX = 0, textY = 0;

    // ORCA resolves the toolbar item bitmap using the actual window DPI context used for painting.
    // GetBitmap() / GetDisabledBitmap() was using internal window pointer (m_window), not the paint-time wnd
    // m_window was created before final DPI context was known so items not scales properly
    const wxBitmap bmp = item.GetCurrentBitmapFor(wnd);

    const wxSize bmpSize = bmp.IsOk() ? bmp.GetScaledSize() : wxSize(0, 0);

    if (m_textOrientation == wxAUI_TBTOOL_TEXT_BOTTOM)
    {
        bmpX = rect.x +
            (rect.width / 2) -
            (bmpSize.x / 2);

        bmpY = rect.y +
            ((rect.height - textHeight) / 2) -
            (bmpSize.y / 2);

        textX = rect.x + (rect.width / 2) - (textWidth / 2) + 1;
        textY = rect.y + rect.height - textHeight - 1;
    }
    else if (m_textOrientation == wxAUI_TBTOOL_TEXT_RIGHT)
    {
        bmpX = rect.x + wnd->FromDIP(3);

        bmpY = rect.y +
            (rect.height / 2) -
            (bmpSize.y / 2);

        textX = bmpX + wnd->FromDIP(3) + bmpSize.x;
        textY = bmpY + bmpSize.y / 2 - textHeight / 2 - fm.externalLeading + 1;
    }


    const int id=item.GetId();
    const int state=item.GetState();
    const bool hot=!(state & wxAUI_BUTTON_STATE_DISABLED) &&
        ((state & (wxAUI_BUTTON_STATE_HOVER | wxAUI_BUTTON_STATE_PRESSED | wxAUI_BUTTON_STATE_CHECKED)) || item.IsSticky());
    wxColour bg(hot?"#50505A":"#38383D");
    if (hot && id==wxID_CLOSE_FRAME) bg=wxColour(state & wxAUI_BUTTON_STATE_PRESSED?"#BB2434":"#E63B49");
    if (hot && id==ID_REPORT_BUG) bg=wxColour(state & wxAUI_BUTTON_STATE_PRESSED?"#1555A8":"#1972CF");
#ifdef __WXMSW__
    if (id==ID_TOP_FILE_MENU && PlusAssistant::opened(wnd->GetParent())) bg=wxColour("#FF9B42");
#endif
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(bg));
    if(id==ID_TOP_FILE_MENU && PlusAssistant::opened(wnd->GetParent())){
        auto link=rect;link.x=0;link.width=rect.GetRight()+1;
        const int radius=wnd->FromDIP(5);
        for(int y=0;y<link.height;++y){
            int edge=std::min(y,link.height-1-y);
            int inset=edge<radius?radius-int(std::sqrt(double(radius*radius-(radius-edge)*(radius-edge)))):0;
            dc.GradientFillLinear(wxRect(0,link.y+y,link.width-inset,1),wxColour("#FFAB75"),wxColour("#FF8A8D"),wxEAST);
        }
    }else dc.DrawRoundedRectangle(rect,wnd->FromDIP(5));
#ifdef __WXMSW__
    if (id == ID_REPORT_BUG) {
        const wxColour ink = hot ? *wxWHITE : wxColour("#76C6FF");
        if (auto gc = std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))) {
            gc->Translate(rect.x + rect.width * 0.5, rect.y + rect.height * 0.5);
            const double scale = wnd->FromDIP(20) / 20.0;
            gc->Scale(scale, scale);
            gc->SetPen(wxPen(ink, 2));
            gc->SetBrush(wxBrush(bg));
            for (int side : {-1, 1}) {
                gc->StrokeLine(2 * side, -5, 4 * side, -8);
                gc->StrokeLine(4 * side, -1, 7 * side, -4);
                gc->StrokeLine(5 * side,  2, 8 * side,  2);
                gc->StrokeLine(4 * side,  5, 7 * side,  8);
            }
            gc->DrawEllipse(-3, -6, 6, 6);
            gc->DrawRoundedRectangle(-5, -2, 10, 10, 4);
            gc->StrokeLine(0, 3, 0, 7);
        }
        return;
    }
#endif
    if(id==wxID_CLOSE_FRAME || id==wxID_MAXIMIZE_FRAME || id==wxID_ICONIZE_FRAME){
        int x=rect.x+rect.width/2,y=rect.y+rect.height/2,d=wnd->FromDIP(6);
        if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
            gc->SetPen(wxPen(*wxWHITE,wnd->FromDIP(2)));
            if(id==wxID_CLOSE_FRAME){gc->StrokeLine(x-d,y-d,x+d,y+d);gc->StrokeLine(x-d,y+d,x+d,y-d);}
            else if(id==wxID_ICONIZE_FRAME)gc->StrokeLine(x-d,y,x+d,y);
            else{
                gc->SetBrush(wxBrush(bg));
                if(dynamic_cast<wxTopLevelWindow*>(wxGetTopLevelParent(wnd)) && static_cast<wxTopLevelWindow*>(wxGetTopLevelParent(wnd))->IsMaximized()){
                    gc->DrawRoundedRectangle(x-d+3,y-d,2*d-3,2*d-3,1);
                    gc->DrawRoundedRectangle(x-d,y-d+3,2*d-3,2*d-3,1);
                }else gc->DrawRoundedRectangle(x-d,y-d,2*d,2*d,1);
            }
        }
    }else if(bmp.IsOk()){
        auto image=bmp;
        if(id==ID_TOP_FILE_MENU){
            const bool active=PlusAssistant::opened(wnd->GetParent());
            auto pixels=bmp.ConvertToImage();
            if(pixels.IsOk()){
                auto* rgb=pixels.GetData();
                for(int n=0;n<pixels.GetWidth()*pixels.GetHeight();++n){
                    auto* p=rgb+3*n;
                    if(p[0]<65)continue;
                    if(active){
                        p[0]=16;p[1]=17;p[2]=21;
                    }
                }
                const int side=std::min(bmpSize.x,bmpSize.y);
                if(side>0){
                    pixels.Rescale(side,side,wxIMAGE_QUALITY_HIGH);
                    dc.DrawBitmap(wxBitmap(pixels),rect.x+(rect.width-side)/2,rect.y+(rect.height-side)/2,true);
                }
            }
        }else dc.DrawBitmap(image,rect.x+(rect.width-bmpSize.x)/2,rect.y+(rect.height-bmpSize.y)/2,true);
    }

    // set the item's text color based on if it is disabled
#ifdef __WINDOWS__
    dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT));
#else
    dc.SetTextForeground(*wxWHITE);
#endif
    if (item.GetState() & wxAUI_BUTTON_STATE_DISABLED)
    {
        dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
    }

    if ((m_flags & wxAUI_TB_TEXT) && !item.GetLabel().empty())
    {
        dc.DrawText(item.GetLabel(), textX, textY);
    }
}

BBLTopbar::BBLTopbar(wxFrame* parent) 
    : wxAuiToolBar(parent, ID_TOOL_BAR, wxDefaultPosition, wxDefaultSize, wxAUI_TB_TEXT | wxAUI_TB_HORZ_TEXT)
{ 
    Init(parent);
}

BBLTopbar::BBLTopbar(wxWindow* pwin, wxFrame* parent)
    : wxAuiToolBar(pwin, ID_TOOL_BAR, wxDefaultPosition, wxDefaultSize, wxAUI_TB_TEXT | wxAUI_TB_HORZ_TEXT) 
{ 
    Init(parent);
}

void BBLTopbar::Init(wxFrame* parent) 
{
    auto* art = new BBLTopbarArt();
    art->SetFont(Label::Body_12);
    SetArtProvider(art);
    SetMargins(0,FromDIP(6),0,0);
    SetToolBorderPadding(0);
    SetToolPacking(0);
    m_frame = parent;
    wxInitAllImageHandlers();

    bool window_btns_on_left = false;

#ifdef __linux__
    window_btns_on_left = wxGetApp().app_config->get("window_buttons_on_left")  == "true";

    if(window_btns_on_left){
        wxBitmap close_bitmap = create_scaled_bitmap("topbar_close", nullptr, TOPBAR_ICON_SIZE);
        wxAuiToolBarItem* close_btn = this->AddTool(wxID_CLOSE_FRAME, "", close_bitmap);

        this->AddSpacer(FromDIP(5));

        maximize_bitmap = create_scaled_bitmap("topbar_max", nullptr, TOPBAR_ICON_SIZE);
        window_bitmap = create_scaled_bitmap("topbar_win", nullptr, TOPBAR_ICON_SIZE);
        if (m_frame->IsMaximized()) {
            maximize_btn = this->AddTool(wxID_MAXIMIZE_FRAME, "", window_bitmap);
        }
        else {
            maximize_btn = this->AddTool(wxID_MAXIMIZE_FRAME, "", maximize_bitmap);
        }

        this->AddSpacer(FromDIP(5));

        wxBitmap iconize_bitmap = create_scaled_bitmap("topbar_min", nullptr, TOPBAR_ICON_SIZE);
        wxAuiToolBarItem* iconize_btn = this->AddTool(wxID_ICONIZE_FRAME, "", iconize_bitmap);

        this->AddSpacer(15);
    }
#endif

    if(!window_btns_on_left)
        this->AddSpacer(5);

    /*wxBitmap logo_bitmap = create_scaled_bitmap("topbar_logo", nullptr, TOPBAR_ICON_SIZE);
    wxAuiToolBarItem* logo_item = this->AddTool(ID_LOGO, "", logo_bitmap);
    logo_item->SetHoverBitmap(logo_bitmap);
    logo_item->SetActive(false);*/

    wxBitmap file_bitmap = create_scaled_bitmap("orca_plus_mark", this, 30);
    m_file_menu_item = this->AddTool(ID_TOP_FILE_MENU, "", file_bitmap, "Orca PLUS AI\nOpen or close the printing assistant.", wxITEM_NORMAL);

    this->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT));

    this->AddSpacer(FromDIP(5));

    m_dropdown_menu_item=nullptr;
    m_undo_item = m_redo_item = nullptr;

    wxBitmap calib_bitmap          = create_scaled_bitmap("calib_sf", nullptr, TOPBAR_ICON_SIZE);
    wxBitmap calib_bitmap_inactive = create_scaled_bitmap("calib_sf_inactive", nullptr, TOPBAR_ICON_SIZE);
    m_calib_item                   = this->AddTool(ID_CALIB, "", calib_bitmap, _L("Calibration"));
    m_calib_item->SetDisabledBitmap(calib_bitmap_inactive);

    // Calibration is hidden in the PLUS header.
#ifdef __WXMSW__
    if (auto* main = dynamic_cast<MainFrame*>(parent); main && wxGetApp().is_editor())
        m_title_ctrl = new PlusTabs(this, main);
    else
#endif
        m_title_ctrl = new CenteredTitle(this);
    m_title_ctrl->SetFont(Label::Body_12);
    wxAuiToolBarItem* title_item = this->AddControl(m_title_ctrl, "");
    title_item->SetProportion(1); 

    this->AddSpacer(FromDIP(7));
    //this->AddStretchSpacer(1);

    //this->EnableTool(m_publish_item->GetId(), false);
    //this->AddSpacer(FromDIP(5));

    /*wxBitmap model_store_bitmap = create_scaled_bitmap("topbar_store", nullptr, TOPBAR_ICON_SIZE);
    m_model_store_item = this->AddTool(ID_MODEL_STORE, "", model_store_bitmap);
    this->AddSpacer(12);
    */

    //this->AddSeparator();
    //this->AddSpacer(FromDIP(5));

#ifdef __WXMSW__
    // Keep this outside the flexible tab strip, alongside the window buttons.
    if (wxGetApp().is_editor()) {
        AddTool(ID_REPORT_BUG, _L("Report Bug"), wxBitmapBundle(), _L("Report Bug"));
        AddSpacer(FromDIP(5));
        Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, [this](wxAuiToolBarEvent&) {
            CallAfter([] { wxGetApp().troubleshoot(); });
        }, ID_REPORT_BUG);
    }
#endif
    if(!window_btns_on_left){
    wxBitmap iconize_bitmap = create_scaled_bitmap("topbar_min", nullptr, TOPBAR_ICON_SIZE);
    wxAuiToolBarItem* iconize_btn = this->AddTool(wxID_ICONIZE_FRAME, "", iconize_bitmap);

    this->AddSpacer(FromDIP(5));

    maximize_bitmap = create_scaled_bitmap("topbar_max", nullptr, TOPBAR_ICON_SIZE);
    window_bitmap = create_scaled_bitmap("topbar_win", nullptr, TOPBAR_ICON_SIZE);
    if (m_frame->IsMaximized()) {
        maximize_btn = this->AddTool(wxID_MAXIMIZE_FRAME, "", window_bitmap);
    }
    else {
        maximize_btn = this->AddTool(wxID_MAXIMIZE_FRAME, "", maximize_bitmap);
    }

    this->AddSpacer(FromDIP(5));

    wxBitmap close_bitmap = create_scaled_bitmap("topbar_close", nullptr, TOPBAR_ICON_SIZE);
    wxAuiToolBarItem* close_btn = this->AddTool(wxID_CLOSE_FRAME, "", close_bitmap);
    }

    Realize();
    if(m_calib_item) ShowCalibrationButton(false);
    // m_toolbar_h = this->GetSize().GetHeight();
    m_toolbar_h = FromDIP(50);
    SetMinSize(wxSize(-1,m_toolbar_h));

    int client_w = parent->GetClientSize().GetWidth();
    this->SetSize(client_w, m_toolbar_h);

    this->Bind(wxEVT_MOTION, &BBLTopbar::OnMouseMotion, this);
    this->Bind(wxEVT_MOUSE_CAPTURE_LOST, &BBLTopbar::OnMouseCaptureLost, this);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnFileToolItem, this, ID_TOP_FILE_MENU);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnDropdownToolItem, this, ID_TOP_DROPDOWN_MENU);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnCalibToolItem, this, ID_CALIB);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnIconize, this, wxID_ICONIZE_FRAME);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnFullScreen, this, wxID_MAXIMIZE_FRAME);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnCloseFrame, this, wxID_CLOSE_FRAME);
#ifdef __WXMSW__
    // Keep PLUS actions independent of upstream menu dismissal and capture logic.
    Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, [this](wxAuiToolBarEvent& event) {
        if (auto* main = dynamic_cast<MainFrame*>(GetParent()); main && wxGetApp().is_editor())
            PlusAssistant::toggle(main, this);
        else
            event.Skip();
    }, ID_TOP_FILE_MENU);
    auto open_plus_menu = [this](wxAuiToolBarEvent& event) {
        const bool calibration = event.GetId() == ID_CALIB;
        const wxPoint anchor(GetToolRect(event.GetId()).GetLeft(), GetClientSize().y);
        new PlusDropdown(this, ClientToScreen(anchor), calibration ? "Calibration" : "Menu",
                         PlusDropdown::fromMenu(GetParent(), calibration ? &m_calib_menu : &m_top_menu), 275);
    };
    Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, open_plus_menu, ID_TOP_DROPDOWN_MENU);
    Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, open_plus_menu, ID_CALIB);
#endif
    this->Bind(wxEVT_LEFT_DCLICK, &BBLTopbar::OnMouseLeftDClock, this);
    this->Bind(wxEVT_LEFT_DOWN, &BBLTopbar::OnMouseLeftDown, this);
    this->Bind(wxEVT_LEFT_UP, &BBLTopbar::OnMouseLeftUp, this);
    this->Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent& event) {
        m_last_mouse_position = wxDefaultPosition;
        event.Skip();
    });
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnOpenProject, this, wxID_OPEN);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnSaveProject, this, wxID_SAVE);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnRedo, this, wxID_REDO);
    this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnUndo, this, wxID_UNDO);
    //this->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, &BBLTopbar::OnModelStoreClicked, this, ID_MODEL_STORE);
}

BBLTopbar::~BBLTopbar()
{
    m_file_menu_item = nullptr;
    m_dropdown_menu_item = nullptr;
    m_file_menu = nullptr;
}

void BBLTopbar::OnOpenProject(wxAuiToolBarEvent& event)
{
    MainFrame* main_frame = dynamic_cast<MainFrame*>(m_frame);
    Plater* plater = main_frame->plater();
    plater->load_project();
}

void BBLTopbar::OnSaveProject(wxAuiToolBarEvent& event)
{
    MainFrame* main_frame = dynamic_cast<MainFrame*>(m_frame);
    Plater* plater = main_frame->plater();
    plater->save_project();
}

void BBLTopbar::OnUndo(wxAuiToolBarEvent& event)
{
    MainFrame* main_frame = dynamic_cast<MainFrame*>(m_frame);
#ifdef SLIC3R_CAD
    if (DesignPanel* design = main_frame->shown_design_panel()) { design->menu_undo_redo(false); return; }
#endif
    Plater* plater = main_frame->plater();
    plater->undo();
}

void BBLTopbar::OnRedo(wxAuiToolBarEvent& event)
{
    MainFrame* main_frame = dynamic_cast<MainFrame*>(m_frame);
#ifdef SLIC3R_CAD
    if (DesignPanel* design = main_frame->shown_design_panel()) { design->menu_undo_redo(true); return; }
#endif
    Plater* plater = main_frame->plater();
    plater->redo();
}

void BBLTopbar::EnableUndoRedoItems()
{
    this->EnableTool(m_calib_item->GetId(), true);
    Refresh();
}

void BBLTopbar::EnableUndoRedo(bool undo, bool redo)
{
    Refresh();
}

void BBLTopbar::DisableUndoRedoItems()
{
    this->EnableTool(m_calib_item->GetId(), false);
    Refresh();
}

void BBLTopbar::SaveNormalRect()
{
    m_normalRect = m_frame->GetRect();
}

void BBLTopbar::ShowCalibrationButton(bool show)
{
    show=false;
    m_calib_item->GetSizerItem()->Show(show);
    m_sizer->Layout();
    if (!show)
        m_calib_item->GetSizerItem()->SetDimension({-1000, 0}, {0, 0});
    Refresh();
}

void BBLTopbar::OnModelStoreClicked(wxAuiToolBarEvent& event)
{
    //GUI::wxGetApp().load_url(wxString(wxGetApp().app_config->get_web_host_url() + MODEL_STORE_URL));
}

void BBLTopbar::SetFileMenu(wxMenu* file_menu)
{
    m_file_menu = file_menu;
}

void BBLTopbar::AddDropDownSubMenu(wxMenu* sub_menu, const wxString& title)
{
    m_top_menu.AppendSubMenu(sub_menu, title);
}

void BBLTopbar::AddDropDownMenuItem(wxMenuItem* menu_item)
{
    m_top_menu.Append(menu_item);
}

wxMenu* BBLTopbar::GetTopMenu()
{
    return &m_top_menu;
}

wxMenu* BBLTopbar::GetCalibMenu()
{
    return &m_calib_menu;
}

void BBLTopbar::SetTitle(wxString title)
{
    m_titleText = title;
    if (m_title_ctrl)
        m_title_ctrl->SetTitle(title);
}

void BBLTopbar::SetMaximizedSize()
{
    maximize_btn->SetBitmap(maximize_bitmap);
}

void BBLTopbar::SetWindowSize()
{
    maximize_btn->SetBitmap(window_bitmap);
}

void BBLTopbar::UpdateToolbarWidth(int width)
{
    this->SetSize(width, m_toolbar_h);
}

void BBLTopbar::Rescale() {
    int em = em_unit(this);
    wxAuiToolBarItem* item;

    /*item = this->FindTool(ID_LOGO);
    item->SetBitmap(create_scaled_bitmap("topbar_logo", nullptr, TOPBAR_ICON_SIZE));*/

    item = this->FindTool(ID_TOP_FILE_MENU);
    item->SetBitmap(create_scaled_bitmap("orca_plus_mark", this, 30));



    item = this->FindTool(ID_CALIB);
    item->SetBitmap(create_scaled_bitmap("calib_sf", this, TOPBAR_ICON_SIZE));
    item->SetDisabledBitmap(create_scaled_bitmap("calib_sf_inactive", this, TOPBAR_ICON_SIZE));

    if (m_title_ctrl)
        m_title_ctrl->SetTitle(m_titleText);

    /*item = this->FindTool(ID_MODEL_STORE);
    item->SetBitmap(create_scaled_bitmap("topbar_store", this, TOPBAR_ICON_SIZE));
    */

    item = this->FindTool(wxID_ICONIZE_FRAME);
    item->SetBitmap(create_scaled_bitmap("topbar_min", this, TOPBAR_ICON_SIZE));

    item = this->FindTool(wxID_MAXIMIZE_FRAME);
    maximize_bitmap = create_scaled_bitmap("topbar_max", this, TOPBAR_ICON_SIZE);
    window_bitmap   = create_scaled_bitmap("topbar_win", this, TOPBAR_ICON_SIZE);
    if (m_frame->IsMaximized()) {
        item->SetBitmap(window_bitmap);
    }
    else {
        item->SetBitmap(maximize_bitmap);
    }

    item = this->FindTool(wxID_CLOSE_FRAME);
    item->SetBitmap(create_scaled_bitmap("topbar_close", this, TOPBAR_ICON_SIZE));

    Realize();
    if(m_calib_item) ShowCalibrationButton(false);
}

void BBLTopbar::OnIconize(wxAuiToolBarEvent& event)
{
    m_frame->Iconize();
}

void BBLTopbar::OnFullScreen(wxAuiToolBarEvent& event)
{
#ifdef __WXGTK__
    GtkWindow* gtk_window = GTK_WINDOW(m_frame->m_widget);
    if (gtk_window_is_maximized(gtk_window)) {
        gtk_window_unmaximize(gtk_window);
    }
    else {
        m_normalRect = m_frame->GetRect();
        gtk_window_maximize(gtk_window);
    }
    return;
#endif

    if (m_frame->IsMaximized()) {
        m_frame->Restore();
    }
    else {
        m_normalRect = m_frame->GetRect();
        m_frame->Maximize();
    }
}

void BBLTopbar::OnCloseFrame(wxAuiToolBarEvent& event)
{
#ifdef __WXMSW__
    if(auto* tabs=dynamic_cast<PlusTabs*>(m_title_ctrl)){tabs->closeAll();return;}
#endif
    m_frame->Close();
}

void BBLTopbar::OnMouseLeftDClock(wxMouseEvent& mouse)
{
    m_last_mouse_position = mouse.GetPosition();
    wxPoint mouse_pos = this->ClientToScreen(mouse.GetPosition());
    wxAuiToolBarItem* item = this->FindToolByPosition(mouse.GetX(), mouse.GetY());
    // check whether mouse is not on any tool item
    if (item != NULL && item->GetWindow() != m_title_ctrl) {
        ProcessToolClick(mouse);
        return;
    }
#ifdef __W1XMSW__
    ::PostMessage((HWND) m_frame->GetHandle(), WM_NCLBUTTONDBLCLK, HTCAPTION, MAKELPARAM(mouse_pos.x, mouse_pos.y));
    return;
#endif //  __WXMSW__

    wxAuiToolBarEvent evt;
    OnFullScreen(evt);
}

void BBLTopbar::ProcessToolClick(wxMouseEvent& event)
{
    wxAuiToolBar::OnLeftDown(event);
    // wxAuiToolBar clears the pressed state only on mouse up with capture, which it never has here
    if (!HasCapture())
        SetPressedItem(nullptr);
}

void BBLTopbar::PopupToolMenu(int tool_id, wxMenu& menu)
{
    SetToolSticky(tool_id, true);
    popup_menu(*GetParent(), menu, wxPoint(GetToolRect(tool_id).GetLeft(), GetSize().GetHeight() - 2));
    // make sure the button is "un-stuck"
    SetToolSticky(tool_id, false);

#ifdef __WXMSW__
    // drop the click that closed the menu, otherwise clicking the button again reopens it
    MSG msg;
    const HWND hwnd = (HWND) GetHandle();
    if (::PeekMessage(&msg, hwnd, WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, PM_NOREMOVE) && msg.message != WM_LBUTTONUP &&
        GetToolRect(tool_id).Contains((short) LOWORD(msg.lParam), (short) HIWORD(msg.lParam)))
        ::PeekMessage(&msg, hwnd, msg.message, msg.message, PM_REMOVE);
#endif
}

void BBLTopbar::OnFileToolItem(wxAuiToolBarEvent& evt)
{
    PopupToolMenu(evt.GetId(), *m_file_menu);
}

void BBLTopbar::OnDropdownToolItem(wxAuiToolBarEvent& evt)
{
    PopupToolMenu(evt.GetId(), m_top_menu);
}

void BBLTopbar::OnCalibToolItem(wxAuiToolBarEvent &evt)
{
    PopupToolMenu(evt.GetId(), m_calib_menu);
}

void BBLTopbar::OnMouseLeftDown(wxMouseEvent& event)
{
    m_last_mouse_position = event.GetPosition();
    // Use event-relative coords converted to screen, instead of wxGetMousePosition()
    // which returns (0,0) on Wayland for global screen coordinates.
    wxPoint mouse_pos = this->ClientToScreen(event.GetPosition());
    wxPoint frame_pos = m_frame->GetScreenPosition();
    wxAuiToolBarItem* item = this->FindToolByPosition(event.GetX(), event.GetY());
    m_delta = mouse_pos - frame_pos;

    if (item == NULL || item->GetWindow() == m_title_ctrl)
    {
#ifdef __WXMSW__
        CaptureMouse();
        ReleaseMouse();
        ::PostMessage((HWND) m_frame->GetHandle(), WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(mouse_pos.x, mouse_pos.y));
        return;
#elif defined(__WXGTK__)
        // Use WM-integrated drag for smoother window movement on Linux.
        gtk_window_begin_move_drag(
            GTK_WINDOW(m_frame->m_widget),
            1,  // left mouse button
            mouse_pos.x, mouse_pos.y,
            gtk_get_current_event_time());
        return;
#else
        CaptureMouse();
#endif
    }
    else {
        ProcessToolClick(event);
        return;
    }

    event.Skip();
}

void BBLTopbar::OnMouseLeftUp(wxMouseEvent& event)
{
    m_last_mouse_position = event.GetPosition();
    wxPoint mouse_pos = this->ClientToScreen(event.GetPosition());
    if (HasCapture())
    {
        ReleaseMouse();
    }

    event.Skip();
}

void BBLTopbar::OnMouseMotion(wxMouseEvent& event)
{
    m_last_mouse_position = event.GetPosition();
    // Use event-relative coords converted to screen, instead of wxGetMousePosition()
    // which returns (0,0) on Wayland for global screen coordinates.
    wxPoint mouse_pos = this->ClientToScreen(event.GetPosition());

    if (!HasCapture()) {
        //m_frame->OnMouseMotion(event);

        event.Skip();
        return;
    }

    if (event.Dragging() && event.LeftIsDown())
    {
        // leave max state and adjust position 
        if (m_frame->IsMaximized()) {
            wxRect rect = m_frame->GetRect();
            // Filter unexcept mouse move
            if (m_delta + rect.GetLeftTop() != mouse_pos) {
                m_delta = mouse_pos - rect.GetLeftTop();
                m_delta.x = m_delta.x * m_normalRect.width / rect.width;
                m_delta.y = m_delta.y * m_normalRect.height / rect.height;
                m_frame->Restore();
            }
        }
        m_frame->Move(mouse_pos - m_delta);
    }
    event.Skip();
}

void BBLTopbar::OnMouseCaptureLost(wxMouseCaptureLostEvent& event)
{
}

void BBLTopbar::sys_color_changed()
{
    wxSysColourChangedEvent evt;
    evt.SetEventObject(this);
    ProcessWindowEvent(evt);
}

wxAuiToolBarItem* BBLTopbar::FindToolByCurrentPosition()
{
    if (m_last_mouse_position != wxDefaultPosition && GetClientRect().Contains(m_last_mouse_position))
        return this->FindToolByPosition(m_last_mouse_position.x, m_last_mouse_position.y);

#ifdef __WXGTK__
    if (Slic3r::GUI::is_running_on_wayland())
        return nullptr;
#endif

    wxPoint mouse_pos = ::wxGetMousePosition();
    wxPoint client_pos = this->ScreenToClient(mouse_pos);
    return this->FindToolByPosition(client_pos.x, client_pos.y);
}

#ifdef __WXMSW__
#include <windowsx.h>

WXLRESULT CenteredTitle::MSWWindowProc(WXUINT nMsg, WXWPARAM wParam, WXLPARAM lParam)
{
    switch (nMsg) {
    case WM_NCHITTEST: {
        // Pass all mouse event to parent
        return HTTRANSPARENT;
    }
    }

    return wxControl::MSWWindowProc(nMsg, wParam, lParam);
}

WXLRESULT BBLTopbar::MSWWindowProc(WXUINT nMsg, WXWPARAM wParam, WXLPARAM lParam)
{
    switch (nMsg) {
    case WM_NCHITTEST: {
        m_last_mouse_position = ScreenToClient({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});

        wxAuiToolBarItem* item = this->FindToolByCurrentPosition();
        if (item != NULL && item->GetWindow() != m_title_ctrl) {
            break;
        }

        // Pass the event to main window if mouse is on the top bar and not on any of the buttons
        return HTTRANSPARENT;
    }
    }

    return wxAuiToolBar::MSWWindowProc(nMsg, wParam, lParam);
}
#endif

#ifdef __WXMSW__
namespace Slic3r::GUI::PlusSvgLibrary {
void folderDropdown(wxWindow* owner,wxPoint pos,const std::vector<wxString>& labels,
                    int selected,std::function<void(int)> choose){
    PlusDropdown::Choices rows;
    for(int i=0;i<int(labels.size());++i){
        PlusChoice row;
        row.label=labels[i];
        row.current=i==selected;
        row.run=[choose,i]{choose(i);};
        rows.push_back(std::move(row));
    }
    new PlusDropdown(owner,pos,"Folders",std::move(rows),290);
}
}
#endif
