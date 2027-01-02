// Screen-space handles use the same coordinates as the cut contour.
// Keep an immutable drag start so snapping and scaling never accumulate error.
struct OutlineDrag {
    int grip=-1,ring=-1;
    Vec3d ringOrigin=Vec3d::Zero(),normal=Vec3d::Zero();
    float svgWidth=0;
    Vec2d pivot=Vec2d::Zero(),down=Vec2d::Zero();
    float angle=0;
    std::vector<Vec2d> outline;
    std::vector<Knot> knots;
    std::vector<Vec3d> sourceAnchors;
    indexed_triangle_set patch;
} edit;
bool transformPatch=false;
bool canTransform()const{
    if(addPin||cutView||drag==-2||nodeMoving)return false;
    if(mode>=7)return transformPatch&&!patch.indices.empty()&&pathRay;
    return mode>0&&points.size()>=3&&(mode!=5||(closed&&pathVisible));
}
struct HandleBox {
    Vec2d p[5];
    double scale=1;
};
HandleBox handleBox()const{
    Vec2d lo=Vec2d::Constant(1.e20),hi=-lo;
    auto add=[&](const Vec2d& p){lo=lo.cwiseMin(p);hi=hi.cwiseMax(p);};
    if(mode>=7){
        auto& cam=wxGetApp().plater()->get_camera();
        for(const auto& v:patch.vertices)add(screen(pathMatrix*v.cast<double>(),cam));
    }else for(auto& p:points)add(p);
    HandleBox h;
    h.scale=std::max(1.,double(ImGui::GetFontSize())/15.);
    double gap=19*h.scale;
    h.p[0]=(lo+hi)*.5;
    h.p[1]=Vec2d(hi.x()+gap,h.p[0].y());
    h.p[2]=Vec2d(h.p[0].x(),hi.y()+gap);
    h.p[3]=hi+Vec2d::Constant(gap);
    h.p[4]=Vec2d(lo.x()-gap,h.p[0].y());
    return h;
}
Vec2d transferHandle(const Vec2d& p,const Camera& from,const Camera& to)const{
    Vec3d o,d;
    MeshRaycaster::line_from_mouse_pos(p,Transform3d::Identity(),from,o,d);
    Vec3d n=cutCamera().get_dir_forward();
    double depth=onFace()&&faceOrigin?n.dot(*faceOrigin):n.dot(wxGetApp().plater()->get_selection().get_bounding_box().center());
    if(std::abs(n.dot(d))<1.e-6)return Vec2d::Constant(std::numeric_limits<double>::quiet_NaN());
    return screen(o+d*((depth-n.dot(o))/n.dot(d)),to);
}
Vec2d displayHandle(const Vec2d& p)const{
    return inspecting()?transferHandle(p,cutCamera(),wxGetApp().plater()->get_camera()):p;
}
void drawHandles()const{
    if(!canTransform())return;
    auto h=handleBox();
    auto* dl=ImGui::GetBackgroundDrawList();
    auto pos=[](const Vec2d& p){return ImVec2(float(p.x()),float(p.y()));};
    float s=float(h.scale);
    auto mouse=ImGui::GetIO().MousePos;
    static const char* names[]={"Move","Scale X","Scale Y","Uniform scale","Rotate (Shift: 15 degrees)"};
    for(int i=0;i<5;++i){
        Vec2d q=displayHandle(h.p[i]);if(!q.allFinite())continue;auto a=pos(q);
        bool hot=!ImGui::GetIO().WantCaptureMouse&&std::hypot(a.x-mouse.x,a.y-mouse.y)<=9*s;
        auto color=hot||edit.grip==i?IM_COL32(255,157,83,255):i==1?IM_COL32(251,85,91,255):i==2?IM_COL32(114,223,129,255):IM_COL32_WHITE;
        if(i==0||i==4){
            dl->AddCircleFilled(a,8*s,IM_COL32(32,32,38,245));
            dl->AddCircle(a,7*s,color,24,1.8f*s);
            if(i==4)dl->AddTriangleFilled({a.x+2*s,a.y-3*s},{a.x+10*s,a.y-3*s},{a.x+7*s,a.y+3*s},color);
            else dl->AddLine({a.x-3*s,a.y},{a.x+3*s,a.y},color,1.3f*s),dl->AddLine({a.x,a.y-3*s},{a.x,a.y+3*s},color,1.3f*s);
        }else{
            dl->AddRectFilled({a.x-7*s,a.y-7*s},{a.x+7*s,a.y+7*s},IM_COL32(28,28,33,230),2*s);
            dl->AddRectFilled({a.x-5*s,a.y-5*s},{a.x+5*s,a.y+5*s},color,1.5f*s);
        }
        if(hot&&edit.grip<0)ImGui::SetTooltip("%s",mode==5&&ringAxis>=0?
            (i==0?"Move along loop axis":i==4?"Rotate around loop axis":"Scale loop height"):names[i]);
    }
}
bool transformMouse(const wxMouseEvent& e,const Vec2d& raw){
    if(edit.grip<0&&!e.LeftDown())return false;
    const Vec2d p=inspecting()?transferHandle(raw,wxGetApp().plater()->get_camera(),cutCamera()):raw;
    if(!p.allFinite()){edit=OutlineDrag{};return false;}
    if(e.LeftDown()&&canTransform()){
        auto h=handleBox();
        for(int i=0;i<5;++i)if((raw-displayHandle(h.p[i])).norm()<10*h.scale){
            edit.grip=i;edit.pivot=h.p[0];edit.down=p;edit.angle=sectionAngle;
            edit.outline=points;edit.knots=nodes;edit.sourceAnchors=anchors;
            edit.svgWidth=stencilWidth;
            if(mode>=7)edit.patch=patch;
            if(mode==5&&ringAxis>=0){
                edit.ring=ringAxis;edit.ringOrigin=ringCenter;edit.normal=Vec3d::Unit(ringAxis);
                if(localDisc){
                    Vec3d normal=Vec3d::Zero();
                    for(size_t k=0;k<anchors.size();++k){
                        Vec3d a=pathMatrix.inverse()*anchors[k]-ringCenter;
                        Vec3d b=pathMatrix.inverse()*anchors[(k+1)%anchors.size()]-ringCenter;
                        normal+=a.cross(b);
                    }
                    if(normal.norm()>1.e-6)edit.normal=normal.normalized();
                }
            }
            warning.clear();return true;
        }
    }
    if(edit.grip<0)return false;
    if(e.LeftUp()||!e.LeftIsDown()){edit=OutlineDrag{};return true;}
    if(!e.Dragging())return true;
    const Vec2d a=edit.down-edit.pivot,b=p-edit.pivot;
    Vec2d delta=Vec2d::Zero(),scale=Vec2d::Ones();
    double angle=0;
    if(edit.grip==0)delta=p-edit.down;
    else if(edit.grip==4){
        angle=std::atan2(a.x()*b.y()-a.y()*b.x(),a.dot(b));
        if(e.ShiftDown())angle=std::round(angle*12/PI)*PI/12;
    }else{
        int axis=edit.grip-1;
        double f=axis==2?b.norm()/std::max(1.,a.norm()):b[axis]/std::max(1.,a[axis]);
        f=std::clamp(f,.05,30.);
        if(axis==2||((mode==1||mode==2)&&square)||e.ShiftDown())scale.setConstant(f);
        else scale[axis]=f;
    }
    const double local=(mode==1||mode==2)?edit.angle*PI/180.:0.;
    Eigen::Matrix2d mat=Eigen::Rotation2Dd(angle+local).toRotationMatrix()*scale.asDiagonal()*Eigen::Rotation2Dd(-local).toRotationMatrix();
    auto move=[&](const Vec2d& q)->Vec2d{return edit.pivot+delta+mat*(q-edit.pivot);};
    auto& cam=wxGetApp().plater()->get_camera();
    warning.clear();
    if(mode>=7){
        auto next=edit.patch;
        const auto inverse=pathMatrix.inverse();
        for(auto& vertex:next.vertices){
            Vec3d world=pathMatrix*vertex.cast<double>(),old,hit;
            Vec2d at=screen(world,cam);
            if(!trace(at,old)||(old-world).norm()>.3||!trace(move(at),hit)){
                warning="Keep the whole selected patch on the visible surface.";return true;
            }
            vertex=(inverse*hit).cast<float>();
        }
        for(const auto& tri:next.indices){
            Vec3d center=pathMatrix*((next.vertices[tri[0]]+next.vertices[tri[1]]+next.vertices[tri[2]])/3.f).cast<double>(),hit;
            if(!trace(screen(center,cam),hit)||(hit-center).norm()>.15){
                warning="The selection crosses an edge or leaves the surface.";return true;
            }
        }
        showPatch(std::move(next),slot);
    }else if(mode==5&&edit.ring>=0){
        auto next=edit.sourceAnchors;
        const Vec3d n=edit.normal,origin=edit.ringOrigin;
        Vec2d axis=screen(pathMatrix*(origin+n),cam)-screen(pathMatrix*origin,cam);
        double dz=delta.dot(axis)/std::max(.0001,axis.squaredNorm());
        double stretch=edit.grip==1?scale.x():scale.y();
        for(auto& q:next){
            Vec3d vec=pathMatrix.inverse()*q-origin;
            const double elevation=vec.dot(n);
            Vec3d dir=vec-elevation*n;
            if(dir.norm()<1.e-6)return true;
            dir=Eigen::AngleAxisd(angle,n)*dir.normalized();
            Vec3d base=origin+(dz+elevation*stretch)*n;
            auto hit=pathRay->get_aabb_mesh().query_ray_hit(base,dir);
            if(!hit.is_hit()||hit.distance()<=0||hit.normal().dot(dir)<=0){
                warning="Keep the loop on a continuous surface.";return true;
            }
            q=pathMatrix*(base+hit.distance()*dir);
        }
        auto before=anchors;anchors=std::move(next);surface.clear();updatePath();
        if(!pathVisible||ringAxis<0){anchors=std::move(before);surface.clear();updatePath();warning="The loop must stay closed.";}
    }else if(mode==5&&edit.knots.empty()){
        auto next=edit.sourceAnchors;
        for(auto& q:next){
            Vec3d hit;
            if(!trace(move(screen(q,cam)),hit)){warning="Keep the path on the model.";return true;}
            q=hit;
        }
        auto before=anchors;anchors=std::move(next);surface.clear();updatePath();
        if(!pathVisible){anchors=std::move(before);surface.clear();updatePath();warning="Path leaves the surface.";}
    }else{
        auto next=edit.knots;
        for(auto& n:next){
            n.p=move(n.p);n.in=mat*n.in;n.out=mat*n.out;
            if(mode==5){Vec3d hit;if(!trace(n.p,hit)){warning="Keep the path on the model.";return true;}}
        }
        if(mode==5){
            auto before=nodes;nodes=std::move(next);sampleNodes();
            if(!pathVisible){nodes=std::move(before);sampleNodes();warning="Path leaves the surface.";}
            anchors=knotWorld;
        }else{
            nodes=std::move(next);points=edit.outline;
            for(auto& q:points)q=move(q);
        }
        if(mode==6)stencilWidth=std::clamp(float(edit.svgWidth*scale.x()),20.f,1000.f);
        sectionAngle=float(std::remainder(edit.angle+angle*180/PI,360.));
    }
    lastRays.clear();return true;
}
