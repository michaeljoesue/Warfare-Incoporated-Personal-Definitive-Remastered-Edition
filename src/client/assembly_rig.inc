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
std::array<std::unique_ptr<AssemblyRig>,4> rigs;
}

Materials::Frame YardSample::assembly(int index,int facing,int tier,float fraction) {
    const auto& rig=rigs.at(index);
    if (!rig) return {};
    const int sample=std::clamp(int(std::round(240*fraction)),0,240);
    const auto& model=facing?views.at(12*index+facing):(index?buildings.at(index-1):data);
    const string key="R5/"+std::to_string(index)+"/"+std::to_string(facing)+"/"+
        std::to_string(tier)+"/"+std::to_string(sample);
    if (!lastAssembly || lastAssembly->name!=key) {
        lastAssembly=rig->draw(*model,tier,sample);
        lastAssembly->name=key;
    }
    return lastAssembly;
}
