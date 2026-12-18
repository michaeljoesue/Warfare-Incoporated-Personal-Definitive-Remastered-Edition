#pragma once
#include <charconv>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// A narrow data reader for indexed animation documents. Never instantiate
// serialized types, resolve entities or evaluate a filename as a path.
namespace wi::basin::ui::sequence {
using Text=std::string_view;
struct Layer { std::string file; int x,y; };
struct Frame { int hold; std::vector<Layer> layers; int mountX=0,mountY=0; };
struct Clip { std::string name; std::vector<Frame> frames; };
struct Node { Text type,body; };
inline int number(Text s,int fallback=-1000) {
    if (s.empty()) return fallback;
    int value=0;
    auto result=std::from_chars(s.data(),s.data()+s.size(),value);
    return !s.empty() && result.ec==std::errc() && result.ptr==s.data()+s.size()?value:fallback;
}
inline Text between(Text s,Text open,Text close) {
    auto a=s.find(open);
    if (a==Text::npos) return {};
    a+=open.size();
    const auto b=s.find(close,a);
    return b==Text::npos?Text{}:s.substr(a,b-a);
}
inline Text content(Text s,Text tag) {
    auto a=s.find(tag);
    if (a==Text::npos) return {};
    return between(s.substr(a),">","<");
}
inline std::vector<int> refs(Text s) {
    std::vector<int> result;
    while (!s.empty()) {
        auto a=s.find("<_x");
        if (a==Text::npos) break;
        s.remove_prefix(a);
        auto b=s.find('>');
        if (b==Text::npos || result.size()>=64) return {};
        result.push_back(number(between(s.substr(0,b),"href=\"#ref-","\"")));
        s.remove_prefix(b+1);
    }
    return result;
}
inline std::vector<Clip> read(Text raw,Text stem) {
    if (raw.empty() || raw.size()>262144 || raw.find("<!")!=Text::npos) return {};
    std::map<int,Node> objects;
    int set=-1;
    while (!raw.empty()) {
        auto start=raw.find("<a1:");
        if (start==Text::npos) break;
        raw.remove_prefix(start+4);
        const auto end=raw.find('>'),space=raw.find(' ');
        if (end==Text::npos || space>24 || space>=end || objects.size()>=2048) return {};
        const auto type=raw.substr(0,space);
        const int id=number(between(raw.substr(0,end),"id=\"ref-","\""));
        raw.remove_prefix(end+1);
        const std::string close="</a1:"+std::string(type)+">";
        const auto b=raw.find(close);
        if (id<0 || b==Text::npos || !objects.emplace(id,Node{type,raw.substr(0,b)}).second) return {};
        if (type=="StripSet") set=id;
        raw.remove_prefix(b+close.size());
    }
    auto node=[&](int id,Text type) {
        auto it=objects.find(id);
        return it!=objects.end() && it->second.type==type?it->second.body:Text{};
    };
    std::vector<Clip> clips;
    int total=0;
    for (int id:refs(node(set,"StripSet"))) {
        const auto strip=node(id,"Strip");
        const int delay=number(content(strip,"<DefHoldCount>"));
        const auto list=refs(strip);
        if (delay<0 || delay>255 || list.empty() || int(list.size())!=number(content(strip,"<FrameCount>"))) return {};
        const auto name=content(strip,"<Name ");
        if (name.empty() || name.size()>48) return {};
        Clip clip{std::string(name),{}};
        for (int fi:list) {
            const auto frame=node(fi,"Frame");
            const int hold=number(content(frame,"<HoldCount>"));
            if (hold<0 || hold>255 || ++total>256) return {};
            Frame next{1+delay+hold,{}};
            // Where a turret sits on a body, or where a shot leaves a barrel.
            const auto mount=between(frame,"<SpecialPoint","</SpecialPoint>");
            const int mx=number(content(mount,"<x>"),0),my=number(content(mount,"<y>"),0);
            if (mx>=-128 && mx<=127 && my>=-128 && my<=127) { next.mountX=mx; next.mountY=my; }
            const int index=number(between(frame,"<BitmapPlacers href=\"#ref-","\""));
            const auto places=refs(node(index,"BitmapPlacerList"));
            // A frame without pictures is a timed pause.
            if (places.size()>8 || node(index,"BitmapPlacerList").data()==nullptr) return {};
            for (int pi:places) {
                const auto p=node(pi,"BitmapPlacer");
                const int x=number(content(p,"<x>")),y=number(content(p,"<y>"));
                if (x< -256 || x>256 || y< -256 || y>256) return {};
                const int bitmap=number(between(p,"<XBitmap href=\"#ref-","\""));
                const auto path=content(node(bitmap,"XBitmap"),"<FileName ");
                const auto split=path.find_first_of("\\/");
                if (split!=stem.size() || path.substr(0,split)!=stem) return {};
                auto file=path.substr(split+1);
                if (!file.ends_with(".png") || file.size()<5 || file.size()>100 ||
                    file.substr(0,file.size()-4).find_first_not_of(
                        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=Text::npos) return {};
                next.layers.push_back({std::string(file),-x,-y});
            }
            clip.frames.push_back(std::move(next));
        }
        clips.push_back(std::move(clip));
    }
    return clips;
}
}
