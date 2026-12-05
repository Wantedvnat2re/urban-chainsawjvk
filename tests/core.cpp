#include "../src/engine.hpp"
#include <cassert>
#include <iostream>
using namespace deco;
int main(){
 Types t{{1,Kind::Block},{289,Kind::Slope},{8,Kind::Hazard},{100,Kind::Deco},{901,Kind::Effect}};
 Capture c{"demo","kS38,1_255_2_128_3_0_6_1_4_0;kA,0;1,1,2,30,3,30;1,289,2,100,3,30,6,0;1,100,2,35,3,40,21,1,57,3.8,51,100,32,1;1,100,2,110,3,35,6,15;1,901,2,0,3,0;",t};
 auto l=parse(c);auto s=stats(l);assert(s.total==5&&s.anchors==2&&s.slopes==1&&s.decorations==2&&s.effects==1);
 Database d{{"Style1",{c}}};auto buf=pack(d);auto rt=unpack(buf);assert(rt&&rt->at("Style1")[0].raw==c.raw);assert(!unpack(buf.substr(0,buf.size()-2)));assert(!unpack("bad"));
 auto model=learn(d.at("Style1"));assert(model.size()==2);assert(!model[0].parts[0].p.count(57)&&!model[0].parts[0].p.count(51));assert(model[0].parts[0].p.at(21)=="1011");
 Capture target{"target","1,1,2,230,3,30;1,289,2,300,3,30,6,90,32,2;",t};auto tl=parse(target);auto p=generate(model,tl);assert(p.objects.size()==2&&p.matched==2);auto a=p.objects[0];assert(std::abs(a.x-235)<.001&&std::abs(a.y-40)<.001);auto b=p.objects[1];assert(std::abs(b.x-310)<.001&&std::abs(b.y-10)<.001&&std::abs(b.r-105)<.001&&std::abs(b.s-2)<.001);
 auto only=generate(model,tl,{key(tl.objects[1])});assert(only.anchors==1&&only.objects.size()==1);
 target.raw+=output(p);auto repeat=generate(model,parse(target));assert(repeat.objects.empty());
 Capture flipped{"flip","1,1,2,230,3,30,4,1;",t};auto f=generate(model,parse(flipped));assert(f.objects.size()==1&&std::abs(f.objects[0].x-225)<.001&&f.objects[0].fx);
 assert(generate({},tl).objects.empty());assert(!parse(Capture{}).valid);assert(!validName("a\nb"));assert(!make(parseProps("1,1,2,nan,3,0"),t));
 std::cout<<"PASS: parsing, stats, database roundtrip, corruption rejection, static palette, safe properties, matching, slope rotation/scale, selection, deduplication, flip, empty data\n";
}
