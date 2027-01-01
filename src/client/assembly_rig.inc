// Included in yard_sample.cpp after the verified material bank decoder.
// Geometry and 241 transforms are shared across views. A pose produces the
// same surface atlas and shadow columns consumed by the normal scene pass.
namespace {
struct AssemblyRig {
    vector<V> points,normals;
    vector<Uint16> owners,finishes;
    vector<Tri> triangles;
    vector<Matrix> motion;
    vector<Finish> palette;
    int count=0;

    explicit AssemblyRig(const Bank& b) {
        const auto& meta=b.root.at("metadata");
        count=meta.at("tracks").integer();
        points=b.read<V>("xyz","<f4");
        normals=b.read<V>("normal","<f4");
        owners=b.read<Uint16>("track","<u2");
        triangles=b.read<Tri>("tri","<u4");
        finishes=b.read<Uint16>("finish","<u2");
        motion=b.read<Matrix>("poses","<f4");
        const auto swatches=b.read<float>("palette","<f4");
        need(swatches.size()%6==0 && count>0 && count<4096 &&
             motion.size()==241u*count && points.size()==normals.size() &&
             points.size()==owners.size() && triangles.size()==finishes.size(),"assembly dimensions");
        for (std::size_t j=0;j<swatches.size();j+=6) {
            const auto* c=swatches.data()+j;
            palette.push_back({rgb({c[0],c[1],c[2]},255),{223,byte(c[3]),byte(c[4]),byte(c[5])},{}});
        }
        for (auto owner:owners) need(owner<count,"assembly joint");
        for (auto m:finishes) need(m<palette.size(),"assembly material");
        for (const auto& t:triangles)
            need(std::max({t.i,t.j,t.k})<points.size(),"assembly face");
    }

    Materials::Frame draw(const YardSample::Data& base,int tier,int sample) const {
        const auto& shell=base.layers[tier].base;
        const auto& cam=base.camera;
        auto result=std::make_shared<F>();
        auto& f=*result;
        const int n=f.n=shell.n;
        f.ax=shell.ax; f.ay=shell.ay; f.rect=shell.rect;
        f.cols=shell.cols; f.rows=shell.rows; f.span=shell.span; f.maxZ=shell.maxZ;
        f.atlas.resize(4*n*n);
        const int side=int(std::ceil(f.span));
        f.columns.resize(side*side);
        // The empty endpoint leaves no contact patch or shadow.
        if (!sample) return result;
        vector<Transform> joint(count);
        for (int i=0;i<count;++i) joint[i].set(motion[sample*count+i]);
        vector<Vertex> vertices(points.size());
        vector<V> feet(points.size());
        vector<float> depth(n*n,1.e9f);
        // Each worker writes to a disjoint set of vertices, then a disjoint
        // range of screen and ground rows. Face order in a row is stable.
        constexpr int bands=9;
        distribute(true,[&](int band) {
            const auto end=points.size()*(band+1)/bands;
            for (std::size_t j=points.size()*band/bands;j<end;++j) {
                const auto& matrix=joint[owners[j]];
                const auto p=matrix.matrix.point(points[j]);
                auto& q=vertices[j];
                q.pos=cam.project(p,float(n));
                q.height=p.z*cam.scale*cam.span;
                q.normal=cam.normal(matrix.normal(normals[j]));
                feet[j]=cam.foot(p,f,side);
                feet[j].z=q.height;
            }
        });
        distribute(true,[&](int band) {
            const int start=n*band/bands,end=n*(band+1)/bands;
            const int lo=side*band/bands,hi=side*(band+1)/bands;
            for (std::size_t j=0;j<triangles.size();++j) {
                const auto t=triangles[j];
                const auto& a=vertices[t.i]; const auto& b=vertices[t.j]; const auto& c=vertices[t.k];
                if (std::max({a.height,b.height,c.height})<=0) continue;
                const auto& l=feet[t.i]; const auto& m=feet[t.j]; const auto& r=feet[t.k];
                if (std::max({l.y,m.y,r.y})>=lo && std::min({l.y,m.y,r.y})<hi) {
                    raster(l,m,r,side,[&](int x,int y,float,float,float z) {
                        if (z<=0) return;
                        auto& cell=f.columns[y*side+x];
                        const float capped=std::min(255.f,z);
                        if (!cell.high || cell.low>capped) cell.low=Uint8(capped);
                        cell.high=std::max(cell.high,Uint8(std::ceil(capped)));
                    },lo,hi);
                }
                if (std::max({a.pos.y,b.pos.y,c.pos.y})<start || std::min({a.pos.y,b.pos.y,c.pos.y})>=end) continue;
                const auto& mat=palette[finishes[j]];
                raster(a.pos,b.pos,c.pos,n,[&](int x,int y,float u,float v,float z) {
                    auto& prev=depth[y*n+x];
                    if (z>=prev) return;
                    const float w=1-u-v;
                    const float h=a.height*w+b.height*u+c.height*v;
                    if (h<=0) return;
                    prev=z;
                    const int k=2*y*n+x;
                    f.atlas[k]=mat.paint;
                    f.atlas[k+n]=nh((a.normal*w+b.normal*u+c.normal*v).unit(),h);
                    f.atlas[k+2*n*n]=mat.orm;
                },start,end);
            }
        });
        return result;
    }
};
// Only projection is cached. The frame still goes through material shading,
// occlusion, team colour, daylight and the current world shadow pass.
// XOR patches work in either direction. Each 30th pose is also a seek point.
#ifdef _WIN32
struct ProjectionFile {
    struct Entry { Uint32 at=0,bytes=0,raw=0; char digest[64]{}; };
    std::array<Entry,249> entries{};
    std::ifstream stream;
    DECOMPRESSOR_HANDLE decoder{};
    string packed,plain;
    static string file(int k) { return "view-"+std::to_string(k)+".r5"; }
    static string tag(int k) {
        return "WI-R5-projection-1/"+std::to_string(k)+"/"+string(assemblyFiles[k/12].sha)+"/"+
               string(studies[0].catalog)+"/"+string(studies[0].yard.sha)+"/"+string(k<12?studies[0].yard.sha:latestSites[k/12-1].sha);
    }
    explicit ProjectionFile(const std::filesystem::path& folder,int k) {
        const string signature=tag(k);
        stream.open(folder/file(k),std::ios::binary|std::ios::ate);
        const auto length=std::streamoff(stream.tellg());
        string prefix(signature.size(),' ');
        need(length>0 && length<1024ll*1024*1024 &&
             stream.seekg(0).read(prefix.data(),prefix.size()) && prefix==signature &&
             stream.read(reinterpret_cast<char*>(entries.data()),sizeof(entries)),"projection header");
        auto at=std::streamoff(stream.tellg());
        auto validate=[&](int i) {
            const auto& e=entries[i];
            need(e.at==at && e.bytes<=(48u<<20) && e.raw<=(48u<<20) &&
                 e.raw>=e.bytes && e.raw>=4 && !(e.raw%4),"projection index");
            at+=e.bytes;
        };
        for (int i=1;i<=240;++i) {
            validate(i);
            if (!(i%30)) validate(240+i/30);
        }
        need(length==at && CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&decoder),"projection length");
    }
    ~ProjectionFile() { if (decoder) CloseDecompressor(decoder); }
    static Uint32 word(const void* ptr) {
        Uint32 x; std::memcpy(&x,ptr,4);return x;
    }
    // Pack only changed runs. Split large spans to keep each header in
    // one word. Atlas and caster layout are exactly the verified rig's.
    static string patch(const F& to,const F& from) {
        string bytes;
        auto put=[&](Uint32 v) {bytes.append(reinterpret_cast<const char*>(&v),4);};
        auto plane=[&](const auto& a,const auto& b) {
            const auto* p=reinterpret_cast<const unsigned char*>(a.data());
            const auto* q=reinterpret_cast<const unsigned char*>(b.data());
            const size_t n=a.size()*sizeof(a[0]);
            need(n%2==0 && n<=(1u<<26) && a.size()==b.size(),"projection shape");
            for (size_t i=0;i+4<=n;) {
                if (i+64<=n && !std::memcmp(p+i,q+i,64)) {i+=64;continue;}
                if (word(p+i)==word(q+i)) {i+=4;continue;}
                const size_t header=bytes.size(),first=i;
                put(0);
                do {
                    put(word(p+i)^word(q+i));
                    i+=4;
                } while (i+4<=n && i-first<255*4 && word(p+i)!=word(q+i));
                const auto v=Uint32((first/4)<<8)|Uint32((i-first)/4);
                std::memcpy(bytes.data()+header,&v,4);
            }
            put(0);
            if (n%4) put(Uint32(p[n-2]^q[n-2])|(Uint32(p[n-1]^q[n-1])<<8));
        };
        plane(to.atlas,from.atlas);
        plane(to.columns,from.columns);
        return bytes;
    }
    // Track every modified texel (including erasures) in one plane's
    // coordinates. A seek through a key frame clears the entire atlas.
    struct Bounds {
        int left=4096,top=4096,right=0,bottom=0;
        void add(int n,int first,int length) {
            const int y=first/(2*n);
            int x=first-y*(2*n);
            if (x>=n) x-=n;
            if (x+length>n) { full(n);return; }
            const int row=y>=n?y-n:y;
            left=std::min(left,x);top=std::min(top,row);
            right=std::max(right,x+length);bottom=std::max(bottom,row+1);
        }
        void full(int n) {left=top=0;right=bottom=n;}
    };
    void apply(F& f,int index,Bounds& dirty) {
        const auto& e=entries.at(index);
        packed.resize(e.bytes);
        need(bool(stream.seekg(e.at).read(packed.data(),e.bytes)),"projection read");
        need(archiveDigest(packed)==std::string_view(e.digest,64),"projection digest");
        if (e.bytes==e.raw) plain.swap(packed);
        else {
            plain.resize(e.raw);
            SIZE_T size=0;
            need(Decompress(decoder,packed.data(),packed.size(),plain.data(),plain.size(),&size) &&
                 size==e.raw,"projection decompression");
        }
        size_t cursor=0;
        auto take=[&]() {
            if (cursor+4>plain.size()) throw std::runtime_error("projection data");
            cursor+=4;return word(plain.data()+cursor-4);
        };
        auto plane=[&](auto& a,bool materialPlane) {
            auto* p=reinterpret_cast<unsigned char*>(a.data());
            const size_t n=a.size()*sizeof(a[0]);
            size_t last=0;
            while (const auto header=take()) {
                const size_t off=(header>>8)*4,len=(header&255)*4;
                if (!len || off<last || off+len>n || cursor+len>plain.size())
                    throw std::runtime_error("projection run");
                if (materialPlane) dirty.add(f.n,int(off/4),int(len/4));
                for (size_t j=0;j<len;j+=4) {
                    const auto value=word(p+off+j)^word(plain.data()+cursor+j);
                    std::memcpy(p+off+j,&value,4);
                }
                cursor+=len;last=off+len;
            }
            if (n%4) {
                const auto v=take();
                p[n-2]^=Uint8(v);p[n-1]^=Uint8(v>>8);
            }
        };
        plane(f.atlas,true);plane(f.columns,false);
        need(cursor==plain.size(),"projection trailing data");
    }
    SDL_Rect seek(F& f,int at,int target) {
        Bounds dirty;
        const int key=std::min(240,30*((target+15)/30));
        if (at<0 || std::abs(at-target)>std::abs(key-target)+1) {
            std::fill(f.atlas.begin(),f.atlas.end(),SDL_Color{});
            std::fill(f.columns.begin(),f.columns.end(),F::Caster{});
            dirty.full(f.n);
            if (key) apply(f,240+key/30,dirty);
            at=key;
        }
        while (at<target) apply(f,++at,dirty);
        while (at>target) apply(f,at--,dirty);
        if (!dirty.right) return {};
        return {dirty.left,dirty.top,dirty.right-dirty.left,dirty.bottom-dirty.top};
    }
    static void bake(const std::filesystem::path& folder,int k,const AssemblyRig& rig,const YardSample::Data& model) {
        std::array<Entry,249> table{};
        const auto path=folder/file(k);
        need(!std::filesystem::exists(path),"projection already exists");
        std::ofstream dst(path,std::ios::binary);
        dst<<tag(k);
        const auto header=dst.tellp();
        dst.write(reinterpret_cast<const char*>(table.data()),sizeof(table));
        struct Compressor {
            COMPRESSOR_HANDLE api{};
            ~Compressor() {if(api) CloseCompressor(api);}
        } codec;
        need(CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&codec.api)!=0,"projection compression");
        string output;
        auto emit=[&](int i,string raw) {
            auto& e=table[i];
            e.raw=Uint32(raw.size());
            output.resize(raw.size());
            SIZE_T used=0;
            if (raw.size()>64 && Compress(codec.api,raw.data(),raw.size(),output.data(),output.size(),&used)
                && used<raw.size()) {output.resize(used);output.swap(raw);}
            const auto digest=archiveDigest(raw);
            std::memcpy(e.digest,digest.data(),64);
            e.at=Uint32(std::streamoff(dst.tellp()));
            e.bytes=Uint32(raw.size());
            need(bool(dst.write(raw.data(),raw.size())),"write projection");
        };
        const auto empty=rig.draw(model,k%3,0);
        auto last=empty;
        for (int i=1;i<=240;++i) {
            auto frame=rig.draw(model,k%3,i);
            emit(i,patch(*frame,*last));
            if (!(i%30)) emit(240+i/30,patch(*frame,*empty));
            last=std::move(frame);
        }
        const auto size=std::streamoff(dst.tellp());
        dst.seekp(header).write(reinterpret_cast<const char*>(table.data()),sizeof(table));
        dst.close();
        need(bool(dst),"finish projection");
        ProjectionFile fileCheck(folder,k);
        auto decoded=rig.draw(model,k%3,0);
        int at=0;
        for (int n:{1,29,30,46,109,121,219,240,239,235,161,58,3,0}) {
            fileCheck.seek(*decoded,at,n);
            const auto truth=rig.draw(model,k%3,n);
            need(!std::memcmp(decoded->atlas.data(),truth->atlas.data(),truth->atlas.size()*sizeof(SDL_Color)) &&
                 !std::memcmp(decoded->columns.data(),truth->columns.data(),truth->columns.size()*sizeof(F::Caster)),
                 "projection roundtrip");
            at=n;
        }
        std::printf("R5 PROJECTION view=%d bytes=%lld checks=14\n",k,static_cast<long long>(size));
        std::fflush(stdout);
    }
};
std::filesystem::path projectionRoot;
std::array<std::unique_ptr<ProjectionFile>,48> projections;
std::array<bool,48> unavailable{};
#endif
std::array<std::unique_ptr<AssemblyRig>,4> rigs;
}

void YardSample::bakeProjections(const std::filesystem::path& folder) {
#ifdef _WIN32
    need(expanded() && rigs[0] && std::filesystem::create_directory(folder),"new T10 cache folder required");
    // Start with the default facing, then complete the other three.
    for (int a=0;a<4;++a) for (int t:{1,0,2}) for (int i=0;i<4;++i) {
        const auto& model=a?views.at(12*i+a):(i?buildings.at(i-1):data);
        ProjectionFile::bake(folder,i*12+a*3+t,*rigs.at(i),*model);
    }
#else
    (void)folder;need(false,"T10 cache requires Windows");
#endif
}

Materials::Frame YardSample::assembly(int index,int facing,int tier,float fraction,int actor,Uploads* pending) {
    const auto& rig=rigs.at(index);
    if (!rig) return {};
    const int sample=std::clamp(int(std::round(240*fraction)),0,240);
    const auto& model=facing?views.at(12*index+facing):(index?buildings.at(index-1):data);
    const int k=index*12+facing*3+tier;
    const string key="R5/"+std::to_string(index)+"/"+std::to_string(facing)+"/"+
        std::to_string(tier)+"/"+std::to_string(sample);
    auto pos=std::find_if(slots.begin(),slots.end(),[&](const auto& v) {return v.actor==actor;});
    if (pos!=slots.end()) slots.splice(slots.begin(),slots,pos);
    else slots.emplace_front();
    while (slots.size()>3) slots.pop_back();
    auto& cursor=slots.front();
    auto& frame=cursor.frame;
    const bool available=cursor.used!=submitted && pending && pending->size()<maxUpdates;
    cursor.used=submitted;
#ifndef _WIN32
    (void)available;
#endif
    if (frame && frame->name==key) return frame;
#ifdef _WIN32
    const bool required=SDL_getenv("WI_R5_REQUIRE")!=nullptr;
    if (!unavailable[k] && !SDL_getenv("WI_R5_REFERENCE")) {
        try {
            auto& file=projections[k];
            if (!file) file=std::make_unique<ProjectionFile>(projectionRoot,k);
            // A pending scene can still be drawing its own snapshot.
            if (cursor.view!=k || !frame || frame.use_count()!=1) {
                frame=rig->draw(*model,tier,0);
                cursor.sample=0;
            }
            const auto rect=file->seek(*frame,cursor.sample,sample);
            // Only enqueue a texture from an earlier presentation. The
            // standard path also handles software and pending full uploads.
            if (available && frame->image && frame->silhouette && !frame->refreshProjection &&
                frame->rect.w==frame->n && frame->rect.h==frame->n) {
                if (rect.w) {
                    Changes delta{};
                    delta.metal[0]=delta.coverage[0]=rect;
                    pending->push_back({frame,{},delta});
                }
            } else frame->refreshProjection=true;
        } catch (const std::runtime_error& ex) {
            projections[k].reset();unavailable[k]=true;frame.reset();
            std::fprintf(stderr,"R5 view %d, using geometry (%s)\n",k,ex.what());
        }
    } else frame.reset();
    if (required && !frame) need(false,"required T10 projection not available");
#else
    frame.reset();
#endif
    if (!frame) frame=rig->draw(*model,tier,sample);
    frame->name=key;
    cursor.view=k;cursor.sample=sample;cursor.actor=actor;
    return frame;
}
