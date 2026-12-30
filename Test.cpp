#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Plugins/GroundEffects/src/Settings.h"
#include "Plugins/GroundEffects/src/PanelVisibility.h"
#include "Plugins/GroundEffects/src/FreezeRecorder.h"
#include "Plugins/GroundEffects/src/Scanner.h"
#include "Plugins/GroundEffects/src/AtomicFile.h"
#include <cassert>
#include <filesystem>
#include <string>
using namespace GroundEffects;

// A small stand-in for the program: a player and two entities, one of them a ground effect.
namespace mock {
const char* buff="";
uint32_t scan=0; int useless=0;
void fill(uint32_t id,EntityInfoAbi* e,ComponentAddressesAbi* c) {
    *e={}; *c={};
    e->id=id; e->address=0x1000*id; e->is_valid=1;
    e->world_x=id==1?0.0f:id==2?120.0f:9000.0f;
    e->entity_type=id==1?PSDK_ENTITY_TYPE_PLAYER:PSDK_ENTITY_TYPE_RENDERABLE;
    e->path_addr=reinterpret_cast<uintptr_t>(id==2?L"Metadata/Effects/ground_effects/VisibleServerGroundEffect":L"Metadata/Other");
    e->player_name_addr=reinterpret_cast<uintptr_t>(L"SecretName");
    if(id==1) c->buffs=1;
}
HostAbi host() {
    HostAbi h{};
    h.size_bytes=sizeof(h);
    h.memory.read_string=[](uintptr_t a,char* b,size_t n)->size_t { auto s=reinterpret_cast<const char*>(a); size_t k=strlen(s)+1; if(k<=n) memcpy(b,s,k); return k; };
    h.memory.read_wstring=[](uintptr_t a,wchar_t* b,size_t n)->size_t { auto s=reinterpret_cast<const wchar_t*>(a); size_t k=wcslen(s)+1; if(k<=n) memcpy(b,s,k*2); return k; };
    h.entities.get_player=[](EntityInfoAbi* e,ComponentAddressesAbi* c) { fill(1,e,c); };
    h.entities.find_by_id=[](uint32_t id,EntityInfoAbi* e,ComponentAddressesAbi* c)->int32_t { fill(id,e,c); return 1; };
    h.entities.enumerate=[](auto cb,void* u) { for(uint32_t i=1;i<=3;i++) { EntityInfoAbi e; ComponentAddressesAbi c; fill(i,&e,&c); if(!cb(&e,&c,u)) break; } };
    h.components.enumerate_buffs=[](uintptr_t,auto cb,void* u) { if(!*buff) return; BuffAbi b{}; b.time_left=1; b.source_entity_id=3; b.name_addr=reinterpret_cast<uintptr_t>(buff); cb(&b,u); };
    h.read_ground_effect=[](uintptr_t a,GroundEffectAbi* g)->int32_t { if(a!=0x2000) return 0; *g={}; g->valid=1; g->radius=190; g->type_id_addr=reinterpret_cast<uintptr_t>(L"TestBubble"); return 1; };
    h.overlay.set_include_sleeping_entities=[](void*,int32_t on) { useless=on; };
    h.set_entity_scan_flags=[](void*,uint32_t f) { scan=f; };
    return h;
}
}

// A bubble is marked with the default settings (hostile only, fast path filter), other objects are not.
void testBubble() {
    HostAbi h=mock::host();
    h.game.get_snapshot=[](SnapshotAbi* s) { *s={}; s->is_attached=1; s->game_state=PSDK_GAME_STATE_IN_GAME; };
    h.entities.enumerate=[](auto cb,void* u) {
        const wchar_t* paths[]={L"Metadata/Monsters/EssenceModDaemons/EssenceModSpeed1/SpeedEssenceTimeTrap",
                                L"Metadata/Monsters/EssenceModDaemons/EssenceModFire1/FireEssenceModSolarOrb"};
        for(uint32_t i=0;i<2;i++) { EntityInfoAbi e; ComponentAddressesAbi c; mock::fill(2+i,&e,&c); e.world_x=50; e.path_addr=reinterpret_cast<uintptr_t>(paths[i]); cb(&e,&c,u); }
    };
    h.read_ground_effect=[](uintptr_t,GroundEffectAbi*)->int32_t { return 0; };
    PluginSDK::Context c;
    c.Game.Init(&h.game,&h); c.Components.Init(&h.components,&h);
    Settings s=DefaultSettings();
    Scanner scan;
    scan.Tick(c,s,Scanner::Clock::now());
    assert(scan.Markers().size()==1);
    const Marker& m=scan.Markers()[0];
    assert(m.entityId==2 && m.radius>112 && m.typeId=="SpeedEssenceTimeTrap" && s.rules[static_cast<size_t>(m.rule)].label==kFreezeBubbleLabel);
}

// The map's area of effect makes the bubbles wider, not the ground effects, whose radius is the game's.
void testSizes(const std::filesystem::path& dir) {
    HostAbi h=mock::host();
    h.game.get_snapshot=[](SnapshotAbi* s) { *s={}; s->is_attached=1; s->game_state=PSDK_GAME_STATE_IN_GAME; };
    h.entities.enumerate=[](auto cb,void* u) {
        for(uint32_t i=2;i<4;i++) { EntityInfoAbi e; ComponentAddressesAbi c; mock::fill(i,&e,&c); e.world_x=300;
            if(i==3) e.path_addr=reinterpret_cast<uintptr_t>(L"Metadata/X/SpeedEssenceTimeTrap"); cb(&e,&c,u); }
    };
    h.enumerate_area_mods_ex=[](PsdkAreaModExVisitorFn cb,void* u) { AreaModAbi m{}; m.value=44; m.text=""; m.stat_id="map_monsters_area_of_effect_+%"; cb(&m,u); };
    PluginSDK::Context c;
    c.Game.Init(&h.game,&h); c.Components.Init(&h.components,&h); c.Memory.Init(&h.memory,&h);
    Settings s=DefaultSettings();
    s.onlyHostile=false;
    s.rules.push_back({true,"","TestBubble"});
    Scanner scan;
    scan.SetSizeLog(dir/"dumps"/"sizes.log");
    scan.Tick(c,s,Scanner::Clock::now());
    assert(scan.MonsterAreaPercent()==44 && scan.Markers().size()==2);
    for(const Marker& m:scan.Markers()) {
        const float expected=m.entityId==2?190.0f:115.0f*1.2f;
        assert(std::fabs(m.radius-expected)<0.01f && std::fabs(m.edgeDistance-(300-expected))<0.01f);
    }
    for(Rule& r:s.rules) r.size=200;                                    // the rule's size comes on top
    scan.RequestRescan(); scan.Tick(c,s,Scanner::Clock::now());
    for(const Marker& m:scan.Markers()) assert(std::fabs(m.edgeDistance-(300-2*m.radius))<0.01f);
    std::string text;
    assert(AtomicFile::ReadAll(dir/"dumps"/"sizes.log",text));
    assert(text.find("type=TestBubble | radius=190.000")==0 && text.find("map_monsters_area_of_effect_+%:44")!=std::string::npos);
    assert(std::count(text.begin(),text.end(),'\n')==1);                // once per kind and size
}

void testRecorder(const std::filesystem::path& dir) {
    assert(IsFreezeDebuff("Sanctum_frozen") && IsFreezeDebuff("frozen") && IsFreezeDebuff("time_stop_debuff"));
    assert(!IsFreezeDebuff("was_just_frozen") && !IsFreezeDebuff("have_been_frozen_recently") && !IsFreezeDebuff("chilled"));
    HostAbi h=mock::host();
    PluginSDK::Context c;
    c.Entities.Init(&h.entities,&h); c.Components.Init(&h.components,&h); c.Overlay.Init(&h.overlay,&h,&h);
    using namespace std::chrono_literals;
    FreezeRecorder r;
    auto t=FreezeRecorder::Clock::now();
    auto run=[&](std::chrono::milliseconds span,bool on=true) { for(auto end=t+span;t<end;t+=10ms) r.Tick(c,on,dir/"dumps",t); };
    std::vector<PluginSDK::Entity> seen;
    c.Entities.Enumerate([&](const PluginSDK::Entity& e) { seen.push_back(e); return true; });
    r.Observe(c,seen,0,0,t);
    run(1s); assert(!r.Written() && !mock::scan);                       // not frozen: nothing
    mock::buff="Sanctum_frozen";
    run(500ms); assert(!r.Written() && mock::scan && mock::useless);    // still looking, with the wider lists
    run(5s); assert(r.Written()==1 && !mock::scan && !mock::useless);   // one file for one freeze
    std::string text;
    assert(AtomicFile::ReadAll(dir/"dumps"/r.LastFile(),text));
    auto j=nlohmann::json::parse(text);
    assert(j["debuff"]=="Sanctum_frozen" && j["source"]["id"]==3 && j["lists"].size()==4);
    assert(j["lists"][0]["entities"].size()==1 && j["lists"][3]["entities"][0]["ground"]["type"]=="TestBubble");   // the far one is left out
    assert(j["before"].size()==2 && j["before"].dump().find("TestBubble")!=std::string::npos);
    assert(text.find("SecretName")==std::string::npos);
    mock::buff=""; run(100ms); mock::buff="Sanctum_frozen"; run(100ms);
    r.Stop(c); assert(r.Written()==2 && !mock::scan);                   // leaving the map keeps what there is
    mock::buff=""; run(4s); mock::buff="frozen"; run(4s,false); assert(r.Written()==2 && !mock::scan);   // switched off
}
int main() {
    Settings s=DefaultSettings(), loaded;
    assert(s.followHealthBars && s.recordFreezes && !HideForPanels(true));
    s.followHealthBars=s.recordFreezes=false;
    assert(ParseJson(ToJson(s),loaded) && !loaded.followHealthBars && !loaded.recordFreezes);
    wchar_t name[96];
    swprintf_s(name,L"Local\\Tenneteu.AHB.HidePanels.v1.%lu",GetCurrentProcessId());
    for(int i=0;i<10;i++) {
        HANDLE h=CreateEventW(nullptr,TRUE,TRUE,name);
        assert(h && HideForPanels(true) && !HideForPanels(false));
        CloseHandle(h);
        assert(!HideForPanels(true));
    }

    // Settings of an older version get the rule for the freeze bubbles once, and a deleted one stays deleted.
    assert(ParseJson(R"({"version":1,"rules":[{"label":"Mine","match":"X"}]})",loaded) && loaded.rules.size()==2 && loaded.rules[1].match=="TimeTrap");
    loaded.rules.pop_back();
    Settings again;
    assert(ParseJson(ToJson(loaded),again) && again.rules.size()==1);
    assert(ParseJson(R"({"version":1,"rules":[{"label":"Mine","match":"SpeedEssenceTimeTrap"}]})",again) && again.rules.size()==1);

    // A rule's size is kept, is 100% where an older file has none, and stays in its range.
    s.rules[0].size=150;
    assert(ParseJson(ToJson(s),again) && again.rules[0].size==150 && again.rules[1].size==100);
    assert(ParseJson(R"({"rules":[{"match":"X"},{"match":"Y","size":9999}]})",again) && again.rules[0].size==100 && again.rules[1].size==Limits::kSizeMax);

    // Settings survive a save and a load, and an existing file is replaced.
    const auto dir=std::filesystem::temp_directory_path()/(L"poe_groundEffects_test_"+std::to_wstring(GetCurrentProcessId()));
    assert(Load(dir,loaded)==LoadSource::Defaults && loaded.followHealthBars);
    s.maxMarkers=33;
    s.rules[0].label="My rule";
    unsigned long error=0;
    assert(Save(dir,ToJson(DefaultSettings()),&error) && Save(dir,ToJson(s),&error) && error==0);
    assert(Load(dir,loaded)==LoadSource::Json && ToJson(loaded)==ToJson(s));

    // A file held open by another program is reported and stays as it was.
    const auto file=ConfigDir(dir)/L"GroundEffects.json";
    HANDLE held=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(held!=INVALID_HANDLE_VALUE);
    assert(!Save(dir,ToJson(DefaultSettings()),&error) && error!=0);
    CloseHandle(held);
    assert(Load(dir,loaded)==LoadSource::Json && ToJson(loaded)==ToJson(s));
    testRecorder(dir);
    testBubble();
    testSizes(dir);
    std::filesystem::remove_all(dir);
}
