#include "PlusNotice.hpp"
#include "GUI_ObjectList.hpp"
#include "PlusPreview89.hpp"
#include "PlusSplitRim.hpp"
#pragma once
#include "PlusVaseGeometry.hpp"
#include "PlusCreatorPaint.hpp"
#include "libslic3r/PlusSurface.hpp"
#include "PlusLiveVase.hpp"
#include <wx/spinctrl.h>
#include <wx/dir.h>
#include <wx/filedlg.h>
#include <wx/dirdlg.h>
#include <wx/filename.h>
#include <wx/choice.h>
#include <wx/listbox.h>
#include <wx/dialog.h>
#include <wx/slider.h>
#include "OrcaPlusLibrary.hpp"
#include "PlusModelTools.hpp"
#include "libslic3r/MeshBoolean.hpp"
#include <wx/checkbox.h>
#include <wx/stattext.h>
namespace Slic3r::GUI {
inline bool plusHasOverhang(Plater* pl,int index){
    if(index<0 || size_t(index)>=pl->model().objects.size())return false;
    auto* obj=pl->model().objects[index];
    if(obj->volumes.size()!=1 || obj->instances.size()!=1 || !obj->volumes[0]->is_model_part())return false;
    auto* part=obj->volumes[0];
    const auto& mesh=part->mesh().its;
    const Transform3d tf=obj->instances[0]->get_matrix()*part->get_matrix();
    auto* plate=pl->get_partplate_list().get_curr_plate();
    if(!plate)return false;
    double z=plate->get_center_origin().z();
    static const TriangleMesh* previous=nullptr;
    static Transform3d prior=Transform3d::Identity();
    static double priorZ=0.;
    static bool result=false;
    if(previous==&part->mesh() && prior.matrix().isApprox(tf.matrix()) && priorZ==z)return result;
    previous=&part->mesh();prior=tf;priorZ=z;
    const double sign=tf.linear().determinant()<0?-1.:1.;
    for(auto& face:mesh.indices){
        Vec3d a=tf*mesh.vertices[face[0]].cast<double>(),b=tf*mesh.vertices[face[1]].cast<double>(),c=tf*mesh.vertices[face[2]].cast<double>();
        if(std::max({a.z(),b.z(),c.z()})<=z+.48)continue;
        Vec3d n=(b-a).cross(c-a);
        if(sign*n.z()<-.707*n.norm())return result=true;
    }
    return result=false;
}
inline void plusArrayTool(int nx,int ny,float dx,float dy){
    auto* pl=wxGetApp().plater();
    using namespace PlusShapePanel;
    int total=nx*ny*((pattern==0||pattern==2)?layers:1);
    if(!pl || nx<1 || ny<1 || total>400 || total<2)return;
    if(pattern==1 && !dx && !dy && !gapZ){plusNotice("Choose a nonzero step.");return;}
    if(pattern==3 && !rise && sweep>=360){plusNotice("Choose a nonzero rise per turn.");return;}
    const auto& selection=pl->get_selection();
    const int idx=selection.get_object_idx(), inst=selection.get_instance_idx();
    if(idx<0 || inst<0 || size_t(idx)>=pl->model().objects.size() || !pl->can_increase_instances()){
        plusNotice("Select one object instance for the array.");return;
    }
    auto* obj=pl->model().objects[idx];
    if(size_t(inst)>=obj->instances.size())return;
    auto poses=posesFor(obj,inst,nx,ny,dx,dy);
    if(poses.empty())return;
    const auto start=obj->instances.size();
    pl->get_view3D_canvas3D()->reset_all_gizmos();
    Plater::TakeSnapshot snapshot(pl,"Array");
    for(auto& pose:poses){
        auto tf=obj->instances[inst]->get_transformation();tf.set_matrix(pose);
        obj->add_instance()->set_transformation(tf);
        pl->get_partplate_list().notify_instance_update(idx,int(obj->instances.size()-1));
    }
    pl->model().set_assembly_pos_of_copies(obj,inst,start);
    obj->invalidate_bounding_box();
    pl->update();
    pl->get_view3D_canvas3D()->get_selection().add_instance(idx,int(obj->instances.size()-1));
    wxGetApp().obj_list()->increase_object_instances(idx,start==1?total:total-1);
    pl->schedule_background_process();
}
inline void plusShapeTool(bool supports){
    auto* pl=wxGetApp().plater();if(!pl)return;
    auto report=[&](const wxString& reason){
        if(!supports && PlusShapePanel::shellLattice)PlusShapePanel::mode=1;
        plusNotice(reason,supports?"Fins":"Shell",wxOK,pl);
    };
    const int idx=pl->get_selection().get_object_idx();
    if(idx<0||size_t(idx)>=pl->model().objects.size()){report("Select a single object on the plate.");return;}
    auto* source=pl->model().objects[idx];
    if(source->instances.size()!=1||source->volumes.size()!=1||!source->volumes.front()->is_model_part()){
        report("Select a single solid with one instance.");return;
    }
    auto* canvas=pl->get_view3D_canvas3D();
    auto* plate=pl->get_partplate_list().get_curr_plate();if(!plate)return;
    using namespace PlusShapePanel;
    const double width=supports?thickness:wall;
    if(supports&&spacing<=width){report("Increase spacing beyond fin thickness.");return;}
    try{
        wxBusyCursor busy;
        auto instance=source->instances.front()->get_matrix();
        auto* part=source->volumes.front();
        TriangleMesh mesh=part->mesh();mesh.transform(instance*part->get_matrix(),true);
        if(!supports && its_volume(mesh.its)<0)mesh.flip_triangles();
        const bool openings=!supports && shellLattice && !shellInternal;
        if(!supports && shellLattice){
            const Vec3d size=mesh.bounding_box().size();
            if(its_num_open_edges(mesh.its)){report("Voronoi needs a closed solid. Repair the open mesh first.");return;}
            if(size.minCoeff()<=2*width){report("Wall thickness must be less than half the smallest model dimension.");return;}
            if(shellStrut>=shellCell*.5){report("Strut width must be less than half the cell size.");return;}
            if(PlusModelTools::shellPitch(size,width,shellStrut)*2>std::min(width,double(shellStrut))){
                report(width<shellStrut?"Wall too thin for this model size. Increase wall thickness.":"Struts too narrow for this model size. Increase strut width.");return;
            }
        }
        auto result=supports?PlusModelTools::fins(mesh,plate->get_center_origin().z(),spacing,width,gap,raft,finMode==2?&feet:nullptr,direction,limit,nullptr,finLength,overhangAngle,finMode!=3):
                             PlusModelTools::cavity(mesh,width,openings?0.:shellBevel,shellLattice?shellCell:0.,shellStrut,openings);
        if(result.indices.empty()||its_num_open_edges(result)){
            report(supports?"No accessible overhangs found. Try a smaller spacing or narrower feet.":shellLattice?"Could not generate a closed Voronoi mesh. The original model is unchanged.":"Cannot form a closed cavity. Check the mesh or adjust thickness.");return;
        }
        Model temp;auto* copy=temp.add_object(*source);
        TriangleMesh generated(std::move(result));
        if(supports){
            generated.transform(instance.inverse(),true);
            canvas->reset_all_gizmos();
            Plater::TakeSnapshot snapshot(pl,"Place fins");
            auto* fin=source->add_volume(std::move(generated),ModelVolumeType::MODEL_PART,false);
            fin->name="Breakaway fins";fin->calculate_convex_hull();
            source->invalidate_bounding_box();
            wxGetApp().obj_list()->add_volumes_to_object_in_list(idx);
            pl->changed_object(idx);pl->update();resetPreview();return;
        }else{
            if(its_volume(generated.its)<0)generated.flip_triangles();
            if(openings){
                // The field already represents the finished walls, including the hole rims.
                mesh=std::move(generated);
            }else{
            const auto before=std::abs(its_volume(mesh.its));
            // The distance field creates an enclosed cavity. Preserve the outer detail
            // exactly when both surfaces are closed and disjoint.
            TriangleMesh nested(mesh);
            generated.flip_triangles();
            nested.merge(generated);
            generated.flip_triangles();
            if(!its_num_open_edges(nested.its) && its_volume(nested.its)>0 &&
               !MeshBoolean::cgal::does_self_intersect(nested))
                mesh=std::move(nested);
            else
                MeshBoolean::cgal::minus(mesh,generated);
            if(mesh.empty() || its_num_open_edges(mesh.its) || std::abs(its_volume(mesh.its))>=before){
                report("Could not subtract a closed cavity. Adjust wall thickness.");return;
            }
            }
            if(!shellLattice && shellRim.enabled){
                auto halves=plusSplitRim(mesh,shellRim);
                Model cut;
                for(auto& half:halves){
                    auto* piece=cut.add_object(*source);
                    half.transform((instance*part->get_matrix()).inverse(),true);
                    auto* volume=piece->volumes.front();
                    volume->reset_extra_facets();volume->set_mesh(std::move(half));volume->calculate_convex_hull();
                    piece->invalidate_bounding_box();
                }
                canvas->reset_all_gizmos();
                Plater::TakeSnapshot snapshot(pl,"Shell with Thin Walls");
                pl->apply_cut_object_to_model(idx,cut.objects);return;
            }
            mesh.transform((instance*part->get_matrix()).inverse(),true);
            auto* shell=copy->volumes.front();
            shell->reset_extra_facets();shell->set_mesh(std::move(mesh));shell->calculate_convex_hull();
        }
        copy->invalidate_bounding_box();
        canvas->reset_all_gizmos();
        Plater::TakeSnapshot snapshot(pl,supports?"Auto place fins":"Shell");
        pl->apply_cut_object_to_model(idx,temp.objects);
    }catch(const std::exception& e){report(wxString("Geometry generation failed. ")+wxString::FromUTF8(e.what()));}
}
inline void plusMakeVase(PlusVaseGeometry vase){
        auto* pl=wxGetApp().plater();if(!pl)return;
        auto* parent=pl->get_view3D_canvas3D()->get_wxglcanvas();
        auto* tab=wxGetApp().get_tab(Preset::TYPE_PRINT);
        if(!tab||!tab->get_config())return;
        DynamicPrintConfig cfg=*tab->get_config();
        try{
            wxBusyCursor busy;
            PlusVaseGeometry::Skin skin;
            auto mesh=vase.build(false,&skin);
            if(mesh.indices.empty()||its_num_open_edges(mesh)||its_volume(mesh)<=0)
                throw std::runtime_error("Invalid vase mesh. Check the profile and wall.");
            std::vector<TriangleMesh> pieces;
            if(vase.hollow && PlusShapePanel::vaseRim.enabled)
                pieces=plusSplitRim(TriangleMesh(mesh),PlusShapePanel::vaseRim);
            else pieces.emplace_back(std::move(mesh));
            Model generated;
            for(size_t i=0;i<pieces.size();++i){
                auto* obj=generated.add_object(pieces.size()==1?"Creator":i?"Creator - lower":"Creator - upper","",std::move(pieces[i]));
                obj->center_around_origin();
                if(vase.useColor&&pieces.size()==1&&skin.n&&vase.material.field.valid()){
                    auto* part=obj->volumes.front();
                    PlusCreatorPaint::annotate(part->mmu_segmentation_facets,part->mesh().its,skin,
                                               vase,vase.material.field,8,vase.filament,vase.maskLink?vase.ink.transition:vase.material.transition);
                }
            }
            const auto faceCount=generated.objects.front()->volumes.front()->mesh().its.indices.size();
            const auto firstNew=pl->model().objects.size();
            if(!pl->add_generated_vase(generated.objects))throw std::runtime_error("Could not place vase.");
            auto& target=pl->model();
            int oi=pl->get_selection().get_object_idx();
            if(skin.n&&pieces.size()==1&&oi>=0&&size_t(oi)>=firstNew&&size_t(oi)<target.objects.size()&&!target.objects[oi]->volumes.empty()&&target.model_info){
                auto* part=target.objects[oi]->volumes.front();
                auto& info=target.model_info;
                for(int k=1;k<=3;++k){
                    auto key="OrcaPlusMask0"+std::to_string(k);
                    auto it=info->metadata_items.find(key);if(it==info->metadata_items.end())continue;
                    auto f=PlusMasks::Field::decode(it->second);
                    if(!f.valid()||f.surface.size()<3||f.surface.substr(2)!=PlusLiveVase::sourceId())continue;
                    int id=f.surface[0]-'0';
                    if(id!=4&&id!=5&&id!=8)continue;
                    if(part->mesh().its.indices.size()!=faceCount||
                       size_t(2)*skin.n*skin.rows>part->mesh().its.indices.size())continue;
                    PlusSurface::Snapshot snapshot;
                    // A stored mask may predate later edits. Only inherit the relief
                    // transition when it is still the field used to build this surface.
                    const auto& ink=vase.ink.field;
                    const bool same_ink=id==8&&vase.paint&&vase.ink.transition>0&&
                        f.w==ink.w&&f.h==ink.h&&f.threshold==ink.threshold&&f.invert==ink.invert&&
                        f.rotation==ink.rotation&&f.scale==ink.scale&&f.x==ink.x&&f.y==ink.y&&
                        f.array==ink.array&&f.nx==ink.nx&&f.ny==ink.ny&&
                        f.gapX==ink.gapX&&f.gapY==ink.gapY&&f.data==ink.data;
                    PlusCreatorPaint::annotate(snapshot.paint,part->mesh().its,skin,vase,f,id,1,
                                               same_ink?vase.ink.transition:0.);
                    f.surface=PlusSurface::bind(target,*part,snapshot.paint);
                    if(f.surface.empty())continue;
                    info=std::make_shared<ModelInfo>(*info);info->metadata_items[key]=f.encode();
                }
            }
            PlusLiveVase::close();++PlusLiveVase::generation;
            PlusLiveVase::draft=PlusVaseGeometry{};
            PlusShapePanel::vaseRim={};++PlusLiveVase::revision;
        }catch(const std::exception& e){
            PlusLiveVase::makeError=e.what();
            if(PlusLiveVase::makeError=="Rim too narrow")
                PlusLiveVase::makeError="The connector needs a continuous rim. Move the cut to a straighter section, increase wall thickness or reduce connector thickness and tolerance.";
            parent->Refresh();return;}
        if(vase.hollow||!vase.applyProcess||vase.useColor)return;
        cfg.set_key_value("spiral_mode",new ConfigOptionBool(true));cfg.set_key_value("wall_loops",new ConfigOptionInt(1));
        cfg.set_key_value("top_shell_layers",new ConfigOptionInt(0));cfg.set_key_value("sparse_infill_density",new ConfigOptionPercent(0));
        tab->load_config(cfg);
}
}
