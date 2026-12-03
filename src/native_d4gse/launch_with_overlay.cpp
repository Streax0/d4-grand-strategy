#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

static std::wstring executable_directory() {
    wchar_t module[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, module, MAX_PATH);
    std::wstring path(module);
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

static std::wstring find_python() {
    wchar_t path[MAX_PATH] = {};
    if (SearchPathW(nullptr, L"pythonw.exe", nullptr, MAX_PATH, path, nullptr) > 0)
        return path;
    if (SearchPathW(nullptr, L"python.exe", nullptr, MAX_PATH, path, nullptr) > 0)
        return path;

    const wchar_t* common[] = {
        L"%LOCALAPPDATA%\\Programs\\Python\\Python313\\pythonw.exe",
        L"%LOCALAPPDATA%\\Programs\\Python\\Python312\\pythonw.exe",
        L"%LOCALAPPDATA%\\Programs\\Python\\Python311\\pythonw.exe",
    };
    for (const wchar_t* candidate : common) {
        wchar_t expanded[MAX_PATH] = {};
        ExpandEnvironmentStringsW(candidate, expanded, MAX_PATH);
        if (GetFileAttributesW(expanded) != INVALID_FILE_ATTRIBUTES)
            return expanded;
    }
    return {};
}

static std::wstring configured_mod_directory(const std::wstring& game_dir) {
    const std::wstring config = game_dir + L"\\d4gse_paths.ini";
    wchar_t value[MAX_PATH] = {};
    GetPrivateProfileStringW(L"D4GSE", L"ModDir", L"", value, MAX_PATH, config.c_str());
    return value;
}

static std::wstring make_session_id() {
    return std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(GetTickCount64());
}

static bool wait_for_native_companion_ready(DWORD timeout_ms) {
    wchar_t temp[MAX_PATH] = {};
    wchar_t session[128] = {};
    if (!GetTempPathW(MAX_PATH, temp) ||
        !GetEnvironmentVariableW(L"D4GSE_SESSION_ID", session, static_cast<DWORD>(sizeof(session) / sizeof(session[0]))))
        return false;
    const std::wstring state_file = std::wstring(temp) + L"D4GSE\\" + session + L"\\native-ui-state.txt";
    const DWORD interval = 100;
    for (DWORD elapsed = 0; elapsed < timeout_ms; elapsed += interval) {
        if (GetFileAttributesW(state_file.c_str()) != INVALID_FILE_ATTRIBUTES)
            return true;
        Sleep(interval);
    }
    return GetFileAttributesW(state_file.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static bool start_native_companion(const std::wstring& mod_dir, PROCESS_INFORMATION* launched_process) {
    const std::wstring python = find_python();
    if (python.empty() || GetFileAttributesW(mod_dir.c_str()) == INVALID_FILE_ATTRIBUTES)
        return false;

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    std::wstring command = L"\"" + python + L"\" -m src.companion.dashboard.app";
    const DWORD flags = CREATE_NO_WINDOW;
    const BOOL launched = CreateProcessW(
        python.c_str(), &command[0], nullptr, nullptr, FALSE, flags,
        nullptr, mod_dir.c_str(), &startup, &process);
    if (!launched)
        return false;
    if (launched_process) {
        *launched_process = process;
    } else {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    return true;
}

static bool inject_overlay(DWORD process_id, const std::wstring& dll_path) {
    HANDLE process = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
        PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, process_id);
    if (!process)
        return false;

    const SIZE_T bytes = (dll_path.size() + 1) * sizeof(wchar_t);
    LPVOID remote_path = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote_path) {
        CloseHandle(process);
        return false;
    }

    SIZE_T written = 0;
    const BOOL copied = WriteProcessMemory(process, remote_path, dll_path.c_str(), bytes, &written);
    HANDLE thread = nullptr;
    if (copied) {
        HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
        FARPROC load_library = kernel ? GetProcAddress(kernel, "LoadLibraryW") : nullptr;
        if (load_library) {
            thread = CreateRemoteThread(process, nullptr, 0,
                reinterpret_cast<LPTHREAD_START_ROUTINE>(load_library), remote_path, 0, nullptr);
        }
    }

    bool loaded = false;
    if (thread) {
        WaitForSingleObject(thread, 10000);
        DWORD exit_code = 0;
        loaded = GetExitCodeThread(thread, &exit_code) && exit_code != 0;
        CloseHandle(thread);
    }
    VirtualFreeEx(process, remote_path, 0, MEM_RELEASE);
    CloseHandle(process);
    return loaded;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    const std::wstring game_dir = executable_directory();
    const std::wstring original_game = game_dir + L"\\Democracy4.vanilla.exe";
    const std::wstring overlay = game_dir + L"\\d4gse_native_overlay.dll";
    std::wstring mod_dir = configured_mod_directory(game_dir);
    if (mod_dir.empty())
        mod_dir = game_dir;

    if (GetFileAttributesW(original_game.c_str()) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(nullptr,
            L"Nie znaleziono oryginalnego pliku Democracy4.vanilla.exe. Uruchom naprawę plików gry w instalatorze Steam.",
            L"Democracy 4: Parliament Overhaul", MB_OK | MB_ICONERROR);
        return 1;
    }

    SetEnvironmentVariableW(L"D4GSE_GAME_DIR", game_dir.c_str());
    const std::wstring session_id = make_session_id();
    SetEnvironmentVariableW(L"D4GSE_SESSION_ID", session_id.c_str());
    PROCESS_INFORMATION companion = {};
    const bool companion_started = start_native_companion(mod_dir, &companion);
    if (!companion_started || !wait_for_native_companion_ready(15000)) {
        if (companion_started && companion.hProcess) {
            TerminateProcess(companion.hProcess, 1);
            WaitForSingleObject(companion.hProcess, 3000);
            CloseHandle(companion.hThread);
            CloseHandle(companion.hProcess);
        }
        MessageBoxW(nullptr,
            L"Nie udało się uruchomić natywnego systemu Parlamentu. Sprawdź instalację Pythona i pliki moda, a potem uruchom grę ponownie skrótem D4GSE.",
            L"Democracy 4: Parliament Overhaul", MB_OK | MB_ICONERROR);
        return 1;
    }

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION game = {};
    std::wstring command = L"\"" + original_game + L"\"";
    if (!CreateProcessW(original_game.c_str(), &command[0], nullptr, nullptr, FALSE,
            0, nullptr, game_dir.c_str(), &startup, &game)) {
        if (companion.hProcess) {
            TerminateProcess(companion.hProcess, 0);
            CloseHandle(companion.hThread);
            CloseHandle(companion.hProcess);
        }
        MessageBoxW(nullptr,
            L"Nie udało się uruchomić oryginalnej gry Democracy 4.",
            L"Democracy 4: Parliament Overhaul", MB_OK | MB_ICONERROR);
        return 1;
    }

    WaitForInputIdle(game.hProcess, 15000);
    if (GetFileAttributesW(overlay.c_str()) != INVALID_FILE_ATTRIBUTES &&
        !inject_overlay(game.dwProcessId, overlay)) {
        MessageBoxW(nullptr,
            L"Gra działa, ale nie udało się podłączyć przycisku Parlamentu. Sprawdź, czy wersja gry jest zgodna z modem.",
            L"Democracy 4: Parliament Overhaul", MB_OK | MB_ICONWARNING);
    }

    WaitForSingleObject(game.hProcess, INFINITE);
    if (companion.hProcess) {
        TerminateProcess(companion.hProcess, 0);
        WaitForSingleObject(companion.hProcess, 3000);
        CloseHandle(companion.hThread);
        CloseHandle(companion.hProcess);
    }
    CloseHandle(game.hThread);
    CloseHandle(game.hProcess);
    return 0;
}
