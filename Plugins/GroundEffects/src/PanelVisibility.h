#pragma once
#include <windows.h>
#include <cwchar>

namespace GroundEffects {
inline bool HideForPanels(bool follow) {
    if (!follow) return false;
    wchar_t name[96];
    swprintf_s(name, L"Local\\Tenneteu.AHB.HidePanels.v1.%lu", GetCurrentProcessId());
    // Never retain the handle. The publisher closes its handle to restore visibility.
    HANDLE signal = OpenEventW(SYNCHRONIZE, FALSE, name);
    if (!signal) return false;
    CloseHandle(signal);
    return true;
}
}
