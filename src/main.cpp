#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/EffectGameObject.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/UndoObject.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/cocos/support/zip_support/ZipUtils.h>
#include "engine.hpp"
using namespace geode::prelude;
namespace {
using namespace deco;
constexpr auto DBKey="examples-v1";
Kind classify(GameObject* o){
    if(!o)return Kind::Unknown;
    switch(o->m_objectType){
        case GameObjectType::Solid: case GameObjectType::Breakable: return Kind::Block;
        case GameObjectType::Slope:return Kind::Slope;
        case GameObjectType::Hazard:case GameObjectType::AnimatedHazard:return Kind::Hazard;
        case GameObjectType::Modifier:case GameObjectType::EnterEffectObject:case GameObjectType::CollisionObject:case GameObjectType::Special:return Kind::Effect;
        case GameObjectType::Decoration:
            if(typeinfo_cast<EffectGameObject*>(o)||o->m_isStartPos)return Kind::Effect;
            return Kind::Deco;
        default:return Kind::Interactive;
    }
}
Kind prototype(int id){if(id<=0||id>10000)return Kind::Unknown;return classify(GameObject::createWithKey(id));}
void readTypes(CCArray* arr,Types& t){if(!arr)return;for(unsigned i=0;i<arr->count();++i){auto* o=typeinfo_cast<GameObject*>(arr->objectAtIndex(i));if(!o||o->m_objectID<=0)continue;auto k=classify(o);auto [it,newId]=t.emplace(o->m_objectID,k);if(!newId&&it->second!=k)it->second=Kind::Unknown;}}
Capture capture(GJBaseGameLayer* layer,bool editor){Capture c;if(!layer||!layer->m_level)return c;auto* level=layer->m_level;c.source=level->m_levelName;if(c.source.size()>512)c.source.resize(512);if(editor){auto* e=LevelEditorLayer::get();if(!e||e!=layer)return c;c.raw=e->getLevelString();readTypes(e->getAllObjects(),c.types);}else{c.raw=level->m_levelString;if(!c.raw.empty()&&c.raw[0]!='k'&&c.raw.find(';')==std::string::npos)c.raw=ZipUtils::decompressString(c.raw,false,11);readTypes(layer->m_objects,c.types);}if(c.raw.size()>MaxRaw){c.raw.clear();return c;}
    // Entire serialized level is read even if only part is loaded in the play scene.
    // Unknown or unloaded IDs remain archived but are not used unless the factory classifies them.
    size_t pos=0,probes=0;while(pos<c.raw.size()){auto end=c.raw.find(';',pos);if(end==std::string::npos)end=c.raw.size();std::string_view raw(c.raw.data()+pos,end-pos);if(!raw.empty()&&raw[0]!='k'){auto p=parseProps(raw);int id=int(get(p,1));if(id>0&&!c.types.count(id)&&probes<2048){c.types[id]=prototype(id);++probes;}}pos=end+1;}return c;
}
std::unordered_set<std::string> selection(EditorUI* ui,Types const& types){std::unordered_set<std::string> keys;if(!ui)return keys;auto* ar=ui->getSelectedObjects();auto* e=LevelEditorLayer::get();if(!ar||!e)return keys;for(unsigned i=0;i<ar->count();++i)if(auto* o=typeinfo_cast<GameObject*>(ar->objectAtIndex(i))){auto raw=o->getSaveString(e);if(!raw.empty()&&raw.back()==';')raw.pop_back();if(auto obj=make(parseProps(raw),types))keys.insert(key(*obj));}return keys;}
std::string countLine(Stats const& s){return ::fmt::format("Objects: {} | Anchors: {} | Slopes: {}\nDeco: {} | Effects: {} | Unknown: {}\nGroups: {} | Color IDs: {}",s.total,s.anchors,s.slopes,s.decorations,s.effects,s.unknown,s.groups,s.colors);}
std::optional<Database> loadDB(){return unpack(Mod::get()->getSavedValue<std::string>(DBKey,""));}
bool saveDB(Database const& d){auto str=pack(d);if(str.empty())return false;auto* mod=Mod::get();auto old=mod->getSavedValue<std::string>(DBKey,"");mod->setSavedValue<std::string>(DBKey,str);if(mod->saveData().isErr()){mod->setSavedValue<std::string>(DBKey,old);return false;}return true;}
class StudioPopup : public Popup {
    bool m_editor=false;TextInput* m_name=nullptr;CCLabelBMFont* m_status=nullptr;CCLabelBMFont* m_library=nullptr;Capture m_pending;Plan m_plan;uint64_t m_targetHash=0;std::string m_planName;std::vector<std::string> m_names;
    void status(std::string const& s){m_status->setString(s.c_str());m_status->setScale(.48f);auto w=m_status->getContentSize().width*.48f;if(w>320)m_status->setScale(.48f*320/w);}
    std::string name() const {return m_name->getString();}
    void clearPlan(){m_plan={};m_targetHash=0;m_planName.clear();}
    void library(){m_names.clear();auto db=loadDB();if(!db){m_library->setString("Database unreadable - not overwritten");return;}for(auto const& [n,cs]:*db)m_names.push_back(n);auto it=db->find(name());std::string msg=::fmt::format("Templates: {}",m_names.size());if(it!=db->end())msg+=::fmt::format(" | {} examples",it->second.size());m_library->setString(msg.c_str());}
    void button(char const* title,float x,float y,SEL_MenuHandler sel){auto* spr=ButtonSprite::create(title);spr->setScale(.58f);auto* btn=CCMenuItemSpriteExtra::create(spr,this,sel);btn->setPosition({x,y});m_buttonMenu->addChild(btn);}
    bool initStudio(bool editor){if(!Popup::init(350,240))return false;m_editor=editor;setTitle("Deco Studio");m_name=TextInput::create(220,"Template name (Latin)");m_name->setPosition({175,196});m_mainLayer->addChild(m_name);m_name->setString(Mod::get()->getSavedValue<std::string>("last-template","Style1"));m_library=CCLabelBMFont::create("","bigFont.fnt");m_library->setScale(.42f);m_library->setPosition({175,170});m_mainLayer->addChild(m_library);m_status=CCLabelBMFont::create("","bigFont.fnt");m_status->setPosition({175,111});m_mainLayer->addChild(m_status);button("<",30,196,menu_selector(StudioPopup::onPrev));button(">",320,196,menu_selector(StudioPopup::onNext));button("Check",60,54,menu_selector(StudioPopup::onCheck));button("Save",175,54,menu_selector(StudioPopup::onSave));button("Library",290,54,menu_selector(StudioPopup::onLibrary));if(editor){button("Decor",105,20,menu_selector(StudioPopup::onDecor));button("Apply",245,20,menu_selector(StudioPopup::onApply));}library();status(editor?"Check: study selection or level\nDecor: plan additions (selection or whole level)\nApply: insert with undo":"Check: scan original level data\nSave: add example to named template\nUse Decor in your editor");return true;}
    GJBaseGameLayer* current(){return m_editor?static_cast<GJBaseGameLayer*>(LevelEditorLayer::get()):static_cast<GJBaseGameLayer*>(PlayLayer::get());}
    void onCheck(CCObject*){clearPlan();m_pending={};status("Checking...");auto c=capture(current(),m_editor);auto l=parse(c);if(!l.valid||l.objects.empty()){status("Check failed: no readable level data");return;}bool part=false;if(m_editor&&EditorUI::get()){auto* ui=EditorUI::get();auto* ar=ui->getSelectedObjects();if(ar&&ar->count()>0){auto chosen=selection(ui,c.types);if(chosen.empty()){status("Selection cannot be read; deselect or retry");return;}std::string cut=l.header.empty()?"":l.header+";";for(auto const& o:l.objects)if(chosen.count(key(o)))cut+=encode(o.p)+";";c.raw=std::move(cut);c.source+=" [selection]";if(c.source.size()>512)c.source.resize(512);l=parse(c);part=true;}}if(!l.valid||l.objects.empty()){status("No readable selected objects");return;}auto s=stats(l);auto motifs=learn({c}).size();m_pending=std::move(c);status(::fmt::format("{}: {} motifs. Press Save.\n",part?"Selection checked":"Level checked",motifs)+countLine(s));}
    void onSave(CCObject*){if(m_pending.raw.empty()){status("Run Check first");return;}auto n=name();if(!validName(n)){status("Enter a template name (1-64 bytes)");return;}auto db=loadDB();if(!db){status("Database invalid; no data overwritten");return;}auto& cs=(*db)[n];if(std::any_of(cs.begin(),cs.end(),[&](auto const& c){return c.raw==m_pending.raw;})){status("This level is already saved in this template");return;}size_t count=0;for(auto const& [_,v]:*db)count+=v.size();if(count>=512){status("Database example limit reached");return;}cs.push_back(m_pending);if(!saveDB(*db)){status("Save failed: storage limit or write error");return;}Mod::get()->setSavedValue<std::string>("last-template",n);(void)Mod::get()->saveData();library();status(::fmt::format("Saved to {}\n{} example(s) in this template",n,cs.size()));m_pending={};}
    void cycle(int d){library();if(m_names.empty()){status("No saved templates");return;}auto it=std::find(m_names.begin(),m_names.end(),name());int i=it==m_names.end()?(d>0?-1:0):int(it-m_names.begin());i=(i+d+int(m_names.size()))%int(m_names.size());m_name->setString(m_names[i]);clearPlan();library();}
    void onPrev(CCObject*){cycle(-1);}void onNext(CCObject*){cycle(1);}void onLibrary(CCObject*){library();auto db=loadDB();if(!db){status("Database unreadable");return;}std::string msg="Saved templates: ";if(db->empty())msg+="none";size_t shown=0;for(auto const& [n,cs]:*db){if(shown++==5){msg+="\nUse arrows for more";break;}msg+="\n"+n+" ("+std::to_string(cs.size())+")";}status(msg);}
    void onDecor(CCObject*){clearPlan();if(!m_editor||!LevelEditorLayer::get()||!EditorUI::get()){status("Open the editor first");return;}auto db=loadDB();if(!db||!db->count(name())){status("Template not found. Use arrows or Save.");return;}auto c=capture(current(),true);auto target=parse(c);if(!target.valid||target.objects.empty()){status("Target level unavailable");return;}auto selected=selection(EditorUI::get(),c.types);auto* ar=EditorUI::get()->getSelectedObjects();if(ar&&ar->count()>0&&selected.empty()){status("Selection cannot be read; deselect or retry");return;}auto samples=learn(db->at(name()));if(samples.empty()){status("No static decoration motifs found.\nStudy decorated examples with structures.");return;}m_plan=generate(samples,target,selected);m_targetHash=hash(c.raw);m_planName=name();double conf=m_plan.matched?100*m_plan.confidence/m_plan.matched:0;status(::fmt::format("Plan: {} new deco | {} / {} anchors\n{} learned motifs | match score {:.0f}%{}\n{}",m_plan.objects.size(),m_plan.matched,m_plan.anchors,m_plan.samples,conf,m_plan.capped?" | capped":"",m_plan.objects.empty()?"Nothing to apply":"Press Apply to insert; Undo available"));}
    void onApply(CCObject*){if(!m_editor||m_plan.objects.empty()||m_planName!=name()){status("Run Decor first for this template");return;}auto* e=LevelEditorLayer::get();auto* ui=EditorUI::get();if(!e||!ui){status("Editor closed");return;}auto raw=e->getLevelString();if(hash(raw)!=m_targetHash){clearPlan();status("Level changed. Run Decor again.");return;}
        // Validate every unique object ID against the actual game factory, fail closed.
        std::map<int,Kind> checked;for(auto const& o:m_plan.objects){if(!checked.count(o.id))checked[o.id]=prototype(o.id);if(checked[o.id]!=Kind::Deco){clearPlan();status("Unsafe object type in plan. Nothing inserted.");return;}}
        auto* mod=Mod::get();if(raw.size()>MaxRaw){status("Backup exceeds limit. Nothing inserted.");return;}mod->setSavedValue<std::string>("last-level-backup",raw);if(mod->saveData().isErr()){status("Backup failed. Nothing inserted.");return;}
        auto data=output(m_plan);auto expected=m_plan.objects.size();auto* added=e->createObjectsFromString(data,true,false);if(!added||!added->count()){clearPlan();status("Game rejected the plan");return;}Ref<CCArray> keep(added);std::vector<GameObject*> all;bool unsafe=false;for(unsigned i=0;i<added->count();++i){auto* o=typeinfo_cast<GameObject*>(added->objectAtIndex(i));if(!o){unsafe=true;continue;}all.push_back(o);if(classify(o)!=Kind::Deco)unsafe=true;}if(unsafe||all.size()!=expected){for(auto* o:all)e->removeObject(o,true);clearPlan();status("Insertion validation failed; additions removed");return;}
        e->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);ui->deselectAll();ui->selectObjects(added,true);clearPlan();onClose(nullptr);FLAlertLayer::create("Deco Studio",::fmt::format("Inserted {} decoration objects. Undo if needed.",expected),"OK")->show();}
public:
    static StudioPopup* create(bool editor){auto* p=new StudioPopup();if(p->initStudio(editor)){p->autorelease();return p;}delete p;return nullptr;}
};
void openStudio(bool editor){if(auto* p=StudioPopup::create(editor))p->show();}
void addLauncher(CCNode* parent,CCObject* target,SEL_MenuHandler sel,float x,float y){auto* menu=CCMenu::create();menu->setPosition({0,0});menu->setID("decostudio-menu");auto* spr=ButtonSprite::create("AI Deco");spr->setScale(.58f);auto* item=CCMenuItemSpriteExtra::create(spr,target,sel);item->setPosition({x,y});menu->addChild(item);parent->addChild(menu,100);}
} // namespace
class $modify(DecoEditorUI,EditorUI){bool init(LevelEditorLayer* layer){if(!EditorUI::init(layer))return false;auto size=CCDirector::sharedDirector()->getWinSize();addLauncher(this,this,menu_selector(DecoEditorUI::onStudio),size.width-75,size.height-18);return true;}void onStudio(CCObject*){auto* e=LevelEditorLayer::get();if(e&&e->m_playbackMode==PlaybackMode::Not)openStudio(true);else FLAlertLayer::create("Deco Studio","Stop editor playtest first.","OK")->show();}};
class $modify(DecoPauseLayer,PauseLayer){void customSetup(){PauseLayer::customSetup();auto size=CCDirector::sharedDirector()->getWinSize();addLauncher(this,this,menu_selector(DecoPauseLayer::onStudio),size.width-55,size.height-22);}void onStudio(CCObject*){openStudio(false);}};
