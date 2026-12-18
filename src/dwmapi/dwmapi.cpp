// dwmapi.dll Dynamic Proxy — loads real System32\dwmapi.dll by full path
// so Steam builds that statically import dwmapi.dll (e.g. DwmSetWindowAttribute
// in steamui.dll >= 1797451042) never trigger a self-forwarding loader loop.

#include <windows.h>
#include <cstring>
#include <cwchar>

constexpr size_t kExportCount = 103;
extern "C" void* g_dwmProcs[kExportCount] = {};

namespace {

HMODULE g_hRealDwmapi = nullptr;

HRESULT WINAPI DwmapiUnavailableStub()
{
    return E_NOTIMPL;
}

void InitStubs()
{
    for (size_t i = 0; i < kExportCount; ++i)
        g_dwmProcs[i] = reinterpret_cast<void*>(&DwmapiUnavailableStub);
}

void LoadRealDwmapi(HMODULE hSelf)
{
    if (g_hRealDwmapi) return;
    InitStubs();

    wchar_t sysDir[MAX_PATH] = {};
    const UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
    if (len == 0 || len >= MAX_PATH - 16) return;

    wchar_t realPath[MAX_PATH] = {};
    wcscpy_s(realPath, sysDir);
    wcscat_s(realPath, L"\\dwmapi.dll");

    HMODULE hReal = LoadLibraryW(realPath);
    if (!hReal || hReal == hSelf) return;
    g_hRealDwmapi = hReal;

    if (FARPROC p = GetProcAddress(hReal, "DllCanUnloadNow")) g_dwmProcs[0] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DllGetClassObject")) g_dwmProcs[1] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmAttachMilContent")) g_dwmProcs[2] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmDefWindowProc")) g_dwmProcs[3] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmDetachMilContent")) g_dwmProcs[4] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmEnableBlurBehindWindow")) g_dwmProcs[5] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmEnableComposition")) g_dwmProcs[6] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmEnableMMCSS")) g_dwmProcs[7] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmExtendFrameIntoClientArea")) g_dwmProcs[8] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmFlush")) g_dwmProcs[9] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmGetColorizationColor")) g_dwmProcs[10] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmGetCompositionTimingInfo")) g_dwmProcs[11] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmGetGraphicsStreamClient")) g_dwmProcs[12] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmGetGraphicsStreamTransformHint")) g_dwmProcs[13] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmGetTransportAttributes")) g_dwmProcs[14] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmGetUnmetTabRequirements")) g_dwmProcs[15] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmGetWindowAttribute")) g_dwmProcs[16] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmInvalidateIconicBitmaps")) g_dwmProcs[17] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmIsCompositionEnabled")) g_dwmProcs[18] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmModifyPreviousDxFrameDuration")) g_dwmProcs[19] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmQueryThumbnailSourceSize")) g_dwmProcs[20] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmRegisterThumbnail")) g_dwmProcs[21] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmRenderGesture")) g_dwmProcs[22] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmSetDxFrameDuration")) g_dwmProcs[23] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmSetIconicLivePreviewBitmap")) g_dwmProcs[24] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmSetIconicThumbnail")) g_dwmProcs[25] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmSetPresentParameters")) g_dwmProcs[26] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmSetWindowAttribute")) g_dwmProcs[27] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmShowContact")) g_dwmProcs[28] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmTetherContact")) g_dwmProcs[29] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmTetherTextContact")) g_dwmProcs[30] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmTransitionOwnedWindow")) g_dwmProcs[31] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmUnregisterThumbnail")) g_dwmProcs[32] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmUpdateThumbnailProperties")) g_dwmProcs[33] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpAllocateSecurityDescriptor")) g_dwmProcs[34] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpDxGetWindowSharedSurface")) g_dwmProcs[35] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpDxUpdateWindowSharedSurface")) g_dwmProcs[36] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpDxgiIsThreadDesktopComposited")) g_dwmProcs[37] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpEnableDDASupport")) g_dwmProcs[38] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpFreeSecurityDescriptor")) g_dwmProcs[39] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpGetColorizationParameters")) g_dwmProcs[40] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpRenderFlick")) g_dwmProcs[41] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpSetColorizationParameters")) g_dwmProcs[42] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, "DwmpUpdateProxyWindowForCapture")) g_dwmProcs[43] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(103))) g_dwmProcs[44] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(104))) g_dwmProcs[45] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(105))) g_dwmProcs[46] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(106))) g_dwmProcs[47] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(107))) g_dwmProcs[48] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(108))) g_dwmProcs[49] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(109))) g_dwmProcs[50] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(110))) g_dwmProcs[51] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(112))) g_dwmProcs[52] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(113))) g_dwmProcs[53] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(114))) g_dwmProcs[54] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(124))) g_dwmProcs[55] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(132))) g_dwmProcs[56] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(138))) g_dwmProcs[57] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(139))) g_dwmProcs[58] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(140))) g_dwmProcs[59] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(141))) g_dwmProcs[60] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(142))) g_dwmProcs[61] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(144))) g_dwmProcs[62] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(145))) g_dwmProcs[63] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(146))) g_dwmProcs[64] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(147))) g_dwmProcs[65] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(148))) g_dwmProcs[66] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(150))) g_dwmProcs[67] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(151))) g_dwmProcs[68] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(152))) g_dwmProcs[69] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(153))) g_dwmProcs[70] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(154))) g_dwmProcs[71] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(155))) g_dwmProcs[72] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(157))) g_dwmProcs[73] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(158))) g_dwmProcs[74] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(159))) g_dwmProcs[75] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(160))) g_dwmProcs[76] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(161))) g_dwmProcs[77] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(162))) g_dwmProcs[78] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(163))) g_dwmProcs[79] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(164))) g_dwmProcs[80] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(165))) g_dwmProcs[81] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(166))) g_dwmProcs[82] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(167))) g_dwmProcs[83] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(168))) g_dwmProcs[84] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(169))) g_dwmProcs[85] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(170))) g_dwmProcs[86] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(171))) g_dwmProcs[87] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(172))) g_dwmProcs[88] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(173))) g_dwmProcs[89] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(174))) g_dwmProcs[90] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(175))) g_dwmProcs[91] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(176))) g_dwmProcs[92] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(177))) g_dwmProcs[93] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(178))) g_dwmProcs[94] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(179))) g_dwmProcs[95] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(180))) g_dwmProcs[96] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(181))) g_dwmProcs[97] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(182))) g_dwmProcs[98] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(184))) g_dwmProcs[99] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(185))) g_dwmProcs[100] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(186))) g_dwmProcs[101] = reinterpret_cast<void*>(p);
    if (FARPROC p = GetProcAddress(hReal, MAKEINTRESOURCEA(187))) g_dwmProcs[102] = reinterpret_cast<void*>(p);
}

// Only inject when the host process is steam.exe (case-insensitive).
// LoadLibraryA guarantees OpenSteamTool.dll's DllMain runs at most once per
// process, so multiple hijack DLLs can safely call this.
BOOL OpenSteamToolLoad()
{
    char exePath[MAX_PATH];
    if (GetModuleFileNameA(NULL, exePath, MAX_PATH))
    {
        const char* exeName = strrchr(exePath, '\\');
        exeName = exeName ? exeName + 1 : exePath;
        if (_stricmp(exeName, "steam.exe") != 0)
            return TRUE;
    }
    return LoadLibraryA("OpenSteamTool.dll") != NULL;
}

} // namespace


BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, PVOID /*pvReserved*/)
{
    if (dwReason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);
        LoadRealDwmapi(hModule);
        if (!OpenSteamToolLoad())
            return FALSE;
    }
    return TRUE;
}
