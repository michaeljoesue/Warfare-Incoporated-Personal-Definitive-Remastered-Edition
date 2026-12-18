#include "sound_bank.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace wi::ui {
namespace {
namespace fs=std::filesystem;
std::string slurp(const fs::path& path,std::uintmax_t max) {
    std::error_code error;
    const auto size=fs::file_size(path,error);
    if (error || !size || size>max) return {};
    std::ifstream in(path,std::ios::binary);
    std::string data(std::size_t(size),'\0');
    return in.read(data.data(),std::streamsize(size))?data:std::string{};
}
std::string lower(std::string s) { for (char& c:s) if (c>='A' && c<='Z') c=char(c+32); return s; }
unsigned little(const std::string& s,std::size_t at,int bytes) {
    unsigned v=0;
    for (int i=0;i<bytes;++i) v|=unsigned((unsigned char)s.at(at+i))<<(8*i);
    return v;
}
struct Code {
    std::array<int,16> count{};
    std::vector<int> symbol;
    explicit Code(const std::vector<int>& length) {
        for (int n:length) ++count[n];
        count[0]=0;
        std::array<int,16> at{};
        for (int i=1;i<15;++i) at[i+1]=at[i]+count[i];
        symbol.resize(length.size());
        for (int i=0;i<int(length.size());++i) if (length[i]) symbol[at[length[i]]++]=i;
    }
};
}
// RFC 1951. Throws on anything that is not a complete, well formed stream.
std::string inflate(const std::string& raw,std::size_t size) {
    std::string out;
    out.reserve(size);
    std::size_t at=0;
    unsigned hold=0; int have=0;
    auto bits=[&](int n) {
        while (have<n) { hold|=unsigned((unsigned char)raw.at(at++))<<have; have+=8; }
        const unsigned v=hold&((1u<<n)-1);
        hold>>=n; have-=n; return int(v);
    };
    auto pick=[&](const Code& c) {
        int code=0,first=0,index=0;
        for (int n=1;n<16;++n) {
            code|=bits(1);
            if (code-c.count[n]<first) return c.symbol.at(index+code-first);
            index+=c.count[n]; first=(first+c.count[n])<<1; code<<=1;
        }
        throw std::runtime_error("deflate code");
    };
    constexpr int base[]{3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    constexpr int more[]{0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    constexpr int back[]{1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    for (bool last=false;!last;) {
        last=bits(1);
        const int type=bits(2);
        if (type==3) throw std::runtime_error("deflate block");
        if (!type) {
            hold=0; have=0;
            const auto n=little(raw,at,2);
            if ((n^0xffffu)!=little(raw,at+2,2)) throw std::runtime_error("deflate length");
            at+=4;
            if (raw.size()-at<n || out.size()+n>size) throw std::runtime_error("deflate size");
            out.append(raw,at,n); at+=n; continue;
        }
        std::vector<int> literal(288,8),distance(30,5);
        if (type==1) {
            std::fill(literal.begin()+144,literal.begin()+256,9);
            std::fill(literal.begin()+256,literal.begin()+280,7);
        } else {
            const int a=bits(5)+257,b=bits(5)+1,n=bits(4)+4;
            constexpr int order[]{16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            std::vector<int> small(19),all;
            for (int i=0;i<n;++i) small[order[i]]=bits(3);
            const Code lengths(small);
            while (int(all.size())<a+b) {
                const int s=pick(lengths);
                if (s<16) { all.push_back(s); continue; }
                if (s==16 && all.empty()) throw std::runtime_error("deflate repeat");
                const int value=s==16?all.back():0,times=s==16?3+bits(2):s==17?3+bits(3):11+bits(7);
                all.insert(all.end(),times,value);
            }
            if (int(all.size())!=a+b || a>286 || b>30) throw std::runtime_error("deflate table");
            literal.assign(all.begin(),all.begin()+a); distance.assign(all.begin()+a,all.end());
        }
        const Code text(literal),far(distance);
        for (int s;(s=pick(text))!=256;) {
            if (s<256) { if (out.size()>=size) throw std::runtime_error("deflate size"); out+=char(s); continue; }
            if (s>285) throw std::runtime_error("deflate symbol");
            const int n=base[s-257]+bits(more[s-257]),d=pick(far);
            const int step=back[d]+(d<2?0:bits(d/2-1));
            if (std::size_t(step)>out.size() || out.size()+n>size) throw std::runtime_error("deflate distance");
            for (int i=0;i<n;++i) out+=out[out.size()-step];
        }
    }
    if (out.size()!=size) throw std::runtime_error("deflate end");
    return out;
}
void SoundBank::open(const fs::path& dir,const fs::path& list) {
    *this={};
    folder=dir;
    std::istringstream in(slurp(list,262144));
    std::string line,name;
    while (std::getline(in,line)) {
        while (!line.empty() && line.back()=='\r') line.pop_back();
        if (!name.empty()) {
            // Only leaf names inside the bundled sound bank are valid.
            if (line.size()>4 && line.find_first_of("/\\:")==std::string::npos &&
                line.find('\0')==std::string::npos && lower(line).ends_with(".wav"))
                files[name]=lower(line);
            name.clear();
        }
        else if (line.starts_with("ksfx")) name=line.substr(4);
    }
    if (folder.empty() || fs::is_directory(folder)) return;
    // Central directory of an ordinary zip. No zip64, encryption or paths.
    auto zip=folder; zip+=".zip";
    archive=slurp(zip,32u<<20);
    try {
        const auto end=archive.rfind("PK\5\6");
        if (end==std::string::npos) return;
        std::size_t at=little(archive,end+16,4);
        for (unsigned n=little(archive,end+10,2);n>0;--n) {
            if (archive.compare(at,4,"PK\1\2")) break;
            const auto letters=little(archive,at+28,2);
            Entry e{little(archive,at+42,4),little(archive,at+20,4),little(archive,at+24,4),int(little(archive,at+10,2))};
            entries[lower(archive.substr(at+46,letters))]=e;
            at+=46+letters+little(archive,at+30,2)+little(archive,at+32,2);
        }
    } catch (const std::exception&) { entries.clear(); }
}
std::string SoundBank::fetch(const std::string& file) const {
    if (archive.empty()) {
        std::error_code error;
        auto direct=slurp(folder/file,1u<<20);
        if (!direct.empty()) return direct;
        for (const auto& item:fs::directory_iterator(folder,error))
            if (lower(item.path().filename().string())==file) return slurp(item.path(),1u<<20);
        return {};
    }
    const auto it=entries.find(file);
    if (it==entries.end() || it->second.full>1u<<20) return {};
    const auto& e=it->second;
    const auto start=e.at+30+little(archive,e.at+26,2)+little(archive,e.at+28,2);
    const auto body=archive.substr(start,e.packed);
    return e.method==0?body:e.method==8?inflate(body,e.full):std::string{};
}
Wave SoundBank::wave(const std::string& name) {
    const auto it=files.find(name);
    if (it==files.end()) return nullptr;
    auto [slot,fresh]=ready.try_emplace(it->second);
    if (!fresh) return slot->second;
    try {
        const auto wav=fetch(it->second);
        if (wav.size()<45 || !wav.starts_with("RIFF") || wav.compare(8,8,"WAVEfmt ")) return nullptr;
        // Mono 8 kHz, 8 bit PCM throughout, interpolated to the mixer's rate.
        if (little(wav,20,2)!=1 || little(wav,22,2)!=1 || little(wav,24,4)!=8000 || little(wav,34,2)!=8) return nullptr;
        std::size_t at=20+little(wav,16,4);
        while (at+8<wav.size() && wav.compare(at,4,"data")) at+=8+little(wav,at+4,4);
        if (at+8>=wav.size()) return nullptr;
        const std::size_t n=std::min<std::size_t>(little(wav,at+4,4),wav.size()-at-8);
        at+=8;
        auto samples=std::make_shared<std::vector<float>>();
        samples->reserve(n*3);
        for (std::size_t i=0;i<n;++i) {
            const float x=float((unsigned char)wav[at+i])-128.f;
            const float y=i+1<n?float((unsigned char)wav[at+i+1])-128.f:0.f;
            for (int t=0;t<3;++t) samples->push_back((x+(y-x)*(t/3.f))/128.f);
        }
        if (!samples->empty()) slot->second=samples;
    } catch (const std::exception&) {}
    return slot->second;
}
int SoundBank::audit() {
    int good=0;
    for (const auto& [name,file]:files) good+=int(bool(wave(name)));
    return good;
}
}
