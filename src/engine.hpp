#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <locale>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
namespace deco {
constexpr size_t MaxRaw=24*1024*1024, MaxDB=48*1024*1024, MaxObjects=150000, MaxSamples=24000, MaxOutput=12000;
using Props=std::map<int,std::string>;
enum class Kind:int { Unknown=0, Block=1, Slope=2, Hazard=3, Interactive=4, Deco=5, Effect=6 };
struct Obj { Props p; int id=0; Kind kind=Kind::Unknown; double x=0,y=0,r=0,s=1; bool fx=false,fy=false; };
using Types=std::map<int,Kind>;
struct Capture { std::string source, raw; Types types; };
using Database=std::map<std::string,std::vector<Capture>>;
struct Level { std::vector<Obj> objects; std::string header; size_t skipped=0; bool valid=true; };
struct Stats { size_t total=0,anchors=0,slopes=0,decorations=0,effects=0,unknown=0,groups=0,colors=0; };
struct Plan { std::vector<Obj> objects; size_t anchors=0,matched=0,skipped=0,samples=0; bool capped=false; double confidence=0; };
inline std::vector<std::string_view> split(std::string_view s,char sep) { std::vector<std::string_view> v; size_t start=0; for(;;){auto end=s.find(sep,start); if(end==s.npos){v.push_back(s.substr(start));break;}v.push_back(s.substr(start,end-start));start=end+1;} return v; }
inline double num(std::string_view s,double fallback=0) { if(s.empty()||s.size()>40)return fallback;std::string t(s);char* end=nullptr;double x=std::strtod(t.c_str(),&end);return end==t.c_str()+t.size()&&std::isfinite(x)?x:fallback; }
inline int integer(std::string_view s,int fallback=0) { double n=num(s,fallback);return n>=-100000000&&n<=100000000&&std::floor(n)==n?int(n):fallback; }
inline double get(Props const& p,int k,double d=0){auto i=p.find(k);return i==p.end()?d:num(i->second,d);}
inline std::string fmt(double n) {std::ostringstream o;o.imbue(std::locale::classic());o<<std::fixed<<std::setprecision(5)<<n;auto s=o.str();while(s.size()>1&&s.back()=='0')s.pop_back();if(s.back()=='.')s.pop_back();return s=="-0"?"0":s;}
inline Props parseProps(std::string_view s,char sep=',') {Props p;auto v=split(s,sep);if(v.size()%2||v.size()>4096)return p;for(size_t i=0;i<v.size();i+=2){int k=integer(v[i],-1);if(k<=0||v[i+1].size()>16384)return {};p[k]=std::string(v[i+1]);}return p;}
inline std::string encode(Props const& p){std::string s;for(auto const& [k,v]:p){if(!s.empty())s+=',';s+=std::to_string(k)+','+v;}return s;}
inline std::optional<Obj> make(Props p, Types const& types){int id=int(get(p,1)); if(id<=0||!p.count(2)||!p.count(3))return {};Obj o;o.id=id;o.x=get(p,2,1e9);o.y=get(p,3,1e9);o.r=get(p,6);o.s=get(p,32,1);o.fx=get(p,4)!=0;o.fy=get(p,5)!=0;if(std::abs(o.x)>1e7||std::abs(o.y)>1e7||o.s<.05||o.s>20||std::abs(o.r)>1e6)return {};auto i=types.find(id);if(i!=types.end())o.kind=i->second;o.p=std::move(p);return o;}
inline Level parse(Capture const& c){Level l;if(c.raw.empty()||c.raw.size()>MaxRaw){l.valid=false;return l;}size_t pos=0;while(pos<c.raw.size()){auto end=c.raw.find(';',pos);if(end==std::string::npos)end=c.raw.size();std::string_view s(c.raw.data()+pos,end-pos);if(!s.empty()){if(s[0]=='k'&&l.header.empty())l.header=std::string(s);else if(auto o=make(parseProps(s),c.types)){if(l.objects.size()==MaxObjects){l.valid=false;break;}l.objects.push_back(std::move(*o));}else ++l.skipped;}pos=end+1;}return l;}
inline bool anchor(Kind k){return k==Kind::Block||k==Kind::Slope||k==Kind::Hazard||k==Kind::Interactive;}
inline Stats stats(Level const& l){Stats s;s.total=l.objects.size();s.unknown=l.skipped;std::set<std::string> groups,colors;for(auto const& o:l.objects){s.anchors+=anchor(o.kind);s.slopes+=o.kind==Kind::Slope;s.decorations+=o.kind==Kind::Deco;s.effects+=o.kind==Kind::Effect;s.unknown+=o.kind==Kind::Unknown;auto g=o.p.find(57);if(g!=o.p.end())for(auto x:split(g->second,'.'))groups.insert(std::string(x));for(int k:{21,22})if(auto i=o.p.find(k);i!=o.p.end())colors.insert(i->second);}s.groups=groups.size();s.colors=colors.size();return s;}
inline bool validName(std::string const& n){return !n.empty()&&n.size()<=64&&n.find_first_of("\r\n\t") == std::string::npos;}
inline std::string pack(Database const& d){std::ostringstream s;s<<"DECO_DB_1\n";for(auto const& [n,cs]:d)for(auto const& c:cs){s<<std::quoted(n)<<' '<<std::quoted(c.source)<<' '<<c.types.size()<<' '<<c.raw.size()<<'\n';for(auto const& [id,k]:c.types)s<<id<<' '<<int(k)<<'\n';s.write(c.raw.data(),c.raw.size());s<<'\n';if(size_t(s.tellp())>MaxDB)return {};}return s.str();}
inline std::optional<Database> unpack(std::string const& data){Database d;if(data.empty())return d;if(data.size()>MaxDB)return {};std::istringstream s(data);std::string magic;std::getline(s,magic);if(magic!="DECO_DB_1")return {};size_t count=0;while(s.peek()!=EOF){std::string n,src;size_t nt=0,sz=0;if(!(s>>std::quoted(n)>>std::quoted(src)>>nt>>sz)||!validName(n)||src.size()>512||nt>20000||sz>MaxRaw||++count>512)return {};if(s.get()!='\n')return {};Capture c;c.source=src;for(size_t j=0;j<nt;++j){int id,k;if(!(s>>id>>k)||id<=0||k<0||k>6||s.get()!='\n')return {};c.types[id]=Kind(k);}c.raw.resize(sz);if(!s.read(c.raw.data(),sz)||s.get()!='\n')return {};d[n].push_back(std::move(c));}return d;}
inline uint64_t hash(std::string_view s){uint64_t h=14695981039346656037ull;for(unsigned char c:s){h^=c;h*=1099511628211ull;}return h;}
// Static color profile: only direct RGB channels, never copy channels, triggers or groups.
using RGB=std::array<double,3>; using Palette=std::map<int,RGB>;
inline Palette palette(std::string_view header){Palette p;auto v=split(header,',');for(size_t i=0;i+1<v.size();i+=2)if(v[i]=="kS38")for(auto col:split(v[i+1],'|')){auto q=parseProps(col,'_');int id=int(get(q,6));if(id>0&&q.count(1)&&q.count(2)&&q.count(3)&&get(q,9)==0&&get(q,4)<=0)p[id]={std::clamp(get(q,1)/255.,0.,1.),std::clamp(get(q,2)/255.,0.,1.),std::clamp(get(q,3)/255.,0.,1.)};}p[1011]={1,1,1};p[1010]={0,0,0};return p;}
inline RGB hsv(RGB c){double mx=std::max({c[0],c[1],c[2]}),mn=std::min({c[0],c[1],c[2]}),d=mx-mn,h=0;if(d>1e-8){if(mx==c[0])h=60*std::fmod((c[1]-c[2])/d,6.);else if(mx==c[1])h=60*((c[2]-c[0])/d+2);else h=60*((c[0]-c[1])/d+4);}if(h<0)h+=360;return {h,mx==0?0:d/mx,mx};}
inline void bake(Props& p,Palette const& pal,int channel,int flag,int hv){auto it=p.find(channel);if(it==p.end())return;int id=integer(it->second);auto c=pal.find(id);if(c==pal.end()){p.erase(channel);p.erase(flag);p.erase(hv);return;}auto h=hsv(c->second);if(get(p,flag)!=0&&p.count(hv)){auto a=split(p[hv],'a');if(a.size()==5){h[0]+=num(a[0]);h[1]=std::clamp(num(a[3])?h[1]+num(a[1]):h[1]*num(a[1],1),0.,1.);h[2]=std::clamp(num(a[4])?h[2]+num(a[2]):h[2]*num(a[2],1),0.,1.);}}p[channel]="1011";p[flag]="1";p[hv]=fmt(std::remainder(h[0],360.))+"a"+fmt(h[1])+"a"+fmt(h[2])+"a1a0";}
inline Props safeVisual(Obj const& o,Palette const& pal){Props p;for(int k:{1,2,3,4,5,6,21,22,24,25,32,41,42,43,44,64,67,103,116})if(auto i=o.p.find(k);i!=o.p.end())p[k]=i->second;bake(p,pal,21,41,43);bake(p,pal,22,42,44);return p;}
using Vec=std::array<double,2>;
inline Vec rotate(Vec p,double deg){double r=deg*3.141592653589793/180.,c=std::cos(r),s=std::sin(r);return {p[0]*c+p[1]*s,-p[0]*s+p[1]*c};}
inline Vec local(Obj const& a,double x,double y){auto v=rotate({(x-a.x)/a.s,(y-a.y)/a.s},-a.r);if(a.fx)v[0]=-v[0];if(a.fy)v[1]=-v[1];return v;}
inline Vec world(Obj const& a,Vec v){if(a.fx)v[0]=-v[0];if(a.fy)v[1]=-v[1];v=rotate(v,a.r);return {a.x+v[0]*a.s,a.y+v[1]*a.s};}
inline uint64_t gridKey(int x,int y){return (uint64_t(uint32_t(x))<<32)|uint32_t(y);}
struct Grid {std::unordered_map<uint64_t,std::vector<size_t>> cells;double step;explicit Grid(double s=90):step(s){}int cell(double x)const{return int(std::floor(x/step));}void put(double x,double y,size_t i){cells[gridKey(cell(x),cell(y))].push_back(i);}template<class F> void around(double x,double y,double radius,F f)const{int n=std::min(5,int(std::ceil(radius/step)));for(int a=-n;a<=n;++a)for(int b=-n;b<=n;++b)if(auto it=cells.find(gridKey(cell(x)+a,cell(y)+b));it!=cells.end()){size_t seen=0;for(auto i:it->second){if(++seen>512)break;f(i);}}}};
using Feature=std::array<float,24>;
inline Feature describe(Obj const& a,std::vector<Obj> const& os,Grid const& g){Feature v{};g.around(a.x,a.y,std::min(360.,95*a.s),[&](size_t i){auto const& b=os[i];if(&b==&a)return;auto q=local(a,b.x,b.y);double d=std::hypot(q[0],q[1]);if(d<2||d>95)return;int sector=int(std::floor((std::atan2(q[1],q[0])+3.141592653589793)*4/3.141592653589793))%8;v[sector+(d>38?8:0)]+=1;v[16+int(b.kind)-1]+=1;});for(auto& x:v)x=std::min(x,6.f)/6.f;return v;}
inline double distance(Feature const& a,Feature const& b){double s=0;for(size_t i=0;i<a.size();++i)s+=std::abs(a[i]-b[i]);return s;}
struct Part{Props p;Vec offset;double angle=0,scale=1;bool fx=false,fy=false;};
struct Sample{int id;Kind kind;Feature f;std::vector<Part> parts;};
inline std::vector<Sample> learn(std::vector<Capture> const& cs){std::vector<Sample> out;for(auto const& c:cs){auto l=parse(c);if(!l.valid)continue;auto pal=palette(l.header);auto& os=l.objects;Grid g;for(size_t i=0;i<os.size();++i)if(anchor(os[i].kind))g.put(os[i].x,os[i].y,i);std::unordered_map<size_t,std::vector<Part>> motifs;for(auto const& o:os)if(o.kind==Kind::Deco){size_t best=os.size();double score=95;g.around(o.x,o.y,180,[&](size_t i){auto const& a=os[i];double d=std::hypot(a.x-o.x,a.y-o.y)/std::clamp(a.s,.5,2.);if(d<score){score=d;best=i;}});if(best==os.size())continue;auto& m=motifs[best];if(m.size()>=64)continue;auto const& a=os[best];double angle=o.r-a.r;if(a.fx!=a.fy)angle=-angle;m.push_back({safeVisual(o,pal),local(a,o.x,o.y),angle,o.s/a.s,o.fx!=a.fx,o.fy!=a.fy});}for(size_t i=0;i<os.size();++i)if(auto it=motifs.find(i);it!=motifs.end()&&!it->second.empty()){auto const& a=os[i];out.push_back({a.id,a.kind,describe(a,os,g),std::move(it->second)});if(out.size()>=MaxSamples)return out;}}return out;}
inline std::string key(Obj const& o){return std::to_string(o.id)+":"+std::to_string(std::llround(o.x*2))+":"+std::to_string(std::llround(o.y*2))+":"+std::to_string(std::llround(std::remainder(o.r,360.)/2))+":"+std::to_string(o.fx)+std::to_string(o.fy);}
inline Plan generate(std::vector<Sample> const& samples,Level const& target,std::unordered_set<std::string> const& selected={}){Plan plan;plan.samples=samples.size();if(!target.valid)return plan;Grid g;std::unordered_set<std::string> seen;auto const& os=target.objects;std::map<int,std::vector<size_t>> byId;std::map<Kind,std::vector<size_t>> byKind;for(size_t i=0;i<samples.size();++i){byId[samples[i].id].push_back(i);byKind[samples[i].kind].push_back(i);}for(size_t i=0;i<os.size();++i){if(anchor(os[i].kind))g.put(os[i].x,os[i].y,i);if(os[i].kind==Kind::Deco)seen.insert(key(os[i]));}for(auto const& a:os){if(!anchor(a.kind)||(!selected.empty()&&!selected.count(key(a))))continue;++plan.anchors;auto f=describe(a,os,g);size_t best=samples.size();double cost=100;auto scan=[&](std::vector<size_t> const& pool,double penalty){size_t step=std::max<size_t>(1,(pool.size()+255)/256);for(size_t j=0;j<pool.size();j+=step){size_t i=pool[j];double d=distance(f,samples[i].f)+penalty;if(d<cost){cost=d;best=i;}}};if(auto i=byId.find(a.id);i!=byId.end())scan(i->second,0);if(cost>1.2)if(auto i=byKind.find(a.kind);i!=byKind.end())scan(i->second,1.1);if(best==samples.size()||cost>3.0){++plan.skipped;continue;}++plan.matched;plan.confidence+=std::max(0.,1-cost/3.);for(auto const& part:samples[best].parts){auto p=part.p;auto q=world(a,part.offset);if(std::abs(q[0])>1e7||std::abs(q[1])>1e7)continue;double scale=part.scale*a.s;if(scale<.05||scale>20)continue;p[2]=fmt(q[0]);p[3]=fmt(q[1]);p[6]=fmt(std::remainder(a.r+((a.fx!=a.fy)?-part.angle:part.angle),360.));p[32]=fmt(scale);p[4]=(a.fx!=part.fx)?"1":"0";p[5]=(a.fy!=part.fy)?"1":"0";Types t{{int(get(p,1)),Kind::Deco}};auto o=make(std::move(p),t);if(o&&seen.insert(key(*o)).second){plan.objects.push_back(std::move(*o));if(plan.objects.size()>=MaxOutput){plan.capped=true;return plan;}}}}return plan;}
inline std::string output(Plan const& p){std::string s;for(auto const& o:p.objects)s+=encode(o.p)+';';return s;}
} // namespace deco
