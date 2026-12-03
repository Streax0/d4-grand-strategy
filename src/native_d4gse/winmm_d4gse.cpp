#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

static HMODULE g_original_winmm = nullptr;
static HMODULE g_overlay_dll = nullptr;
static constexpr size_t WINMM_EXPORT_COUNT = 193;
static FARPROC g_procs[WINMM_EXPORT_COUNT] = {};
static const char* g_names[WINMM_EXPORT_COUNT] = {
    nullptr, "mciExecute", "CloseDriver", "DefDriverProc", "DriverCallback", "DrvGetModuleHandle", "GetDriverModuleHandle", "NotifyCallbackData", "OpenDriver", "PlaySound", "PlaySoundA", "PlaySoundW", "SendDriverMessage", "WOW32DriverCallback", "WOW32ResolveMultiMediaHandle", "WOWAppExit", "aux32Message", "auxGetDevCapsA", "auxGetDevCapsW", "auxGetNumDevs", "auxGetVolume", "auxOutMessage", "auxSetVolume", "joy32Message", "joyConfigChanged", "joyGetDevCapsA", "joyGetDevCapsW", "joyGetNumDevs", "joyGetPos", "joyGetPosEx", "joyGetThreshold", "joyReleaseCapture", "joySetCapture", "joySetThreshold", "mci32Message", "mciDriverNotify", "mciDriverYield", "mciFreeCommandResource", "mciGetCreatorTask", "mciGetDeviceIDA", "mciGetDeviceIDFromElementIDA", "mciGetDeviceIDFromElementIDW", "mciGetDeviceIDW", "mciGetDriverData", "mciGetErrorStringA", "mciGetErrorStringW", "mciGetYieldProc", "mciLoadCommandResource", "mciSendCommandA", "mciSendCommandW", "mciSendStringA", "mciSendStringW", "mciSetDriverData", "mciSetYieldProc", "mid32Message", "midiConnect", "midiDisconnect", "midiInAddBuffer", "midiInClose", "midiInGetDevCapsA", "midiInGetDevCapsW", "midiInGetErrorTextA", "midiInGetErrorTextW", "midiInGetID", "midiInGetNumDevs", "midiInMessage", "midiInOpen", "midiInPrepareHeader", "midiInReset", "midiInStart", "midiInStop", "midiInUnprepareHeader", "midiOutCacheDrumPatches", "midiOutCachePatches", "midiOutClose", "midiOutGetDevCapsA", "midiOutGetDevCapsW", "midiOutGetErrorTextA", "midiOutGetErrorTextW", "midiOutGetID", "midiOutGetNumDevs", "midiOutGetVolume", "midiOutLongMsg", "midiOutMessage", "midiOutOpen", "midiOutPrepareHeader", "midiOutReset", "midiOutSetVolume", "midiOutShortMsg", "midiOutUnprepareHeader", "midiStreamClose", "midiStreamOpen", "midiStreamOut", "midiStreamPause", "midiStreamPosition", "midiStreamProperty", "midiStreamRestart", "midiStreamStop", "mixerClose", "mixerGetControlDetailsA", "mixerGetControlDetailsW", "mixerGetDevCapsA", "mixerGetDevCapsW", "mixerGetID", "mixerGetLineControlsA", "mixerGetLineControlsW", "mixerGetLineInfoA", "mixerGetLineInfoW", "mixerGetNumDevs", "mixerMessage", "mixerOpen", "mixerSetControlDetails", "mmDrvInstall", "mmGetCurrentTask", "mmTaskBlock", "mmTaskCreate", "mmTaskSignal", "mmTaskYield", "mmioAdvance", "mmioAscend", "mmioClose", "mmioCreateChunk", "mmioDescend", "mmioFlush", "mmioGetInfo", "mmioInstallIOProcA", "mmioInstallIOProcW", "mmioOpenA", "mmioOpenW", "mmioRead", "mmioRenameA", "mmioRenameW", "mmioSeek", "mmioSendMessage", "mmioSetBuffer", "mmioSetInfo", "mmioStringToFOURCCA", "mmioStringToFOURCCW", "mmioWrite", "mmsystemGetVersion", "mod32Message", "mxd32Message", "sndPlaySoundA", "sndPlaySoundW", "tid32Message", "timeBeginPeriod", "timeEndPeriod", "timeGetDevCaps", "timeGetSystemTime", "timeGetTime", "timeKillEvent", "timeSetEvent", "waveInAddBuffer", "waveInClose", "waveInGetDevCapsA", "waveInGetDevCapsW", "waveInGetErrorTextA", "waveInGetErrorTextW", "waveInGetID", "waveInGetNumDevs", "waveInGetPosition", "waveInMessage", "waveInOpen", "waveInPrepareHeader", "waveInReset", "waveInStart", "waveInStop", "waveInUnprepareHeader", "waveOutBreakLoop", "waveOutClose", "waveOutGetDevCapsA", "waveOutGetDevCapsW", "waveOutGetErrorTextA", "waveOutGetErrorTextW", "waveOutGetID", "waveOutGetNumDevs", "waveOutGetPitch", "waveOutGetPlaybackRate", "waveOutGetPosition", "waveOutGetVolume", "waveOutMessage", "waveOutOpen", "waveOutPause", "waveOutPrepareHeader", "waveOutReset", "waveOutRestart", "waveOutSetPitch", "waveOutSetPlaybackRate", "waveOutSetVolume", "waveOutUnprepareHeader", "waveOutWrite", "wid32Message", "wod32Message"
};

static void load_orig_winmm() {
    if (g_original_winmm) return;
    char sysdir[MAX_PATH] = {};
    if (GetSystemDirectoryA(sysdir, MAX_PATH)) {
        std::string orig = std::string(sysdir) + "\\winmm.dll";
        g_original_winmm = LoadLibraryA(orig.c_str());
        if (g_original_winmm) {
            g_procs[0] = GetProcAddress(g_original_winmm, reinterpret_cast<LPCSTR>(2));
            for (size_t i = 1; i < WINMM_EXPORT_COUNT; ++i) {
                if (g_names[i])
                    g_procs[i] = GetProcAddress(g_original_winmm, g_names[i]);
            }
        }
    }
}

extern "C" FARPROC __stdcall d4gse_resolve_proc(size_t idx) {
    load_orig_winmm();
    return (idx < WINMM_EXPORT_COUNT) ? g_procs[idx] : nullptr;
}

#define FWD(idx, sym) extern "C" __declspec(naked) void __cdecl d4gse_##sym() { \
    __asm { mov eax, dword ptr [g_procs + (idx) * 4] } \
    __asm { test eax, eax } \
    __asm { jnz short ok_##sym } \
    __asm { push ecx } \
    __asm { push edx } \
    __asm { push idx } \
    __asm { call d4gse_resolve_proc } \
    __asm { pop edx } \
    __asm { pop ecx } \
    __asm { test eax, eax } \
    __asm { jz short fail_##sym } \
    __asm { ok_##sym: } \
    __asm { jmp eax } \
    __asm { fail_##sym: } \
    __asm { xor eax, eax } \
    __asm { ret } \
}

FWD(0, ord2)
FWD(1, mciExecute)
FWD(2, CloseDriver)
FWD(3, DefDriverProc)
FWD(4, DriverCallback)
FWD(5, DrvGetModuleHandle)
FWD(6, GetDriverModuleHandle)
FWD(7, NotifyCallbackData)
FWD(8, OpenDriver)
FWD(9, PlaySound)
FWD(10, PlaySoundA)
FWD(11, PlaySoundW)
FWD(12, SendDriverMessage)
FWD(13, WOW32DriverCallback)
FWD(14, WOW32ResolveMultiMediaHandle)
FWD(15, WOWAppExit)
FWD(16, aux32Message)
FWD(17, auxGetDevCapsA)
FWD(18, auxGetDevCapsW)
FWD(19, auxGetNumDevs)
FWD(20, auxGetVolume)
FWD(21, auxOutMessage)
FWD(22, auxSetVolume)
FWD(23, joy32Message)
FWD(24, joyConfigChanged)
FWD(25, joyGetDevCapsA)
FWD(26, joyGetDevCapsW)
FWD(27, joyGetNumDevs)
FWD(28, joyGetPos)
FWD(29, joyGetPosEx)
FWD(30, joyGetThreshold)
FWD(31, joyReleaseCapture)
FWD(32, joySetCapture)
FWD(33, joySetThreshold)
FWD(34, mci32Message)
FWD(35, mciDriverNotify)
FWD(36, mciDriverYield)
FWD(37, mciFreeCommandResource)
FWD(38, mciGetCreatorTask)
FWD(39, mciGetDeviceIDA)
FWD(40, mciGetDeviceIDFromElementIDA)
FWD(41, mciGetDeviceIDFromElementIDW)
FWD(42, mciGetDeviceIDW)
FWD(43, mciGetDriverData)
FWD(44, mciGetErrorStringA)
FWD(45, mciGetErrorStringW)
FWD(46, mciGetYieldProc)
FWD(47, mciLoadCommandResource)
FWD(48, mciSendCommandA)
FWD(49, mciSendCommandW)
FWD(50, mciSendStringA)
FWD(51, mciSendStringW)
FWD(52, mciSetDriverData)
FWD(53, mciSetYieldProc)
FWD(54, mid32Message)
FWD(55, midiConnect)
FWD(56, midiDisconnect)
FWD(57, midiInAddBuffer)
FWD(58, midiInClose)
FWD(59, midiInGetDevCapsA)
FWD(60, midiInGetDevCapsW)
FWD(61, midiInGetErrorTextA)
FWD(62, midiInGetErrorTextW)
FWD(63, midiInGetID)
FWD(64, midiInGetNumDevs)
FWD(65, midiInMessage)
FWD(66, midiInOpen)
FWD(67, midiInPrepareHeader)
FWD(68, midiInReset)
FWD(69, midiInStart)
FWD(70, midiInStop)
FWD(71, midiInUnprepareHeader)
FWD(72, midiOutCacheDrumPatches)
FWD(73, midiOutCachePatches)
FWD(74, midiOutClose)
FWD(75, midiOutGetDevCapsA)
FWD(76, midiOutGetDevCapsW)
FWD(77, midiOutGetErrorTextA)
FWD(78, midiOutGetErrorTextW)
FWD(79, midiOutGetID)
FWD(80, midiOutGetNumDevs)
FWD(81, midiOutGetVolume)
FWD(82, midiOutLongMsg)
FWD(83, midiOutMessage)
FWD(84, midiOutOpen)
FWD(85, midiOutPrepareHeader)
FWD(86, midiOutReset)
FWD(87, midiOutSetVolume)
FWD(88, midiOutShortMsg)
FWD(89, midiOutUnprepareHeader)
FWD(90, midiStreamClose)
FWD(91, midiStreamOpen)
FWD(92, midiStreamOut)
FWD(93, midiStreamPause)
FWD(94, midiStreamPosition)
FWD(95, midiStreamProperty)
FWD(96, midiStreamRestart)
FWD(97, midiStreamStop)
FWD(98, mixerClose)
FWD(99, mixerGetControlDetailsA)
FWD(100, mixerGetControlDetailsW)
FWD(101, mixerGetDevCapsA)
FWD(102, mixerGetDevCapsW)
FWD(103, mixerGetID)
FWD(104, mixerGetLineControlsA)
FWD(105, mixerGetLineControlsW)
FWD(106, mixerGetLineInfoA)
FWD(107, mixerGetLineInfoW)
FWD(108, mixerGetNumDevs)
FWD(109, mixerMessage)
FWD(110, mixerOpen)
FWD(111, mixerSetControlDetails)
FWD(112, mmDrvInstall)
FWD(113, mmGetCurrentTask)
FWD(114, mmTaskBlock)
FWD(115, mmTaskCreate)
FWD(116, mmTaskSignal)
FWD(117, mmTaskYield)
FWD(118, mmioAdvance)
FWD(119, mmioAscend)
FWD(120, mmioClose)
FWD(121, mmioCreateChunk)
FWD(122, mmioDescend)
FWD(123, mmioFlush)
FWD(124, mmioGetInfo)
FWD(125, mmioInstallIOProcA)
FWD(126, mmioInstallIOProcW)
FWD(127, mmioOpenA)
FWD(128, mmioOpenW)
FWD(129, mmioRead)
FWD(130, mmioRenameA)
FWD(131, mmioRenameW)
FWD(132, mmioSeek)
FWD(133, mmioSendMessage)
FWD(134, mmioSetBuffer)
FWD(135, mmioSetInfo)
FWD(136, mmioStringToFOURCCA)
FWD(137, mmioStringToFOURCCW)
FWD(138, mmioWrite)
FWD(139, mmsystemGetVersion)
FWD(140, mod32Message)
FWD(141, mxd32Message)
FWD(142, sndPlaySoundA)
FWD(143, sndPlaySoundW)
FWD(144, tid32Message)
FWD(145, timeBeginPeriod)
FWD(146, timeEndPeriod)
FWD(147, timeGetDevCaps)
FWD(148, timeGetSystemTime)
FWD(149, timeGetTime)
FWD(150, timeKillEvent)
FWD(151, timeSetEvent)
FWD(152, waveInAddBuffer)
FWD(153, waveInClose)
FWD(154, waveInGetDevCapsA)
FWD(155, waveInGetDevCapsW)
FWD(156, waveInGetErrorTextA)
FWD(157, waveInGetErrorTextW)
FWD(158, waveInGetID)
FWD(159, waveInGetNumDevs)
FWD(160, waveInGetPosition)
FWD(161, waveInMessage)
FWD(162, waveInOpen)
FWD(163, waveInPrepareHeader)
FWD(164, waveInReset)
FWD(165, waveInStart)
FWD(166, waveInStop)
FWD(167, waveInUnprepareHeader)
FWD(168, waveOutBreakLoop)
FWD(169, waveOutClose)
FWD(170, waveOutGetDevCapsA)
FWD(171, waveOutGetDevCapsW)
FWD(172, waveOutGetErrorTextA)
FWD(173, waveOutGetErrorTextW)
FWD(174, waveOutGetID)
FWD(175, waveOutGetNumDevs)
FWD(176, waveOutGetPitch)
FWD(177, waveOutGetPlaybackRate)
FWD(178, waveOutGetPosition)
FWD(179, waveOutGetVolume)
FWD(180, waveOutMessage)
FWD(181, waveOutOpen)
FWD(182, waveOutPause)
FWD(183, waveOutPrepareHeader)
FWD(184, waveOutReset)
FWD(185, waveOutRestart)
FWD(186, waveOutSetPitch)
FWD(187, waveOutSetPlaybackRate)
FWD(188, waveOutSetVolume)
FWD(189, waveOutUnprepareHeader)
FWD(190, waveOutWrite)
FWD(191, wid32Message)
FWD(192, wod32Message)

static DWORD WINAPI load_overlay_worker(LPVOID instance_ptr) {
    HMODULE self = reinterpret_cast<HMODULE>(instance_ptr);
    char path[MAX_PATH] = {};
    if (GetModuleFileNameA(self, path, MAX_PATH)) {
        std::string full(path);
        size_t pos = full.find_last_of("\\/");
        if (pos != std::string::npos) {
            std::string overlay = full.substr(0, pos + 1) + "d4gse_native_overlay.dll";
            g_overlay_dll = LoadLibraryA(overlay.c_str());
        }
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        load_orig_winmm();
        HANDLE thread = CreateThread(nullptr, 0, load_overlay_worker, instance, 0, nullptr);
        if (thread)
            CloseHandle(thread);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_overlay_dll)
            FreeLibrary(g_overlay_dll);
        if (g_original_winmm)
            FreeLibrary(g_original_winmm);
    }
    return TRUE;
}
