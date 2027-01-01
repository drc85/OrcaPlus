    if(plus_header_canvas(this)&&PlusLiveVase::active){
        float sc=get_scale();
        auto* ui=wxGetApp().imgui();
        ImGuiWrapper::push_toolbar_style(sc);
        PlusToolPanel panelStyle(sc);
        ImVec2 screen=ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowSize(ImVec2(std::min(370*sc,screen.x-20*sc),std::min(690*sc,screen.y-32*sc)),ImGuiCond_Always);
        bool show=ui->begin(std::string("CREATOR##PlusVase"),ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoScrollbar);
        if(show){
            auto& g=PlusLiveVase::draft;
            auto& rim=PlusShapePanel::vaseRim;
            bool changed=std::exchange(plusViewportEdited,false);
            static size_t historyId=size_t(-1);
            static std::vector<PlusVaseGeometry> history;
            static size_t cursor=0;
            static bool pendingEdit=false;
            if(historyId!=PlusLiveVase::generation){
                CreatorBrush::stroke.reset();
                CreatorBrush::pendingPress=CreatorBrush::editing=CreatorBrush::panelOpen=false;
                CreatorBrush::colorView=g.useColor&&!g.paint;
                historyId=PlusLiveVase::generation;history={g};cursor=0;pendingEdit=false;
            }
            static std::vector<double> original,radial,radialSnapshot;
            static bool imageSection=false,invalidSvg=false;
            if(g.shape!=3){imageSection=false;invalidSvg=false;}
            static bool focus=false,topView=false;
            static int index=-1,drag=0;
            static float zoom=1.f, focusX=.5f,focusY=.5f;
            auto num=[&](const char* label,double& d,float lo,float hi){
                float v=float(d);if(plusToolSlider(label,&v,lo,hi,"%.2f",ImGuiSliderFlags_AlwaysClamp)){d=std::clamp(v,lo,hi);changed=true;}
            };
            auto count=[&](const char* label,int& i,int lo,int hi){changed|=plusToolSlider(label,&i,lo,hi);};
            auto choices=[&](const char* label,int& i,const char* values){
                ImGui::SetNextItemWidth(-1);changed|=ImGui::Combo(label,&i,values);
            };
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,ImVec4(.59f,.59f,.64f,1));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered,ImVec4(1,.6f,.37f,1));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,ImVec4(1,.5f,.28f,1));
            static bool grid=true,bottomView=false;
            static std::vector<double> lowerOriginal;
            if(!topView||g.bottomReason())bottomView=false;
            static int point=-1;static std::set<int> removed;
            auto resetSectionEditor=[&]{
                radial.clear();removed.clear();radialSnapshot.clear();drag=0;zoom=1;focusX=focusY=.5f;
            };
            const float wide=ImGui::GetContentRegionAvail().x,half=(wide-10*sc)/3;
            auto viewBtn=[&](int section){
                bool top=section!=0;
                bool unavailable=section==2&&g.bottomReason();
                ui->disabled_begin(unavailable);
                auto p=ImGui::GetCursorScreenPos();
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,7*sc);
                ImGui::PushStyleColor(ImGuiCol_Button,section==(bottomView?2:topView?1:0)?ImVec4(1,.55f,.29f,1):ImVec4(.69f,.32f,.17f,1));
                if(ImGui::Button(section==2?"Bottom":top?"Top":"Shape",ImVec2(half,29*sc))&&!unavailable){
                    topView=top;bottomView=section==2;point=-1;resetSectionEditor();
                    if(top)ImGui::GetStateStorage()->SetBool(ImGui::GetID("##sectionRequest"),true);
                }
                if(unavailable&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))ImGui::SetTooltip("%s",g.bottomReason());
                ImGui::PopStyleColor();ImGui::PopStyleVar();
                ui->disabled_end();
                auto* d=ImGui::GetWindowDrawList();
                ImVec2 c(p.x+18*sc,p.y+14*sc);
                ImVec2 last;
                for(int i=0;i<=24;++i){
                    float t=i/24.f;
                    ImVec2 v=top?ImVec2(c.x+8*sc*cos(2*PI*t),c.y+8*sc*sin(2*PI*t)):
                        ImVec2(c.x+sc*(4*sin(6*t)-2),c.y+sc*(18*t-9));
                    if(i)d->AddLine(last,v,IM_COL32_WHITE,1.3f*sc);
                    if(!(i%6))d->AddCircleFilled(v,2*sc,IM_COL32_WHITE);
                    last=v;
                }
            };
            viewBtn(0);ImGui::SameLine(0,5*sc);viewBtn(1);ImGui::SameLine(0,5*sc);viewBtn(2);
            bool requestSection=ImGui::GetStateStorage()->GetBool(ImGui::GetID("##sectionRequest"),false);
            if(requestSection)ImGui::GetStateStorage()->SetBool(ImGui::GetID("##sectionRequest"),false);
            PlusCreatorHistory::active=true;
            const int action=PlusCreatorHistory::requested;
            PlusCreatorHistory::requested=0;
            if((action<0&&cursor>0)||(action>0&&cursor+1<history.size())){
                cursor=action<0?cursor-1:cursor+1;
                g=history[cursor];resetSectionEditor();point=index=-1;pendingEdit=false;
                ++PlusLiveVase::revision;request_extra_frame();
                if(g.bottomReason())bottomView=false;
            }
            if(bottomView){
                if(ImGui::SmallButton("Reset to Top")&&!g.linked){
                    g.linked=true;g.bottomRotation=0;
                    g.profile.front().r=g.profile.back().r;
                    point=-1;resetSectionEditor();changed=true;
                }
                if(g.linked){g.lower=static_cast<const PlusCreatorSection&>(g);lowerOriginal=original;}
            }
            const bool editingLower=bottomView;
            const double initialRadius=g.profile.front().r;
            auto exchangeSections=[&]{
                std::swap(static_cast<PlusCreatorSection&>(g),g.lower);
                original.swap(lowerOriginal);
            };
            if(editingLower)exchangeSections();
            bool requestPaint=false;
            bool floating=focus;
            if(floating){
                auto panelPos=ImGui::GetWindowPos();
                float fw=std::min(460*sc,std::max(300*sc,panelPos.x-18*sc));
                float fh=std::min(510*sc,screen.y-20*sc);
                ImGui::SetNextWindowSize({fw,fh},ImGuiCond_Appearing);
                ImGui::SetNextWindowPos({std::max(4.f,panelPos.x-fw-8*sc),std::max(4.f,std::min(panelPos.y,screen.y-fh-4*sc))},ImGuiCond_Appearing);
                ImGui::SetNextWindowSizeConstraints(ImVec2(300*sc,260*sc),screen);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,10*sc);
                ImGui::PushStyleColor(ImGuiCol_TitleBgActive,ImVec4(1,.63f,.41f,1));
                ImGui::PushStyleColor(ImGuiCol_TitleBg,ImVec4(.8f,.8f,.83f,1));
                ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(.07f,.07f,.08f,1));
                ImGui::Begin("Creator editor",&focus,ImGuiWindowFlags_NoCollapse);
                ImGui::PopStyleColor(3);ImGui::PopStyleVar();
            }
            {
            const ImVec2 p=ImGui::GetCursorScreenPos();float w=ImGui::GetContentRegionAvail().x,h=floating?ImGui::GetContentRegionAvail().y-72*sc:std::clamp(screen.y-410*sc,84*sc,185*sc);
            ImGui::InvisibleButton("##profile",ImVec2(w,h));
            auto& nodes=g.profile;
            
            if(index>=int(nodes.size()))index=-1;
            auto mouse=ImGui::GetIO().MousePos;
            auto* dl=ImGui::GetWindowDrawList();

            if(ImGui::IsItemHovered())ImGui::SetItemUsingMouseWheel();
            if(ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel!=0){
                float old=zoom;zoom=std::clamp(old*std::pow(1.2f,ImGui::GetIO().MouseWheel),1.f,5.f);
                focusX=std::clamp(focusX+((mouse.x-p.x)/w-.5f)*(1/old-1/zoom),.5f/zoom,1.f-.5f/zoom);
                focusY=std::clamp(focusY+((mouse.y-p.y)/h-.5f)*(1/old-1/zoom),.5f/zoom,1.f-.5f/zoom);
            }
            if(ImGui::IsItemHovered()&&ImGui::IsMouseDragging(2)){
                auto delta=ImGui::GetIO().MouseDelta;
                focusX=std::clamp(focusX-delta.x/(w*zoom),.5f/zoom,1.f-.5f/zoom);
                focusY=std::clamp(focusY-delta.y/(h*zoom),.5f/zoom,1.f-.5f/zoom);
            }
            dl->PushClipRect(p,ImVec2(p.x+w,p.y+h),true);
            dl->AddRectFilled(p,ImVec2(p.x+w,p.y+h),IM_COL32(49,49,54,255),8*sc);
            if(grid){
                float step=16*sc*zoom;
                for(float x=p.x+std::fmod(w*(.5f+(.5f-focusX)*zoom),step);x<p.x+w;x+=step)
                    dl->AddLine({x,p.y},{x,p.y+h},IM_COL32(105,105,114,105));
                for(float y=p.y+std::fmod(h*(.5f+(.5f-focusY)*zoom),step);y<p.y+h;y+=step)
                    dl->AddLine({p.x,y},{p.x+w,y},IM_COL32(105,105,114,105));
            }
            float cx=p.x+w*(.5f+(.5f-focusX)*zoom),unit=std::max(.001f,std::min((w-24*sc)/float(g.diameter),(h-24*sc)/float(g.height)))*zoom,rx=unit*float(g.diameter)*.5f,span=unit*float(g.height),base=p.y+h*(.5f+(.5f-focusY)*zoom)+span/2;
            auto pos=[&](double z,double r){return ImVec2(cx+float(r)*rx,base-float(z)*span);};
            auto nearPt=[&](ImVec2 a,float d){return std::hypot(a.x-mouse.x,a.y-mouse.y)<=d*sc;};
            auto trash=[&](){auto a=pos(nodes[index].z,nodes[index].r);return ImVec2(a.x-21*sc,a.y);};
            auto ctrl=[&](int index,int side){
                auto& n=nodes[index];double dz=(nodes[index+side].z-n.z)/3;
                return pos(n.z+dz,std::clamp(n.r+(n.split?(side<0?n.leftSlope:n.rightSlope):n.slope)*dz,.04,1.));
            };

            bool overHistory=mouse.x>=p.x&&mouse.x<p.x+28*sc&&mouse.y>=p.y&&mouse.y<p.y+52*sc;
            bool left=ImGui::IsItemClicked(0)||(ImGui::IsItemHovered()&&ImGui::IsMouseDoubleClicked(0)),right=ImGui::IsItemHovered()&&ImGui::IsMouseClicked(1);
            if(overHistory){left=right=false;}
            if(!ImGui::IsItemActive())drag=0;
            if(topView){
                float cy=p.y+h*(.5f+(.5f-focusY)*zoom),sz=std::max(1.f,std::min(w,h)*.5f-10*sc)*zoom;

                dl->AddLine({p.x,cy},{p.x+w,cy},IM_COL32(244,65,75,180),1);
                dl->AddLine({cx,p.y},{cx,p.y+h},IM_COL32(244,65,75,180),1);
                const bool imported=g.shape==3;
                const int symmetry=g.shape==5?g.symmetry:3;
                const bool loop=symmetry==3;
                const double sweep=loop?2*PI:symmetry==0?PI:PI*.5;
                const auto key=std::make_tuple(g.shape,symmetry,g.lobes,g.soft,g.depth,g.straight,g.seed,g.uniform);
                static auto previousKey=key;
                auto& samples=radialSnapshot;
                if(!imported&&(radial.empty()||key!=previousKey||(g.shape==5&&samples!=g.drawn))){
                    radial.clear();point=-1;if(drag!=8)drag=0;
                    int segments=g.shape==1?g.lobes:g.shape==2?2*g.lobes:g.shape==5?int(sweep*8/PI):8;
                    segments=std::max(3,segments);
                    const double step=sweep/segments;
                    auto profilePoint=[&](double angle)->Vec2d{return Vec2d(cos(angle),sin(angle))*g.factor(angle);};
                    for(int i=0;i<segments+int(!loop);++i){
                        double a=i*step;
                        Vec2d pos=profilePoint(a),h=Vec2d::Zero();
                        if(g.shape!=1&&!(g.shape==2&&g.straight)){
                            h=(profilePoint(a+.001)-profilePoint(a-.001))*(4.*tan(step*.25)/.006);
                        }
                        PlusCurve::append(radial,pos,pos-h,pos+h);
                    }
                    previousKey=key;samples=g.drawn;
                }
                auto& v=imported?g.contour:radial;
                int count=int(v.size()/6);
                if(point>=count)point=-1;
                auto pos2=[&](int k){return ImVec2(cx+sz*v[k],cy-sz*v[k+1]);};
                const Vec2d cursor((mouse.x-cx)/sz,(cy-mouse.y)/sz);
                const double angle=std::atan2(cursor.y(),cursor.x());
                const bool editable=loop||(angle>=-.001&&angle<=sweep+.001);
                bool edited=false;
                const auto previous=(!imported&&(left||right||drag))?v:std::vector<double>{};
                auto canHandle=[&](int i,int k){return loop||(k==2?i>0:i+1<count);};
                if(left||right){
                    drag=0;
                    if(left&&!ImGui::IsMouseDoubleClicked(0)){
                        float best=5*sc;
                        for(int i=0;i<count;++i){
                            if(!PlusCurve::curved(v,6*i))continue;
                            for(int k:{2,4})if(canHandle(i,k)){
                                auto a=pos2(i*6+k);
                                float d=std::hypot(a.x-mouse.x,a.y-mouse.y);
                                if(d<best&&!nearPt(pos2(i*6),4)){best=d;point=i;drag=k;}
                            }
                        }
                    }
                    if(!drag){
                        point=-1;float dist=7*sc;
                        for(int i=0;i<count;++i){
                            auto a=pos2(i*6);
                            float d=std::hypot(a.x-mouse.x,a.y-mouse.y);
                            if(d<dist){dist=d;point=i;}
                        }
                        if(point>=0){
                            if(right&&count>3&&(loop||(point>0&&point+1<count))){
                                v.erase(v.begin()+point*6,v.begin()+point*6+6);
                                --count;point=-1;edited=true;
                            }else if(left&&ImGui::IsMouseDoubleClicked(0)){
                                PlusCurve::toggle(v,6*point);edited=true;
                            }else if(left)drag=1;
                        }else if(left&&editable&&count>=2){
                            point=PlusCurve::insert(v,cursor,6*sc/sz,loop);
                            if(point>=0){++count;drag=1;edited=true;}
                            else if(!imported)drag=8;
                        }
                    }
                }
                if(drag&&ImGui::IsItemActive()&&ImGui::IsMouseDragging(0)){
                    if(drag==8&&editable){
                        if(g.shape!=5){
                            for(int j=0;j<g.N;++j)g.drawn[j]=g.factor(2*PI*j/g.N);
                            g.shape=5;g.symmetry=3;
                        }
                        double a=angle<0?angle+2*PI:angle;
                        int slot=int(std::round(a/sweep*(symmetry<2?g.N-1:g.N)))%g.N;
                        double delta=std::clamp(cursor.norm(),.1,1.)-g.drawn[slot];
                        for(int k=-5;k<=5;++k){
                            int j=slot+k;if(symmetry<2&&(j<0||j>=g.N))continue;
                            auto& x=g.drawn[(j+g.N)%g.N];
                            x=std::clamp(x+delta*(.5+.5*cos(k*PI/6)),.1,1.);
                        }
                        changed=true;
                    }else if(point>=0){
                        auto delta=ImGui::GetIO().MouseDelta;
                        Vec2d shift(delta.x/sz,-delta.y/sz);
                        if(drag==1&&!loop&&(point==0||point+1==count)){
                            Vec2d axis=point==0?Vec2d(1,0):Vec2d(cos(sweep),sin(sweep));
                            shift=axis*shift.dot(axis);
                        }
                        for(int k:{0,2,4})if(drag==1||drag==k){
                            int i=6*point+k;
                            PlusCurve::set(v,i,PlusCurve::at(v,i)+shift);
                        }
                        if(symmetry==2&&drag==1&&(point==0||point==count-1)){
                            int other=point==0?count-1:0;
                            Vec2d step=point==0?Vec2d(0,shift.x()):Vec2d(shift.y(),0);
                            for(int k:{0,2,4})PlusCurve::set(v,6*other+k,PlusCurve::at(v,6*other+k)+step);
                        }
                        edited=true;
                    }
                }
                if(edited&&!imported){
                    std::vector<double> values(g.N+(symmetry==2));
                    if(PlusCurve::radii(v,sweep,loop,values)){
                        values.resize(g.N);g.drawn=values;samples=values;
                        g.shape=5;g.symmetry=symmetry;
                        previousKey=key;std::get<0>(previousKey)=5;
                    }else{v=previous;count=int(v.size()/6);point=-1;drag=0;edited=false;}
                }
                changed|=edited;
                if(!imported){
                    for(int i=0;i<384;i++){
                        auto pt=[&](double a){double r=sz*g.factor(a);return ImVec2(cx+float(r*cos(a)),cy-float(r*sin(a)));};
                        dl->AddLine(pt(2*PI*i/384),pt(2*PI*(i+1)/384),2*PI*i/384<sweep?IM_COL32(255,154,96,255):IM_COL32(189,189,198,170),2*sc);
                    }
                    if(symmetry==2)for(int k=0;k<4;k++){
                        double a=PI*(.25+.5*k);
                        auto arrow=[&](double t,double r){return ImVec2(cx+float(r*cos(t)),cy-float(r*sin(t)));};
                        dl->AddTriangleFilled(arrow(a+.15,sz*.48),arrow(a-.06,sz*.40),arrow(a-.06,sz*.56),IM_COL32(255,167,105,215));
                    }
                }else{
                    for(int i=0;i<count;++i){
                        int j=(i+1)%count;
                        if(!plusSvgError.empty())
                            dl->AddBezierCubic(pos2(i*6),pos2(i*6+4),pos2(j*6+2),pos2(j*6),IM_COL32(255,40,59,80),7*sc);
                        dl->AddBezierCubic(pos2(i*6),pos2(i*6+4),pos2(j*6+2),pos2(j*6),plusSvgError.empty()?IM_COL32(255,154,96,255):IM_COL32(255,58,66,255),2*sc);
                    }
                    if(count){
                        ImVec2 status(p.x+w-15*sc,p.y+15*sc);
                        bool ok=plusSvgError.empty();
                        dl->AddCircleFilled(status,11*sc,ok?IM_COL32(90,198,120,60):IM_COL32(255,50,62,90));
                        dl->AddCircleFilled(status,8*sc,ok?IM_COL32(44,160,91,255):IM_COL32(216,42,59,255));
                        if(ok){
                            dl->AddLine({status.x-4*sc,status.y},{status.x-sc,status.y+3*sc},IM_COL32_WHITE,1.5f);
                            dl->AddLine({status.x-sc,status.y+3*sc},{status.x+4*sc,status.y-3*sc},IM_COL32_WHITE,1.5f);
                        }else dl->AddText({status.x-2*sc,status.y-7*sc},IM_COL32_WHITE,"!");
                    }
                }
                for(int i=0;i<count;++i){
                    auto a=pos2(i*6);
                    if(imported&&!plusSvgError.empty())dl->AddCircleFilled(a,6*sc,IM_COL32(255,30,50,175));
                    bool curve=PlusCurve::curved(v,6*i);
                    if(curve)for(int k:{2,4}){
                        if(!canHandle(i,k))continue;
                        auto b=pos2(i*6+k);
                        dl->AddLine(a,b,i==point?IM_COL32_WHITE:IM_COL32(211,211,219,140),sc);
                        dl->AddCircleFilled(b,(i==point?3.5f:2.f)*sc,IM_COL32(255,126,150,255));
                    }
                    ImU32 color=i==point?IM_COL32(255,215,65,255):IM_COL32_WHITE;
                    if(curve)dl->AddCircleFilled(a,3.5f*sc,color);
                    else dl->AddRectFilled({a.x-3*sc,a.y-3*sc},{a.x+3*sc,a.y+3*sc},color);
                }
            }else{
            dl->AddLine({cx,p.y},{cx,p.y+h},IM_COL32(244,65,75,180),1);
            if(left||right){
                drag=0;
                int hit=-1;
                for(int i=0;i<int(nodes.size());++i)if(nearPt(pos(nodes[i].z,nodes[i].r),5)){hit=i;break;}
                int del=right?hit:(index>=0&&nearPt(trash(),9)?index:-1);
                if(del>=0&&nodes.size()>2){
                    nodes.erase(nodes.begin()+del);nodes.front().z=0;nodes.back().z=1;
                    index=-1;changed=true;
                }else if(left&&hit>=0){
                    index=hit;drag=2;
                    if(ImGui::IsMouseDoubleClicked(0)){nodes[index].smooth=!nodes[index].smooth;changed=true;}
                }else if(left){
                    float nearest=6*sc;
                    for(int i=0;i<int(nodes.size());++i)if(nodes[i].smooth)for(int side:{-1,1}){
                        if(i+side<0||i+side>=int(nodes.size()))continue;
                        auto h=ctrl(i,side);
                        float dist=std::hypot(mouse.x-h.x,mouse.y-h.y);
                        if(dist<nearest){nearest=dist;index=i;drag=side;}
                    }
                    if(drag&&ImGui::IsMouseDoubleClicked(0)){
                        auto& node=nodes[index];
                        if(!node.split)node.leftSlope=node.rightSlope=node.slope;
                        node.split=!node.split;changed=true;
                    }
                    if(!drag){
                        double z=(base-mouse.y)/span;
                        index=-1;
                        for(int i=1;i<int(nodes.size());++i)if(z>nodes[i-1].z+.03&&z<nodes[i].z-.03&&mouse.x>cx){
                            nodes.insert(nodes.begin()+i,PlusVaseGeometry::Knot{z,g.radiusAt(z)});
                            index=i;drag=2;changed=true;break;
                        }
                    }
                }
            }
            if(index>=0&&drag&&ImGui::IsItemActive()&&ImGui::IsMouseDragging(0)){
                auto& n=nodes[index];double r=std::clamp(double(mouse.x-cx)/rx,.04,1.);
                if(drag==2){
                    n.r=r;
                    if(index>0&&index+1<int(nodes.size()))n.z=std::clamp(double(base-mouse.y)/span,nodes[index-1].z+.01,nodes[index+1].z-.01);
                }else if(index+drag>=0&&index+drag<int(nodes.size())){
                    auto& slope=n.split?(drag<0?n.leftSlope:n.rightSlope):n.slope;
                    slope=3*(r-n.r)/(nodes[index+drag].z-n.z);
                }
                changed=true;
            }

            for(int i=0;i<160;++i){
                double a=i/160.,b=(i+1)/160.;
                dl->AddRectFilled(pos(b,-g.radiusAt(b)),pos(a,g.radiusAt(a)),IM_COL32(133,77,64,255));
            }
            for(int side:{-1,1})for(int i=0;i<160;++i){
                double a=i/160.,b=(i+1)/160.;
                dl->AddLine(pos(a,side*g.radiusAt(a)),pos(b,side*g.radiusAt(b)),IM_COL32(255,154,96,255),1.6f*sc);
            }
            for(int i=0;i<int(nodes.size());++i){
                auto& n=nodes[i];
                if(n.smooth)for(int side:{-1,1})if(i+side>=0&&i+side<int(nodes.size())){
                    dl->AddLine(pos(n.z,n.r),ctrl(i,side),i==index?IM_COL32_WHITE:IM_COL32(211,211,219,160),sc);
                    dl->AddCircleFilled(ctrl(i,side),(i==index?4.f:3.f)*sc,n.split?IM_COL32(255,220,40,255):IM_COL32(255,117,148,255));
                }
            }
            if(index>=0&&nodes.size()>2)dl->AddCircleFilled(trash(),5*sc,IM_COL32(255,70,80,255));
            for(int i=0;i<int(nodes.size());++i){
                auto a=pos(nodes[i].z,nodes[i].r);
                auto color=i==index?IM_COL32(255,140,75,255):IM_COL32_WHITE;
                if(nodes[i].smooth)dl->AddCircleFilled(a,4*sc,color);
                else dl->AddRectFilled({a.x-3*sc,a.y-3*sc},{a.x+3*sc,a.y+3*sc},color);
            }
            }
            for(int i=0;i<2;++i){
                ImVec2 a(p.x+4*sc,p.y+(4+23*i)*sc),b(a.x+21*sc,a.y+21*sc);
                bool hot=ImGui::IsItemHovered()&&ImGui::IsMouseHoveringRect(a,b);
                bool enabled=i?cursor+1<history.size():cursor>0;
                dl->AddRectFilled(a,b,hot&&enabled?IM_COL32(133,82,61,255):IM_COL32(54,54,61,240),4*sc);
                auto color=enabled?IM_COL32_WHITE:IM_COL32(125,125,133,255);
                auto pt=[&](float x,float y){return ImVec2(a.x+(i?21-x:x)*sc,a.y+y*sc);};
                dl->AddTriangleFilled(pt(3,8),pt(9,3),pt(9,13),color);
                dl->AddBezierCubic(pt(8,8),pt(18,7),pt(18,12),pt(16,16),color,1.6f*sc);
                if(hot){
                    ImGui::SetTooltip("%s",i?"Redo":"Undo");
                    if(enabled&&ImGui::IsItemClicked()){PlusCreatorHistory::requested=i?1:-1;request_extra_frame();}
                }
            }
            dl->PopClipRect();
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(3*sc,ImGui::GetStyle().ItemSpacing.y));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(3*sc,ImGui::GetStyle().FramePadding.y));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing,ImVec2(2*sc,2*sc));
            const float rowWidth=ImGui::GetContentRegionAvail().x;
            const float textWidth=ImGui::CalcTextSize(floating?"Fit-+GridPaintCloseReset":"Fit-+GridPaintFocusReset").x;
            const float overhead=2*ImGui::GetFrameHeight()+52*sc;
            const float fontScale=std::clamp((rowWidth-overhead)/std::max(textWidth,1.f),.60f,1.f);
            ImGui::SetWindowFontScale(fontScale);
            if(ImGui::Button("Fit")){zoom=1;focusX=focusY=.5f;}
            ImGui::SameLine();if(ImGui::Button("-")){zoom=std::max(1.f,zoom/1.2f);if(zoom==1)focusX=focusY=.5f;}
            ImGui::SameLine();if(ImGui::Button("+"))zoom=std::min(5.f,zoom*1.2f);
            ImGui::SameLine();
            ImGui::Checkbox("Grid",&grid);ImGui::SameLine();
            bool showPaint=g.paint||g.useColor;
            if(ImGui::Checkbox("Paint",&showPaint)){if(!showPaint){g.removePaint();g.removeColor();}else {g.paint=true;requestPaint=true;CreatorBrush::colorView=false;}changed=true;}

            ImGui::SameLine();if(ImGui::Button(floating?"Close":"Focus"))focus=!floating;
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(40,105,198,255));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(50,130,235,255));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,IM_COL32(32,86,170,255));
            if(ImGui::Button("Reset##current_view")){
                PlusVaseGeometry defaults;
                if(!topView){
                    g.profile=defaults.profile;g.profileSmooth=defaults.profileSmooth;
                    if(g.shape==4)for(auto& node:g.profile)node={node.z,1.};
                }else if(g.shape==3&&!g.contour.empty())g.contour=original;
                else{
                    g.drawn=defaults.drawn;g.lobes=defaults.lobes;g.soft=defaults.soft;
                    g.seed=defaults.seed;g.uniform=false;g.straight=false;g.depth=defaults.depth;
                }
                index=point=-1;drag=0;radial.clear();removed.clear();zoom=1;focusX=focusY=.5f;changed=true;
            }
            ImGui::SetWindowFontScale(1.f);ImGui::PopStyleColor(3);ImGui::PopStyleVar(3);
            if(floating){
                if(!topView&&index>=0){
                    auto& k=nodes[index];
                    num("Radius",k.r,.04f,1.f);
                    if(index>0&&index+1<int(nodes.size()))num("Height ratio",k.z,float(nodes[index-1].z+.01),float(nodes[index+1].z-.01));
                }else if(topView&&point>=0&&g.shape==5&&point<int(radial.size()/6)){
                    auto a=PlusCurve::at(radial,6*point);
                    double radius=a.norm(),before=radius;
                    num("Point radius",radius,.1f,1.f);
                    if(radius!=before&&before>1.e-6){
                        auto next=radial;
                        auto moveKnot=[&](int i){
                            Vec2d shift=PlusCurve::at(next,i)*(radius/before-1);
                            for(int k:{0,2,4})PlusCurve::set(next,i+k,PlusCurve::at(next,i+k)+shift);
                        };
                        moveKnot(6*point);
                        if(g.symmetry==2&&(point==0||6*point+6==int(next.size())))moveKnot(point==0?int(next.size())-6:0);
                        double arc=g.symmetry==3?2*PI:g.symmetry==0?PI:PI*.5;
                        std::vector<double> values(g.N+(g.symmetry==2));
                        if(PlusCurve::radii(next,arc,g.symmetry==3,values)){
                            values.resize(g.N);g.drawn=values;radial.swap(next);radialSnapshot=values;
                        }
                    }
                }

            }
            }
            if(floating)ImGui::End();
            const bool wasOpen=CreatorBrush::panelOpen;
            CreatorBrush::editing=CreatorBrush::panelOpen=false;
            // The arrows overlay the list. Neither one participates in layout,
            // so opening a category cannot move its header under the pointer.
            const float footer=ImGui::GetFrameHeightWithSpacing()+18*sc;
            ImGui::BeginChild("##vaselist",ImVec2(0,std::max(36.f,ImGui::GetContentRegionAvail().y-footer)),false);
            const auto listRect=ImGui::GetCurrentWindow()->InnerRect;
            const float arrowHeight=std::min(22.f*sc,listRect.GetHeight()*.25f);
            const float scrollY=ImGui::GetScrollY(),maxScroll=ImGui::GetScrollMaxY();
            const bool canUp=scrollY>.5f,canDown=scrollY+.5f<maxScroll;
            const ImRect upRect(listRect.Min,{listRect.Max.x,listRect.Min.y+arrowHeight});
            const ImRect downRect({listRect.Min.x,listRect.Max.y-arrowHeight},listRect.Max);
            const auto& mouse=ImGui::GetIO();
            const int direction=!ImGui::IsWindowHovered()?0:
                canUp && upRect.Contains(mouse.MousePos)?-1:canDown && downRect.Contains(mouse.MousePos)?1:0;
            static int hoverDirection=0;
            static double hoverSince=0.;
            static bool waitForExit=false;
            static float previousMax=0.f;
            const double now=ImGui::GetTime();
            if(direction!=hoverDirection || ImGui::IsWindowAppearing()){
                hoverDirection=direction;
                hoverSince=now;
                waitForExit=direction && (ImGui::IsWindowAppearing() || std::abs(previousMax-maxScroll)>.5f);
            }
            previousMax=maxScroll;
            const bool showUp=canUp && !(direction<0 && waitForExit);
            const bool showDown=canDown && !(direction>0 && waitForExit);
            if(direction && !waitForExit && !requestPaint && !requestSection){
                if(ImGui::IsMouseClicked(0) && !ImGui::IsAnyItemActive()){
                    ImGui::SetScrollY(std::clamp(scrollY+direction*24.f*sc,0.f,maxScroll));
                    hoverSince=now;
                    request_extra_frame();
                }else if(!waitForExit && !ImGui::IsAnyMouseDown() && !ImGui::IsAnyItemActive()){
                    if(now-hoverSince>=.28)
                        ImGui::SetScrollY(std::clamp(scrollY+direction*sc*210.f*std::clamp(mouse.DeltaTime,.005f,.06f),0.f,maxScroll));
                    request_extra_frame();
                }
            }
            ImGui::PushClipRect({listRect.Min.x,showUp?upRect.Max.y:listRect.Min.y},
                                {listRect.Max.x,showDown?downRect.Min.y:listRect.Max.y},true);
            std::vector<int> visible;
            for(int id:g.order)if(id!=8||g.paint||g.useColor)visible.push_back(id);
            int from=-1,to=-1;
            auto loadInk=[&](const PlusMasks::Field& f){g.paint=true;g.ink.field=f;g.ink.field.surface.clear();g.maskLink=0;changed=true;};
            auto category=[&](const char* title,int id){
                auto key=ImGui::GetID(title);auto* store=ImGui::GetStateStorage();
                if(id==1&&requestSection){store->SetBool(key,true);ImGui::SetScrollY(0.f);}
                if(id==8&&requestPaint){store->SetBool(key,true);ImGui::SetScrollHereY(.1f);}
                bool open=store->GetBool(key,false);
                auto p=ImGui::GetCursorScreenPos();float w=ImGui::GetContentRegionAvail().x,h=ImGui::GetFrameHeight()+3*sc;
                const bool sortable=id>=3&&id<=8&&id!=7;
                float grip=sortable?21*sc:0.f;
                ImGui::SetCursorScreenPos({p.x+grip,p.y});
                if(ImGui::InvisibleButton(title,{w-grip-(sortable?97*sc:0),h})){
                    store->SetBool(key,open=!open);
                    if(open&&(id==1||id==2))topView=id==1;
                }
                auto drop=[&]{
                    if(!ImGui::BeginDragDropTarget())return;
                    auto* payload=ImGui::AcceptDragDropPayload("VASEMOD",ImGuiDragDropFlags_AcceptBeforeDelivery|ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
                    if(payload&&payload->DataSize==sizeof(int)){
                        int source=*static_cast<const int*>(payload->Data);
                        if(source!=id){
                            bool below=std::find(visible.begin(),visible.end(),source)<std::find(visible.begin(),visible.end(),id);
                            float y=below?p.y+h:p.y;
                            auto* line=ImGui::GetWindowDrawList();
                            line->AddLine({p.x,y},{p.x+w,y},IM_COL32(255,144,82,255),3*sc);
                            line->AddCircleFilled({p.x+3*sc,y},3*sc,IM_COL32(255,144,82,255));
                            if(payload->IsDelivery()){from=source;to=id;}
                        }
                    }
                    ImGui::EndDragDropTarget();
                };
                auto* d=ImGui::GetWindowDrawList();
                d->AddRectFilled(p,{p.x+w,p.y+h},ImGui::IsItemHovered()?IM_COL32(88,88,96,255):IM_COL32(63,63,70,255),4*sc);
                if(sortable)drop();
                auto color=IM_COL32(255,153,95,255);
                float y=p.y+h*.5f,x=p.x+w-13*sc;
                auto xy=[&](float a,float b){return ImVec2(p.x+grip+(14+a)*sc,y+b*sc);};
                auto line=[&](float a,float b,float c,float e){d->AddLine(xy(a,b),xy(c,e),color,1.4f*sc);};
                switch(id){
                case 1: // Section and control points
                    d->AddCircle(xy(0,0),6*sc,color,24,1.2f*sc);
                    for(float k:{-6.f,6.f}){d->AddCircleFilled(xy(k,0),1.8f*sc,color);d->AddCircleFilled(xy(0,k),1.8f*sc,color);}break;
                case 2: // Vase profile
                    for(float k:{-1.f,1.f}){line(4*k,-7,2*k,-3);line(2*k,-3,6*k,3);line(6*k,3,4*k,7);}
                    line(-4,-7,4,-7);line(-4,7,4,7);break;
                case 3: // Relief
                    for(float k:{-4.f,0.f,4.f}){line(-7,k,-3,k-2);line(-3,k-2,3,k+2);line(3,k+2,7,k);}break;
                case 4:
                    for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j)d->AddCircleFilled(xy(5*i,5*j),1.55f*sc,color);break;
                case 5:
                    d->AddRect(xy(-7,-6),xy(7,6),color,2*sc,0,1.3f*sc);
                    line(-7,4,-2,-1);line(-2,-1,1,2);line(1,2,4,0);line(4,0,7,3);d->AddCircleFilled(xy(3,-3),1.4f*sc,color);break;
                case 6:
                    line(-6,-6,6,-6);line(-6,6,6,6);line(-5,-6,5,6);line(5,-6,-5,6);break;
                case 8:
                    line(-4,2,4,-6);line(-1,5,7,-3);line(4,-6,7,-3);line(-4,2,-1,5);
                    d->AddTriangleFilled(xy(-5,2),xy(-1,6),xy(-8,7),color);break;
                case 7:
                    for(float k:{-5.f,0.f,5.f}){line(-7,k,7,k);d->AddCircleFilled(xy(k==0?3:-3,k),2.1f*sc,color);}break;
                }
                d->AddText({p.x+grip+29*sc,y-ImGui::GetFontSize()/2},IM_COL32_WHITE,title);
                for(float side:{-1.f,1.f})d->AddLine({x+side*5*sc,y+(open?2:-2)*sc},{x,y+(open?-3:3)*sc},IM_COL32_WHITE,1.6f*sc);
                if(id>=3&&id<=8&&id!=7){
                    int pos=int(std::find(visible.begin(),visible.end(),id)-visible.begin());
                    float step=21*sc;
                    auto ctrl=[&](const char* label,int offset,bool enabled){
                        float left=offset==3?p.x:x-step*offset-31*sc;
                        ImGui::SetCursorScreenPos({left,p.y});
                        bool click=ImGui::InvisibleButton(label,{step,h});
                        if(ImGui::IsItemHovered()&&enabled)d->AddRectFilled({left,p.y},{left+step,p.y+h},offset==0?IM_COL32(217,51,69,255):IM_COL32(110,90,84,255),3);
                        if(offset==3){
                            for(int j=-1;j<2;++j)for(int i:{-1,1})d->AddCircleFilled({left+step*.5f+i*2*sc,y+j*4*sc},1.3f*sc,IM_COL32(206,206,214,255));
                        }else if(offset==1||offset==2){
                            float cx=left+step*.5f,dy=offset==2?4*sc:-4*sc;
                            d->AddTriangleFilled({cx-5*sc,y+dy},{cx+5*sc,y+dy},{cx,y-dy},enabled?IM_COL32_WHITE:IM_COL32(125,125,133,255));
                        }else if(offset>=0)d->AddText({left+step*.5f-ImGui::CalcTextSize(label).x*.5f,y-ImGui::GetFontSize()*.5f},enabled?IM_COL32_WHITE:IM_COL32(125,125,133,255),label);
                        return click&&enabled;
                    };
                    auto after=ImGui::GetCursorScreenPos();
                    ImGui::PushID(id);
                    ctrl("##drag",3,true);
                    drop();
                    if(ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoDisableHover)){
                        ImGui::SetDragDropPayload("VASEMOD",&id,sizeof(int));
                        auto corner=ImGui::GetCursorScreenPos();
                        ImGui::Dummy({w,h});
                        auto* ghost=ImGui::GetWindowDrawList();
                        ghost->AddRectFilled(corner,{corner.x+w,corner.y+h},IM_COL32(70,70,79,240),4*sc);
                        for(int j=-1;j<2;++j)for(int k:{-1,1})
                            ghost->AddCircleFilled({corner.x+(11+k*2)*sc,corner.y+h*.5f+j*4*sc},1.4f*sc,IM_COL32(210,210,217,255));
                        ghost->AddText({corner.x+26*sc,corner.y+(h-ImGui::GetFontSize())*.5f},IM_COL32_WHITE,title);
                        ImGui::EndDragDropSource();
                    }
                    if(ctrl("^",2,pos>0)){from=id;to=visible[pos-1];}
                    if(ctrl("v",1,pos+1<int(visible.size()))){from=id;to=visible[pos+1];}
                    if(id==8&&ctrl("x",0,true)){g.removeColor();g.removePaint();changed=true;}
                    if(ctrl("##expand",-1,true))store->SetBool(key,open=!open);
                    ImGui::PopID();
                    ImGui::SetCursorScreenPos(after);
                }
                ImGui::PushID(title);
                return open;
            };
            if(category(bottomView?"1   Bottom Section":"1   Cross Section Shape",1)){
            if(editingLower){
                num("Bottom rotation",g.bottomRotation,-180,180);
                double size=g.profile.front().r*g.diameter;
                num("Bottom size",size,float(.04*g.diameter),float(g.diameter));
                if(size!=initialRadius*g.diameter)g.profile.front().r=std::clamp(size/g.diameter,.04,1.);
            }
            int previous=g.shape;
            ImGui::TextUnformatted("Style");ImGui::SameLine();
            choices("##section",g.shape,"Round\0Polygon\0Wave\0SVG / Image\0Cylinder\0Draw\0Free Shape\0");
            if(editingLower&&g.shape==4)g.shape=previous;
            if(previous!=g.shape){
                invalidSvg=false;
                if(previous==4||g.shape==4){
                    if(g.cylinderProfile.empty()){
                        g.cylinderProfile=g.profile;
                        for(auto& k:g.cylinderProfile)k={k.z,1.};
                    }
                    g.profile.swap(g.cylinderProfile);index=-1;drag=0;
                }
                topView=true;point=-1;radial.clear();removed.clear();zoom=1;focusX=focusY=.5f;}
                if(g.shape==1||g.shape==2)count(g.shape==1?"Edges":"Waves",g.lobes,3,32);
                if(g.shape==1)num("Rounding",g.soft,0,1);
                if(g.shape==2){num("Amplitude (%)",g.depth,0,80);changed|=ImGui::Checkbox("Straight",&g.straight);}
                if(g.shape==3){
                    {
                        auto file=PlusSvgLibrary::choose(PlusSvgLibrary::Filter::Stamp);
                        ImGui::SameLine();ImGui::TextDisabled("Simple single shapes only");


                        if(!file.empty()){
                            imageSection=!file.Lower().EndsWith(".svg");
                            invalidSvg=!(imageSection?plusImageOutline(file,original):plusVaseOutline(file,original));
                            if(!invalidSvg){g.contour=original;changed=true;point=-1;drag=0;topView=true;zoom=1;focusX=focusY=.5f;}
                        }
                        ui->disabled_begin(g.contour.empty()||original.empty());
                        if(ImGui::Button("Reset outline")){g.contour=original;point=-1;changed=true;}
                        ui->disabled_end();
                        ImGui::SameLine();
                        ui->disabled_begin(point<0||point>=int(g.contour.size()/6)||g.contour.size()<=18);
                        if(ImGui::Button("Delete point")&&point>=0&&point<int(g.contour.size()/6)&&g.contour.size()>18){
                            g.contour.erase(g.contour.begin()+6*point,g.contour.begin()+6*point+6);
                            point=-1;changed=true;
                        }
                        ui->disabled_end();
                        ImGui::TextDisabled("Outer path only. Right-click a point to delete.");
                        if(!g.contour.empty()&&!plusSvgError.empty())ImGui::TextWrapped("%s",plusSvgError.c_str());
                        if(invalidSvg)ImGui::TextWrapped("%s",imageSection?"Use a simple silhouette on a transparent or contrasting background.":"Cannot read this SVG. Choose a visible path or outline.");
                    }
                    if(g.contour.empty())ImGui::TextDisabled("%s","Choose an SVG outline or silhouette image.");
                }
                if(g.shape==5){
                    int oldSymmetry=g.symmetry;
                    choices("##symmetry",g.symmetry,"Half\0Quarter\0Windmill\0Free\0");
                    if(oldSymmetry!=g.symmetry){radial.clear();removed.clear();point=-1;topView=true;}
                    if(g.symmetry==2)ImGui::TextDisabled("Windmill: rotate by 90 degrees.");
                    if(g.symmetry==1)ImGui::TextDisabled("Quarter: mirror across both axes.");
                    ImGui::TextDisabled("Click path to add. Double-click to toggle curve.");
                    if(ImGui::Button("Smooth")){
                        auto prev=g.drawn;
                        for(int j=0;j<g.N;++j){
                            int l=g.symmetry<2?std::max(0,j-1):(j+g.N-1)%g.N;
                            int r=g.symmetry<2?std::min(g.N-1,j+1):(j+1)%g.N;
                            g.drawn[j]=(prev[l]+2*prev[j]+prev[r])/4;
                        }
                        changed=true;
                    }
                }
                if(g.shape==6){changed|=ImGui::Checkbox("Uniform",&g.uniform);ImGui::SameLine();if(ImGui::Button("Reroll")){++g.seed;changed=true;}}
                ImGui::TextUnformatted("Mesh resolution");ImGui::SameLine();choices("##quality",g.quality,"Standard\0High\0Ultra\0");
                if(ImGui::IsItemHovered())ImGui::SetTooltip("Higher resolution adds more triangles for smoother curves and increases generation time.");
                count("Subdivision",g.subdiv,1,4);
            }
            ImGui::PopID();
            if(changed&&g.shape==3)g.sampleSvg();
            if(editingLower){
                exchangeSections();
                auto params=[](const PlusCreatorSection& a){
                    return std::tie(a.shape,a.lobes,a.symmetry,a.seed,a.depth,a.soft,a.straight,a.uniform,a.contour,a.drawn);
                };
                if(g.linked&&(params(g)!=params(g.lower)||g.bottomRotation!=0||
                    std::abs(g.profile.front().r-initialRadius)>1e-8)){
                    g.linked=false;g.lowerCreated=true;changed=true;
                }
            }
            if(g.independent()&&g.lower.shape==3&&g.lower.radii.empty())
                ImGui::TextWrapped("Bottom needs a closed silhouette with one intersection per ray from the center.");
            if(category("2   Body Shape",2)){
                num("Height",g.height,10,500);num("Diameter",g.diameter,10,400);
                double topDiameter=g.profile.back().r*g.diameter;
                num("Top diameter",topDiameter,float(.04*g.diameter),float(g.diameter));
                g.profile.back().r=std::clamp(topDiameter/g.diameter,.04,1.);
                double bottomDiameter=g.profile.front().r*g.diameter;
                num("Bottom diameter",bottomDiameter,float(.04*g.diameter),float(g.diameter));
                if(bottomDiameter!=g.profile.front().r*g.diameter){
                    if(g.linked&&!g.bottomReason()){
                        g.lower=static_cast<const PlusCreatorSection&>(g);lowerOriginal=original;
                        g.lowerCreated=true;g.linked=false;
                    }
                    g.profile.front().r=std::clamp(bottomDiameter/g.diameter,.04,1.);
                }
                num("Smoothing",g.profileSmooth,0,1);
            }
            ImGui::PopID();
            for(int mod:visible){
            ui->disabled_begin(g.shape==3&&!g.independent()&&mod!=6);
            if(mod==3){
            if(category("Surface Effects",3)){
                choices("##effects",g.effect,"None\0Soft Strip\0Voronoi\0Low Poly\0Hard Strip\0");
                if(g.effect==1||g.effect==4){
                    changed|=ImGui::Checkbox("Double strip",&g.doubleStrip);
                    if(g.doubleStrip)changed|=ImGui::Checkbox("Invert One Line",&g.reverseLine);
                    count("Density",g.strips,3,128);num("Strip width",g.stripWidth,.2f,4);num("Strip height",g.stripSize,.1f,6);num("Rotation",g.stripTwist,-360,360);
                }
                if(g.effect==2){count("Density",g.cells,4,22);num("Web width",g.web,.12f,.6f);
                    num("Top opening (%)",g.holesTop,0,200);
                    num("Bottom opening (%)",g.holesBottom,0,200);
                    num("Solid top rim (mm)",g.rimTopMM,0,float(g.height));
                    num("Solid bottom rim (mm)",g.rimBottomMM,0,float(g.height));}
                if(g.effect==3)count("Facets",g.facets,5,40);
            }
            ImGui::PopID();
            }
            if(mod==4){
            if(category("Pattern",4)){
                choices("##pattern",g.pattern,"None\0Sine\0Grooves\0Diamond\0Ripple\0Horizontal wave\0Vertical wave\0Bumps\0Bubbles\0Pleats\0Hexagon\0Triangle\0Guilloche\0Voronoi\0");
                if(g.pattern){
                    num("Amplitude",g.amount,0,8);if(g.pattern==13)count("Cells",g.cells,4,22);else{
                    count("Repeat",g.repeat,1,64);num("Cycles",g.cycles,1,40);}
                    num("Phase",g.phase,0,360);num("Turn",g.turn,-720,720);
                }

                if(g.pattern||g.texture||g.effect==1||g.effect==4){
                    changed|=ImGui::Checkbox("Invert",&g.invert);
                    num("Fade top (%)",g.fadeTop,0,100);num("Fade bottom (%)",g.fadeBottom,0,100);
                    num("Smooth top (%)",g.capTop,0,50);num("Smooth bottom (%)",g.capBottom,0,50);
                }
            }
            ImGui::PopID();
            }
            if(mod==5){
            if(category("Texture & Heightmap",5)){
                auto file=PlusSvgLibrary::choose(PlusSvgLibrary::Filter::Stamp);
                ImGui::SameLine();ImGui::TextDisabled("SVG or image");
                static bool heightmapError=false;
                if(!file.empty()){
                    wxImage image=plusVaseHeightmap(file);
                    heightmapError=!image.IsOk();
                    if(image.IsOk()){
                        image=image.ConvertToGreyscale();
                        double ratio=std::min(1.,2048./std::max(image.GetWidth(),image.GetHeight()));
                        g.texW=std::max(1,int(image.GetWidth()*ratio));g.texH=std::max(1,int(image.GetHeight()*ratio));
                        image.Rescale(g.texW,g.texH,wxIMAGE_QUALITY_HIGH);g.original.resize(g.texW*g.texH);
                        for(size_t i=0;i<g.original.size();++i)g.original[i]=image.GetData()[i*3];
                        g.smoothTexture();g.texture=true;changed=true;
                    }
                }
                changed|=PlusMasks::slotsUI(!g.pixels.empty(),[&]{
                    PlusMasks::Field f;f.w=1024;f.h=512;f.data.resize(f.w*f.h);
                    for(int j=0;j<f.h;++j)for(int i=0;i<f.w;++i){
                        double q=(i+.5)/f.w,t=1-(j+.5)/f.h;
                        double radius=g.diameter*.5*g.radiusAt(t)*g.sectionRadius(2*PI*q,t);
                        f.data[j*f.w+i]=(unsigned char)std::clamp(255*g.textureSample(q,t,radius),0.,255.);
                    }
                    f.surface="5:"+PlusLiveVase::sourceId();
                    return f;
                },[&](const PlusMasks::Field& f){
                    g.original.resize(f.w*f.h);
                    for(int j=0;j<f.h;++j)for(int i=0;i<f.w;++i)g.original[j*f.w+i]=(unsigned char)(255*f.sample((i+.5)/f.w,(j+.5)/f.h));
                    g.mapping=0;g.texScale=g.texRepeat=g.texRows=1;g.texAngle=g.texOffset=g.texShiftY=0;
                    g.texW=f.w;g.texH=f.h;g.blur=0;g.smoothTexture();g.texture=true;
                },nullptr,PlusLiveVase::sourceId());
                if(heightmapError)ImGui::TextColored(ImVec4(1,.4f,.35f,1),"Could not read the heightmap.");
                if(!g.pixels.empty()){
                    changed|=ImGui::Checkbox("Use heightmap",&g.texture);
                    choices("##mapping",g.mapping,"Cylinder\0Square\0Planar XY\0");
                    int before=g.blur;count("Smoothing",g.blur,0,16);if(before!=g.blur)g.smoothTexture();
                    num("Depth",g.texDepth,0,5);num("Scale",g.texScale,.1f,5);
                    num("Repeat X",g.texRepeat,1,24);num("Repeat Y",g.texRows,1,24);
                    num("Shear (deg)",g.texAngle,-360,360);num("Offset X",g.texOffset,-1,1);num("Offset Y",g.texShiftY,-1,1);
                    num("Fade top (%)",g.fadeTop,0,100);num("Fade bottom (%)",g.fadeBottom,0,100);
                }
            }
            ImGui::PopID();
            }
            if(mod==6){
                if(category("Shape Transform",6)){
                    choices("##transform",g.transform,"None\0Twist\0");
                    if(g.transform)num("Twist (deg)",g.twist,-720,720);
                }
                ImGui::PopID();
            }
            if(mod==8){
                if(category("Paint",8)){
                    CreatorBrush::panelOpen=g.paint||g.useColor;
                    auto& colorView=CreatorBrush::colorView;
                    float tile=(ImGui::GetContentRegionAvail().x-2*sc)*.5f;
                    for(int i=0;i<2;++i){
                        if(i)ImGui::SameLine(0,2*sc);
                        ImGui::PushStyleColor(ImGuiCol_Button,(colorView==bool(i))?ImVec4(.88f,.43f,.27f,1):ImVec4(.27f,.27f,.30f,1));
                        if(ImGui::Button(i?"Color":"Mask",{tile,0})){
                            colorView=i!=0;
                            if(colorView&&!g.useColor&&!g.material.field.valid()&&g.filament==1&&
                               wxGetApp().plater()->get_extruders_colors().size()>1)g.filament=2;
                            changed=true;
                        }
                        ImGui::PopStyleColor();
                    }
                    auto paintField=[&](PlusMasks::Field& f){
                        auto& brush=CreatorBrush::tool;
                        auto& stroke=CreatorBrush::stroke;
                        const bool writable=colorView?g.maskLink!=1:g.maskLink!=2;
                        CreatorBrush::editing=writable&&g.supportsFacets();
                        if(auto clicked=plusColorBrushRow(ui,GUI_App::dark_mode(),brush,PlusStamp::active(&f),sc,260*sc,true)){
                            PlusStamp::off(&f);brush=clicked;
                        }
                        const bool wasStamp=PlusStamp::active(&f);
                        bool stamp=PlusStamp::button(&f,true,24*sc);
                        if(wasStamp&&!stamp)brush=ImGui::CircleButtonIcon;
                        if(stamp)plusToolSlider("Stamp size",&PlusStamp::creatorSize,.5f,200.f,"%.2f mm");
                        bool gap=false;
                        if(!stamp){
                            if(brush==ImGui::CircleButtonIcon||brush==ImGui::SphereButtonIcon)
                                plusToolSlider("Brush size",&CreatorBrush::radius,.4f,40.f,"%.2f mm");
                            else if(brush==ImGui::HeightRangeIcon)
                                plusToolSlider("Height range",&CreatorBrush::height,.2f,50.f,"%.2f mm");
                            else if(brush==ImGui::FillButtonIcon)
                                plusToolSlider("Fill angle",&CreatorBrush::angle,0.f,90.f,"%.1f deg");
                            else if(brush==ImGui::GapFillIcon){
                                plusToolSlider("Gap area",&TriangleSelectorPatch::gap_area,0.f,5.f,"%.2f mm^2");
                                gap=ImGui::Button("Perform");
                            }
                        }
                        ImU32 tint=IM_COL32(255,125,31,255);
                        if(colorView){
                            const auto colors=wxGetApp().plater()->get_extruders_colors();
                            if(g.filament>0&&size_t(g.filament)<=colors.size()){
                                const auto& c=colors[g.filament-1];
                                tint=ImGui::ColorConvertFloat4ToU32({c.r(),c.g(),c.b(),1.f});
                            }
                        }
                        changed|=PlusMasks::slotsUI(f.valid(),[&]{
                            auto saved=f;saved.surface="8:"+PlusLiveVase::sourceId();return saved;
                        },[&](const PlusMasks::Field& source){
                            if(colorView){g.useColor=true;f=source;f.surface.clear();g.maskLink=0;}
                            else loadInk(source);
                        },nullptr,PlusLiveVase::sourceId(),tint);
                        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(3*sc,3*sc));
                        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(2*sc,4*sc));
                        if(ImGui::Button("Blank mask")){
                            f={};f.w=512;f.h=256;f.data.resize(f.w*f.h);changed=true;
                        }
                        ImGui::SameLine();
                        const bool canCopy=g.ink.field.valid();
                        ui->disabled_begin(!canCopy);
                        if(ImGui::Button(colorView?"Copy mask to color":"Copy to color")){
                            g.useColor=true;g.material.field=g.ink.field;g.maskLink=0;changed=true;
                        }
                        ui->disabled_end();
                        ImGui::SameLine();
                        if(ImGui::Button(g.maskLink?"Unlink":colorView?"Link to mask":"Link to color")){
                            if(g.maskLink)g.maskLink=0;
                            else{
                                g.useColor=true;g.paint=true;
                                if(colorView)g.ink.field=f;else g.material.field=f;
                                g.maskLink=colorView?2:1;
                            }
                            changed=true;
                        }
                        ImGui::PopStyleVar(2);
                        auto& io=ImGui::GetIO();
                        bool over=CreatorBrush::editing&&!io.WantCaptureMouse&&!ImGui::IsAnyItemActive()&&!ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow);
                        const bool queued=std::exchange(CreatorBrush::pendingPress,false);
                        bool first=queued||(over&&ImGui::IsMouseClicked(0));
                        const Vec2d pixel=queued?CreatorBrush::pressPixel:Vec2d(io.MousePos.x,io.MousePos.y);
                        if(over){
                            float zoom=float(wxGetApp().plater()->get_camera().get_zoom());
                            if(stamp)PlusStamp::outline(&f,PlusStamp::creatorSize*zoom);
                            else if(brush==ImGui::CircleButtonIcon||brush==ImGui::SphereButtonIcon)
                                ImGui::GetForegroundDrawList()->AddCircle(io.MousePos,CreatorBrush::radius*zoom,io.KeyShift?IM_COL32(255,87,100,255):IM_COL32(255,169,91,255),64,1.5f);
                        }
                        if(!io.MouseDown[0]||!over)stroke.reset();
                        if((first&&(stamp||brush!=ImGui::GapFillIcon))||gap){
                            stroke=std::make_unique<CreatorBrush::Stroke>();
                            if(!stroke->begin(g))stroke.reset();
                        }
                        bool applied=false;
                        if(stroke&&(first||gap||(!stamp&&over&&io.MouseDown[0]&&brush!=ImGui::FillButtonIcon)))
                            applied=stroke->paint(g,f,brush,CreatorBrush::radius,CreatorBrush::height,CreatorBrush::angle,gap,pixel);
                        if(stamp){
                            applied=PlusStamp::creatorPanel(f,g.diameter,g.height,[&](double u,double t){
                                return g.diameter*.5*g.radiusAt(t)*g.sectionRadius(2*PI*u,t);
                            });
                            PlusStamp::creatorClick=false;
                        }
                        if(!io.MouseDown[0])stroke.reset();
                        if(applied){changed=true;if(colorView)g.useColor=true;else g.paint=true;}
                        if(!g.supportsFacets())ImGui::TextWrapped("Direct painting needs a non-perforated loft with an editable surface.");
                        else if(!stamp)ImGui::TextDisabled("Paint on model  /  Shift to erase");
                    };
                    if(colorView){
                        if(g.maskLink==1&&ImGui::Button("Unlink from mask")){g.maskLink=0;changed=true;}
                        if(g.useColor&&ImGui::SmallButton("Clear color")){g.removeColor();changed=true;}
                        ImGui::PushID("material");
                    const auto palette=wxGetApp().plater()->get_extruders_colors();
                    int n=int(palette.size());
                    for(int i=0;i<n;++i){
                        ImGui::PushID(i);
                        const auto& col=palette[i];
                        if(i%8)ImGui::SameLine(0,4*sc);
                        if(ImGui::ColorButton("##filament",ImVec4(col.r(),col.g(),col.b(),1),ImGuiColorEditFlags_NoTooltip|ImGuiColorEditFlags_NoDragDrop,{25*sc,25*sc})){
                            g.filament=i+1;changed=true;
                        }
                        if(g.filament==i+1)ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),IM_COL32(255,154,91,255),3,0,2*sc);
                        if(ImGui::IsItemHovered())ImGui::SetTooltip("Filament %d",i+1);
                        ImGui::PopID();
                    }
                    if(n<2)ImGui::TextWrapped("Add a second filament for multicolor printing.");
                    if(!g.supportsFacets()||rim.enabled)ImGui::TextWrapped("Surface assignment needs a single non-perforated loft.");
                    if(g.applyProcess)ImGui::TextWrapped("Spiral vase settings will not be applied with Color.");
                    auto& f=g.material.field;

                    if(g.maskLink!=1){
                        if(!f.valid()){f={};f.w=512;f.h=256;f.data.resize(f.w*f.h);}
                        paintField(f);
                    }
                    if(f.valid()&&g.maskLink!=1&&!PlusStamp::active(&f)){
                        num("Scale",f.scale,.05f,5);num("Rotation",f.rotation,-180,180);
                        num("Offset X",f.x,-1,1);num("Offset Y",f.y,-1,1);
                        changed|=ImGui::Checkbox("Array",&f.array);
                        if(f.array){
                            count("Count X",f.nx,1,40);count("Count Y",f.ny,1,40);
                            num("Gap X",f.gapX,0,2);num("Gap Y",f.gapY,0,2);
                        }
                    }
                        ImGui::PopID();
                    }else{
                    auto& ink=g.ink;
                    auto& f=ink.field;
                    if(g.maskLink==2&&ImGui::Button("Unlink from color")){g.maskLink=0;changed=true;}
                    if(g.maskLink==2)ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true);


                    if(!f.valid()&&g.maskLink!=2){f={};f.w=512;f.h=256;f.data.resize(f.w*f.h);}
                    if(f.valid()){
                        paintField(f);
                        if(g.maskLink==2)ImGui::PopItemFlag();
                        choices("##relief",ink.mode,"Emboss\0Deboss\0Both\0");
                        num("Depth (mm)",ink.depth,0,8);
                        if(g.maskLink==2)ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true);
                        if(!PlusStamp::active(&f)){
                        num("Scale",f.scale,.05f,5);num("Rotation",f.rotation,-180,180);
                        num("Offset X",f.x,-1,1);num("Offset Y",f.y,-1,1);
                        changed|=ImGui::Checkbox("Array",&f.array);
                        if(f.array){
                            count("Count X",f.nx,1,40);count("Count Y",f.ny,1,40);
                            num("Gap X",f.gapX,0,2);num("Gap Y",f.gapY,0,2);
                        }
                        changed|=ImGui::Checkbox("Invert Mask",&f.invert);
                        }
                        if(g.maskLink==2)ImGui::PopItemFlag();
                        num("Transition (%)",ink.transition,0,5);

                    }
                    if(!f.valid()&&g.maskLink==2)ImGui::PopItemFlag();
                    }
                }
                ImGui::PopID();
            }
            ui->disabled_end();
            }
            if(!CreatorBrush::editing){CreatorBrush::stroke.reset();CreatorBrush::pendingPress=false;}
            if(wasOpen!=CreatorBrush::panelOpen){++PlusLiveVase::revision;request_extra_frame();}
            if(from!=to&&to>=0&&from>=0){
                auto first=std::find(g.order.begin(),g.order.end(),from),last=std::find(g.order.begin(),g.order.end(),to);
                if(first!=g.order.end()&&last!=g.order.end()){
                    if(first<last)std::rotate(first,first+1,last+1);
                    else std::rotate(last,first,first+1);
                    changed=true;
                }
            }
            if(g.shape!=3&&g.effect==2)g.hollow=true;
            g.perforate=g.effect==2;
            if(changed&&g.maskLink==1)g.material.field=g.ink.field;
            if(changed&&g.maskLink==2)g.ink.field=g.material.field;
            auto masked=[&](int id){
                return g.paint&&g.ink.field.valid()&&std::find(g.order.begin(),g.order.end(),8)<std::find(g.order.begin(),g.order.end(),id);
            };
            g.ink.skipStrip=masked(3);g.ink.skipWave=g.ink.skipPattern=masked(4);
            g.ink.skipTexture=masked(5);g.ink.skipTwist=masked(6);
            if(category("7   Extras",7)){
            ImGui::Separator();
            if(ImGui::Checkbox("Hollow",&g.hollow)){changed=true;if(!g.hollow&&g.effect==2){g.effect=0;g.perforate=false;}}
            if(g.hollow){
                g.floorMM=std::min(g.floorMM,g.height*.45);
                num("Wall thickness",g.wall,.4f,12);
                changed|=ImGui::Checkbox("Bottom",&g.bottom);
                if(g.bottom){
                    num("Floor thickness",g.floorMM,.4f,float(g.height*.45));
                    ui->disabled_begin(g.shape==3);
                    changed|=ImGui::Checkbox("Drain hole",&g.hole);
                    if(g.shape!=3&&g.hole){num("Hole diameter",g.holeMM,1,float(g.diameter));num("Hole X",g.holeX,-100,100);num("Hole Y",g.holeY,-100,100);}
                    ui->disabled_end();
                }
            }
            ImGui::Separator();rimControls(rim,float(g.wall),g.hollow,float(g.height),float(g.bottom?g.floorMM:0));
            if(g.hollow&&g.bottom){ui->disabled_begin(g.shape==3);num("Inner bevel",g.bevel,0,50);ui->disabled_end();}
            ImGui::Separator();
            ui->disabled_begin(g.hollow);ImGui::Checkbox("Apply process settings for vase mode",&g.applyProcess);ui->disabled_end();
            }
            const double lid=g.hollow&&g.wall>=2&&rim.enabled&&rim.closeTop&&g.height-(g.bottom?g.floorMM:0.)>=2.?std::min(double(rim.lidMM),g.height-(g.bottom?g.floorMM:0.)-1.6):0.;
            if(g.lidMM!=lid){g.lidMM=lid;changed=true;}
            ImGui::PopID();
            ImGui::PopClipRect();
            auto drawScrollArrow=[&](const ImRect& rect,int dir){
                auto* draw=ImGui::GetWindowDrawList();
                const auto c=rect.GetCenter();
                const float r=4.5f*sc;
                draw->AddRectFilled(rect.Min,rect.Max,direction==dir?IM_COL32(69,69,76,255):IM_COL32(48,48,52,255),5.f*sc);
                draw->AddTriangleFilled({c.x-r,c.y-dir*r*.65f},{c.x+r,c.y-dir*r*.65f},
                                        {c.x,c.y+dir*r*.8f},IM_COL32(255,152,126,255));
            };
            if(showUp)drawScrollArrow(upRect,-1);
            if(showDown)drawScrollArrow(downRect,1);
            ImGui::EndChild();ImGui::PopStyleColor(3);
            ImGui::Separator();
            GLGizmoUtils::render_tooltip_button(ui,*this,{{"Wheel","Zoom"},{"Middle drag","Pan"},{"Ring handles","Drag to resize or change height"},{"Click outline","Insert point"},{"Double-click point","Corner / Bezier"},{"Right click","Delete point"}},ImGui::GetWindowPos().x,ImGui::GetWindowPos().y);
            ImGui::SameLine();
            if(ImGui::Button("Reset")){zoom=1;focusX=focusY=.5f;g=PlusVaseGeometry{};rim={};radial.clear();removed.clear();point=-1;index=-1;drag=0;topView=false;changed=true;}
            ImGui::SameLine();
            GLGizmoUtils::begin_right_aligned_buttons({_L("Make"),_L("Cancel")});
            bool missing=(g.shape==3&&(g.contour.empty()||!plusSvgError.empty()))||(g.independent()&&g.lower.shape==3&&g.lower.radii.empty());
            bool invalidColor=g.useColor&&(!g.supportsFacets()||rim.enabled||!g.material.field.valid()||
                g.filament<1||size_t(g.filament)>wxGetApp().plater()->get_extruders_colors().size());
            missing|=invalidColor||PlusLiveVase::generating;
            ui->disabled_begin(missing);
            if(makeButton("Make")&&PlusLiveVase::make&&!missing){
                auto fn=PlusLiveVase::make;auto value=g;PlusLiveVase::generating=true;
                wxGetApp().CallAfter([fn,value]{
                    if(!PlusLiveVase::generating)return;
                    fn(value);PlusLiveVase::generating=false;
                    if(!PlusLiveVase::active){
                        zoom=1;focusX=focusY=.5f;index=point=-1;radial.clear();removed.clear();topView=focus=false;
                    }
                    wxGetApp().plater()->get_view3D_canvas3D()->set_as_dirty();
                });
            }
            if(invalidColor&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Color requires a mask, an available filament and a single non-perforated loft.");
            ui->disabled_end();ImGui::SameLine();
            if(ImGui::Button("Cancel")){PlusLiveVase::close();changed=true;focus=false;}
            if(!g.hollow||g.wall<2)rim.enabled=false;
            if(!PlusLiveVase::makeError.empty())ImGui::OpenPopup("Creator##makeError");
            if(ImGui::BeginPopupModal("Creator##makeError",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
                ImGui::PushTextWrapPos(340*sc);ImGui::TextUnformatted(PlusLiveVase::makeError.c_str());ImGui::PopTextWrapPos();
                if(ImGui::Button("OK",{-1,0})){PlusLiveVase::makeError.clear();ImGui::CloseCurrentPopup();}
                ImGui::EndPopup();
            }
            pendingEdit|=changed;
            if(pendingEdit&&!ImGui::IsAnyItemActive()&&!CreatorBrush::stroke&&PlusLiveVase::active){
                history.resize(cursor+1);history.push_back(g);
                size_t bytes=0;
                for(auto& step:history)bytes+=step.original.size()+step.pixels.size()+step.ink.field.data.size()+step.material.field.data.size();
                if(history.size()>24||bytes>48000000)history.erase(history.begin());
                cursor=history.size()-1;pendingEdit=false;
            }
            PlusCreatorHistory::canUndo=cursor>0;
            PlusCreatorHistory::canRedo=cursor+1<history.size();
            if(changed){++PlusLiveVase::revision;set_as_dirty();request_extra_frame();}
            auto& handles=PlusLiveVase::handles;handles.clear();
            auto* plate=wxGetApp().plater()->get_partplate_list().get_curr_plate();
            if(PlusLiveVase::active&&plate&&!missing&&!CreatorBrush::editing){
                const auto& cam=wxGetApp().plater()->get_camera();
                Matrix4d mat=cam.get_projection_matrix().matrix()*cam.get_view_matrix().matrix();
                Vec3d c=plate->get_center_origin();
                auto project=[&](double x,double y,double t){
                    Vec4d p=mat*Vec4d(c.x()+x,c.y()+y,c.z()+t*g.height,1.);
                    return ImVec2(float((1+p.x()/p.w())*.5*screen.x),float((1-p.y()/p.w())*.5*screen.y));
                };
                auto* draw=ImGui::GetBackgroundDrawList();
                double dy=project(0,0,1).y-project(0,0,0).y;
                auto ring=[&](int id,double t,double r){
                    ImVec2 a,b,last;
                    auto col=id==-2?IM_COL32(255,109,154,255):IM_COL32(255,255,255,155);
                    int samples=g.shape==3&&!g.independent()?int(g.contour.size()/6)*8:144;
                    if(!samples)return;
                    for(int i=0;i<=samples;++i){
                        ImVec2 p;
                        if(g.shape==3&&!g.independent()){
                            int j=((i%samples)/8)*6,k=(j+6)%int(g.contour.size());
                            double v=double(i%8)/8,u=1-v;
                            auto cubic=[&](int dim){
                                auto& q=g.contour;
                                return u*u*u*q[j+dim]+3*u*u*v*q[j+4+dim]+3*u*v*v*q[k+2+dim]+v*v*v*q[k+dim];
                            };
                            double x=cubic(0),y=cubic(1),angle=g.transform?g.twist*t*PI/180.:0.;
                            double scale=g.diameter*.5*g.radiusAt(t);
                            p=project(scale*(x*cos(angle)-y*sin(angle)),scale*(x*sin(angle)+y*cos(angle)),t);
                        }else{
                            double u=i/144.,rad=g.outer(u,t);
                            p=project(rad*cos(2*PI*u),rad*sin(2*PI*u),t);
                        }
                        if(!i||p.x<a.x)a=p;if(!i||p.x>b.x)b=p;
                        if(i)draw->AddLine(last,p,col,sc);
                        last=p;
                    }
                    for(auto p:{a,b}){
                        double dx=(p.x-project(0,0,t).x)/r;
                        if(std::abs(dx)<1||std::abs(dy)<1)continue;
                        draw->AddCircleFilled(p,5*sc,id==-2?col:IM_COL32(255,155,90,255));
                        handles.push_back({id,p.x,p.y,t,r,dx,dy});
                    }
                };
                for(int i=0;i<int(g.profile.size());++i)ring(i,g.profile[i].z,g.profile[i].r);
                if(rim.enabled)ring(-2,rim.level*.01,1);
            }
        }
        ui->end();ImGuiWrapper::pop_toolbar_style();
    }
