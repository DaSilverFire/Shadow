// Sculpted locks for the same skin atlas as the raised eye kit. Sections
// travel along a Bezier tangent and gradually taper to a single rounded tip.
    void lock(V3 a,V3 b,V3 c,V3 d,double wide,double depth,RGB tint,int bone,
              double pointiness=.58,V3 axis={0,-1,0},int sides=14,int steps=12) {
        V3 normal=axis;
        shell(sides,steps,[&](int index,double ca,double sa){
            const double t=double(index)/steps,u=1.-t;
            auto p=a*(u*u*u)+b*(3*u*u*t)+c*(3*u*t*t)+d*(t*t*t);
            auto tangent=(b-a)*(u*u)+(c-b)*(2*u*t)+(d-c)*(t*t);
            tangent=tangent*(1./std::max(1.e-8,length(tangent)));
            auto across=cross(normal,tangent);
            if (length(across)<.002) across=cross(std::abs(tangent.x)<.91 ? V3{1,0,0}:V3{0,0,1},tangent);
            across=across*(1./std::max(1.e-8,length(across)));
            normal=cross(tangent,across);
            double radius=std::sqrt(t*u)*2*(1+pointiness*(.58-1.5*t));
            // Shallow ridges and a soft rim of guard hairs catch grazing light.
            radius*=1+.055*pointiness*(4*ca*ca*ca-3*ca);
            p=p+(across*(ca*wide)+normal*(sa*depth))*radius;
            RGB col=mix(tint,0x210e26,.17*u+.11*std::max(0.,-sa));
            col=mix(col,ivory,(.054+.061*pointiness)*std::max(0.,sa)*t);
            point(p,bone,col);
        });
    }
    void trimEye(int i) {
        const double sign=i?-1:1;
        const RGB color=detail.browColor<0 ? (skin.brightness<.15 ? 0xf4c293:coffee):detail.browColor;
        const double cx=sign*fit.eyeX, cz=fit.eyeZ;
        const double s=fit.eyeScale*(dog?.895:1.);
        auto face=[&](double x,double h,double depth) {
            x=cx+sign*x*s;
            double z=cz+h*s;
            auto p=eyeSurface(i,x,z,true);
            for (int n=0;n<15 && p.y>=-.71;++n) {
                z-=.012;
                p=eyeSurface(i,x,z,true);
            }
            if (p.y>=-.71) p.y=-.93;
            p.y-=depth;
            return p;
        };
        if (detail.brow) {
            bool heavy=detail.brow==2;
            double raised=detail.brow==3 ? (i ? .048:-.017):0.;
            double angle=detail.brow==4 ? -.041:detail.brow==3 ? (i?.010:.023):.003;
            double y=.211+raised;
            auto start=face(-.096,y-angle,-.006), end=face(.105,y+angle,-.004);
            auto left=face(-.051,y+.038-angle*.76,.026),right=face(.044,y+.045+angle*.8,.031);
            lock(start,left,right,end,heavy?.039:.020,.022,color,49+i,.18,{0,-1,0},10,16);
        }
        if (!detail.lash) return;
        const int shape=style.eyes>0 && (i?detail.eyeR:detail.eyeL)? (i?detail.eyeR:detail.eyeL):style.eyes;
        double lift=shape==5 ? -.042:shape==3 ? -.013:shape==4?.012:.0;
        const double x=shape==2?.088:.113;
        const double h=.096+lift;
        int count=detail.lash==2 ? 3:detail.lash==3 ? 2:1;
        RGB ink=detail.browColor<0 ? (skin.brightness<.12 ? 0xffcd78:0x241525):detail.browColor;
        for (int j=0;j<count;++j) {
            double a=x-.027*j, z=h+.019*j;
            lock(face(a-.027,z-.006,.019),face(a+.036,z-.017,.037),
                 face(a+.074-.016*j,z+.004+.025*j,.031),
                 face(a+.084-.022*j,z+.048+.020*j,.010),.015,.012,ink,51+i,.53,{0,-1,0},8,8);
        }
    }

    void groom(const SCMesh &body,const SCVertex *vertices) {
        for (int j:{0,1}) trimEye(j);
        if (!detail.hair && !detail.mane && !detail.cheekTufts && !detail.earTufts) return;
        double width=.44, top=1.74;
        V3 root[2]{}, tip[2]{};
        double level[2]{},low[2]{9,9};
        int total[2]{};
        double pigments[3]{},n=0;
        for (int i=0;i<body.vertexCount;++i) {
            const auto &v=vertices[i];
            const auto p=get(v.position);
            const int j=p.x<0;
            if (v.bones[0]==5) {
                if (p.z>1.18 && p.z<1.65 && p.y<-.47) width=std::max(width,std::abs(p.x));
                if (p.z>1.72 && std::abs(p.x)<.135 && p.y<-.61 && p.y>-.93 && v.weights[0]>230)
                    top=std::max(top,p.z);
                if (p.z>1.60 && p.z<1.88 && p.y<-.73 && std::abs(p.x)<.41 &&
                    v.uv[0]>=0 && v.uv[0]<=65535 && v.uv[1]>=0 && v.uv[1]<=255) {
                    pigments[0]+=int(v.uv[0])>>8;
                    pigments[1]+=int(v.uv[0])&255;
                    pigments[2]+=v.uv[1];
                    ++n;
                }
            }
            if (v.bones[0]==(j?12:7) && v.weights[0]>108) {
                root[j]=root[j]+p;
                ++total[j];
                if (p.z>level[j]) {tip[j]=p;level[j]=p.z;}
                low[j]=std::min(low[j],p.z);
            }
        }
        // With no ear bones, anchor tufts at the same two crown points
        // as sc_creator_face_points. Rank the bind mesh, use fitted positions.
        const bool crown=lateral && detail.earTufts && !total[0] && !total[1];
        if (crown) {
            const auto &head=body.parts[2];
            double best[2]{-1.e10,-1.e10};
            for (uint32_t k=0;k<head.count;++k) {
                const auto index=body.indices[head.first+k];
                const auto p=get(body.vertices[index].position);
                const auto a=std::abs(p.x);
                if (a<=.12 || vertices[index].bones[0]!=skull) continue;
                const int side=p.x<0;
                const double score=p.z-2.*((p.y+.765)*(p.y+.765))-4.*((a-.36)*(a-.36));
                if (score>best[side]) {
                    best[side]=score;
                    tip[side]=get(vertices[index].position);
                }
            }
        }
        const RGB fur=detail.furColor>=0 ? detail.furColor:n>0 ?
            ((int(pigments[0]/n)<<16)|(int(pigments[1]/n)<<8)|int(pigments[2]/n)):0x51313d;
        const RGB hair=detail.hairColor>=0 ? detail.hairColor:mix(fur,tone(fur)<.22?0x897194:coffee,.38);
        const double w=std::clamp(width,.46,.80);
        const double z=std::clamp(top,1.87,2.17);
        for (int j:{0,1}) {
            double s=j?-1:1;
            if (detail.earTufts && (total[j] || (crown && tip[j].z>0))) {
                double amount=detail.earTufts*.01;
                auto contact=tip[j];
                if (total[j]) {
                    auto center=root[j]*(1./total[j]);
                    contact=tip[j]*.92+center*.08;
                    if (low[j]<1.51) contact=V3{center.x+.06*s,center.y-.064,center.z+.108};
                }
                for (int k=0;k<3;++k) {
                    double up=amount*(.209-.048*k),side=amount*(.033+.064*k);
                    lock(contact+V3{0,.027,-.075},contact+V3{.015*s,-.012,.009},
                         contact+V3{side*s*.77,-.061,up*.4},contact+V3{side*s,-.029+.024*k,up},
                         .022+.029*amount,.025+.019*amount,k==2?mix(fur,ivory,.054):fur,total[j]?(j?12:7):skull,.93);
                }
            }
            if (detail.cheekTufts) {
                double amount=detail.cheekTufts*.01;
                for (int k=0;k<3;++k) {
                    double h=1.432-.072*k;
                    double reach=w+(k==1?.182:k==0?.15:.109)*amount;
                    double fall=(.090-.118*k)*amount;
                    lock({s*(w-.24),-.73,h+.067},{s*(w-.146),-.927,h+.012},
                         {s*(w+.018),-.915,h-.094},{s*reach,-.765+.019*k,h+fall},
                         .067+.036*amount,.077+.038*amount,mix(fur,ivory,.019*k),54,.94);
                }
            }
        }
        if (detail.mane) {
            const int kind=detail.mane;
            const int count=kind==1?10:kind==2?15:13;
            const double half=kind==1?1.40:kind==2?3.14:2.31;
            const double step=2*half/(kind==2?count:count-1);
            for (int i=0;i<count;++i) {
                const double a=-half+i*step, out=std::sin(a), down=std::cos(a);
                double extra=(kind==1?.060:kind==2?.145:.159)+.044*std::sin(7*a);
                double span=w+(kind==1?.018:.061);
                auto ring=[&](double amt,double y,double curl) {
                    return V3{(span+amt)*std::sin(a+curl),y,1.47-(.505+amt)*std::cos(a+curl)};
                };
                double turn=kind==3? .122*std::copysign(1.,out) : .042;
                auto color=mix(fur,ivory,.035*(i%3));
                if (down<-.49 && kind==2 && detail.hair) continue;
                lock(ring(-.29,-.551,0),ring(-.1,-.701,0),ring(.036,-.818,-turn),
                     ring(extra,-.54,turn),kind==1?.169:.213,.206,color,54,kind==3?.87:.67,{0,-1,0},16,12);
            }
        }
        auto toneAt=[&](double amt){return mix(hair,ivory,amt);};
        auto hairline=[&](double x,double h) {
            double y=skin.front(x,h,true);
            return V3{x,(y<-.71 ? y:-.96)-.041,h};
        };
        switch (detail.hair) {
            case 1:
                for (int i=0;i<3;++i) {
                    const double dx=.155*i;
                    lock({-.32+dx,-.54,z-.08},{-.21+dx,-.78,z+.28},
                         {.02+dx,-1.13,z+.045},hairline(.12+dx,1.75+.045*i),
                         .169-.014*i,.138-.011*i,toneAt(.047*i),53,.57,{0,-1,0},18,16);
                }
                break;
            case 2:
                for (int i=0;i<4;++i) {
                    double y=-.91+.15*i;
                    lock({-.032,y,z-.145},{-.049,y-.078,z+.035},{.034,y+.013,z+.163},
                         {.069+.018*i,y+.178,z+.255-.041*i},.122,.135,toneAt(.026*(3-i)),53,.89);
                }
                break;
            case 3:
                for (double side:{-1.,1.}) {
                    for (int i=0;i<3;++i) {
                        const double x=side*(.04+.138*i);
                        lock({x,-.59,z-.085},{x+.047,-.86,z+.22},
                             {x+.03,-1.103,z-.02},hairline(x+.023,1.751+.028*i),
                             .138,.142,toneAt(.04*i),53,.27,{0,-1,0},18,16);
                    }
                    lock({side*.24,-.648,z-.064},{side*(w+.036),-.637,z+.136},
                         {side*(w+.093),-.823,1.476},{side*(w-.05),-.824,1.18},.211,.217,hair,53,.23,
                         {0,-1,0},20,16);
                }
                break;
            case 4:
                for (int row=0;row<2;++row) for (int i=0;i<5-row;++i) {
                    const double x=(i-2+.5*row)*.192;
                    const double h=z+.009+.101*row-.58*x*x+.045*std::cos(i*1.94);
                    const double y=-.935+.212*row+.51*x*x;
                    lock({x-.10,y+.065,h-.11},{x-.086,y-.153,h+.116},
                         {x+.100,y-.065,h+.132},{x+.064,y+.095,h-.125},
                         .153,.143,toneAt(.027*(i%3)),53,.05,{0,1,0},18,14);
                }
                break;
        }
    }
