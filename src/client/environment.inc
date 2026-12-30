// Shared world-space sampling for unlit sprites, ground pools and vegetation.
// Socket XY and visible heights are in the same projected space as Site::at.
bool Relight::Scene::clear(const View& v,const Light& source,float x,float y,int target,float z) const {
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
        const auto wall=blockers[pos];
        if (wall.blocks(source.owner,target)) return false;
        if (wall.owner==source.owner) {
            // Wall-mounted luminaires face outwards. Do not light the far
            // side of the same building even when its entire roof is hidden.
            const auto& s=sites[indices.at(source.owner)];
            if ((b.x-s.cx)*dx+(b.y-s.cy)*dy<-4*std::max(1.f,std::hypot(b.x-s.cx,b.y-s.cy))) return false;
        }
    }
    const float y0=b.y+space::lift*b.z;
    const float dyGround=y+space::lift*z-y0;
    for (auto index:source.nearby) {
        const auto& wall=sites[index];
        if (wall.id==target) continue;
        const float half=wall.size*.5f;
        if (std::min(x,b.x)>wall.cx+half || std::max(x,b.x)<wall.cx-half ||
            std::min(y0,y0+dyGround)>wall.cy+half || std::max(y0,y0+dyGround)<wall.cy-half) continue;
        // Traverse the footprint of a ray through a column map, including
        // its start and end. Retain the empty space below raised equipment.
        const int steps=1+int(std::max(std::abs(dx),std::abs(dyGround))*1.5f);
        const float inv=1.f/steps;
        for (int i=0;i<=steps;++i) {
            const float u=i*inv;
            if (wall.intersects(b.x+dx*u,y0+dyGround*u,b.z+(z-b.z)*u)) return false;
        }
    }
    return true;
}
std::array<float,3> Relight::Scene::receiver(const View& v,float x,float y,float z,bool local,int& count) const {
    const float occlusion=projection.data.empty()?0.f:projection.shade(0,x,y,z);
    const float key=sun.power*(.09f-.43f*occlusion);
    std::array<float,3> color{1+key,1+key,1+.86f*key};
    if (local) for (const auto& s:lamps) {
        const auto& b=s.beam;
        const float d=(square(x-b.x)+square(y-b.y)+.18f*square(b.z-z))/square(b.radius);
        if (d>=1 || !clear(v,s,x,y,0,z)) continue;
        const float f=1.82f*b.gain*square(1-d)/(1+1.5f*d);
        ++count;
        color[0]+=f*b.r;color[1]+=f*b.g;color[2]+=f*b.b;
    }
    for (auto& c:color) c=std::min(c,2.25f);
    return color;
}
void Relight::Scene::prepareRays(const View& v) {
    // Match every input read by clear(). A map edit, newly revealed blocker,
    // rotated/damaged wall or change of viewpoint must not leak an old ray.
    // Oversized bases take the ordinary path rather than grow an unbounded cache.
    if (SDL_getenv("WI_R3_REFERENCE_CAST") || sites.size()>48 || lamps.size()>256) {
        rays.clear();walls.clear();
        return;
    }
    bool same=walls.size()==sites.size() && std::equal(walls.begin(),walls.end(),sites.begin(),
        [](const OcclusionSite& a,const space::Site& b){return a.matches(b);});
    for (int p=0;p<tiles;++p) {
        const bool open=v.world.visible(v.side,p) && v.world.surface(p)!='#';
        if (open!=openGround[p] || blockers[p].owner!=previousBlockers[p].owner ||
            blockers[p].detailed!=previousBlockers[p].detailed) same=false;
        openGround[p]=open;
    }
    if (!same) {
        previousBlockers=blockers;
        walls.clear();
        for (const auto& s:sites) walls.push_back({s.id,s.size,s.cx,s.cy,s.columns});
        rays.clear();
    }
    rays.resize(lamps.size());
    for (std::size_t i=0;i<lamps.size();++i) rays[i].bind(lamps[i]);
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
        // Interleave scan lines to balance a cluster of small lamps.
        // A worker owns every contribution to its rows in submission order.
        prepareRays(v);
        struct Totals { int blocked=0,hits=0,reused=0; };
        std::array<Totals,8> totals{};
        constexpr std::array<int,8> stripes{0,1,2,3,4,5,6,7};
        const auto paint=[&](int stripe) {
            int hits=0,blocked=0,reused=0;
            for (std::size_t k=0;k<lamps.size();++k) {
                const auto& s=lamps[k];
                auto* cache=rays.empty()?nullptr:&rays[k];
                const auto& b=s.beam;
                const float cy=b.y+b.z*.36f,inv=1/square(b.radius);
                const auto& owner=sites[indices.at(s.owner)];
                const float ax=b.x-owner.cx,ay=b.y-owner.cy,fall=1.f/(14*std::max(1.f,std::hypot(ax,ay)));
                const int left=std::max(0,int((b.x-b.radius-l)*.5f)),right=std::min(w,1+int((b.x+b.radius-l)*.5f));
                const int top=std::max(0,int((cy-b.radius-t)*.5f)),bottom=std::min(h,1+int((cy+b.radius-t)*.5f));
                for (int j=top+(stripe-top%8+8)%8;j<bottom;j+=8) for (int i=left;i<right;++i) {
                    const int x=l+i*2+1,y=t+j*2+1;
                    const float dx=b.x-x,dy=cy-y,d=(dx*dx+1.36f*dy*dy)*inv;
                    if (d>=1) continue;
                    auto* entry=cache?cache->at(x,y):nullptr;
                    Uint8 visible=entry?*entry:0;
                    if (visible) ++reused;
                    else {
                        visible=clear(v,s,float(x),float(y))?2:1;
                        if (entry) *entry=visible;
                    }
                    if (visible==1) {++blocked;continue;}
                    const auto info=v.ground.receiver(v.biome,x,y);
                    const float nx=(int(info>>16&255)-128)*.008f,ny=(int(info>>8&255)-128)*.008f;
                    const float ao=o.on(R2::AO)?float(info>>24)/255:1.f;
                    const float rough=o.on(R2::Roughness)?float(info&255)/255:.72f;
                    const float slope=o.on(R2::Relief) && o.on(R2::Normals)?
                        std::clamp((dx*nx+dy*ny)/b.radius,-.32f,.32f):0;
                    const float facing=lampLevel(sat(.28f-(dx*ax+dy*ay)*fall));
                    const float f=facing*b.gain*square(1-d)/(1+1.8f*d)*ao*(1+slope+.28f*(1-rough));
                    auto& c=lightmap[j*w+i];
                    // The ground receives the sky once in Lighting::paint.
                    // Compensate for its RGB tint before that common pass.
                    auto sum=[&](Uint8 a,float e){return Uint8(std::min(236.f,a+e*f));};
                    c.r=sum(c.r,(90+145*night)*b.r);c.g=sum(c.g,(90+108*night)*b.g);
                    c.b=sum(c.b,(90+52*night)*b.b);++hits;
                }
            }
            totals[stripe]={blocked,hits,reused};
        };
#ifdef _MSC_VER
        std::for_each(std::execution::par,stripes.begin(),stripes.end(),paint);
#else
        for (int stripe:stripes) paint(stripe);
#endif
        for (const auto& row:totals) {
            stats.blocked+=row.blocked;stats.pools+=row.hits;stats.reusedRays+=row.reused;
        }
        const SDL_FRect dest{base.x+l,base.y+t,float(w*2),float(h*2)};
        // Pools are opaque additive RGB. Most samples are unlit, so avoid
        // allocating and scaling a second full map for the SDL CPU path.
        SoftwareField poolSurface;
        if (pools && !(poolSurface.acquire(r) && poolSurface.blit<true>(dest,w,h,lightmap.data(),w*int(sizeof(SDL_Color)),1)) &&
            SDL_UpdateTexture(pools.get(),nullptr,lightmap.data(),w*sizeof(SDL_Color)))
            SDL_RenderTexture(r,pools.get(),nullptr,&dest);
    }
    if (!o.on(R2::Landscape) || !o.on(R2::Brush)) return;
    // Build a tiny atlas from overlapping leaf clusters and leaf normals.
    // The same masks rotate through light, without changing plant geometry.
    const int phase=int(std::round(sun.x*30))+65*int(std::round(sun.power*32))+4096*int(v.biome);
    constexpr int side=32;
    if (!foliage) {
        foliage.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,side*8,side),SDL_DestroyTexture);
        if (!foliage) return;
        SDL_SetTextureBlendMode(foliage.get(),SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(foliage.get(),SDL_SCALEMODE_LINEAR);
    }
    if (phase!=plantPhase) {
        std::array<SDL_Color,side*side*8> pixels{};
        const bool snow=v.biome==Biome::snow,dry=v.biome==Biome::desert;
        for (unsigned n=0;n<8;++n) for (int j=1;j<31;++j) for (int i=1;i<31;++i) {
            const float x=(i-15.5f)/14.f,y=(j-15.5f)/13.f;
            const unsigned seed=space::mix(n*9473u+i*37+j*793);
            const float leaf=space::noise(seed);
            float mass=0;
            for (unsigned k=0;k<8;++k) {
                const unsigned key=n*7+k*31;
                const float a=space::noise(key+14)-.5f,b=space::noise(key+23)-.5f;
                mass=std::max(mass,.32f+.43f*space::noise(key+129)-std::sqrt(square(x-a)+square(y-b)));
            }
            if (mass<.18f*leaf || x*x+y*y>1-leaf*.17f) continue;
            const float d=sat(.54f+(x*sun.x+y*sun.y)*.55f+mass*.4f);
            const float brightness=(.46f+.50f*leaf+.42f*mass)*(.87f+sun.power*(d-.36f));
            auto byte=[&](float c){return Uint8(std::min(255.f,c*brightness));};
            const bool ice=snow && mass+leaf>.70f;
            pixels[j*side*8+i+side*n]={byte(ice?219.f:dry?153.f:101.f),
                byte(ice?229.f:dry?116.f:113.f),byte(ice?238.f:dry?61.f:47.f),Uint8(100+155*sat(mass*7))};
        }
        if (SDL_UpdateTexture(foliage.get(),nullptr,pixels.data(),side*8*sizeof(SDL_Color))) plantPhase=phase;
    }
    // Seeded low vegetation. Keep the same tufts across camera pans and
    // occupancy changes. Reject water, construction, ore and fog borders.
    for (int j=std::max(0,t/32-1);j<=std::min(height-1,(t+2*h)/32+1);++j)
    for (int i=std::max(0,l/32-1);i<=std::min(width-1,(l+2*w)/32+1);++i) {
        const int p=cell(i,j);
        const unsigned seed=space::mix(unsigned(p)*379u+13u);
        if (seed%100>=(v.biome==Biome::grass?45u:19u) || v.world.surface(p)!='.' || v.world.ore[p] ||
            !v.world.visible(v.side,p)) continue;
        const float x=i*32.f+7+float((seed>>8)%18),y=j*32.f+10+float((seed>>16)%15);
        const float size=2.9f+5.6f*space::noise(seed+3);
        const auto color=receiver(v,x,y,3,o.on(R2::Plants),stats.litPlants);
        ++stats.plants;
        if (sun.power>0 && v.lighting7.mode==LightMode::shadows) {
            const float reach=size/std::sqrt(.128f+sun.z*sun.z);
            const float sx=x-.51f*reach*sun.x,sy=y-.41f*reach*sun.y;
            const float radius=clearance(v,sx,sy,size*1.12f);
            if (radius>0) puff(r,soft,base,sx,sy,radius,{19,27,18,255},.56f*sun.power,.52f);
        }
        const SDL_FRect src{float((seed%8)*side),0,side,side};
        const SDL_FRect dest{x+base.x-size,y+base.y-1.33f*size,2*size,1.68f*size};
        const float pigment=.82f+.31f*space::noise(seed+79);
        const float red=color[0]*pigment,green=color[1]*pigment,blue=color[2]*pigment;
        SDL_SetTextureColorModFloat(foliage.get(),red,green,blue);
        SDL_RenderTexture(r,foliage.get(),&src,&dest);
        if (!pipeline->pass && std::max({red,green,blue})>1 && SDL_strcmp(SDL_GetRendererName(r),"software")==0) {
            SDL_SetTextureColorModFloat(foliage.get(),sat(red-1),sat(green-1),sat(blue-1));
            SDL_SetTextureBlendMode(foliage.get(),SDL_BLENDMODE_ADD);
            SDL_RenderTexture(r,foliage.get(),&src,&dest);
            SDL_SetTextureBlendMode(foliage.get(),SDL_BLENDMODE_BLEND);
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
