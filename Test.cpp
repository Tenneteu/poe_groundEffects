#define NOMINMAX
#include "Plugins/GroundEffects/src/Settings.h"
#include "Plugins/GroundEffects/src/PanelVisibility.h"
#include <cassert>
#include <filesystem>
#include <string>
using namespace GroundEffects;
int main() {
    Settings s=DefaultSettings(), loaded;
    assert(s.followHealthBars && !HideForPanels(true));
    s.followHealthBars=false;
    assert(ParseJson(ToJson(s),loaded) && !loaded.followHealthBars);
    wchar_t name[96];
    swprintf_s(name,L"Local\\Tenneteu.AHB.HidePanels.v1.%lu",GetCurrentProcessId());
    for(int i=0;i<10;i++) {
        HANDLE h=CreateEventW(nullptr,TRUE,TRUE,name);
        assert(h && HideForPanels(true) && !HideForPanels(false));
        CloseHandle(h);
        assert(!HideForPanels(true));
    }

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
    std::filesystem::remove_all(dir);
}
