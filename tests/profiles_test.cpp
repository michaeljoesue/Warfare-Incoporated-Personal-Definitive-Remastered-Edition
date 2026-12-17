#include "wi/copper.hpp"
#include <iostream>
#include <stdexcept>
#include <algorithm>
using namespace wi::copper;
namespace {
void expect(bool value,const char* why) { if (!value) throw std::runtime_error(why); }
void checkBalance(const World& w) {
    const auto cfg=w.config();
    for (const auto& b:w.base) {
        expect(b.credits>=0 && b.spent+b.credits==cfg.start+b.earned,"unbalanced account");
        expect(b.spent==b.built*cfg.cost+cfg.paid(b.work),"double charge");
        expect(b.queue>=0 && b.queue<=cfg.queueMax,"queue bounds");
    }
}
void factory(Rule rule) {
    World w(rule);
    const auto cfg=w.config();
    auto& b=w.base[0];
    for (int i=0;i<cfg.queueMax;++i) expect(w.issue(0,Order::train),"queue");
    expect(!w.issue(0,Order::train) && b.credits==900,"cap");
    for (int i=0;i<480;++i) w.step();
    expect(b.work==480 && b.spent==225,"half payment");
    while (b.queue>1) expect(w.issue(0,Order::cancel) && b.spent==225,"tail refund");
    expect(w.issue(0,Order::cancel) && !w.issue(0,Order::cancel) && !b.spent && !b.work,"full refund");
    checkBalance(w);
    expect(w.issue(0,Order::train),"new job");
    b.credits=0;
    while (w.tick<539) w.step();
    expect(b.work==2 && !b.credits,"unfunded build");
    w.step();
    expect(b.work==3 && b.credits==9,"funded build");
    World capped(rule);
    for (int i=3;i<capacity;++i) {
        auto& a=capped.units[i];
        a.at=a.from=a.target={0,i}; a.hp=125;
    }
    capped.issue(0,Order::train);
    for (int i=0;i<970;++i) capped.step();
    expect(!capped.base[0].built && capped.base[0].work==960 && capped.base[0].spent==450,"blocked exit");
    capped.units[4].hp=0;
    capped.step();
    expect(capped.base[0].built==1 && !capped.base[0].queue && capped.units[4].hp==125,"release");
    checkBalance(capped);
}
void weapons(Rule rule) {
    World w(rule);
    auto& a=w.units[0];
    auto& e=w.units[capacity];
    e.at=e.from=e.target={8,4};
    w.step(); expect(!a.fired,"too far");
    e.at=e.from=e.target={7,4};
    w.step(); expect(a.fired==2 && e.hp==116 && a.hp==116,"simultaneous");
    for (int i=0;i<89;++i) w.step();
    expect(e.hp==116,"reload early");
    w.step(); expect(e.hp==107 && a.fired==92,"reload");
    World walk(rule);
    auto& target=walk.units[capacity];
    target.at=target.from=target.target={7,4};
    expect(walk.issue(0,Order::move,1,{6,4}),"move");
    walk.step();
    expect(target.hp==(rule==Rule::classic?125:116),"fire on move");
    World walls(rule);
    // Remove the screening vehicles. A nearer tank takes target priority over HQ.
    for (int i=capacity;i<total;++i) walls.units[i].hp=0;
    walls.units[0].at=walls.units[0].from=walls.units[0].target={19,7};
    walls.step(); expect(walls.base[1].hp==485,"HQ damage");
    World motion(rule);
    expect(motion.issue(0,Order::move,1,{6,4}),"go east");
    for (int i=0;i<76;++i) motion.step();
    if (rule==Rule::classic) expect(motion.units[0].motor.distance==960,"classic cadence");
    motion.step();
    if (rule==Rule::modern) {
        // Fourteen ticks to cruise. 14*77 - (1+...+13) = 987.
        expect(motion.units[0].motor.distance==987 && motion.units[0].motor.speed==14,"acceleration");
        motion.step(); motion.step();
        expect(motion.units[0].motor.distance==1015,"pre-arrival");
        motion.step();
    }
    expect(motion.units[0].at==wi::Cell{5,4},"movement rate");
    expect(!motion.issue(0,Order::move,1,{12,7}),"river");
    std::cout<<"PROFILES "<<w.config().name<<" price=450 build=960 range=3 reload=90 cap="
             <<w.config().queueMax<<" accounts=ok stall=ok movement=ok combat=ok\n";
}
void setWord(std::string& bytes,std::size_t offset,Word n) {
    for (int i=0;i<4;++i) bytes.at(offset+i)=char((n>>(8*i))&255);
}
void checkpoint(const Session& original) {
    Session next;
    auto bytes=pack(original);
    expect(bytes[8]==3 && unpack(bytes,next).empty() && next==original,"restore");
    bytes[8]=2;
    expect(!unpack(bytes,next).empty() && next==original,"format downgrade");
    bytes[8]=3;
    bytes[40]^=1;
    expect(unpack(bytes,next)=="BAD CHECKSUM" && next==original,"revision corruption");
    // Also reject an unknown revision inside a correctly checksummed block.
    Word length=0;
    for (int i=0;i<4;++i) length|=Word(static_cast<unsigned char>(bytes[16+i]))<<(i*8);
    Word crc=~Word{};
    for (Word k=0;k<length;++k) {
        crc^=static_cast<unsigned char>(bytes.at(24+k));
        for (int bit=0;bit<8;++bit) crc=(crc>>1)^(0xedb88320u*(crc&1u));
    }
    setWord(bytes,20,~crc);
    expect(unpack(bytes,next)=="UNSUPPORTED RULE REVISION" && next==original,"unknown revision");
    Session other(original.world.rule==Rule::classic?Rule::modern:Rule::classic,original.world.seed);
    expect(!other.playbackFrame(original) && other.orders.empty() && !other.world.tick,"cross-profile replay");
}
Result match(Rule rule,Word seed,Word attack) {
    Session s(rule,seed),restored(rule,seed);
    if (attack) {
        expect(s.send(Order::automatic) && s.send(Order::move,1,pump[0]) && s.send(Order::move,4,pump[1]),"opening");
    }
    auto& w=s.world;
    while (w.result==Result::live && w.tick<20000) {
        if (attack && w.tick>=attack && w.tick%300==0 && w.live()) {
            expect(s.send(Order::assault,w.live()),"assault");
            if (w.tick>=960) expect(restored.send(Order::assault,restored.world.live()),"resumed assault");
        }
        if (w.tick==0 || w.tick==87 || w.tick==959) checkpoint(s);
        if (w.tick==960) expect(unpack(pack(s),restored).empty() && s==restored,"production checkpoint");
        if (w.tick>=960) restored.advance();
        s.advance(); checkBalance(w);
        if (w.tick>960) expect(s==restored,"continuation");
        for (const auto& a:w.units) if (a.active()) {
            expect(terrain().open(a.at.x,a.at.y),"off map");
            if (a.motor.moving()) expect(terrain().open(a.motor.to.x,a.motor.to.y),"crossed river");
            for (const auto& b:w.units) if (&a!=&b && b.active()) {
                expect(a.at!=b.at && a.at!=b.motor.to && (!a.motor.moving() || a.motor.to!=b.motor.to),"overlap");
            }
        }
    }
    std::cout<<"PROFILES "<<w.config().name<<" seed="<<seed<<" push_sec="<<attack/60<<" result="<<Word(w.result)
             <<" tick="<<w.tick<<" built="<<w.base[0].built<<" earned="<<w.base[0].earned<<" crc="<<signature(w)<<std::endl;
    expect(w.result==Result::victory || w.result==Result::defeat,"no decisive result");
    if (!attack) expect(w.result==Result::defeat,"unopposed raid");
    if (attack==1200 && rule==Rule::classic)
        expect(w.result==Result::victory && signature(w)==(seed==1?3456293865u:546995791u),"classic rush drift");
    if (attack==1200 && rule==Rule::modern && seed==1)
        expect(w.result==Result::defeat && signature(w)==2578004618u,"modern rush drift");
    checkpoint(s);
    Session replay(rule,seed);
    while (replay.world.tick<w.tick) expect(replay.playbackFrame(s),"replay");
    expect(replay.playbackFrame(s) && replay.world==w,"final replay");
    return w.result;
}
}
int main() {
    try {
        for (Rule r:{Rule::classic,Rule::modern}) {
            factory(r); weapons(r);
            for (Word seed:{1u,2u}) {
                match(r,seed,0);
                int wins=0;
                // Compare the same timings, not an assumption that the same rush
                // wins under both movement and firing policies.
                for (Word seconds:{20u,30u,40u,50u,60u,75u})
                    if (match(r,seed,seconds*60)==Result::victory) ++wins;
                expect(wins>0,"no winning assault for profile and seed");
            }
        }
    } catch (const std::exception& e) {
        std::cerr<<"PROFILES failed "<<e.what()<<"\n"; return 1;
    }
}
