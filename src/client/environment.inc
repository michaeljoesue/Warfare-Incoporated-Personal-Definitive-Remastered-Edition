// Shared world-space sampling for unlit sprites, ground pools and vegetation.
// Socket XY and visible heights are in the same projected space as Site::at.
bool Relight::Scene::clear(const View& v,const Light& source,float x,float y,int target) const {
    const auto& b=source.beam;
    const float dx=x-b.x,dy=y-b.y;
    const int n=1+int(std::max(std::abs(dx),std::abs(dy))/5);
    int last=-1;
    for (int k=1;k<=n;++k) {
        const float u=float(k)/n;
        const int pos=at(b.x+dx*u,b.y+dy*u);
        if (!valid(pos)) return false;
        if (last==pos) continue;
        last=pos;
        if (!v.world.visible(v.side,pos) || v.world.surface(pos)=='#') return false;
        const int id=v.world.at(pos);
        if (!id || id==target) continue;
        if (id==source.owner) {
            // Wall-mounted luminaires face outwards. Do not light the far
            // side of the same building even when its entire roof is hidden.
            const auto& s=sites[indices.at(id)];
            if ((b.x-s.cx)*dx+(b.y-s.cy)*dy<0) return false;
        } else if (const auto* a=v.world.get(id);a && !portable(a->kind)) return false;
    }
    return true;
}
std::array<float,3> Relight::Scene::receiver(const View& v,float x,float y,float z,bool local,int& count) const {
    const float shadow=projection.data.empty()?0.f:projection.shade(0,x,y,z);
    const float key=sun.power*(.09f-.43f*shadow);
    std::array<float,3> color{1+key,1+key,1+.86f*key};
    if (local) for (const auto& s:lamps) {
        const auto& b=s.beam;
        const float d=(square(x-b.x)+square(y-b.y)+.18f*square(b.z-z))/square(b.radius);
        if (d>=1 || !clear(v,s,x,y)) continue;
        const float f=1.42f*b.gain*attenuation(d);
        ++count;
        color[0]+=f*b.r;color[1]+=f*b.g;color[2]+=f*b.b;
    }
    for (auto& c:color) c=std::min(c,2.25f);
    return color;
}
void Relight::Scene::environment(SDL_Renderer* r,const View& v) {
    if (v.soilChannel) return;
    const auto& o=v.lighting7.options;
    const auto base=v.base(),lo=v.toMap(ox,oy),hi=v.toMap(ox+v.mapW(),oy+v.mapH());
    const int l=int(std::floor((lo.x-base.x)/2))*2-2,t=int(std::floor((lo.y-base.y)/2))*2-2;
    const int w=int((hi.x-lo.x)/2)+5,h=int((hi.y-lo.y)/2)+5;
    if (!lamps.empty() && o.on(R2::GroundLight)) {
        if (!pools || pools->w!=w || pools->h!=h) {
            pools.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,w,h),SDL_DestroyTexture);
            if (pools) {
                SDL_SetTextureBlendMode(pools.get(),SDL_BLENDMODE_ADD);
                SDL_SetTextureScaleMode(pools.get(),SDL_SCALEMODE_LINEAR);
            }
        }
        lightmap.assign(w*h,{0,0,0,255});
        for (const auto& s:lamps) {
            const auto& b=s.beam;
            const float cy=b.y+b.z*.36f,inv=1/square(b.radius);
            const int left=std::max(0,int((b.x-b.radius-l)*.5f)),right=std::min(w,1+int((b.x+b.radius-l)*.5f));
            const int top=std::max(0,int((cy-b.radius-t)*.5f)),bottom=std::min(h,1+int((cy+b.radius-t)*.5f));
            for (int j=top;j<bottom;++j) for (int i=left;i<right;++i) {
                const int x=l+i*2+1,y=t+j*2+1;
                const float dx=b.x-x,dy=cy-y,d=(dx*dx+1.36f*dy*dy)*inv;
                if (d>=1) continue;
                if (!clear(v,s,float(x),float(y))) {++stats.blocked;continue;}
                const auto info=v.ground.receiver(v.biome,x,y);
                const float nx=(int(info>>16&255)-128)*.008f,ny=(int(info>>8&255)-128)*.008f;
                const float ao=o.on(R2::AO)?float(info>>24)/255:1.f;
                const float rough=o.on(R2::Roughness)?float(info&255)/255:.72f;
                const float slope=o.on(R2::Relief) && o.on(R2::Normals)?
                    std::clamp((dx*nx+dy*ny)/b.radius,-.32f,.32f):0;
                const float f=b.gain*attenuation(d)*ao*(1+slope+.28f*(1-rough));
                auto& c=lightmap[j*w+i];
                // The ground receives the sky once in Lighting::paint.
                // Compensate for its RGB tint before that common pass.
                auto sum=[&](Uint8 a,float e){return Uint8(std::min(236.f,a+e*f));};
                c.r=sum(c.r,(90+145*night)*b.r);c.g=sum(c.g,(90+108*night)*b.g);
                c.b=sum(c.b,(90+52*night)*b.b);++stats.pools;
            }
        }
        const SDL_FRect dest{base.x+l,base.y+t,float(w*2),float(h*2)};
        if (pools && SDL_UpdateTexture(pools.get(),nullptr,lightmap.data(),w*sizeof(SDL_Color)))
            SDL_RenderTexture(r,pools.get(),nullptr,&dest);
    }
    if (!o.on(R2::Landscape) || !o.on(R2::Brush)) return;
    // Seeded low vegetation. Keep the same tufts across camera pans and
    // occupancy changes. Reject water, construction, ore and fog borders.
    for (int j=std::max(0,t/32-1);j<=std::min(height-1,(t+2*h)/32+1);++j)
    for (int i=std::max(0,l/32-1);i<=std::min(width-1,(l+2*w)/32+1);++i) {
        const int p=cell(i,j);
        const unsigned seed=space::mix(unsigned(p)*379u+13u);
        if (seed%100>=(v.biome==Biome::grass?45u:19u) || v.world.surface(p)!='.' || v.world.ore[p] ||
            !v.world.visible(v.side,p)) continue;
        const float x=i*32.f+7+float((seed>>8)%18),y=j*32.f+10+float((seed>>16)%15);
        const float size=3+3*space::noise(seed+3);
        const auto color=receiver(v,x,y,3,o.on(R2::Plants),stats.litPlants);
        ++stats.plants;
        if (sun.power>0 && v.lighting7.mode==LightMode::shadows) {
            const float reach=size/std::sqrt(.128f+sun.z*sun.z);
            const float sx=x-.51f*reach*sun.x,sy=y-.41f*reach*sun.y;
            const float radius=clearance(v,sx,sy,size*1.12f);
            if (radius>0) puff(r,soft,base,sx,sy,radius,{19,27,18,255},.56f*sun.power,.52f);
        }
        const float warmth=space::noise(seed+1);
        const bool green=v.biome==Biome::grass;
        for (unsigned k=0;k<11;++k) {
            const float dx=space::noise(seed+k*91u)*2-1;
            const float e=space::noise(seed+k*51u);
            const float tone=(.61f+.53f*e)*(.97f-.22f*std::abs(dx));
            auto byte=[&](int c,float a){return Uint8(std::min(255.f,color[c]*a*tone));};
            const bool snow=v.biome==Biome::snow;
            SDL_SetRenderDrawColor(r,byte(0,snow?145.f:green?80+62*warmth:158),
                byte(1,snow?157.f:green?112+23*warmth:107),byte(2,snow?158.f:green?46+24*warmth:54),219);
            SDL_RenderLine(r,x+base.x+dx*size*.44f,y+base.y+e,
                x+base.x+dx*size,y+base.y-size*(.48f+.72f*e-.28f*std::abs(dx)));
        }
    }
}
void Relight::Scene::guides(SDL_Renderer* r,const View& v) const {
    const auto base=v.base();
    auto box=[&](float x,float y,float w,float h,SDL_Color c) {
        if (!v.world.visible(v.side,at(x,y))) return;
        SDL_SetRenderDrawColor(r,c.r,c.g,c.b,235);
        const SDL_FRect rect{x+base.x-w*.5f,y+base.y-h*.5f,w,h};
        SDL_RenderRect(r,&rect);
    };
    for (const auto& s:sites) {
        box(s.anchorX,s.anchorY,2*s.halfW,2*s.halfH,{114,237,191,255});
        box(s.cx,s.cy,5,5,{255,255,255,255});
    }
    for (const auto& p:mounts) box(p.x,p.y,3,3,{253,186,61,255});
    for (const auto& src:sources) box(src.fx.x,src.fx.y,5,5,{255,117,142,255});
    for (const auto& d:doors) {
        const int kind=d.points.size()==2?hrc:vts;
        for (int p:apron(kind,d.pos,d.facing)) if (valid(p))
            box(col(p)*32+16.f,row(p)*32+16.f,30,30,{92,191,255,255});
    }
}
