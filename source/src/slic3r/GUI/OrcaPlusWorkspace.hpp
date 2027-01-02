#include "Preferences.hpp"
#include "libslic3r_version.h"
#include <wx/dcscreen.h>
#include "OrcaPlusToolPanel.hpp"
#include "OrcaPlusVersion.hpp"
#include <wx/graphics.h>
#pragma once
#include "Notebook.hpp"
#include "FilamentGroupPopup.hpp"
#include "ParamsPanel.hpp"
#include "Tab.hpp"
#include "Widgets/SideButton.hpp"
#include "GLCanvas3D.hpp"
#include "Camera.hpp"
#include "Gizmos/GLGizmoBase.hpp"
#include "PartPlate.hpp"
#include "PhysicalPrinterDialog.hpp"
#include "libslic3r/PresetBundle.hpp"
#include <wx/dcbuffer.h>
#include <wx/timer.h>
#include <wx/weakref.h>
#include <wx/menu.h>
#include <wx/glcanvas.h>
#include "GUI_ObjectList.hpp"
#include "OrcaPlusDropdown.hpp"
#include "PlusSvgLibrary.hpp"
#include "OrcaPlusToolOrder.hpp"
#include "BitmapCache.hpp"
#include "OrcaPlusProcessPanel.hpp"
#include "OrcaPlusToolbox.hpp"
#include "PlusStepSlider.hpp"


namespace Slic3r::GUI {
bool plusCanThread(Plater*);
class PlusWorkspace final : public wxPanel {
    std::unique_ptr<PlusWindowStyle> windowStyle;
    static constexpr int barHeight=56;
    std::function<void(int)> webAction;
    std::function<bool(bool)> canNavigate;
    MainFrame* frame;
    Notebook* book;
    std::function<void(bool)> closeAction;
    wxTimer clock, motion{this};
    enum Action { Home, Undo, Redo, Printer, Plate, Nozzle, Filaments, Prepare, Preview, Device,
        Project, Calibration, MultiDevice, Slice, SliceMore, Print, PrintMore, Process, Viewport, Saving, MoreViews, BackToPrepare, WebRefresh, WebExternal, Tool=40, Overflow=80, Extension=100, ExtensionLimit=10000 };
    struct Cell { wxRect rect; Action action; wxString text; bool enabled; };
    std::vector<Cell> cells;
    std::vector<std::string> colours;
    wxString page, printer;
    
    wxBitmap printerCover;
    std::string coverPreset;
    int coverSize=0;
    void refreshPrinter(PresetBundle& bundle) {
        auto& presets=bundle.printers;
        if(presets.get_presets().empty()) return;
        const auto& preset=presets.get_selected_preset();
        if(coverPreset==preset.name && coverSize==dip(26)) return;
        coverPreset=preset.name;coverSize=dip(26);
        printerCover=wxNullBitmap;
        printer=wxString::FromUTF8(preset.name);
        if(!preset.config.has("printer_model")) return;
        const auto model=preset.config.opt_string("printer_model");
        if(model.empty() || model.find_first_of("/\\:")!=std::string::npos) return;
        if(printer.StartsWith(wxString::FromUTF8(model)+" (")) printer=wxString::FromUTF8(model);
        for(const auto& vendor:bundle.vendors) for(const auto& m:vendor.second.models) if(m.name==model) {
            auto path=boost::filesystem::path(resources_dir())/"profiles"/vendor.second.id/(model+"_cover.png");
            boost::system::error_code ec;
            if(!boost::filesystem::exists(path,ec)) continue;
            wxImage image;
            if(image.LoadFile(wxString::FromUTF8(path.string()),wxBITMAP_TYPE_PNG) && image.IsOk()) {
                double ratio=double(coverSize)/std::max(image.GetWidth(),image.GetHeight());
                printerCover=wxBitmap(image.Scale(std::max(1,int(image.GetWidth()*ratio)),std::max(1,int(image.GetHeight()*ratio)),wxIMAGE_QUALITY_HIGH));
            }
            return;
        }
    }
    int hover=-1;
    wxWeakRef<PlusSection> groups[3];
    wxWeakRef<PlusDropdown> home;
    unsigned themeEpoch=0;
    wxBitmap halos[40];
    wxWeakRef<PlusDropdown> views;
    wxWeakRef<PlusFlyout> toolDock;
    wxWeakRef<PlusExtensions::ToolPanel> extensionPanel;
    ULONGLONG closeToolsAfter=0;
    std::function<void(bool)> openCloud;
    wxPanel* footer;
    wxString measures;
    int dip(int n) const {return FromDIP(n);}
    wxRect toolsArrow(wxRect r) const {
        int width=dip(18);
        return wxRect(r.GetRight()+1-width,r.y,width,r.height);
    }
    int find(wxPoint p) const {
        for (const auto& cell:cells) if (cell.rect.Contains(p)) {
            if(!webAction && cell.action==BackToPrepare && toolsArrow(cell.rect).Contains(p))return MoreViews;
            return int(cell.action);
        }
        return -1;
    }
    unsigned long long hideAfter=0;
    bool processKeyboard=false,waitForProcessLeave=false;
    int refreshToolFrames=0;
    void updateDock(bool visible){
        if(!visible)return;
        auto* pl=frame->plater();
        auto* canvas=page==TAB_ID_PREVIEW?pl->get_preview_canvas3D():pl->get_view3D_canvas3D();
        auto* view=canvas?canvas->get_wxglcanvas():nullptr;
        if(!view || !view->IsShownOnScreen())return;
        if(refreshToolFrames>0){--refreshToolFrames;canvas->set_as_dirty();view->Refresh(false);}
        auto* dock=groups[2].get();
        auto pos=wxGetMousePosition();
        auto now=::GetTickCount64();
        if(dock && dock->IsShown()){
            bool inPopup=false;
            auto hwnd=::WindowFromPoint(POINT{pos.x,pos.y});
            for(auto h=hwnd;h;h=::GetParent(h))if(h==(HWND)dock->GetHandle()){inPopup=true;break;}
            for(auto* w=wxFindWindowAtPoint(pos);w;w=w->GetParent())if(w==dock){inPopup=true;break;}
            if(processKeyboard){
                if(!dock->GetScreenRect().Contains(pos))return;
                processKeyboard=false;
            }
            auto keep=dock->GetScreenRect();keep.Inflate(dip(10));
            if(keep.Contains(pos)||plusChoiceIn(dock) || inPopup || dock->isPinned() || dock->GetScreenRect().Contains(pos) || wxGetMouseState().LeftIsDown())
                hideAfter=now+500;
            else if(now>=hideAfter)dock->dismiss();
            return;
        }
        int y=std::clamp(view->GetClientSize().y-dip(40),0,dip(36));
        wxRect tab(view->ClientToScreen(wxPoint(0,y)),wxSize(dip(40),dip(280)));
        processKeyboard=false;
        if(!tab.Contains(pos))waitForProcessLeave=false;
        if(!waitForProcessLeave && tab.Contains(pos) && !wxGetMouseState().LeftIsDown() && wxGetActiveWindow() &&
           ::WindowFromPoint(POINT{pos.x,pos.y})==(HWND)view->GetHandle()){
            hideAfter=now+500;
            dispatch(Process,wxRect());
        }
    }
    bool assemblyShown=false;
    bool sliced=false;
    PlusStepSlider::Motion slider;
    bool assembly() const {
        auto* p=frame->plater();
        return p && p->get_assmeble_canvas3D() && p->get_current_canvas3D()==p->get_assmeble_canvas3D();
    }
    ULONGLONG nextBackgroundRefresh = 0;
    void refreshState() {
        if (frame->IsBeingDeleted() || !frame->plater() || !wxGetApp().preset_bundle) return;
        if (frame->IsIconized() || !::IsWindowVisible(frame->GetHandle())) {
            for(auto& panel:groups)if(panel)panel->follow();
            if(home)home->follow();
            return;
        }
        // Preserve live state for visible split panes while other applications have focus.
        if (!wxGetApp().IsActive()) {
            const auto now = ::GetTickCount64();
            if (now < nextBackgroundRefresh) return;
            nextBackgroundRefresh = now + 1000;
        }
        if(PlusExtensions::refresh()){
            cachedLayout.reset();
            if(toolDock)toolDock->dismiss();
            if(extensionPanel)extensionPanel->dismiss();
            Refresh(false);
        }
        if(assemblyShown!=assembly()){assemblyShown=!assemblyShown;Refresh(false);}
        if(themeEpoch!=PlusTheme::generation){themeEpoch=PlusTheme::generation;Refresh(false);}
        auto* pl=frame->plater();
        const auto selected=book->GetSelectedPageName();
        
        bool prepare=selected==TAB_ID_PREPARE;
        const int h=dip(barHeight);
        auto* host=book->GetBtnsListCtrl();
        if (page!=selected || host->GetMinSize().y!=h) {
            page=selected;
            host->SetMinSize(wxSize(-1,h));
            host->InvalidateBestSize();book->InvalidateBestSize();
            frame->Layout();book->Layout();
            fit();
        }
        if ((prepare || selected==TAB_ID_PREVIEW) && book->IsShownOnScreen() && pl->IsShownOnScreen()) {
            if (auto* canvas=prepare?pl->get_view3D_canvas3D():pl->get_preview_canvas3D()) canvas->enable_collapse_toolbar(false);
            if (!pl->is_sidebar_collapsed() || pl->sidebar().IsShown()) {
                pl->collapse_sidebar(true);
                pl->enable_sidebar(false);
            }
        }
        const bool editing=(prepare || selected==TAB_ID_PREVIEW) && book->IsShownOnScreen() && pl->IsShownOnScreen();
        for(auto& panel:groups) if(panel) {if(frame->IsIconized() || !frame->IsShown())panel->follow();else if(!editing)panel->dismiss();else panel->sync();}
        if(extensionPanel && extensionPanel->IsShown()){
            if(!editing || !prepare || assembly())extensionPanel->dismiss();
            else extensionPanel->resize();
        }
        updateDock(editing && !(extensionPanel && extensionPanel->IsShown()));
        if(home) home->follow();
        if(toolDock && toolDock->IsShown()){
            toolDock->follow();
            auto pos=wxGetMousePosition();
            bool anchored=false;
            for(const auto& item:cells)if(item.action==Overflow)anchored=true;
            if(!prepare || assembly() || !anchored)toolDock->dismiss();
            else if(toolDock->isPinned() || toolDock->GetScreenRect().Contains(pos) || find(ScreenToClient(pos))==Overflow){
                closeToolsAfter=GetTickCount64()+400;
                for(auto* child:toolDock->GetChildren())child->Refresh(false);
            }else if(GetTickCount64()>closeToolsAfter)toolDock->dismiss();
        }
        if(editing){
            refreshPrinter(*wxGetApp().preset_bundle);
            colours=pl->get_extruder_colors_from_plater_config();
        }
        Refresh(false);
    }
    void fit() {
        auto r=GetParent()->GetClientRect();
        if (GetRect()!=r) SetSize(r);
        Raise();
    }
    using GM=GLGizmosManager;
    struct Command {const char* label;const char* id;GM::EType gizmo;const char* svg;};
    static constexpr Command commands[]={
        {"Add","add",GM::Undefined,"toolbar_open_dark"},
        {"Plate","addplate",GM::Undefined,"toolbar_add_plate_dark"},
        {"Orient","orient",GM::Undefined,"toolbar_orient_dark"},
        {"Arrange","arrange",GM::Undefined,"toolbar_arrange_dark"},
        {"+ Inst.","more",GM::Undefined,"instance_add_dark"},
        {"- Inst.","fewer",GM::Undefined,"instance_remove_dark"},
        {"Objects","splitobjects",GM::Undefined,"split_objects_dark"},
        {"Parts","splitvolumes",GM::Undefined,"split_parts_dark"},
        {"Layers","layersediting",GM::Undefined,"toolbar_variable_layer_height_dark"},
        {"Transform","move",GM::Move,"toolbar_move_dark"},
        {"Rotate","rotate",GM::Rotate,"toolbar_rotate_dark"},
        {"Scale","scale",GM::Scale,"toolbar_scale_dark"},
        {"Lay Flat","flatten",GM::Flatten,"toolbar_flatten_dark"},
        {"Cut","cut",GM::Cut,"toolbar_cut_dark"},
        {"Split","plus_split",GM::Cut,"plus_split"},
        {"Boolean","mesh_boolean",GM::MeshBoolean,"toolbar_meshboolean_dark"},
        {"Support","fdm_supports",GM::FdmSupports,"toolbar_support_dark"},
        {"Seam","seam",GM::Seam,"toolbar_seam_dark"},
        {"Fuzzy","fuzzy_skin",GM::FuzzySkin,"toolbar_fuzzy_skin_paint_dark"},
        {"Color","mmu_segmentation",GM::MmSegmentation,"mmu_segmentation_dark"},
        {"Modifier","painted_modifier",GM::PaintedModifier,"toolbar_painted_modifier_dark"},
        {"Fine","fine_layers",GM::FineLayers,"toolbar_fine_layers_dark"},
        {"Texture","texture_displacement",GM::TextureDisplacement,"toolbar_texture_displacement"},
        {"Text","emboss",GM::Emboss,"toolbar_text_dark"},
        {"Measure","measure",GM::Measure,"toolbar_measure_dark"},
        {"Ass.","assembly",GM::Assembly,"toolbar_assembly_dark"},
        {"Brim","brim_ears",GM::BrimEars,"toolbar_brimears_dark"},
        {"Ass. View","assemble_view",GM::Undefined,"toolbar_assemble_dark"},
        {"Creator","Vase",GM::Undefined,"plus_creator"},{"Shell","plus_shell",GM::Undefined,"plus_shell"},
        {"Array","plus_array",GM::Undefined,"plus_array"},{"Fins","plus_fins",GM::Undefined,"plus_fins"},{"Edge","plus_edge",GM::Undefined,"plus_edge"},{"Thread","plus_thread",GM::Undefined,"plus_thread"}};
    static constexpr int toolCount=sizeof(commands)/sizeof(commands[0]);
    static constexpr int plannedStart=toolCount-6;
    BitmapCache originals;
    wxBitmap icons[toolCount][3];
    wxColour toolInk,toolAccent,toolGlow;
    void refreshToolColors(){
        const auto ink=PlusTheme::color(21),accent=PlusTheme::color(22),glow=PlusTheme::color(23);
        if(ink==toolInk&&accent==toolAccent&&glow==toolGlow)return;
        toolInk=ink;toolAccent=accent;toolGlow=glow;
        for(auto& row:icons)for(auto& bmp:row)bmp=wxNullBitmap;
        for(auto& bmp:halos)bmp=wxNullBitmap;
    }
    std::vector<int> members[toolCount];
    wxString groupName[toolCount];
    std::vector<std::string> recent;
    bool toolActive(int i) const {
        auto* pl=frame->plater();
        auto* c=pl?pl->get_view3D_canvas3D():nullptr;
        if(i==plannedStart-1)return assembly();
        if(i==plannedStart)return PlusLiveVase::active;
        if(i==plannedStart+1)return PlusShapePanel::mode==1;
        if(i==plannedStart+2)return PlusShapePanel::mode==3;
        if(i==plannedStart+5)return PlusShapePanel::mode==5;
        if(i==plannedStart+4)return PlusShapePanel::mode==4;
        if(i==plannedStart+3)return PlusShapePanel::mode==2;
        if(!c || i<0 || i>=plannedStart)return false;
        const auto& t=commands[i];
        if(t.gizmo==GM::Move){auto type=c->get_gizmos_manager().get_current_type();return type==GM::Move||type==GM::Rotate||type==GM::Scale;}
        if(t.gizmo==GM::Cut)return c->get_gizmos_manager().get_current_type()==GM::Cut && PlusToolPanel::splitActive==(std::string(t.id)=="plus_split");
        if(t.gizmo==GM::Undefined){
            auto* item=c->get_main_toolbar().get_item(t.id);
            return item && item->is_pressed();
        }
        return c->get_gizmos_manager().get_current_type()==t.gizmo;
    }
    std::unique_ptr<ToolbarLayout> cachedLayout;
    std::string cachedOrder,cachedLegacy;
    std::vector<int> toolbarOrder(bool collapse){
        auto* cfg=wxGetApp().app_config;
        const auto orderKey=cfg->get("toolbar","layout");
        const auto legacyKey=orderKey.empty()?cfg->get("toolbar","plus_order"):std::string{};
        if(!cachedLayout || orderKey!=cachedOrder || legacyKey!=cachedLegacy){
            cachedLayout=std::make_unique<ToolbarLayout>(load_toolbar_layout());
            PlusPluginOrder::attach(*cachedLayout);
            cachedOrder=orderKey;cachedLegacy=legacyKey;
        }
        const auto& layout=*cachedLayout;
        std::vector<int> order;
        auto index=[](const std::string& id){
            if(int k=PlusPluginOrder::index(id);k>=0)return toolCount+k;
            for(int i=0;i<toolCount;++i)if(i!=plannedStart-1 && id!="rotate" && id!="scale" && id==commands[i].id)return i;
            return -1;
        };
        if(collapse)for(int i=0;i<toolCount;++i){members[i].clear();groupName[i].clear();}
        for(const auto* list:{&layout.main,&layout.gizmos}){
            std::vector<std::string> ids;
            std::set<std::string> disabled;
            std::string active;
            for(const auto& id:list->order)if(!list->hidden.count(id)){
                const int i=index(id);
                if(i<0 && id!=TOOLBAR_SEPARATOR_ID)continue;
                if(!collapse){if(i>=0)order.push_back(i);continue;}
                ids.push_back(id);
                if(toolActive(i))active=id;
                if(i>=0 && i<toolCount && !tool(i))disabled.insert(id);
            }
            if(!collapse)continue;
            for(const auto& slot:compute_bar_slots(ids,layout.groups,active,recent,disabled)){
                int i=index(slot.shown);
                if(i<0 && slot.shown!=TOOLBAR_SEPARATOR_ID)continue;
                order.push_back(i);
                if(i>=0 && i<toolCount && slot.group>=0){
                    groupName[i]=wxString::FromUTF8(layout.groups[slot.group].name);
                    for(auto& id:slot.members)if(index(id)>=0)members[i].push_back(index(id));
                }
            }
        }
        order.push_back(plannedStart-1); // Assembly View stays at the right edge.
        return order;
    }
    wxString toolHelp(int i){
        static const char* help[]={
            "Import a model onto the plate.", "Add another build plate.", "Find a suitable print orientation.", "Arrange objects on the plate.",
            "Add a linked copy of the selection.", "Remove one linked copy.", "Split disconnected meshes into separate objects.", "Keep disconnected meshes as parts of one object.",
            "Adjust layer height along the model.", "Move, rotate and scale together. Use individual shortcuts for a single gizmo.", "Turn the selection around an axis.", "Resize the selection by percentage or dimensions.",
            "Place a chosen face flat on the plate.", "Cut objects using planes, shapes and connectors.", "Split along an object path, by color or with a brush.", "Combine, subtract or intersect meshes.",
            "Paint where supports are allowed or blocked.", "Paint where layer seams should appear.", "Paint areas for a rough surface.", "Assign filaments to model surfaces.",
            "Paint areas for local print settings.", "Paint fine layer regions or suggest areas from surface slope.", "Add raised or recessed textures to surfaces.", "Add raised or engraved text.", "Measure distances and angles.", "Align parts by faces or points.",
            "Add small adhesion pads to prevent lifting.", "Inspect the assembled model without changing its print layout.",
            "Create a loft with editable sections and surface effects.", "Hollow out a solid with an adjustable wall thickness.", "Create linked copies in rows and columns. Gaps are measured edge to edge.", "Support Designer: place removable fins under overhangs.", "Chamfer or round a right-angle edge.", "Cut internal or external threads on a circular rim."};
        static_assert(sizeof(help)/sizeof(help[0])==toolCount);
        wxString name=i==plannedStart-1?_L("Ass. View"):wxString::FromUTF8(commands[i].label);
        if(commands[i].gizmo!=GM::Undefined)
            if(auto* pl=frame->plater())if(auto* canvas=pl->get_view3D_canvas3D())
                if(auto* g=canvas->get_gizmos_manager().get_gizmo(commands[i].gizmo))
                    name=wxString::FromUTF8(g->get_name(true));
        if(commands[i].gizmo==GM::Move)name="Transform";
        if(std::string(commands[i].id)=="plus_split")name="Split";
        return name.Upper()+"\n"+wxString::FromUTF8(help[i]);
    }
    bool tool(int i,bool run=false) {
        auto* pl=frame->plater();auto* c=pl?pl->get_view3D_canvas3D():nullptr;
        if(!c || page!=TAB_ID_PREPARE || i<0 || i>=toolCount)return false;
        if(run&&std::string(commands[i].id)!="layersediting"&&c->get_main_toolbar().is_item_pressed("layersediting"))
            c->force_main_toolbar_left_action(c->get_main_toolbar_item_id("layersediting"));
        if(run && extensionPanel)extensionPanel->dismiss();
        if(run&&i<=plannedStart)PlusShapePanel::mode=0;
        if(run&&i!=plannedStart&&PlusLiveVase::active){PlusLiveVase::close();c->set_as_dirty();}
        if(i==plannedStart){
            if(!PlusLiveVase::active&&!pl->get_selection().is_empty())return false;
            if(run){
                if(PlusLiveVase::active)PlusLiveVase::close();
                else{
                    auto* plate=pl->get_partplate_list().get_curr_plate();if(!plate)return false;
                    c->reset_all_gizmos();
                    pl->select_view("front");
                    pl->get_camera().set_type(Camera::EType::Ortho);
                    auto center=plate->get_center_origin();
                    PlusLiveVase::active=true;PlusLiveVase::make=plusMakeVase;++PlusLiveVase::revision;
                    auto& g=PlusLiveVase::draft;
                    double radius=std::max(88.,g.diameter*.88);
                    BoundingBoxf3 box;
                    box.merge(Vec3d(center.x()-radius,center.y()-radius,center.z()-g.height*.24));
                    box.merge(Vec3d(center.x()+radius,center.y()+radius,center.z()+g.height*1.24));
                    pl->get_camera().zoom_to_box(box);
                }
                c->set_as_dirty();c->request_extra_frame();refreshToolFrames=3;
                c->get_wxglcanvas()->Refresh(false);Refresh(false);
            }
            return true;
        }
        if(i>plannedStart && i<toolCount){
            if(i==plannedStart+3 && !toolActive(i) && !plusHasOverhang(pl,pl->get_selection().get_object_idx()))return false;
            if(!toolActive(i) && (pl->get_selection().get_object_idx()<0 || (i==plannedStart+5 && !plusCanThread(pl))))return false;
            if(run){
                c->reset_all_gizmos();
                PlusShapePanel::mode=toolActive(i)?0:(i==plannedStart+1?1:i==plannedStart+2?3:i==plannedStart+4?4:i==plannedStart+5?5:2);
                PlusShapePanel::resetPreview();if(PlusShapePanel::mode==2)PlusShapePanel::finMode=2;PlusShapePanel::makeArray=plusArrayTool;
                PlusShapePanel::apply=plusShapeTool;
                c->set_as_dirty();c->request_extra_frame();Refresh(false);
            }
            return true;
        }
        if(i>plannedStart)return false;
        auto& t=commands[i];
        if(i==plannedStart-1){
            if(assembly()){if(run)dispatch(BackToPrepare,wxRect());return true;}
            if(!pl->has_assmeble_view())return false;
            if(run)wxPostEvent(c->get_wxglcanvas(),SimpleEvent(EVT_GLVIEWTOOLBAR_ASSEMBLE));
            return true;
        }
        if(t.gizmo==GM::Undefined) {
            auto* item=c->get_main_toolbar().get_item(t.id);
            if(!item || !item->is_enabled()) return false;
            if(run) c->force_main_toolbar_left_action(c->get_main_toolbar_item_id(t.id));
        } else {
            auto& m=c->get_gizmos_manager();
            auto* gizmo=m.get_gizmo(t.gizmo);
            if(!gizmo || (t.gizmo!=GM::Emboss && !gizmo->is_activable())) return false;
            if(run) {
                auto* view=c->get_wxglcanvas();
                view->SetFocus();
                if(t.gizmo==GM::Cut){
                    bool split=std::string(t.id)=="plus_split";
                    if(m.get_current_type()==GM::Cut && split!=PlusToolPanel::splitActive)
                        m.click_toolbar_icon(GM::Cut);
                    PlusToolPanel::splitRequested=split;
                }
                m.click_toolbar_icon(t.gizmo);
                PlusToolPanel::splitRequested=false;
                refreshToolFrames=3;
                c->request_extra_frame();
                view->Refresh(false);
            }
        }
        if(run)c->set_as_dirty();
        return true;
    }
    void launchExtension(PlusExtensions::Entry entry) {
        auto* pl = frame->plater();
        auto* canvas = pl ? pl->get_view3D_canvas3D() : nullptr;
        auto* view = canvas ? canvas->get_wxglcanvas() : nullptr;
        if(!view || !view->IsShownOnScreen() || page!=TAB_ID_PREPARE || assembly() || PlusLiveVase::generating)return;
        if(extensionPanel && extensionPanel->IsShown()){
            const bool same = extensionPanel->id == entry.id;
            extensionPanel->dismiss();
            if(same)return;
        }
        if(groups[2])groups[2]->dismiss();
        if(toolDock)toolDock->dismiss();
        if(PlusLiveVase::active)PlusLiveVase::close();
        PlusShapePanel::mode=0;
        canvas->reset_all_gizmos();
        canvas->set_as_dirty();
        canvas->request_extra_frame();
        auto* panel = new PlusExtensions::ToolPanel(view, entry);
        try {
            if(panel->open(entry))extensionPanel=panel;
            else panel->Destroy();
        } catch(const std::exception&) {
            panel->Destroy();
            plusNotice("Check the plugin's orca_plus settings schema.", entry.label, wxOK, frame);
        }
        Refresh(false);
    }
    void drawExtension(wxDC& dc,const wxRect& area,const PlusExtensions::Entry& item,bool hot){
        if (item.gridfinity()) {
            wxDCFontChanger restore(dc, dc.GetFont());
            wxDCTextColourChanger ink(dc, PlusTheme::color(21));
            const auto normal = PlusTheme::color(21), accent = PlusTheme::color(22);
            // Match the native tools' 24 DIP symbol, optical centre and caption baseline.
            auto line = [&](const wxString& word, int size, int width, int y, const wxColour& colour) {
                auto face = GetFont();
                face.SetFaceName("Arial");
                face.SetWeight(wxFONTWEIGHT_BOLD);
                wxSize extent;
                for (int h = dip(size); h >= dip(6); --h) {
                    face.SetPixelSize({0, h});
                    dc.SetFont(face);
                    extent = dc.GetTextExtent(word);
                    if (extent.x <= width) break;
                }
                dc.SetTextForeground(colour);
                dc.DrawText(word, area.x + (area.width - extent.x) / 2, area.y + y - extent.y / 2);
            };
            const int w = std::min(area.width - dip(1), dip(27));
            line("GRID", 14, w, dip(11), hot ? accent : normal);
            line("FINITY", 11, w, dip(22), normal);
            line("Plugin", 9, area.width - dip(1), dip(34), hot ? accent : normal);
            return;
        }
        hot = hot || (extensionPanel && extensionPanel->IsShown() && extensionPanel->id == item.id);
        auto old=dc.GetFont();auto font=GetFont();font.SetFaceName("Segoe UI Symbol");
        if(hot){dc.SetBrush(wxBrush(PlusTheme::color(2)));dc.SetPen(*wxTRANSPARENT_PEN);dc.DrawRoundedRectangle(area,dip(5));}
        dc.SetTextForeground(PlusTheme::color(hot?22:21));
        auto top=area;top.height=area.height*64/100;
        font.SetPixelSize({0,dip(21)});dc.SetFont(font);
        dc.DrawLabel(wxControl::Ellipsize(item.icon,dc,wxELLIPSIZE_END,area.width),top,wxALIGN_CENTER);
        font.SetFaceName("Arial");font.SetPixelSize({0,dip(9)});font.SetWeight(wxFONTWEIGHT_BOLD);dc.SetFont(font);
        auto bottom=area;bottom.y+=top.height;bottom.height-=top.height;
        dc.DrawLabel(wxControl::Ellipsize(item.label,dc,wxELLIPSIZE_END,area.width),bottom,wxALIGN_CENTER);
        dc.SetFont(old);
    }
    void reportBug(){
        const auto py=plusPython(true);
        const auto script=wxString::FromUTF8(resources_dir())+"/orca_plus/report_bug.py";
        if(!wxFileExists(py)||!wxFileExists(script)){
            plusNotice("Report Bug needs Python 3.11 or newer with Tk.","Report Bug",wxOK,frame);return;
        }
        std::string tool="None";
        for(int i=0;i<toolCount;i++)if(toolActive(i)){tool=commands[i].label;break;}
        nlohmann::json info={{"profile",data_dir()},{"pid",GetCurrentProcessId()},
            {"printer",coverPreset},{"tab",page.ToStdString(wxConvUTF8)},{"tool",tool},
            {"version",std::string(plusVersionLabel) + " / "+SLIC3R_VERSION+" / "+__DATE__+" "+__TIME__}};
        {
            wxScreenDC screen;
            auto rect=frame->GetScreenRect();
            wxBitmap image(rect.width,rect.height,24);
            wxMemoryDC memory(image);
            if(memory.Blit(0,0,rect.width,rect.height,&screen,rect.x,rect.y)){
                memory.SelectObject(wxNullBitmap);
                auto capture=image.ConvertToImage();
                if(capture.GetWidth()>1600)capture.Rescale(1600,1600*rect.height/rect.width,wxIMAGE_QUALITY_HIGH);
                wxMemoryOutputStream bytes;
                if(capture.SaveFile(bytes,wxBITMAP_TYPE_JPEG)){
                    std::vector<unsigned char> data(bytes.GetSize());bytes.CopyTo(data.data(),data.size());
                    info["screenshot"]=wxBase64Encode(data.data(),data.size()).ToStdString();
                }
            }
        }
        class ReportProcess final:public wxProcess{
        public:
            void OnTerminate(int,int code)override{
                if(code && wxGetApp().mainframe)plusNotice("Could not run Report Bug. Check Python and Tk.","Report Bug",wxOK,wxGetApp().mainframe);
                delete this;
            }
        };
        auto* child=new ReportProcess();child->Redirect();
        const wchar_t* args[]={py.wc_str(),L"-I",L"-B",script.wc_str(),nullptr};
        if(!wxExecute(args,wxEXEC_ASYNC|wxEXEC_HIDE_CONSOLE,child)){
            delete child;plusNotice("Could not open Report Bug.","Report Bug",wxOK,frame);return;
        }
        auto data=info.dump()+"\\n";
        child->GetOutputStream()->Write(data.data(),data.size());child->CloseOutput();
    }
    bool localU1() const {
        auto *bundle=wxGetApp().preset_bundle;
        if (!bundle || wxGetApp().app_config->get_bool("use_printer_agents")) return false;
        const auto* model=bundle->printers.get_edited_preset().config.option<ConfigOptionString>("printer_model");
        return model && model->value=="Snapmaker U1";
    }
    void printU1(){
        auto* pl=frame->plater();
        if (!pl || !localU1() || pl->model().objects.empty() || !pl->get_partplate_list().get_curr_plate())return;
        // send_gcode_legacy switches to the current plate before applying and validating
        // its slice. A second, unsynchronised apply here can invalidate a fresh reslice.
        if (!pl->get_preview_canvas3D() || !frame->print_action_enabled(MainFrame::ePrintPlate))return;
        // Never reinterpret Print as the last remembered Export action.
        pl->send_gcode_legacy(PLATE_CURRENT_IDX,nullptr);
    }
    // Match the native MainFrame slice selector used by the filament map.
    static constexpr int sliceAllMode=0, slicePlateMode=1;
    void sliceFromMenu(bool all){
        auto* pl=frame->plater();
        if (!pl || !frame->m_slice_btn || pl->is_background_process_slicing() ||
            pl->only_gcode_mode() || pl->using_exported_file() || pl->sidebar().has_broken_mixed_filament())return;
        auto* plate=pl->get_partplate_list().get_curr_plate();
        if (!plate || (!all && !plate->can_slice()))return;
        frame->m_slice_select=all ? sliceAllMode : slicePlateMode;
        // Run the native pre-slice checks even for an explicit re-slice of a valid plate.
        frame->m_slice_btn->SetLabel(all ? _L("Slice all") : _L("Slice plate"));
        wxCommandEvent click(wxEVT_BUTTON,frame->m_slice_btn->GetId());
        click.SetEventObject(frame->m_slice_btn);
        frame->m_slice_btn->GetEventHandler()->ProcessEvent(click);
    }
    void layoutCells() {
        refreshToolColors();
        cells.clear();
        int w=GetClientSize().x,gap=dip(5),x=dip(5);
        auto put=[&](Action a,int width,const wxString& text,bool enabled=true) {
            int h=dip(40);cells.push_back({wxRect(x,(GetClientSize().y-h)/2,width,h),a,text,enabled});x+=width+gap;
        };
        auto* pl=frame->plater();bool narrow=w<dip(1180),tiny=w<dip(920);
        put(Home,dip(40),"",true);
        const int nav=dip(tiny?58:64);
        if(webAction){
            put(Undo,dip(40),"",canNavigate(false));
            put(Redo,dip(40),"",canNavigate(true));
            put(WebRefresh,dip(40),"");
            put(WebExternal,dip(40),"");
            x=std::max(x,w-dip(11)-nav);
            put(BackToPrepare,nav,"");
            return;
        }
        const bool editing=page==TAB_ID_PREPARE||page==TAB_ID_PREVIEW;
        if(editing && !tiny){put(Undo,dip(40),"",pl&&pl->can_undo());put(Redo,dip(40),"",pl&&pl->can_redo());}
        if(editing && w>=dip(565))put(Printer,dip(tiny?106:narrow?144:174),printer.empty()?wxString("Printer"):printer);
        // Reserve the same two-row, ten-filament footprint in every printer tab.
        // Add, all subsequent tools and the overflow threshold share this origin.
        if(editing && w>=dip(710))put(Filaments,dip(23+5*(tiny?20:23)),"");
        const int seg=dip(tiny?61:narrow?65:69),printWidth=dip(58),remoteWidth=dip(tiny?52:63);

        int right=w-dip(11)-2*seg-printWidth-nav-remoteWidth-3*dip(5);
        if(page==TAB_ID_PREPARE){
            int span=right-x-dip(16);
            auto order=toolbarOrder(true);

            const int count=std::max(1,int(order.size()));
            wxClientDC metrics(this);
            wxFont toolFont=GetFont();toolFont.SetFaceName("Arial");toolFont.SetPixelSize(wxSize(0,dip(9)));
            toolFont.SetWeight(wxFONTWEIGHT_BOLD);metrics.SetFont(toolFont);
            std::vector<int> widths;
            int total=0;
            for(int i:order){
                int width=i<0?dip(8):std::max(dip(27),metrics.GetTextExtent(i>=toolCount?PlusExtensions::tools[i-toolCount].caption():wxString::FromUTF8(commands[i].label)).x+dip(5));
                widths.push_back(width);total+=width;
            }
            if(span>=dip(25)*count){
                int extra=std::clamp((span-total)/count,0,dip(10));
                if(total>span){
                    int even=span/count;
                    for(auto& width:widths)width=even;
                    total=count*even;
                }
                // Keep the first tool at its existing pixel position. Spread the
                // spare width (including DPI rounding) across the remaining tools.
                const int inset=(span-total-count*extra)/2;
                x+=inset;
                const int space=std::min(dip(4)*(count-1),span-total-count*extra-inset+dip(11));
                const int intervals=std::max(1,count-1);
                int index=0;
                for(int i:order){
                    const int share=index==0?0:(space*index+intervals/2)/intervals-(space*(index-1)+intervals/2)/intervals;
                    int pitch=widths[index++]+extra+share;
                    if(assembly() && i!=plannedStart-1){x+=pitch;continue;}
                    if(i<0){put(Action(Tool+toolCount),pitch,"",false);}
                    else if(i>=toolCount)put(Action(Extension+i-toolCount),pitch,PlusExtensions::tools[i-toolCount].caption());
                    else put(Action(Tool+i),pitch,commands[i].label,!members[i].empty()||tool(i));
                    x-=gap;
                }
            } else if(right-x-gap>=dip(24)){
                const int width=std::min(remoteWidth,right-x-gap);
                x=right-width-gap;
                if(assembly())put(Action(Tool+plannedStart-1),width,"Ass. View",true);else put(Overflow,width,"Tools",true);
            }
        }
        x=std::max(x,right);
        gap=0;
        const bool toolPage=
#ifdef SLIC3R_CAD
            page==TAB_ID_DESIGN ||
#endif
            page==TAB_ID_PREVIEW || page==TAB_ID_HOME || assembly() || page==TAB_ID_MONITOR || page==TAB_ID_MONITOR_WEB || page==TAB_ID_PROJECT || page==TAB_ID_MULTI_DEVICE || page==TAB_ID_CALIBRATION || page.StartsWith("plugin.");
        put(Device,remoteWidth,"Device",true);

        x+=dip(5);
        put(Prepare,seg,"Prepare",true);
        sliced=pl && pl->get_partplate_list().get_curr_plate() && pl->get_partplate_list().get_curr_plate()->is_slice_result_valid();
        put(Slice,seg-dip(18),sliced?"View":page==TAB_ID_PREVIEW?"Reslice":"Slice",sliced||(frame->m_slice_btn&&frame->m_slice_btn->IsEnabled()));
        put(SliceMore,dip(18),"",frame->m_slice_option_btn&&frame->m_slice_option_btn->IsEnabled());
        const bool u1=localU1();
        const bool printable=sliced && (u1 ? (pl->get_preview_canvas3D() && frame->print_action_enabled(MainFrame::ePrintPlate))
                                            : (frame->m_print_btn && frame->m_print_btn->IsEnabled()));
        x+=dip(5);put(Print,printWidth-dip(18),"",printable);
        cells.back().text="Print";
        put(PrintMore,dip(18),"",u1 ? sliced : printable && frame->m_print_option_btn && frame->m_print_option_btn->IsEnabled());
        x+=dip(5);put(toolPage?BackToPrepare:MoreViews,nav,"");
    }
    void drawTool(wxDC& dc,const Cell& cell,int i,bool hot,bool grouped){
        auto r=cell.rect;
        auto font=[&](int size,bool bold=false){wxFont f=GetFont();f.SetFaceName("Arial");f.SetPixelSize(wxSize(0,dip(size)));f.SetWeight(bold?wxFONTWEIGHT_BOLD:wxFONTWEIGHT_NORMAL);dc.SetFont(f);};
        // Use the Tools glyph for every dropdown in this bar, including grouped tools.
        auto dropdownArrow=[&](int cx,int cy,const wxColour& ink){
            wxDCFontChanger restore(dc,dc.GetFont());
            wxDCTextColourChanger restoreInk(dc,ink);
            font(16,true);
            auto glyph=dc.GetFont();glyph.SetFaceName("Segoe UI Symbol");dc.SetFont(glyph);
            dc.DrawLabel(wxString(L"\u25BE"),wxRect(cx-dip(7),cy-dip(11),dip(14),dip(22)),wxALIGN_CENTER);
        };
                bool selected=toolActive(i);

                int state=selected?2:!cell.enabled?0:hot?2:1;
                auto& icon=icons[i][state];
                int sz=dip(24);
                if(!icon.IsOk() || icon.GetWidth()!=sz){
                    wxImage im;
                    if(commands[i].svg){
                        if(auto* bmp=originals.load_svg(commands[i].svg,sz*4,sz*4))
                            im=bmp->ConvertToImage();
                    } else im.LoadFile(wxString::FromUTF8(resources_dir())+wxString::Format("/orca_plus/tool%d.png",16+i-plannedStart),wxBITMAP_TYPE_PNG);
                    if(im.IsOk()){
                        // Fit the painted area, independent of each source SVG's viewBox padding.
                        if(!im.HasAlpha())im.InitAlpha();
                        int width=im.GetWidth(),height=im.GetHeight();
                        int x0=width,y0=height,x1=-1,y1=-1;
                        for(int y=0;y<height;++y)for(int x=0;x<width;++x)if(im.GetAlpha(x,y)>36){
                            x0=std::min(x0,x);y0=std::min(y0,y);x1=std::max(x1,x);y1=std::max(y1,y);
                        }
                        if(x1>=x0&&y1>=y0)im=im.GetSubImage(wxRect(x0,y0,x1-x0+1,y1-y0+1));
                        // Keep a small margin around narrow glyphs and normalize the line weight at 4x.
                        const int side=sz*4;
                        int target=std::clamp(int(double(side)*im.GetWidth()/im.GetHeight()),side*2/3,side);
                        im.Rescale(target,side,wxIMAGE_QUALITY_HIGH);
                        wxImage tile(side,side);tile.InitAlpha();memset(tile.GetAlpha(),0,side*side);
                        const int stroke=i>=plannedStart||i==plannedStart-1?0:1;
                        for(int y=0;y<side;++y)for(int x=0;x<target;++x){
                            int best=-1,pixel=0;
                            for(int dy=-stroke;dy<=stroke;++dy)for(int dx=-stroke;dx<=stroke;++dx){
                                if(x+dx<0||x+dx>=target||y+dy<0||y+dy>=side)continue;
                                int at=(y+dy)*target+x+dx;
                                int coverage=im.GetAlpha()[at]-(dx||dy?55:0);
                                if(coverage>best){best=coverage;pixel=at;}
                            }
                            int dst=y*side+x+(side-target)/2;
                            auto* src=im.GetData()+3*pixel;
                            bool accent=src[0]>src[2]+24||src[1]>src[0]+24;
                            auto* rgb=tile.GetData()+3*dst;
                            rgb[0]=rgb[1]=rgb[2]=state==0?83:255;
                            if(state==2&&accent){rgb[1]=153;rgb[2]=107;}
                            tile.GetAlpha()[dst]=static_cast<unsigned char>(std::min(255,best*11/10));
                        }
                        im=tile.Scale(sz,sz,wxIMAGE_QUALITY_BOX_AVERAGE);
                        for(int n=0;n<sz*sz;++n){
                            auto* rgb=im.GetData()+3*n;
                            const auto& tint=(state==2&&rgb[0]-rgb[2]>=22)?toolAccent:toolInk;
                            if(state==0)rgb[0]=rgb[1]=rgb[2]=83;
                            else{rgb[0]=tint.Red();rgb[1]=tint.Green();rgb[2]=tint.Blue();}
                            auto& a=im.GetAlpha()[n];
                            a=static_cast<unsigned char>(std::clamp((int(a)-18)*255/204,0,255));
                        }
                        icon=wxBitmap(im);
                    }
                }
                if(grouped && !members[i].empty()){
                    dropdownArrow(r.GetRight()-dip(5),r.y+dip(5),wxColour("#FF997B"));
                }
                if(state==2&&icon.IsOk()){
                    auto& halo=halos[i];int pad=dip(5);
                    if(!halo.IsOk()||halo.GetWidth()!=sz+pad*2){
                        wxImage src=icon.ConvertToImage();int side=sz+2*pad;
                        wxImage glow(side,side);glow.InitAlpha();glow.SetRGB(wxRect(0,0,side,side),toolGlow.Red(),toolGlow.Green(),toolGlow.Blue());
                        memset(glow.GetAlpha(),0,side*side);
                        if(src.HasAlpha())for(int yy=0;yy<sz;++yy)for(int xx=0;xx<sz;++xx){
                            int alpha=src.GetAlpha(xx,yy);if(alpha<30)continue;
                            for(int dy=-pad;dy<=pad;++dy)for(int dx=-pad;dx<=pad;++dx){
                                auto& p=glow.GetAlpha()[(yy+pad+dy)*side+xx+pad+dx];
                                p=(unsigned char)std::max(int(p),int(alpha*.55*std::exp(-3.*(dx*dx+dy*dy)/(pad*pad))));
                            }
                        }
                        halo=wxBitmap(glow);
                    }
                    dc.DrawBitmap(halo,r.x+(r.width-sz)/2-pad,r.y+(dip(30)-sz)/2+dip(1)-pad,true);
                }
                if(icon.IsOk())dc.DrawBitmap(icon,r.x+(r.width-sz)/2,r.y+(dip(30)-sz)/2+dip(1),true);
                font(9,true);
                dc.SetTextForeground(state==0?wxColour("#707077"):state==2?toolAccent:toolInk);
                wxString name=cell.text;
                if(dc.GetTextExtent(name).x>r.width-dip(2)){
                    if(name=="Transform")name="Trans.";
                    else if(name=="Measure")name="Meas.";
                    else if(name=="Ass. View")name="View";
                    if(dc.GetTextExtent(name).x>r.width-dip(2)){
                        while(name.size()>1&&dc.GetTextExtent(name+".").x>r.width-dip(2))name.RemoveLast();
                        name+=".";
                    }
                }
                dc.DrawText(name,r.x+(r.width-dc.GetTextExtent(name).x)/2,r.y+dip(30));
    }
    wxRect pulseArea() const {
        wxRect strip;
        for(const auto& cell:cells){
            if(cell.action==Print){
                auto area=cell.rect;
                area.width+=dip(18);
                area.Inflate(dip(10));
                strip.Union(area);
            }else if(cell.action==Prepare){
                auto track=cell.rect;
                track.width*=2;
                track.Inflate(dip(6));
                strip.Union(track);
            }
        }
        return strip;
    }
    void draw(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(PlusTheme::color(0)));dc.Clear();
        // Keep the slider and print animations in the same narrow repaint region.
        const auto dirty=GetUpdateRegion().GetBox();
        const bool pulseOnly=!dirty.IsEmpty() && pulseArea().Contains(dirty);
        if(!pulseOnly)layoutCells();
        dc.SetPen(*wxTRANSPARENT_PEN);
        auto font=[&](int size,bool bold=false){wxFont f=GetFont();f.SetFaceName("Arial");f.SetPixelSize(wxSize(0,dip(size)));f.SetWeight(bold?wxFONTWEIGHT_BOLD:wxFONTWEIGHT_NORMAL);dc.SetFont(f);};
        // Use the Tools glyph for every dropdown in this bar, including grouped tools.
        auto dropdownArrow=[&](int cx,int cy,const wxColour& ink){
            wxDCFontChanger restore(dc,dc.GetFont());
            wxDCTextColourChanger restoreInk(dc,ink);
            font(16,true);
            auto glyph=dc.GetFont();glyph.SetFaceName("Segoe UI Symbol");dc.SetFont(glyph);
            dc.DrawLabel(wxString(L"\u25BE"),wxRect(cx-dip(7),cy-dip(11),dip(14),dip(22)),wxALIGN_CENTER);
        };
        auto box=[&](wxRect r,int radius,const wxColour& color,bool accent=false){
            dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(color));
            if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
                gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);
                gc->SetPen(*wxTRANSPARENT_PEN);
                if(accent)gc->SetBrush(gc->CreateLinearGradientBrush(r.x,r.y,r.GetRight(),r.y,PlusTheme::color(PlusTheme::Accent),PlusTheme::color(PlusTheme::Accent+1)));
                else gc->SetBrush(dc.GetBrush());
                gc->DrawRoundedRectangle(r.x,r.y,r.width,r.height,std::min(dip(radius),r.height/2));
            }else dc.DrawRoundedRectangle(r,dip(radius));
        };
        // A single thumb spans the active half, including the dropdown on the right.
        // Editor previews only affect the paint state, never the active page or hit targets.
        const int flash=PlusTheme::highlight;
        const bool previewPrint=flash==6 || flash==14 || flash==15;
        const bool previewSlider=flash==PlusTheme::Slider || flash==PlusTheme::SliderOff || flash==PlusStepSlider::glowIndex;
        const bool showView=sliced;
        const bool activePreview=sliced && page==TAB_ID_PREVIEW;
        const bool activePrepare=!activePreview && ((page==TAB_ID_PREPARE && !assemblyShown) || previewSlider);
        const wxColour sliceBg=PlusTheme::color(PlusTheme::SliderOff);
        const wxColour buttonHover=PlusTheme::color(2);
        const bool hotRight=hover==Slice || hover==SliceMore;
        bool hoverPrepare=false, hoverSlice=false;
        const wxColour activeInk=PlusTheme::color(PlusTheme::Slider).GetLuminance()>.5 ? wxColour("#151515") : *wxWHITE;
        const auto now=GetTickCount64();
        const double phase=(now%2400)*6.283185307/2400.;
        const double pulse=.5-.5*std::cos(phase);
        wxRect thumb;
        wxRegion movingFill;
        for(const auto& cell:cells) if(cell.action==Prepare){
            auto track=cell.rect;track.width*=2;
            auto shadow=track;shadow.Offset(0,dip(2));box(shadow,20,wxColour("#151515"));
            box(track,20,sliceBg);
            const double position=slider.update(activePrepare?0:activePreview?1:-1,now);
            if(position>=0){
                thumb=cell.rect;
                thumb.Offset(int(position*thumb.width+.5),0);
            }
            if(slider.moving){
                if(motion.GetInterval()!=16)motion.Start(16);
                // During the slide an icon can straddle the dark track and the gradient.
                // Match the rounded thumb so each part keeps its own contrasting ink.
                const double radius=thumb.height*.5;
                for(int row=0;row<thumb.height;++row){
                    const double dy=row+.5-radius;
                    const int inset=int(radius-std::sqrt(radius*radius-dy*dy)+.5);
                    movingFill.Union(thumb.x+inset,thumb.y+row,thumb.width-2*inset,1);
                }
            }
            hoverPrepare=!slider.moving && hover==Prepare && !activePrepare;
            hoverSlice=!slider.moving && hotRight && !activePreview;
            if(hoverPrepare || hoverSlice){
                auto half=cell.rect;
                if(hoverSlice)half.Offset(half.width,0);
                box(half,20,buttonHover);
            }
            if(position>=0){
                if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc)))
                    PlusStepSlider::drawThumb(*gc,track,position,!slider.moving && activePreview && hotRight);
            }
            break;
        }
        for(const auto& cell:cells){
            auto r=cell.rect;auto a=cell.action;
            if(pulseOnly && a!=Device && a!=Print && a!=PrintMore && a!=Prepare && a!=Slice && a!=SliceMore &&
               a!=BackToPrepare && a!=MoreViews)continue;
            if(a>=Extension){
                if(size_t(a-Extension)<PlusExtensions::tools.size())drawExtension(dc,r,PlusExtensions::tools[a-Extension],hover==a);
                continue;
            }
            if(a>=Tool && a<Overflow){
                int i=int(a)-Tool;
                if(i==toolCount){
                    dc.SetBrush(wxBrush(wxColour("#707077")));
                    dc.DrawRectangle(r.x+r.width/2,r.y+dip(5),1,r.height-dip(10));continue;
                }
                drawTool(dc,cell,i,hover==a || ((flash==22 || flash==23) && i==0),true);
                continue;
            }
            int group=a==Printer?0:a==Filaments?1:a==Process?2:-1;
            bool open=(a==Overflow&&toolDock&&toolDock->IsShown()) || ((a==MoreViews||a==BackToPrepare) && views && views->IsShown()) || (group>=0 && groups[group] && groups[group]->IsShown()) || (a==Home && home && home->IsShown());
            // The ink follows the thumb as it passes each glyph, including the arrow.
            bool current=(((a==Prepare || a==Slice) && !slider.moving) || a==SliceMore) &&
                thumb.Contains(r.x+r.width/2,r.y+r.height/2);
            current=current ||
                (a==Project&&page==TAB_ID_PROJECT)||
                (a==Device&&(page==TAB_ID_MONITOR||page==TAB_ID_MONITOR_WEB))||(a==MultiDevice&&page==TAB_ID_MULTI_DEVICE)||(a==Calibration&&page==TAB_ID_CALIBRATION);
            bool more=a==SliceMore||a==PrintMore,step=a==Prepare||a==Slice||a==Print||more;
            bool hot=hover==a || (a==Print&&hover==PrintMore) || (a==Home && flash==2);
            if(a==Device && (flash==3 || flash==4))current=true;
            const bool enabled=cell.enabled || previewPrint;
            if(a==Print){
                auto bg=r;bg.width+=dip(18);
                if(!enabled){
                    font(9,true);
                    if(auto glow=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
                        glow->SetPen(*wxTRANSPARENT_PEN);
                        for(int k=0;k<6;++k){
                            auto area=bg;area.Deflate(dip(k));
                            glow->SetBrush(wxBrush(wxColour(255,35,55,int(3+7*pulse))));
                            glow->DrawRoundedRectangle(area.x,area.y,area.width,area.height,area.height*.5);
                        }
                    }
                    dc.SetTextForeground(wxColour(226+int(29*pulse),88+int(42*pulse),93+int(36*pulse)));
                    dc.DrawLabel("Waiting\nfor slice",bg,wxALIGN_CENTER);
                    continue;
                }
                auto shadow=bg;shadow.Offset(0,dip(2));box(shadow,20,wxColour("#151515"));
                box(bg,20,PlusTheme::color(1));
                if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
                    const double rad=bg.height*.5;
                    if(enabled){
                        gc->SetBrush(*wxTRANSPARENT_BRUSH);
                        const auto left = PlusTheme::color(14);
                        const auto right = PlusTheme::color(15);
                        const auto ink = PlusTheme::color(6);
                        const int spread = dip(hot ? 9 : 5 + int(2 * pulse));
                        for(int i=spread;i>0;--i){
                            const double falloff=double(spread-i+1)/spread;
                            const int alpha=int((hot?170.:72.+36.*pulse)*falloff*falloff);
                            gc->SetPen(wxPen(wxColour(ink.Red(),ink.Green(),ink.Blue(),alpha),1));
                            gc->DrawRoundedRectangle(bg.x-i,bg.y-i,bg.width+2*i,bg.height+2*i,rad+i);
                        }
                        gc->SetPen(*wxTRANSPARENT_PEN);
                        gc->SetBrush(gc->CreateLinearGradientBrush(bg.x,0,bg.x+bg.width,0,left,right.ChangeLightness(hot?112:100)));
                    }else{gc->SetBrush(wxBrush(wxColour("#303034")));gc->SetPen(*wxTRANSPARENT_PEN);}
                    gc->DrawRoundedRectangle(bg.x,bg.y,bg.width,bg.height,rad);
                    if(enabled && hot){
                        gc->SetBrush(*wxTRANSPARENT_BRUSH);
                        gc->SetPen(wxPen(wxColour(255,255,255,65),dip(1)));
                        gc->DrawRoundedRectangle(bg.x,bg.y,bg.width,bg.height,rad);
                    }
                }
                dc.SetPen(wxPen(wxColour(enabled?"#335C54":"#77777F"),dip(1)));
                dc.DrawLine(r.x+r.width,r.y+dip(8),r.x+r.width,r.GetBottom()-dip(8));
                dc.SetTextForeground(wxColour(enabled?"#122C22":"#85858B"));
                wxRect top=r;top.height=r.height*55/100;top.y+=dip(2);
                if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
                    const auto ink=dc.GetTextForeground();
                    gc->Translate(top.x+top.width*.5,top.y+top.height*.5);
                    gc->Scale(dip(20)/20.,dip(20)/20.);
                    gc->SetPen(wxPen(ink,dip(2)));gc->SetBrush(*wxTRANSPARENT_BRUSH);
                    const double travel=5.*std::sin(phase);
                    gc->StrokeLine(-7,9,travel,9);
                    gc->Translate(travel,0);
                    gc->DrawRoundedRectangle(-5,-8,10,4,1);
                    gc->DrawRoundedRectangle(-8,-4,16,7,1.5);
                    auto cone=gc->CreatePath();
                    cone.MoveToPoint(-5,3);cone.AddLineToPoint(0,7);cone.AddLineToPoint(5,3);
                    gc->StrokePath(cone);
                }
                font(10,true);auto label=r;label.y+=top.height;label.height-=top.height;
                dc.DrawLabel("Print",label,wxALIGN_CENTER);continue;
            }
            if(a==PrintMore){
                if(!enabled)continue;
                dropdownArrow(r.x+r.width/2,r.y+r.height/2,wxColour("#122C22"));continue;
            }
            const bool sectionOpen=open && (a==Printer || a==Filaments || a==Home || a==Overflow || a==MoreViews);
            const bool accent=current || (open && !sectionOpen);
            if(!step){
                const bool pill=a==Overflow || a==Device || a==MoreViews || a==BackToPrepare;
                auto sh=r;sh.Offset(0,dip(2));box(sh,pill?20:4,wxColour("#151515"));
                if(a==BackToPrepare || (a==Device && current)){
                    const auto glow=a==BackToPrepare?wxColour("#FF3046"):PlusTheme::color(PlusStepSlider::glowIndex);
                    if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc)))
                        PlusStepSlider::drawGlow(*gc,r.x,r.y,r.width,r.height,glow);
                }
                if(a!=BackToPrepare){
                    const auto fill=hot?buttonHover:PlusTheme::color(PlusTheme::InactiveButton);
                    box(r,pill?20:5,sectionOpen?wxColour(plusSectionBarColor):fill,accent);
                }
            }
            wxColour ink(accent?"#151515":cell.enabled?"#EEEEEE":"#747477");
            const bool pulsePrepare=a==Prepare && !accent && showView && (activePreview || slider.moving);
            // The eye stays green whenever the slider leaves View exposed, also on Device.
            const bool pulseSlice=a==Slice && !accent && (showView || cell.text=="Slice" || cell.text=="Reslice");
            const auto& stepBg=((a==Prepare && hoverPrepare) || ((a==Slice || a==SliceMore) && hoverSlice)) ? buttonHover : sliceBg;
            if(pulsePrepare)ink=PlusStepSlider::prepareInk(stepBg,pulse);
            else if(pulseSlice)ink=PlusTheme::sliceInk(stepBg,pulse);
            else if(a==Prepare || a==Slice)
                ink=accent?activeInk:(stepBg.GetLuminance()>.5?*wxBLACK:*wxWHITE);
            dc.SetTextForeground(ink);font(a==Process||step?14:12,a==Process||step);
            if(a==MoreViews || a==BackToPrepare){
                const bool back=a==BackToPrepare;
                auto arrow=toolsArrow(r),main=r;
                if(!webAction)main.width-=arrow.width;
                if(back){
                    box(r,20,wxColour("#AE3546"));
                    if(hover==BackToPrepare){
                        dc.SetClippingRegion(main);box(r,20,wxColour("#EF4254"));dc.DestroyClippingRegion();
                    }
                    if(open||hover==MoreViews){
                        dc.SetClippingRegion(arrow);
                        box(r,20,wxColour("#E54B5E"));
                        dc.DestroyClippingRegion();
                    }
                    dc.SetTextForeground(*wxWHITE);
                }
                font(15,true);
                auto f=dc.GetFont();f.SetFaceName("Segoe UI Symbol");dc.SetFont(f);
                if(!back){main.height=r.height*55/100;main.Offset(0,dip(2));font(18,true);auto gear=dc.GetFont();gear.SetFaceName("Segoe UI Symbol");dc.SetFont(gear);}
                dc.DrawLabel(wxString(back?L"\u00D7":L"\u2699"),main,wxALIGN_CENTER);
                if(!back){
                    main.Offset(0,-dip(2));font(10,true);main.y+=main.height;main.height=r.height-main.height;
                    dc.DrawLabel("Extras",main,wxALIGN_CENTER);
                }
                if(webAction)continue;
                const auto color=dc.GetTextForeground();
                dc.SetPen(wxPen(wxColour(back?"#E7818B":open?"#949499":"#696970"),dip(1)));
                dc.DrawLine(arrow.x,r.y+dip(9),arrow.x,r.GetBottom()-dip(9));
                dropdownArrow(arrow.x+arrow.width/2,r.y+r.height/2,color);
                continue;
            }

            if(step && r.width<dip(60))font(11,true);
            if(a==WebRefresh || a==WebExternal){
                font(22,true);
                auto symbol=dc.GetFont();symbol.SetFaceName("Segoe UI Symbol");dc.SetFont(symbol);
                dc.DrawLabel(wxString(a==WebRefresh?L"\u21BB":L"\u2197"),r,wxALIGN_CENTER);
                continue;
            }
            if(a<=Redo){
                const int cx=r.x+r.width/2,cy=r.y+r.height/2;
                auto point=[&](int x,int y){return wxPoint(cx+dip(x),cy+dip(y));};
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(cell.enabled?*wxWHITE:wxColour("#929296")));
                if(a==Home) {
                    const wxPoint house[]={point(-11,-1),point(0,-11),point(11,-1),point(8,-1),
                        point(8,9),point(3,9),point(3,2),point(-3,2),point(-3,9),point(-8,9),point(-8,-1)};
                    dc.DrawPolygon(11,house);
                } else {
                    const int dir=a==Undo?-1:1;
                    const wxPoint arrow[]={point(8*dir,0),point(-6*dir,-9),point(-6*dir,9)};
                    dc.DrawPolygon(3,arrow);
                }
                continue;
            }
            if(a==Filaments){
                const int n=std::min(10,int(colours.size())),cols=n>5?(n+1)/2:std::max(n,1);
                const int pitch=(r.width-dip(23))/5;
                const int start=r.x+dip(5)+(5-cols)*pitch/2;
                for(int j=0;j<n;++j){
                    auto c=wxColour(wxString::FromUTF8(colours[j]).Left(7));if(!c.IsOk())c=wxColour("#999999");
                    wxPoint mid(start+j%cols*pitch+pitch/2,r.y+r.height/2+(n>5?(j<cols?-dip(10):dip(10)):0));
                    int rad=std::min(dip(n>5?9:10),pitch/2);{
                        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::CreateFromUnknownDC(dc));
                        if(gc){
                            gc->SetBrush(wxBrush(c));
                            auto path=gc->CreatePath();path.AddCircle(mid.x,mid.y,rad);
                            gc->FillPath(path);
                        }else{
                            dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(c));dc.DrawCircle(mid,rad);
                        }
                    }
                    font(j<9?12:11,true);dc.SetFont(dc.GetFont().Bold());dc.SetBackgroundMode(wxTRANSPARENT);dc.SetTextForeground(c.GetLuminance()>0.60?*wxBLACK:*wxWHITE);
                    dc.DrawLabel(wxString::Format("%d",j+1),wxRect(mid.x-rad,mid.y-rad,rad*2,rad*2),wxALIGN_CENTER);
                }
            }else if(!cell.text.empty()){
                auto l=r;l.Deflate(dip(2),0);
                if(a==Printer){
                    font(12,true);
                    if(printerCover.IsOk()){dc.DrawBitmap(printerCover,l.x+dip(2),r.y+(r.height-printerCover.GetHeight())/2,true);l.x+=dip(31);l.width-=dip(31);}
                    l.width-=dip(13);
                }
                if(a==Prepare || a==Slice || a==Device || a==MultiDevice || a==Calibration || a==Project || a==Overflow){
                    const bool view = a==Slice && showView;
                    if(view){
                        // Balance the rounded left end against the arrow without moving either hit target.
                        l.x+=dip(12);
                        l.width-=dip(12);
                    }
                    auto drawContent=[&](wxRect label,const wxColour& color,bool pulsing,const wxRegion* clip){
                        int x=label.x+label.width/2,y=r.y+r.height*29/100,u=dip(4);
                        dc.SetBrush(*wxTRANSPARENT_BRUSH);dc.SetPen(wxPen(color,std::max(1,dip(2))));
                        if(a==Prepare||a==Slice||a==Device||a==Overflow){
                            if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
                                if(clip)gc->Clip(*clip);
                                gc->Translate(x,y+.5);gc->Scale(dip(20)/20.,dip(20)/20.);
                                // The graphics transform already scales both the path and its pen.
                                const wxPen iconPen(color,(a==Prepare || a==Slice)?2:dip(2));
                                auto strokeIcon=[&](const wxGraphicsPath& path){
                                    if(pulsing){
                                        for(int width:{9,5}){
                                            const int alpha=int((width==9?34:60)*(.35+.65*pulse));
                                            gc->SetPen(wxPen(wxColour(color.Red(),color.Green(),color.Blue(),alpha),width));
                                            gc->StrokePath(path);
                                        }
                                        gc->SetPen(iconPen);
                                    }
                                    gc->StrokePath(path);
                                };
                                gc->SetPen(iconPen);gc->SetBrush(*wxTRANSPARENT_BRUSH);
                                if(view){
                                    // Use the same 20 DIP canvas and vertical centre as the Prepare cube.
                                    auto eye=gc->CreatePath();
                                    eye.MoveToPoint(-10,.5);
                                    eye.AddCurveToPoint(-4,-7.5,4,-7.5,10,.5);
                                    eye.AddCurveToPoint(4,8.5,-4,8.5,-10,.5);
                                    eye.CloseSubpath();
                                    strokeIcon(eye);
                                    gc->SetBrush(wxBrush(color));
                                    gc->DrawEllipse(-2.8,-2.3,5.6,5.6);
                                }else if(a==Overflow){
                                    gc->DrawRoundedRectangle(-9,-9,7,7,1.3);
                                    gc->DrawEllipse(2,-9,7,7);
                                    auto triangle=gc->CreatePath();
                                    triangle.MoveToPoint(-5.5,1.5);
                                    triangle.AddLineToPoint(-9.5,8.5);
                                    triangle.AddLineToPoint(-1.5,8.5);
                                    triangle.CloseSubpath();
                                    gc->StrokePath(triangle);
                                    gc->StrokeLine(2,5.5,9,5.5);
                                    gc->StrokeLine(5.5,2,5.5,9);
                                }else if(a==Device){
                                    gc->DrawRoundedRectangle(-14,-8,28,11,1.5);
                                    gc->StrokeLine(0,3,0,8);gc->StrokeLine(-6,8,6,8);
                                }else{
                                    auto path=gc->CreatePath();
                                    path.MoveToPoint(0,-8);path.AddLineToPoint(8,-4);
                                    path.AddLineToPoint(8,5);path.AddLineToPoint(0,9);
                                    path.AddLineToPoint(-8,5);path.AddLineToPoint(-8,-4);path.CloseSubpath();
                                    path.MoveToPoint(-8,-4);path.AddLineToPoint(0,0);path.AddLineToPoint(8,-4);
                                    path.MoveToPoint(0,0);path.AddLineToPoint(0,9);
                                    if(a==Slice){path.MoveToPoint(-8,.5);path.AddLineToPoint(0,4.5);path.AddLineToPoint(8,.5);}
                                    strokeIcon(path);
                                }
                            }
                        }
                        else if(a==MultiDevice){for(int dx:{-2,0})for(int dy:{-2,0})dc.DrawRectangle(x+dx*u,y+dy*u,2*u-1,2*u-1);}
                        else if(a==Project){dc.DrawRoundedRectangle(x-2*u,y-u,4*u,3*u,2);dc.DrawLine(x-2*u,y-u,x-2*u,y-2*u);dc.DrawLine(x-2*u,y-2*u,x,y-2*u);dc.DrawLine(x,y-2*u,x+u,y-u);}
                        else if(a==Calibration){for(int j=-1;j<2;++j){dc.DrawLine(x-2*u,y+j*u,x+2*u,y+j*u);dc.DrawCircle(x-j*u,y+j*u,std::max(1,u/2));}}
                        else {dc.DrawLine(x-2*u,y+2*u,x+u,y-u);dc.DrawCircle(x+u,y-u,u);dc.DrawLine(x-2*u,y-2*u,x+2*u,y+2*u);}
                        label.y+=r.height*55/100;label.height-=r.height*55/100;font(10,true);
                        wxString txt=cell.text;
                        txt.Replace("\n"," ");
                        if(dc.GetTextExtent(txt).x>label.width)font(8,true);
                        if(pulsing){
                            if(auto gc=std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::CreateFromUnknownDC(dc))){
                                if(clip)gc->Clip(*clip);
                                gc->SetFont(dc.GetFont(),wxColour(color.Red(),color.Green(),color.Blue(),int(12+24*pulse)));
                                double w=0.,h=0.;
                                gc->GetTextExtent(txt,&w,&h);
                                for(int dx:{-1,0,1})for(int dy:{-1,0,1})if(dx || dy)
                                    gc->DrawText(txt,label.x+(label.width-w)/2+dx*dip(1),label.y+(label.height-h)/2+dy*dip(1));
                            }
                        }
                        if(clip)dc.SetDeviceClippingRegion(*clip);
                        dc.SetTextForeground(color);
                        dc.DrawLabel(txt,label,wxALIGN_CENTER);
                        if(clip)dc.DestroyClippingRegion();
                    };
                    if(slider.moving && (a==Prepare || a==Slice)){
                        wxRegion exposed(r);
                        exposed.Subtract(movingFill);
                        if(!exposed.IsEmpty())drawContent(l,ink,pulsePrepare || pulseSlice,&exposed);
                        if(movingFill.Contains(r)!=wxOutRegion)drawContent(l,activeInk,false,&movingFill);
                    }else drawContent(l,ink,pulsePrepare || pulseSlice,nullptr);
                    continue;
                }
                dc.DrawLabel(wxControl::Ellipsize(cell.text,dc,wxELLIPSIZE_END,std::max(l.width,1)),l,wxALIGN_CENTER);
            }
            if(a==Printer||a==Filaments||more){
                if(more){
                    dc.SetPen(wxPen(wxColour(accent?"#573934":"#97979E"),dip(1)));
                    dc.DrawLine(r.x,r.y+dip(8),r.x,r.GetBottom()-dip(8));
                    dc.SetPen(*wxTRANSPARENT_PEN);
                    ink=accent?activeInk:(stepBg.GetLuminance()>.5?*wxBLACK:*wxWHITE);
                }
                dropdownArrow(r.GetRight()-dip(more?9:8),r.y+r.height/2,ink);
            }
        }
    }
    void click(wxMouseEvent& e) {
        auto* pl=frame->plater();
        if (!pl || !wxGetApp().preset_bundle) return;
        const int a=find(e.GetPosition());
        if (a<0) return;
        wxRect anchor;
        for (auto& cell:cells) if (a==cell.action || (a==MoreViews && cell.action==BackToPrepare)) {
            if (!cell.enabled) return;
            anchor=cell.rect;
        }
        if(a==Overflow && toolDock && toolDock->IsShown() && !toolDock->isPinned())return;
        dispatch(a,anchor);
    }
    void dispatch(int a,wxRect anchor) {
        if(a>=Extension){
            if(size_t(a-Extension)<PlusExtensions::tools.size())launchExtension(PlusExtensions::tools[a-Extension]);
            return;
        }
        auto* pl=frame->plater();
        if(!pl || !wxGetApp().preset_bundle) return;
        auto& presets=*wxGetApp().preset_bundle;

        auto send=[](wxWindow* button) {
            if (!button || !button->IsEnabled()) return;
            wxCommandEvent event(wxEVT_BUTTON,button->GetId());
            event.SetEventObject(button); button->GetEventHandler()->ProcessEvent(event);
        };
        std::vector<PlusChoice> rows;
        wxString title;
        int width=248,columns=1;
        auto entry=[&](wxString text,std::function<void()> fn,bool current=false,wxColour colour=wxNullColour) {
            rows.push_back({text,fn,colour,current});
        };
        if(a>=Tool && a<Overflow){
            const int i=a-Tool;
            if(i>=toolCount)return;
            if(members[i].empty()){tool(i,true);return;}
            for(int j:members[i]){
                PlusChoice row{commands[j].label};
                if(tool(j))row.run=[this,j]{
                    const std::string id=commands[j].id;
                    recent.erase(std::remove(recent.begin(),recent.end(),id),recent.end());
                    recent.insert(recent.begin(),id);
                    tool(j,true);
                };
                rows.push_back(row);
            }
            new PlusDropdown(this,ClientToScreen(wxPoint(anchor.x,anchor.GetBottom()+1)),groupName[i],std::move(rows),190,1);
            return;
        }
        switch (a) {
        case Overflow:{
            if(toolDock&&toolDock->IsShown()){toolDock->dismiss();Refresh(false);return;}
            auto* dock=new PlusFlyout(this,"Tools");toolDock=dock;
            dock->lockAnchor();
            dock->SetBackgroundColour(PlusTheme::color(0));
            dock->Bind(wxEVT_PAINT,[dock](wxPaintEvent&){
                wxAutoBufferedPaintDC dc(dock);dc.SetBackground(wxBrush(PlusTheme::color(0)));dc.Clear();
                dc.SetTextForeground(*wxWHITE);dc.SetFont(dock->GetFont().Bold());
                dc.DrawLabel("TOOLS",wxRect(dock->FromDIP(10),0,dock->FromDIP(80),dock->FromDIP(28)),wxALIGN_CENTER_VERTICAL);
            });
            auto* outer=new wxBoxSizer(wxVERTICAL);outer->AddSpacer(dip(29));
            auto visible=toolbarOrder(false);
            int cols=std::max(1,std::min((int(visible.size())+2)/3,std::max(1,(GetClientSize().x-dip(24))/dip(68))));
            auto* grid=new wxGridSizer(cols,dip(3),dip(3));
            auto weak=wxWeakRef<PlusWorkspace>(this);
            for(int i:visible)if(i>=0&&i<toolCount){
                auto* btn=new wxPanel(dock,wxID_ANY,wxDefaultPosition,wxSize(dip(65),dip(46)),wxBORDER_NONE);
                btn->SetBackgroundStyle(wxBG_STYLE_PAINT);btn->SetToolTip(toolHelp(i));
                btn->Bind(wxEVT_PAINT,[weak,btn,i](wxPaintEvent&){
                    wxAutoBufferedPaintDC dc(btn);dc.SetBackground(wxBrush(PlusTheme::color(0)));dc.Clear();
                    if(!weak || weak->IsBeingDeleted())return;
                    bool hot=btn->GetScreenRect().Contains(wxGetMousePosition());
                    auto r=btn->GetClientRect();r.Deflate(0,btn->FromDIP(3));
                    weak->drawTool(dc,Cell{r,Action(Tool+i),commands[i].label,weak->tool(i)},i,hot,false);
                });
                btn->Bind(wxEVT_ENTER_WINDOW,[btn](wxMouseEvent&){btn->Refresh(false);});
                btn->Bind(wxEVT_LEAVE_WINDOW,[btn](wxMouseEvent&){btn->Refresh(false);});
                btn->Bind(wxEVT_LEFT_DOWN,[weak,dock,i](wxMouseEvent&){
                    if(!weak || !weak->tool(i))return;
                    if(!dock->isPinned())dock->dismiss();
                    weak->tool(i,true);
                });
                grid->Add(btn,0,wxEXPAND);
            }
            else if(i>=toolCount){
                const auto& item=PlusExtensions::tools[i-toolCount];
                auto* btn=new wxPanel(dock,wxID_ANY,wxDefaultPosition,wxSize(dip(65),dip(46)),wxBORDER_NONE);
                btn->SetBackgroundStyle(wxBG_STYLE_PAINT);btn->SetToolTip(item.label);
                btn->Bind(wxEVT_PAINT,[weak,btn,item](wxPaintEvent&){
                    wxAutoBufferedPaintDC dc(btn);dc.SetBackground(wxBrush(PlusTheme::color(0)));dc.Clear();
                    if(weak)weak->drawExtension(dc,btn->GetClientRect(),item,btn->GetScreenRect().Contains(wxGetMousePosition()));
                });
                btn->Bind(wxEVT_ENTER_WINDOW,[btn](wxMouseEvent&){btn->Refresh(false);});
                btn->Bind(wxEVT_LEAVE_WINDOW,[btn](wxMouseEvent&){btn->Refresh(false);});
                btn->Bind(wxEVT_LEFT_DOWN,[weak,item](wxMouseEvent&){
                    if(!weak)return;
                    weak->launchExtension(item);
                });
                grid->Add(btn,0,wxEXPAND);
            }
            outer->Add(grid,1,wxEXPAND|wxALL,dip(5));dock->SetSizerAndFit(outer);
            closeToolsAfter=GetTickCount64()+500;
            dock->attach(this,ClientToScreen(wxPoint(std::clamp(anchor.x+anchor.width/2-dock->GetSize().x/2,0,std::max(0,GetClientSize().x-dock->GetSize().x)),GetClientSize().y)));
            Refresh(false);return;
        }
        case Prepare:
        case BackToPrepare:
            if(assembly()){
                pl->get_assmeble_canvas3D()->get_gizmos_manager().reset_all_states();
                pl->select_view_3D("3D");
                auto* view=pl->get_view3D_canvas3D();
                view->get_gizmos_manager().reset_all_states();view->reload_scene(true);
                Refresh(false);return;
            }
            if(views && !views->isPinned())views->dismiss();
            frame->select_tab(TAB_ID_PREPARE);return;
        case MoreViews:{
            if(views&&views->IsShown()){views->dismiss();Refresh(false);return;}
            title="Extras";width=255;
            entry("Library",[this,anchor]{
                dispatch(Prepare,anchor);
                wxGetApp().CallAfter([]{
                    PlusSvgLibrary::addToPlate(PlusSvgLibrary::Anchor::Toolbar);
                });
            });
            rows.back().glyph=L"\u2605";
            entry("Project",[this,anchor]{dispatch(Project,anchor);},page==TAB_ID_PROJECT);
            rows.back().glyph=L"\u25A4";
#ifdef SLIC3R_CAD
            if(book->GetPageByName(TAB_ID_DESIGN)){
                entry("Orca CAD",[this]{book->SelectPageByName(TAB_ID_DESIGN);},page==TAB_ID_DESIGN);
                rows.back().glyph=L"\u25C7";
            }
#endif
            const bool bambu=wxGetApp().preset_bundle && wxGetApp().preset_bundle->is_bbl_vendor();
            if(bambu && book->GetPageByName(TAB_ID_CALIBRATION)){
                entry("Flow",[this,anchor]{dispatch(Calibration,anchor);},page==TAB_ID_CALIBRATION);
                rows.back().glyph=L"\u224B";rows.back().bambu=true;
            }
            if(bambu && book->GetPageByName(TAB_ID_MULTI_DEVICE)){
                entry("Multi Device",[this,anchor]{dispatch(MultiDevice,anchor);},page==TAB_ID_MULTI_DEVICE);
                rows.back().glyph=L"\u25A6";rows.back().bambu=true;
            }
            if(bambu && pl&&(page==TAB_ID_PREPARE||page==TAB_ID_PREVIEW)&&filament_group_popup_available()){
                entry(_L("Filament-Saving Mode"),[this,anchor]{dispatch(Saving,anchor);});
                rows.back().glyph=L"\u25CE";rows.back().bambu=true;
            }
            rows.back().divider=true;
            const size_t beforePlugins=rows.size();
            // Extras is navigation to Nightly's original Pages tabs, not an execution host.
        // A package can also register Script tools and slicing hooks independently.
        for(const auto& capability:frame->plugin_pages().registered_pages()){
                const auto id=wxString::FromUTF8("plugin."+capability.plugin_key+"."+capability.name);
                entry(wxString::FromUTF8(capability.name),[this,capability]{frame->plugin_pages().select_page(capability);},page==id);
                rows.back().glyph=L"\u25C8";rows.back().plugin=true;
            }
            if(rows.size()==beforePlugins)rows.back().divider=false;
            break;
        }
        case Home: {
            if(home && home->IsShown()) {home->dismiss();Refresh(false);return;}
            title="Home";width=270;
            auto file=PlusDropdown::fromMenu(frame,frame->m_topbar->GetFileMenu());
            PlusDropdown::Choices sub;

            bool first=true;
            for(auto& row:file) {
                if(row.label==_L("Quit")) continue;
                if(row.label.StartsWith(_L("Publish 3MF")) || row.label==_L("Import") || rows.size()>=5) first=false;
                if(first && row.label!=_L("New Window")) rows.push_back(row);else sub.push_back(row);
            }
            if(!rows.empty()) rows.back().divider=true;
            auto other=PlusDropdown::fromMenu(frame,frame->m_topbar->GetTopMenu());
            for(auto& item:other)
                if(item.label!=_L("Calibration") && item.label!=_L_CONTEXT("Edit", "Menu") && item.label!=_L("View") && item.label!=_L("Plugins") &&
                   item.label!=_L("Preferences") && item.label!=_L("Help")) sub.push_back(item);
            rows.push_back({_L("File"),{},wxNullColour,false,{},[sub]{return sub;}});
            for(auto label:{_L_CONTEXT("Edit", "Menu"),_L("View"),_L("Plugins"),_L("Preferences"),_L("Help")}) {
                if(label==_L("Plugins"))rows.push_back({_L("Calibration"),{},wxNullColour,false,{},[this]{
                return PlusDropdown::fromMenu(frame,frame->m_topbar->GetCalibMenu());
            }});
                for(auto& item:other) if(item.label==label){
                    rows.push_back(item);
                    if(label==_L("Plugins") && item.submenu){
                        rows.back().submenu=[original=item.submenu]{
                            auto entries=original();
                            entries.push_back({"Open Plugins Folder",[]{
                                wxLaunchDefaultApplication(wxString::FromUTF8(data_dir())+"/orca_plugins");
                            }});
                            return entries;
                        };
                    }
                    if(label==_L("View") && item.submenu){
                        rows.back().submenu=[original=item.submenu]{
                            auto entries=original();
                            entries.erase(std::remove_if(entries.begin(),entries.end(),[](const PlusChoice& row){
                                return row.label==_L("Customize Toolbar...");
                            }),entries.end());
                            return entries;
                        };
                    }
                }
                if(label==_L("View") || label==_L("Help")) rows.back().divider=true;
            }
            PlusChoice prefs{"Orca PLUS Preferences",[]{wxGetApp().open_preferences(PreferencesTab::OrcaPlus);}};
            PlusChoice theme{"Theme Editor",[]{wxGetApp().open_preferences(PreferencesTab::OrcaPlus,"plus_theme_editor");}};
            theme.glyph=L"\uE790";
            static BitmapCache mark;
            if(auto* logo=mark.load_svg("orca_plus_mark",dip(20),dip(20)))prefs.brand=*logo;
            rows.push_back({_L("Customize Toolbar..."),[owner=frame]{if(owner && !owner->IsBeingDeleted())plusCustomizeToolbar(owner);}});
            rows.back().glyph=L"\uE713";
            theme.brand=prefs.brand;theme.glyph.clear();
            rows.push_back(theme);
            rows.push_back(prefs);
            rows.back().divider=true;
            PlusChoice orca{"Orca Cloud"};orca.provider=ORCA_CLOUD_PROVIDER;rows.push_back(orca);
            rows.back().web=[this]{openCloud(false);};
            auto* cfg=wxGetApp().app_config;
            if(cfg && cfg->has_cloud_provider(BBL_CLOUD_PROVIDER)) {
                PlusChoice bambu{"Bambu Cloud"};bambu.provider=BBL_CLOUD_PROVIDER;rows.push_back(bambu);
                rows.back().web=[this]{openCloud(true);};
            }
            rows.back().divider=true;
            rows.push_back({"Close Instance",[this]{closeAction(false);}});
            rows.push_back({"Close Orca PLUS",[this]{closeAction(true);}});
            for(auto& row:rows)if(row.provider.empty() && !row.brand.IsOk() && row.glyph.empty())
                row.glyph=row.label==_L("Preferences")?L"\uE713":row.label==_L("Help")?L"\uE897":
                    row.label==_L("View")?L"\uE890":row.label==_L_CONTEXT("Edit","Menu")?L"\uE70F":row.label==_L("Plugins")?L"\uE74C":
                    row.label==_L("Calibration")?L"\uE9E9":row.label=="Close Instance"?L"\uE8BB":row.label=="Close Orca PLUS"?L"\uE7E8":
                    row.label==_L("New Project")?L"\uE710":row.label.StartsWith(_L("Open Project"))?L"\uE8E5":
                    row.label==_L("Recent files")?L"\uE81C":row.label.StartsWith(_L("Save Project as"))?L"\uE792":
                    row.label==_L("Save Project")?L"\uE74E":L"\uE8B7";
            break;
        }
        case Undo: if (pl->can_undo()) pl->undo();return;
        case Redo: if (pl->can_redo()) pl->redo();return;
        
        case Preview: frame->select_tab(TAB_ID_PREVIEW);return;
        case MultiDevice: book->SelectPageByName(TAB_ID_MULTI_DEVICE);return;
        case Device: frame->select_tab(book->GetPageByName(TAB_ID_MONITOR)?TAB_ID_MONITOR:TAB_ID_MONITOR_WEB);return;
        case Project: frame->select_tab(TAB_ID_PROJECT);return;
        case Calibration:
            if (book->GetPageByName(TAB_ID_CALIBRATION)) frame->select_tab(TAB_ID_CALIBRATION);
            else PopupMenu(frame->m_topbar->GetCalibMenu(),anchor.x,anchor.GetBottom());
            return;
        case Saving:{
            auto* popup=frame->m_filament_group_popup;
            auto* plate=pl->get_partplate_list().get_curr_plate();
            if(!popup||!plate||!filament_group_popup_available()||popup->CloseOnToggle())return;
            auto* marker=new wxWindow(this,wxID_ANY,anchor.GetPosition(),anchor.GetSize());
            marker->Hide();
            popup->PopupBelow(marker,pl,plate,frame->m_slice_select==0);
            marker->Destroy();return;
        }
        case Slice:
            if(auto* plate=pl->get_partplate_list().get_curr_plate();plate && plate->is_slice_result_valid())frame->select_tab(TAB_ID_PREVIEW);
            else send(frame->m_slice_btn);
            return;
        case SliceMore:{
            title=_L("Slice");width=170;
            entry(_L("Slice plate"),[this]{sliceFromMenu(false);},frame->m_slice_select==slicePlateMode);
            entry(_L("Slice all"),[this]{sliceFromMenu(true);},frame->m_slice_select==sliceAllMode);
            break;
        }
        case PrintMore:{
            if(localU1()){
                // The main segment opens pre-print. The arrow only lists file exports.
                width=226;
                for(auto action:frame->available_print_actions()){
                    if(action!=MainFrame::eExportGcode && action!=MainFrame::eExportSlicedFile)continue;
                    const bool gcode=action==MainFrame::eExportGcode;
                    entry(gcode ? _L("Export G-code file") : _L("Export plate sliced file"),[this,action,gcode]{
                        auto* pl=frame->plater();
                        if(!pl || !localU1() || !frame->print_action_enabled(action))return;
                        if(gcode)wxPostEvent(pl,SimpleEvent(EVT_GLTOOLBAR_EXPORT_GCODE));
                        else wxPostEvent(pl,SimpleEvent(EVT_GLTOOLBAR_EXPORT_SLICED_FILE));
                    });
                }
                break;
            }
            wxWindow* button=frame->m_print_btn;
            if(!button)return;
            auto pt=ClientToScreen(wxPoint(anchor.GetRight()+1,anchor.GetBottom()+1));
            wxWindow* marker=new wxWindow(button,wxID_ANY,button->ScreenToClient(pt),wxSize(1,1),0,"OrcaPlusArrowAnchor");
            marker->SetBackgroundColour(PlusTheme::color(14));
            marker->SetForegroundColour(PlusTheme::color(15));
            marker->Hide();
            send(frame->m_print_option_btn);
            marker->Destroy();return;
        }
        case Print:
            if(localU1())printU1();
            else send(frame->m_print_btn);
            return;

        case Printer: case Filaments: case Process: {
            if(a==Process && extensionPanel)extensionPanel->dismiss();
            if(!groups[0] && !PlusSection::split(pl,groups)) {
                wxLogWarning("Orca PLUS: unexpected sidebar layout");return;
            }
            int index=a==Printer?0:a==Filaments?1:2;
            if(groups[index]) {
                groups[index]->joinButton(anchor.GetSize());
                groups[index]->toggle(this,ClientToScreen(wxPoint(index==2?0:anchor.x,GetClientSize().y)));
                Refresh(false);
            }
            return;
        }
        case Plate: case Nozzle: return;
        case Viewport:
            title="Viewport";width=210;
            for (auto dir:{"top","front","right","left","rear","bottom","plate"}) {
                auto label=wxString::FromUTF8(dir);
                entry(label.Capitalize(),[pl,dir]{pl->select_view(dir);});
            }
            entry(_L("Zoom to selection"),[pl]{if(auto* c=pl->get_current_canvas3D()) c->zoom_to_selection();});
            break;
        }
        if(rows.empty()) entry(_L("Not available"),{});
        const int menuX=a==MoreViews ? std::max(0,GetClientSize().x-dip(width)) :
                        a==PrintMore ? std::max(0,anchor.GetRight()+1-dip(width)) : anchor.x;
        auto* menu=new PlusDropdown(this,ClientToScreen(wxPoint(menuX,a==MoreViews?GetClientSize().y:anchor.GetBottom()+1)),title,std::move(rows),width,columns);
        if(a==Home) {home=menu;menu->joinButton(anchor.GetSize());Refresh(false);}
        if(a==MoreViews){views=menu;menu->joinButton(anchor.GetSize());Refresh(false);}
    }
public:
    friend void plusOpenBugReport();
    friend nlohmann::json run_plus_tool(const nlohmann::json&);
    PlusWorkspace(wxWindow* parent,MainFrame* owner,std::function<void(int)> action,std::function<bool(bool)> enabled)
        :wxPanel(parent,wxID_ANY,wxDefaultPosition,wxDefaultSize,wxBORDER_NONE),
         webAction(std::move(action)),canNavigate(std::move(enabled)),frame(owner),book(nullptr),clock(this),footer(nullptr){
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetFont(Label::Body_12);
        SetMinSize(wxSize(-1,dip(barHeight)));
        Bind(wxEVT_PAINT,&PlusWorkspace::draw,this);
        Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent& e){
            int a=find(e.GetPosition());
            if(a==Home || a==Undo || a==Redo)webAction(a);
            else if(a==WebRefresh)webAction(3);
            else if(a==WebExternal)webAction(4);
            else if(a==BackToPrepare)webAction(5);
        });
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            int a=find(e.GetPosition());
            if(hover==a)return;
            hover=a;
            if(a<0)UnsetToolTip();
            else SetToolTip(a==Home?"Home":a==Undo?"Back":a==Redo?"Forward":
                            a==WebRefresh?"Refresh":a==WebExternal?"Open in browser":"Close tab");
            Refresh(false);
        });
        Bind(wxEVT_LEAVE_WINDOW,[this](wxMouseEvent&){hover=-1;UnsetToolTip();Refresh(false);});
    }
    PlusWorkspace(MainFrame* owner,Notebook* notebook,std::function<void(bool)> close,std::function<void(bool)> cloud)
        :wxPanel(notebook->GetBtnsListCtrl(),wxID_ANY,wxDefaultPosition,wxDefaultSize,wxBORDER_NONE),
         windowStyle(std::make_unique<PlusWindowStyle>()),frame(owner),book(notebook),closeAction(std::move(close)),clock(this) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        openCloud=std::move(cloud);
        SetName("Orca PLUS Workspace");
        auto* cfg=wxGetApp().app_config;
        if(cfg)cfg->set("app","single_instance","false");
        long step=5;
        if(cfg&&wxString::FromUTF8(cfg->get("toolbar","wheel_step")).ToLong(&step))ImGui::PlusWheelStep=.1f*std::clamp(step,1L,50L);
        if(cfg && cfg->get("toolbar","plus_navigation").empty()){
            cfg->set("left_mouse_drag_action","2");
            cfg->set("middle_mouse_drag_action","1");
            cfg->set("right_mouse_drag_action","2");
            cfg->set("toolbar","plus_navigation","1");
        }
        Bind(wxEVT_MENU,[this](wxCommandEvent& event) {
            if((page!=TAB_ID_PREPARE && page!=TAB_ID_PREVIEW) || !frame->plater()) return;
            if(event.GetString()=="ToggleProcess"){
                auto* dock=groups[2].get();
                waitForProcessLeave=dock && dock->IsShown();
                processKeyboard=!waitForProcessLeave;
                hideAfter=::GetTickCount64()+600;
                dispatch(Process,wxRect());
                return;
            }
            int a=event.GetString()=="Process"?Process:Viewport;
            if(a==Process&&groups[2]&&groups[2]->IsShown()){hideAfter=::GetTickCount64()+500;return;}
            auto origin=ScreenToClient(wxPoint(event.GetInt(),int(event.GetExtraLong())));
            const bool compact=frame->plater()->GetClientSize().x<dip(1050);
            origin.y-=dip(32);
            dispatch(a,wxRect(origin,wxSize(dip(compact?126:176),dip(32))));
        },GetId());
        SetFont(Label::Body_12);
        footer=new wxPanel(owner,wxID_ANY,wxDefaultPosition,wxSize(-1,dip(28)),wxBORDER_NONE);
        footer->SetBackgroundStyle(wxBG_STYLE_PAINT);
        footer->Hide();
        owner->GetSizer()->Add(footer,0,wxEXPAND);
        footer->Bind(wxEVT_PAINT,&PlusWorkspace::drawFooter,this);
        GetParent()->Bind(wxEVT_SIZE,&PlusWorkspace::hostSize,this);
        Bind(wxEVT_PAINT,&PlusWorkspace::draw,this);
        wxWeakRef<wxPopupWindow> tip(new wxPopupWindow(this,wxBORDER_NONE));
        tip->SetBackgroundStyle(wxBG_STYLE_PAINT);
        tip->SetFont(GetFont());
        tip->Bind(wxEVT_PAINT,[tip](wxPaintEvent&){
            if(!tip)return;
            wxAutoBufferedPaintDC dc(tip.get());
            dc.SetBackground(wxBrush(wxColour("#16161A")));dc.Clear();
            dc.SetFont(tip->GetFont());dc.SetTextForeground(wxColour("#F2F2F5"));
            auto text=tip->GetName(),title=text.BeforeFirst('\n');
            int start=title.Find('(');if(start<0)start=title.Find('[');
            if(start<0){dc.DrawLabel(text,tip->GetClientRect(),wxALIGN_CENTER);return;}
            auto key=title.Mid(start).Upper();title=title.Left(start);
            auto area=tip->GetClientRect();
            int height=dc.GetCharHeight(),x=dc.GetTextExtent(title).x;
            auto font=dc.GetFont();dc.SetFont(font.Bold());
            int left=(area.width-x-dc.GetTextExtent(key).x)/2;
            dc.SetFont(font);dc.DrawText(title,left,6);
            dc.SetFont(font.Bold());dc.SetTextForeground(wxColour("#234A78"));
            for(auto d:{-1,1}){dc.DrawText(key,left+x+d,6);dc.DrawText(key,left+x,6+d);}
            dc.SetTextForeground(wxColour("#66BAFF"));dc.DrawText(key,left+x,6);
            dc.SetFont(font);dc.SetTextForeground(wxColour("#F2F2F5"));
            area.y=6+height;area.height-=area.y;
            dc.DrawLabel(text.AfterFirst('\n'),area,wxALIGN_CENTER_HORIZONTAL|wxALIGN_TOP);
        });
        Bind(wxEVT_LEFT_DOWN,[this,tip](wxMouseEvent& e){
            if(tip && !tip->IsBeingDeleted())tip->Hide();
            click(e);
        });
        Bind(wxEVT_MOTION,[this,tip](wxMouseEvent& e){
            int i=find(e.GetPosition());
            if(i==hover)return;
            hover=i;Refresh(false);
            if(!tip || tip->IsBeingDeleted())return;
            tip->Hide();
            if(e.LeftIsDown())return;
            if(i==Overflow){
                if(!toolDock||!toolDock->IsShown())for(auto& cell:cells)if(cell.action==Overflow){dispatch(Overflow,cell.rect);break;}
                return;
            }
            wxString label;
            if(i>=Extension&&size_t(i-Extension)<PlusExtensions::tools.size())label=PlusExtensions::tools[i-Extension].label;
                else if(i>=Tool && i<Tool+toolCount)label=toolHelp(i-Tool);
            else if(i==MoreViews)label="EXTRAS\nOpen project, printer services and plugins.";
            else if(i==BackToPrepare)label="CLOSE\nReturn to Prepare.";
            else if(i==Printer)label="PRINTER\n"+wxString::FromUTF8(coverPreset);
            else if(i==Filaments)label="FILAMENTS\nChoose materials and colors.";
            else if(i==Home)label="HOME\nOpen files, preferences and cloud accounts.";
            else if(i==Undo)label="UNDO\nReverse the last change.";
            else if(i==Redo)label="REDO\nRestore the last undone change.";
            else if(i==Prepare)label="PREPARE\nArrange and edit objects on the plate.";
            else if(i==Device)label="DEVICE\nMonitor and control your printer.";
            else if(i==Print)label="PRINT\nSend the sliced plate to your printer.";
            else if(i==PrintMore)label=localU1()?"EXPORT\nSave the sliced plate to a file.":"PRINT OPTIONS\nChoose how to send or export the print.";
            else if(i==SliceMore)label="SLICE OPTIONS\nSelect the slicing scope.";
            else if(i==Slice){
                for(auto& cell:cells)if(cell.action==Slice)
                    label=sliced?"VIEW\nInspect layers and toolpaths.":cell.text=="Reslice"?"RESLICE\nUpdate the preview with your changed settings.":"SLICE\nGenerate toolpaths for printing.";
            }
            if(label.empty())return;
            wxClientDC dc(this);dc.SetFont(tip->GetFont());
            auto size=dc.GetMultiLineTextExtent(label);
            tip->SetName(label);
            tip->SetClientSize(size.x+dip(18),size.y+dip(12));
            wxPoint anchor(e.GetX(),GetClientSize().y);
            for(const auto& item:cells)if(item.action==i){anchor={item.rect.x+(item.rect.width-tip->GetSize().x)/2,item.rect.GetBottom()+dip(3)};break;}
            tip->Position(ClientToScreen(anchor),wxSize(0,0));
            tip->Refresh(false);tip->Show();
        });
        Bind(wxEVT_SHOW,[tip](wxShowEvent& e){if(!e.IsShown() && tip && !tip->IsBeingDeleted())tip->Hide();e.Skip();});
        Bind(wxEVT_RIGHT_UP,[this](wxMouseEvent& e){
            int id=find(e.GetPosition());
            if(page==TAB_ID_PREPARE && (id<0 || id>=Tool))plusCustomizeToolbar(frame);
            else e.Skip();
        });
        Bind(wxEVT_LEAVE_WINDOW,[this,tip](wxMouseEvent&){if(tip && !tip->IsBeingDeleted())tip->Hide();hover=-1;Refresh(false);});
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){refreshState();},clock.GetId());
        // Let the canvas shadow meet the toolbar directly, without a second
        // one-pixel overlay or the notebook's stock bottom divider.
        notebook->SetBackgroundColour(wxColour("#1C1C1F"));
        auto* strip=notebook->GetBtnsListCtrl();
        if(auto* outer=strip->GetSizer();outer && outer->GetItemCount()==2){
            auto* edge=outer->GetItem(size_t(1))->GetWindow();
            if(edge && edge!=this){edge->Hide();strip->Layout();}
        }
        fit();clock.Start(250);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){
            const bool visible=wxGetApp().IsActive() && !frame->IsIconized() && IsShownOnScreen() &&
                               ::IsWindowVisible(frame->GetHandle());
            if(motion.GetInterval()!=80 && (!slider.moving || !visible))motion.Start(80);
            if(!visible)return;
            const auto area=pulseArea();
            if(!area.IsEmpty())RefreshRect(area,false);
        },motion.GetId());
        motion.Start(80);
    }
    void hostSize(wxSizeEvent& event) {fit();event.Skip();}
    void drawFooter(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(footer);
        dc.SetBackground(wxBrush(wxColour("#22252B")));dc.Clear();
        dc.SetFont(GetFont());dc.SetTextForeground(wxColour("#ECEFF2"));
        dc.DrawLabel(measures,footer->GetClientRect(),wxALIGN_CENTER);
    }
};
}

namespace Slic3r::GUI {
void plusOpenBugReport(){
    auto* workspace=dynamic_cast<PlusWorkspace*>(wxWindow::FindWindowByName("Orca PLUS Workspace",wxGetApp().mainframe));
    if(workspace && !workspace->IsBeingDeleted())workspace->reportBug();
    else plusNotice("Open the Orca PLUS workspace first.","Report Bug",wxOK,wxGetApp().mainframe);
}
nlohmann::json run_plus_tool(const nlohmann::json& args){
    using json=nlohmann::json;
    auto* workspace=dynamic_cast<PlusWorkspace*>(wxWindow::FindWindowByName("Orca PLUS Workspace",wxGetApp().mainframe));
    auto* pl=wxGetApp().plater();
    if(!workspace||!pl||workspace->page!=TAB_ID_PREPARE)return json{{"error","Open the Prepare tab."}};
    std::string name=args.at("tool").get<std::string>();
    if(name=="Vase")name="Creator";
    for(int i=0;i<PlusWorkspace::toolCount;++i){
        if(name!=workspace->commands[i].label)continue;
        if(name=="Creator"){
            if(PlusLiveVase::generating)return json{{"error","Creator is busy."}};
            auto next=PlusLiveVase::draft;
            next.diameter=args.value("diameter",next.diameter);
            next.height=args.value("height",next.height);
            if(args.contains("twist")){next.twist=args.at("twist").get<double>();next.transform=next.twist!=0;}
            if(args.contains("wall")){next.wall=args.at("wall").get<double>();next.hollow=true;}
            if(args.contains("sides")){
                int sides=args.at("sides").get<int>();
                if(sides!=0&&(sides<3||sides>64))return json{{"error","Use 0 or 3 to 64 sides."}};
                next.shape=sides?1:0;if(sides)next.lobes=sides;
            }
            if(!(next.diameter>=5&&next.diameter<=500&&next.height>=5&&next.height<=500&&std::abs(next.twist)<=720&&
                (!next.hollow||(next.wall>=.4&&next.wall<=12&&2*next.wall<next.diameter))))
                return json{{"error","Check Creator dimensions, twist and wall thickness."}};
            if(!PlusLiveVase::active)pl->get_view3D_canvas3D()->deselect_all();
            if(!PlusLiveVase::active&&!workspace->tool(i,true))return json{{"error","Cannot open Creator."}};
            PlusLiveVase::draft=next;++PlusLiveVase::revision;
            pl->get_view3D_canvas3D()->set_as_dirty();
            const bool commit=args.value("make",false);
            if(commit){
                const auto before=pl->model().objects.size();
                plusMakeVase(next);
                if(pl->model().objects.size()<=before)return json{{"error",PlusLiveVase::makeError.empty()?"Creator could not generate this model.":PlusLiveVase::makeError}};
            }
            return json{{"tool",name},{"created",commit},{"height",next.height},{"diameter",next.diameter}};
        }
        if(args.value("make",false))return json{{"error","Use the Make control in this tool's panel."}};
        if(!workspace->toolActive(i)&&!workspace->tool(i,true))return json{{"error","Select a compatible model first."}};
        return json{{"tool",name},{"activated",true}};
    }
    return json{{"error","Unknown PLUS tool."}};
}
}
