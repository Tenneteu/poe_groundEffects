#define NOMINMAX
#include "Plugins/GroundEffects/src/Settings.h"
#include "Plugins/GroundEffects/src/PanelVisibility.h"
#include <cassert>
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
}
