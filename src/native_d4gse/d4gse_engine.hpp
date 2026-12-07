#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace d4gse::engine {

// S4: pierscieniowy log ostatnich delt neuronow zastosowanych przez most
// (najnowsze na przodzie, cap 8). Globalny, bo GameBridge jest stanowy const.
inline std::vector<std::string>& recent_neuron_deltas() {
    static std::vector<std::string> log;
    return log;
}

// Verified RVAs from Democracy4.exe (v1.67 x86, ImageBase = 0x00400000, ASLR enabled)
constexpr uint32_t RVA_GAME_MODE_STATE       = 0x34E6AC; // int32_t: 1 = active campaign, 2 = main menu
constexpr uint32_t RVA_TOP_STRIP_PTR         = 0x3E6428; // GUI_TopStrip*
constexpr uint32_t RVA_CTRL_PANEL_PTR        = 0x3D4DA4; // GUI_ControlPanel*
constexpr uint32_t RVA_POLICY_DETAILS_PTR    = 0x3D5D08; // GUI_PolicyDetails* (+0x168 SIM_Policy*, +0x1A4 old_targ)
constexpr uint32_t RVA_POLICY_MGR            = 0x3100A4; // SIM_PolicyManager (+0x04 std::list<SIM_Policy*> head)
constexpr uint32_t RVA_POLICY_VTABLE         = 0x2BD928; // SIM_Policy::vftable
constexpr uint32_t RVA_POL_CAP               = 0x310188; // SIM_PoliticalCapital (+0x120 float pc, +0x138 int max_pc)
constexpr uint32_t RVA_POL_CAP_FLOAT         = 0x3102A8; // direct global of SIM_PoliticalCapital.pc
constexpr uint32_t RVA_PARTY_VEC_BEGIN       = 0x31D588; // std::vector<SIM_Party*> begin
constexpr uint32_t RVA_PARTY_VEC_END         = 0x31D58C; // std::vector<SIM_Party*> end
constexpr uint32_t RVA_VOTER_VEC_BEGIN       = 0x3102E0; // std::vector<SIM_Voter*> begin
constexpr uint32_t RVA_VOTER_VEC_END         = 0x3102E4; // std::vector<SIM_Voter*> end
constexpr uint32_t RVA_GAME                  = 0x30FFDC; // SIM_Game (+0x20 int turn, +0x24 uint8_t election_due)
constexpr uint32_t RVA_ELECTION_MGR          = 0x31D480; // SIM_ElectionManager (+0x00 int turns_since_election, +0x08 uint8_t coalition)
constexpr uint32_t RVA_MISSION_MGR           = 0x31D81C; // SIM_MissionManager (+0x10 SIM_Mission*, where +0xAC is MSVC string name)
constexpr uint32_t RVA_FINANCE_MGR           = 0x310340; // SIM_Finance singleton
constexpr uint32_t RVA_ELECTION_RESULTS      = 0x3100E0; // SIM_ElectionResults (+0x18 player_votes, +0x1C opp_votes, +0x30 total_votes, +0x4C outcome, +0x58 coalition_loss, +0x64 coalition_partner)
constexpr uint32_t RVA_NEURON_VEC_BEGIN      = 0x3F80E0; // std::vector<SIM_Neuron*> begin
constexpr uint32_t RVA_NEURON_VEC_END        = 0x3F80E4; // std::vector<SIM_Neuron*> end

// PARTIE 4+ (E2): SIM_PartyManager — globalna instancja to sam wektor partii
// (begin/end/capacity) + pola progow/opportunizmu za nim (dekompilat
// SIM_RandomNeuron.cpp FUN_00618050/FUN_00619650, SIM_LoadGame.cpp thresh_*).
constexpr uint32_t RVA_PARTY_MGR_FIELD_BASE  = 0x31D588; // = RVA_PARTY_VEC_BEGIN; pola partii liczona od tej bazy
constexpr uint32_t PARTYMGR_THRESH_LOW       = 0x01C;    // float thresh_low (DAT_0071d5a4)
constexpr uint32_t PARTYMGR_THRESH_HIGH      = 0x020;    // float thresh_high (DAT_0071d5a8)
constexpr uint32_t PARTYMGR_THRESH_OPP       = 0x024;    // float licznik oportunizmu (DAT_0071d5ac)
constexpr uint32_t PARTYMGR_THRESH_LOWER     = 0x028;    // float THIRD_PARTY_LOWER_THRESHOLD
constexpr uint32_t PARTYMGR_THRESH_HIGHER    = 0x02C;    // float THIRD_PARTY_HIGHER_THRESHOLD
constexpr uint32_t PARTYMGR_OPP_CENTER       = 0x030;    // float 0.5 (srodek formuly celu)
constexpr uint32_t PARTYMGR_OPP_LIMIT        = 0x034;    // float PARTY_OPPORTUNISM_LIMIT
constexpr uint32_t PARTYMGR_OPP_PER_TURN     = 0x038;    // float PARTY_OPPORTUNISM_PER_TURN

// Verified Function RVAs
constexpr uint32_t RVA_APPLY_CHANGES         = 0x19F090; // void __cdecl FUN_0059f090(void) (GUI_NewPolicyDetails::Implement)
constexpr uint32_t RVA_POLICY_DETAILS_COMMIT = 0x088700; // void __cdecl FUN_00488700(void) (GUI_PolicyDetails::CommitChanges)
constexpr uint32_t RVA_POLICY_ACTIVATE       = 0x21D610; // void __fastcall FUN_0061d610(SIM_Policy*)
constexpr uint32_t RVA_POLICY_SET_ACTIVE     = 0x21C930; // void __thiscall FUN_0061c930(SIM_Policy*, uint8_t active_flag) -> 1 = free cancel
constexpr uint32_t RVA_POLICY_SET_TARG       = 0x21F280; // void __thiscall FUN_0061f280(SIM_Policy*, float targ)
constexpr uint32_t RVA_POLICY_COMMIT_IMP     = 0x21CB30; // void __thiscall FUN_0061cb30(SIM_Policy*, float imp)
constexpr uint32_t RVA_POLICY_ADVANCE_IMP    = 0x21F420; // void __fastcall FUN_0061f420(SIM_Policy*)
constexpr uint32_t RVA_POLICY_MGR_NEXT_TURN  = 0x222230; // void __fastcall FUN_00622230(SIM_PolicyManager*)
constexpr uint32_t RVA_SIM_ADVANCE_TURN      = 0x1F4EF0; // void __fastcall FUN_005f4ef0(SIM_Game*)
constexpr uint32_t RVA_FINANCE_RECALC        = 0x1F0220; // void __thiscall FUN_005f0220(SIM_Finance*)
constexpr uint32_t RVA_POLICY_DETAILS_CANCEL = 0x087E00; // void __fastcall FUN_00487e00(GUI_PolicyDetails*)
constexpr uint32_t RVA_TOP_STRIP_REFRESH     = 0x0BC580; // void __thiscall FUN_004bc580(GUI_TopStrip*)
constexpr uint32_t RVA_TOP_STRIP_LAYOUT      = 0x0BC5A0; // void __fastcall FUN_004bc5a0(GUI_TopStrip*)
constexpr uint32_t RVA_ELECTION_TERM_TURNS   = 0x1EA710; // int __cdecl FUN_005ea710(void)
constexpr uint32_t RVA_ELECTION_SCREEN_FINISH= 0x0FFEF0; // void __fastcall FUN_004ffef0(GUI_ResultsProgress*)
constexpr uint32_t RVA_ELECTION_FINALISE     = 0x1EB010; // void __fastcall FUN_005eb010(SIM_ElectionResults*)
constexpr uint32_t RVA_VOTER_CALC_VOTE_CHANCE= 0x246840; // void __fastcall FUN_00646840(SIM_Voter*)
constexpr uint32_t RVA_VOTER_CAST_VOTE       = 0x246C20; // void __fastcall FUN_00646c20(SIM_Voter*)
constexpr uint32_t RVA_D4_ASSERT            = 0x413640; // void __cdecl D4_Assert(char, uint32_t, uint32_t, char*, char)
// PARTIE 4+ (E2): funkcje gry uzywane przez spawner partii (dekompilat
// SIM_RandomNeuron.cpp:968 SIM_Party::SIM_Party, function_map.csv:7167-7168).
constexpr uint32_t RVA_PARTY_MGR_NEXT_TURN   = 0x219620; // void __thiscall FUN_00619620(SIM_PartyManager*)
constexpr uint32_t RVA_SIM_PARTY_CTOR        = 0x217030; // void __thiscall SIM_Party::SIM_Party(SIM_Party*) (0xD4 bajty)
constexpr uint32_t RVA_OPERATOR_NEW          = 0x25B6B6; // void* __cdecl operator_new(size_t) (MSVCR120)
constexpr uint32_t RVA_OPERATOR_DELETE       = 0x25B6BC; // void __cdecl operator_delete(void*)
// PARTIE 4+ (E3): patch klikalnego kadlubka asercji "partyindex < 3" w
// GUI_VotingIntentions::FUN_004c2420 (dekompilat GUI_VotingIntentions.cpp:608).
constexpr uint32_t RVA_VI_ASSERT_PATCH       = 0x0C257D; // 52 bajty: call D4_Assert + zapis do rekordu grafu
// Verified Struct Offsets
namespace off {
constexpr uint32_t POLICY_VAL            = 0x01C; // float
constexpr uint32_t POLICY_NAME           = 0x020; // MSVC 2012 std::string (24 bytes)
constexpr uint32_t POLICY_ACTIVE         = 0x050; // uint8_t
constexpr uint32_t POLICY_HISTORY_0      = 0x06C; // float
constexpr uint32_t POLICY_ACTIVEHIST_0   = 0x0F0; // uint8_t[33]
constexpr uint32_t POLICY_IMP            = 0x394; // float [0..1]
constexpr uint32_t POLICY_CAN_BE_CANCELLED = 0x400; // uint8_t (GUI_PolicyDetails.cpp:0x26d)
constexpr uint32_t POLICY_IMPL_TURNS     = 0x404; // int32_t implementation turns
constexpr uint32_t POLICY_NEURON_PTR     = 0x408; // SIM_Neuron*
constexpr uint32_t NEURON_TARG           = 0x05C; // float

constexpr uint32_t PARTY_ELECTION_VOTES  = 0x004; // int32_t live election vote tally
constexpr uint32_t PARTY_GUINAME         = 0x028; // MSVC std::string
constexpr uint32_t PARTY_STATUS          = 0x04C; // int32_t (0=Gov, 1=Coalition, 2=Opp)
constexpr uint32_t PARTY_MEMBERS         = 0x050; // int32_t memberslastturn
constexpr uint32_t PARTY_TYPE            = 0x058; // int32_t
constexpr uint32_t PARTY_COLOR_R         = 0x0B0; // int32_t
constexpr uint32_t PARTY_COLOR_G         = 0x0B4; // int32_t
constexpr uint32_t PARTY_COLOR_B         = 0x0B8; // int32_t
constexpr uint32_t PARTY_COLOR_BLOCK     = 0x0B0; // 9 x int32_t (0xB0..0xD0, blok kolorow/serii)
constexpr uint32_t PARTY_OBJECT_SIZE     = 0x0D4; // sizeof(SIM_Party) (operator_new(0xd4) w FUN_00618e40)

constexpr uint32_t VOTER_VOTE_CHANCE     = 0x140; // float [0..1]
constexpr uint32_t VOTER_INCOME          = 0x148; // float
constexpr uint32_t VOTER_SOCIAL          = 0x14C; // float
constexpr uint32_t VOTER_LIBERAL         = 0x150; // float
constexpr uint32_t VOTER_HAPPINESS       = 0x160; // float [0..1]
constexpr uint32_t VOTER_LOYALTY         = 0x16C; // float
constexpr uint32_t VOTER_PARTY_PTR       = 0x184; // SIM_Party*

constexpr uint32_t POLCAP_POINTS         = 0x120; // float
constexpr uint32_t POLCAP_MAX            = 0x138; // int32_t

constexpr uint32_t TOPSTRIP_CTRL_PANEL   = 0x16C; // GUI_ControlPanel*
constexpr uint32_t TOPSTRIP_TIMELINE     = 0x170; // GUI_TimeLine*
constexpr uint32_t TOPSTRIP_LEFT_BAR     = 0x174; // left info panel*
constexpr uint32_t UI_RECT_LEFT          = 0x01C; // int32_t
constexpr uint32_t UI_RECT_TOP           = 0x020; // int32_t
constexpr uint32_t UI_RECT_RIGHT         = 0x024; // int32_t
constexpr uint32_t UI_RECT_BOTTOM        = 0x028; // int32_t

constexpr uint32_t PDETAILS_POLICY_PTR   = 0x168; // SIM_Policy*
constexpr uint32_t PDETAILS_OLD_TARG     = 0x1A4; // float
constexpr uint32_t PDETAILS_DIRTY        = 0x1B4; // uint8_t
constexpr uint32_t PDETAILS_NEWLY_IMPL   = 0x1BC; // uint8_t
} // namespace off

inline bool safe_read_bytes(uintptr_t addr, void* out, size_t size) {
    if (addr < 0x10000 || !out || size == 0)
        return false;
    __try {
        std::memcpy(out, reinterpret_cast<const void*>(addr), size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

template <typename T>
inline bool safe_read(uintptr_t addr, T& out) {
    return safe_read_bytes(addr, &out, sizeof(T));
}

template <typename T>
inline bool safe_write(uintptr_t addr, const T& val) {
    if (addr < 0x10000)
        return false;
    __try {
        *reinterpret_cast<T*>(addr) = val;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// PARTIE 4+ (E2): odpowiednik safe_read_bytes dla zapisow (SEH-guarded).
inline bool safe_write_bytes(uintptr_t addr, const void* src, size_t size) {
    if (addr < 0x10000 || !src || size == 0)
        return false;
    __try {
        std::memcpy(reinterpret_cast<void*>(addr), src, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline std::string read_msvc_string(uintptr_t str_addr) {
    uint32_t size = 0;
    uint32_t cap = 0;
    if (!safe_read(str_addr + 0x10, size) || !safe_read(str_addr + 0x14, cap))
        return {};
    if (size == 0 || size > 512 || cap < size)
        return {};
    uintptr_t buf_addr = str_addr;
    if (cap >= 16) {
        if (!safe_read(str_addr, buf_addr) || buf_addr < 0x10000)
            return {};
    }
    std::string result(size, '\0');
    if (!safe_read_bytes(buf_addr, result.data(), size))
        return {};
    while (!result.empty() && result.back() == '\0')
        result.pop_back();
    return result;
}

// PARTIE 4+ (E2): zapis nazwy partii do MSVC 2012 std::string w trybie SSO
// (bufor inline, capacity=0xF). Nazwy >15 znakow sa odrucane — SSO wymusza
// limit, bo dluzsze wymagalyby alokacji sterta gry przy assign.
inline bool write_msvc_string_sso(uintptr_t str_addr, const std::string& text) {
    if (str_addr < 0x10000) return false;
    if (text.size() > 15) return false; // wolamy sie tylko z obcieta nazwa
    uint8_t buf[16] = {};
    std::memcpy(buf, text.c_str(), text.size());
    if (!safe_write<uint8_t>(str_addr + 0x14, 0x0F)) return false;
    if (!safe_write<uint32_t>(str_addr + 0x10, static_cast<uint32_t>(text.size()))) return false;
    return safe_write_bytes(str_addr, buf, 16);
}

// PARTIE 4+ (E3): mala latka kodu w sekcji .text z weryfikacja oryginalnych
// bajtow. Dwie fazy jak w InlineHook: najpierw ogon, potem pierwszy bajt
// (atomowy zapis 1 bajtu), zeby zaden watek nie wykonal podartej instrukcji.
inline bool patch_code_bytes(uintptr_t target, const uint8_t* expected, size_t len,
                             const uint8_t* replacement) {
    if (target < 0x10000 || !expected || !replacement || len == 0 || len > 64)
        return false;
    uint8_t probe[64] = {};
    if (!safe_read_bytes(target, probe, len)) return false;
    if (std::memcmp(probe, expected, len) != 0) return false;
    DWORD old_prot = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(target), len, PAGE_EXECUTE_READWRITE, &old_prot))
        return false;
    if (len > 1)
        std::memcpy(reinterpret_cast<void*>(target + 1), replacement + 1, len - 1);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target + 1), len - 1);
    volatile uint8_t* first = reinterpret_cast<volatile uint8_t*>(target);
    *first = replacement[0];
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target), len);
    VirtualProtect(reinterpret_cast<void*>(target), len, old_prot, &old_prot);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target), len);
    return true;
}

class InlineHook {
public:
    InlineHook() = default;
    ~InlineHook() { remove(); }

    bool install(uintptr_t target_addr, void* detour_addr, size_t copy_len, const uint8_t* expected_prefix = nullptr, size_t prefix_len = 0) {
        if (installed_ || target_addr < 0x10000 || !detour_addr || copy_len < 5 || copy_len > 24)
            return false;
        if (expected_prefix && prefix_len > 0) {
            uint8_t probe[24] = {};
            if (!safe_read_bytes(target_addr, probe, std::min(prefix_len, sizeof(probe))))
                return false;
            if (std::memcmp(probe, expected_prefix, std::min(prefix_len, sizeof(probe))) != 0)
                return false;
        }

        copy_len_ = copy_len;
        target_ = target_addr;
        std::memcpy(original_, reinterpret_cast<const void*>(target_), copy_len_);

        // Allocate RWX trampoline page: [stolen bytes][JMP target + copy_len]
        uint8_t* tramp = reinterpret_cast<uint8_t*>(
            VirtualAlloc(nullptr, copy_len_ + 5, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!tramp)
            return false;
        std::memcpy(tramp, original_, copy_len_);
        tramp[copy_len_] = 0xE9;
        const int32_t back_rel = static_cast<int32_t>((target_ + copy_len_) - (reinterpret_cast<uintptr_t>(tramp) + copy_len_ + 5));
        std::memcpy(tramp + copy_len_ + 1, &back_rel, 4);
        trampoline_ = tramp;

        DWORD old_prot = 0;
        if (!VirtualProtect(reinterpret_cast<void*>(target_), copy_len_, PAGE_EXECUTE_READWRITE, &old_prot)) {
            VirtualFree(tramp, 0, MEM_RELEASE);
            trampoline_ = nullptr;
            return false;
        }
        uint8_t patch[24];
        std::memset(patch, 0x90, copy_len_);
        patch[0] = 0xE9;
        const int32_t jmp_rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(detour_addr) - (target_ + 5));
        std::memcpy(patch + 1, &jmp_rel, 4);
        // Two-phase hot patch: write the tail bytes first (while the original byte 0
        // still heads the original instruction, so no thread executes them as a new
        // instruction start), then flip byte 0 atomically. Any concurrent thread sees
        // either the full original instruction or the full JMP - never a torn mix.
        if (copy_len_ > 1)
            std::memcpy(reinterpret_cast<void*>(target_ + 1), patch + 1, copy_len_ - 1);
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target_ + 1), copy_len_ - 1);
        volatile uint8_t* first_byte = reinterpret_cast<volatile uint8_t*>(target_);
        *first_byte = patch[0]; // x86 guarantees atomicity for an aligned 1-byte store
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target_), copy_len_);
        DWORD ignored = 0;
        VirtualProtect(reinterpret_cast<void*>(target_), copy_len_, old_prot, &ignored);
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target_), copy_len_);
        installed_ = true;
        return true;
    }

    void remove() {
        if (!installed_)
            return;
        // Single memcpy un-patch: a thread entering the target mid-restore would see a
        // torn instruction. Only safe when no thread can be inside the hooked functions
        // (process/dll teardown); the trampoline is intentionally never freed (see below).
        DWORD old_prot = 0;
        if (VirtualProtect(reinterpret_cast<void*>(target_), copy_len_, PAGE_EXECUTE_READWRITE, &old_prot)) {
            std::memcpy(reinterpret_cast<void*>(target_), original_, copy_len_);
            DWORD ignored = 0;
            VirtualProtect(reinterpret_cast<void*>(target_), copy_len_, old_prot, &ignored);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target_), copy_len_);
        }
        if (trampoline_) {
            // Intentionally leak: another thread may still be executing inside the
            // trampoline's stolen bytes, so freeing it here is a use-after-free.
            // The page is reclaimed at process exit.
            trampoline_ = nullptr;
        }
        installed_ = false;
    }

    void* trampoline() const { return trampoline_; }
    bool is_installed() const { return installed_; }

private:
    uintptr_t target_ = 0;
    size_t copy_len_ = 0;
    uint8_t original_[24] = {};
    void* trampoline_ = nullptr;
    bool installed_ = false;
};

struct LivePolicy {
    uintptr_t ptr = 0;
    std::string name;
    uint8_t active = 0;
    float val = 0.0f;
    float targ = 0.0f;
    float imp = 0.0f;
    int32_t impl_turns = 1;
};

struct LiveParty {
    uintptr_t ptr = 0;
    std::string guiname;
    int32_t status = 2; // 0=lead, 1=coalition, 2=opp
    int32_t members = 0;
    int32_t election_votes = 0;
    int32_t type = 0;
    int32_t r = 128, g = 128, b = 128;
    float avg_social = 0.0f;
    float avg_liberal = 0.0f;
    float avg_income = 0.0f;
    int voter_sample = 0;
    // Share of non-voting / undecided SIM_Voters matching this ideological profile
    int non_voter_sample = 0;
    float non_voter_share = 0.0f;
};

struct ElectionOutcomeInfo {
    int32_t outcome = 0; // 1=Reelected, 2=Coalition, 3=VotedOut
    int32_t player_votes = 0;
    int32_t opp_votes = 0;
    int32_t total_votes = 0;
    uint8_t coalition_loss = 0;
    uintptr_t coalition_partner_ptr = 0;
};

struct TopBarRects {
    bool valid = false;
    int top_left = 0, top_top = 0, top_right = 0, top_bottom = 0;
    int left_bar_right = 0;
    int ctrl_left = 0;
    int btn_x0 = 0, btn_y0 = 0, btn_x1 = 0, btn_y1 = 0;
};

class GameBridge {
public:
    uintptr_t exe_base = 0;
    DWORD main_thread_id = 0;

    void init() {
        exe_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    }

    void bind_main_thread() {
        if (main_thread_id == 0)
            main_thread_id = GetCurrentThreadId();
    }

    bool is_main_thread() const {
        return main_thread_id != 0 && GetCurrentThreadId() == main_thread_id;
    }

    bool is_in_campaign() const {
        if (!exe_base) return false;
        int32_t mode = 0;
        if (!safe_read(exe_base + RVA_GAME_MODE_STATE, mode) || mode != 1)
            return false;
        uintptr_t top_strip = 0;
        if (!safe_read(exe_base + RVA_TOP_STRIP_PTR, top_strip) || top_strip < 0x10000)
            return false;
        return true;
    }

    int get_turn() const {
        int32_t turn = 0;
        if (exe_base)
            safe_read(exe_base + RVA_GAME + 0x20, turn);
        return turn;
    }

    int get_turns_since_election() const {
        int32_t t = 0;
        if (exe_base)
            safe_read(exe_base + RVA_ELECTION_MGR, t);
        return t;
    }

    std::string get_mission_name() const {
        if (!exe_base) return {};
        uintptr_t mission = 0;
        if (!safe_read(exe_base + RVA_MISSION_MGR + 0x10, mission) || mission < 0x10000)
            return {};
        return read_msvc_string(mission + 0xAC);
    }

    float get_pc() const {
        float pc = 0.0f;
        if (exe_base)
            safe_read(exe_base + RVA_POL_CAP + off::POLCAP_POINTS, pc);
        return pc;
    }

    int get_max_pc() const {
        int32_t mx = 50;
        if (exe_base)
            safe_read(exe_base + RVA_POL_CAP + off::POLCAP_MAX, mx);
        return std::max(10, mx);
    }

    bool set_pc(float new_pc) {
        if (!exe_base) return false;
        float mx = static_cast<float>(get_max_pc());
        float clamped = std::max(0.0f, std::min(mx, new_pc));
        bool ok = safe_write(exe_base + RVA_POL_CAP + off::POLCAP_POINTS, clamped);
        if (ok && is_main_thread())
            refresh_top_strip();
        return ok;
    }

    bool spend_pc(float delta) {
        return set_pc(get_pc() - delta);
    }

    bool apply_pc_delta(float delta) {
        // U3: single atomic write path for PC adjustments
        return set_pc(get_pc() + delta);
    }

    void refresh_top_strip() {
        if (!exe_base || !is_main_thread()) return;
        uintptr_t top_strip = 0;
        if (safe_read(exe_base + RVA_TOP_STRIP_PTR, top_strip) && top_strip >= 0x10000) {
            using RefreshFn = void(__fastcall*)(uintptr_t, void*);
            auto fn = reinterpret_cast<RefreshFn>(exe_base + RVA_TOP_STRIP_REFRESH);
            __try { fn(top_strip, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) {}
        }
    }

    void recalc_finance() const {
        if (!exe_base || !is_main_thread()) return;
        using FinFn = void(__fastcall*)(uintptr_t, void*);
        auto fn = reinterpret_cast<FinFn>(exe_base + RVA_FINANCE_RECALC);
        __try { fn(exe_base + RVA_FINANCE_MGR, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }

    bool is_valid_policy_ptr(uintptr_t pol_ptr) const {
        if (!exe_base || pol_ptr < 0x10000) return false;
        uint32_t vtbl = 0;
        if (!safe_read(pol_ptr, vtbl) || vtbl != static_cast<uint32_t>(exe_base + RVA_POLICY_VTABLE))
            return false;
        uintptr_t head = 0;
        if (!safe_read(exe_base + RVA_POLICY_MGR + 0x04, head) || head < 0x10000)
            return false;
        uintptr_t node = 0;
        if (!safe_read(head, node) || node < 0x10000)
            return false;
        for (int guard = 0; guard < 1024 && node != head && node >= 0x10000; ++guard) {
            uintptr_t p = 0;
            if (safe_read(node + 0x08, p) && p == pol_ptr)
                return true;
            uintptr_t nxt = 0;
            if (!safe_read(node, nxt) || nxt == node) break;
            node = nxt;
        }
        return false;
    }

    bool read_policy(uintptr_t pol_ptr, LivePolicy& out) const {
        if (!exe_base || pol_ptr < 0x10000) return false;
        uint32_t vtbl = 0;
        if (!safe_read(pol_ptr, vtbl) || vtbl != static_cast<uint32_t>(exe_base + RVA_POLICY_VTABLE))
            return false;
        out.ptr = pol_ptr;
        out.name = read_msvc_string(pol_ptr + off::POLICY_NAME);
        if (out.name.empty())
            return false;
        safe_read(pol_ptr + off::POLICY_ACTIVE, out.active);
        safe_read(pol_ptr + off::POLICY_VAL, out.val);
        safe_read(pol_ptr + off::POLICY_IMP, out.imp);
        safe_read(pol_ptr + off::POLICY_IMPL_TURNS, out.impl_turns);
        uintptr_t neuron = 0;
        if (safe_read(pol_ptr + off::POLICY_NEURON_PTR, neuron) && neuron >= 0x10000)
            safe_read(neuron + off::NEURON_TARG, out.targ);
        else
            out.targ = out.val;
        return true;
    }

    std::vector<LivePolicy> read_all_policies() const {
        std::vector<LivePolicy> list;
        if (!exe_base) return list;
        uintptr_t head = 0;
        if (!safe_read(exe_base + RVA_POLICY_MGR + 0x04, head) || head < 0x10000)
            return list;
        uintptr_t node = 0;
        if (!safe_read(head, node) || node < 0x10000)
            return list;
        for (int guard = 0; guard < 1024 && node != head && node >= 0x10000; ++guard) {
            uintptr_t pol_ptr = 0;
            if (safe_read(node + 0x08, pol_ptr)) {
                LivePolicy lp;
                if (read_policy(pol_ptr, lp))
                    list.push_back(std::move(lp));
            }
            uintptr_t next_node = 0;
            if (!safe_read(node, next_node) || next_node == node)
                break;
            node = next_node;
        }
        return list;
    }

    bool write_policy_impl_turns(uintptr_t pol_ptr, int32_t turns) const {
        if (pol_ptr < 0x10000) return false;
        return safe_write(pol_ptr + off::POLICY_IMPL_TURNS, turns);
    }

    bool can_policy_be_cancelled(uintptr_t pol_ptr) const {
        if (pol_ptr < 0x10000) return false;
        uint8_t flag = 0;
        if (!safe_read(pol_ptr + off::POLICY_CAN_BE_CANCELLED, flag))
            return false;
        return flag != 0;
    }

    bool write_policy_imp(uintptr_t pol_ptr, float imp) const {
        if (pol_ptr < 0x10000) return false;
        return safe_write(pol_ptr + off::POLICY_IMP, imp);
    }

    bool write_policy_val(uintptr_t pol_ptr, float val) const {
        if (pol_ptr < 0x10000) return false;
        return safe_write(pol_ptr + off::POLICY_VAL, val);
    }

    bool write_policy_targ(uintptr_t pol_ptr, float targ) const {
        if (pol_ptr < 0x10000) return false;
        uintptr_t neuron = 0;
        if (!safe_read(pol_ptr + off::POLICY_NEURON_PTR, neuron) || neuron < 0x10000)
            return false;
        return safe_write(neuron + off::NEURON_TARG, targ);
    }

    std::vector<LiveParty> read_parties_and_voters() const {
        std::vector<LiveParty> out;
        if (!exe_base) return out;
        uintptr_t vec_beg = 0, vec_end = 0;
        if (!safe_read(exe_base + RVA_PARTY_VEC_BEGIN, vec_beg) ||
            !safe_read(exe_base + RVA_PARTY_VEC_END, vec_end) ||
            vec_beg < 0x10000 || vec_end < vec_beg)
            return out;
        size_t count = (vec_end - vec_beg) / 4;
        if (count > 32) count = 32;
        for (size_t i = 0; i < count; ++i) {
            uintptr_t p = 0;
            if (!safe_read(vec_beg + i * 4, p) || p < 0x10000)
                continue;
            LiveParty lp;
            lp.ptr = p;
            lp.guiname = read_msvc_string(p + off::PARTY_GUINAME);
            if (lp.guiname.empty())
                continue;
            safe_read(p + off::PARTY_STATUS, lp.status);
            safe_read(p + off::PARTY_MEMBERS, lp.members);
            safe_read(p + off::PARTY_ELECTION_VOTES, lp.election_votes);
            safe_read(p + off::PARTY_TYPE, lp.type);
            safe_read(p + off::PARTY_COLOR_R, lp.r);
            safe_read(p + off::PARTY_COLOR_G, lp.g);
            safe_read(p + off::PARTY_COLOR_B, lp.b);
            out.push_back(std::move(lp));
        }

        // Accumulate live voter ideological samples grouped by party_ptr, plus non-voters (party_ptr < 0x10000)
        uintptr_t v_beg = 0, v_end = 0;
        if (safe_read(exe_base + RVA_VOTER_VEC_BEGIN, v_beg) &&
            safe_read(exe_base + RVA_VOTER_VEC_END, v_end) &&
            v_beg >= 0x10000 && v_end >= v_beg) {
            size_t v_count = std::min<size_t>(4096, (v_end - v_beg) / 4);
            int total_non_voters = 0;
            // 4 ideological buckets for non-voters: [0]=Green/Lib, [1]=National/Cons, [2]=Market/Lib, [3]=Social/Left
            int nv_buckets[4] = {0, 0, 0, 0};
            for (size_t i = 0; i < v_count; ++i) {
                uintptr_t vp = 0;
                if (!safe_read(v_beg + i * 4, vp) || vp < 0x10000)
                    continue;
                uintptr_t party_ptr = 0;
                safe_read(vp + off::VOTER_PARTY_PTR, party_ptr);
                float inc = 0.5f, soc = 0.5f, lib = 0.5f;
                safe_read(vp + off::VOTER_INCOME, inc);
                safe_read(vp + off::VOTER_SOCIAL, soc);
                safe_read(vp + off::VOTER_LIBERAL, lib);
                float finc = inc * 2.0f - 1.0f;
                float fsoc = soc * 2.0f - 1.0f;
                float flib = lib * 2.0f - 1.0f;
                if (party_ptr < 0x10000) {
                    total_non_voters++;
                    if (fsoc <= 0.0f && flib >= 0.0f) nv_buckets[0]++;
                    else if (fsoc > 0.0f && flib < 0.0f) nv_buckets[1]++;
                    else if (finc >= 0.0f && flib >= 0.0f) nv_buckets[2]++;
                    else nv_buckets[3]++;
                    continue;
                }
                for (auto& lp : out) {
                    if (lp.ptr == party_ptr) {
                        lp.avg_income += finc;
                        lp.avg_social += fsoc;
                        lp.avg_liberal += flib;
                        lp.voter_sample++;
                        break;
                    }
                }
            }
            const float nv_total_ratio = (v_count > 0) ? (static_cast<float>(total_non_voters) / static_cast<float>(v_count)) : 0.0f;
            for (size_t idx = 0; idx < out.size(); ++idx) {
                auto& lp = out[idx];
                if (lp.voter_sample > 0) {
                    lp.avg_income /= static_cast<float>(lp.voter_sample);
                    lp.avg_social /= static_cast<float>(lp.voter_sample);
                    lp.avg_liberal /= static_cast<float>(lp.voter_sample);
                }
                if (idx == 0) {
                    lp.non_voter_sample = total_non_voters;
                    lp.non_voter_share = nv_total_ratio;
                } else if (idx <= 4) {
                    lp.non_voter_sample = nv_buckets[idx - 1];
                    lp.non_voter_share = (total_non_voters > 0)
                        ? (static_cast<float>(nv_buckets[idx - 1]) / static_cast<float>(total_non_voters))
                        : 0.25f;
                }
            }
        }
        return out;
    }

    TopBarRects get_top_bar_rects(int viewport_w, int viewport_h) const {
        TopBarRects res;
        if (!is_in_campaign())
            return res;
        uintptr_t top_strip = 0;
        if (!safe_read(exe_base + RVA_TOP_STRIP_PTR, top_strip) || top_strip < 0x10000)
            return res;
        uintptr_t left_bar = 0, ctrl_panel = 0;
        if (!safe_read(top_strip + off::TOPSTRIP_LEFT_BAR, left_bar) || left_bar < 0x10000)
            return res;
        if (!safe_read(top_strip + off::TOPSTRIP_CTRL_PANEL, ctrl_panel) || ctrl_panel < 0x10000)
            return res;

        safe_read(top_strip + off::UI_RECT_LEFT, res.top_left);
        safe_read(top_strip + off::UI_RECT_TOP, res.top_top);
        safe_read(top_strip + off::UI_RECT_RIGHT, res.top_right);
        safe_read(top_strip + off::UI_RECT_BOTTOM, res.top_bottom);
        safe_read(left_bar + off::UI_RECT_RIGHT, res.left_bar_right);
        safe_read(ctrl_panel + off::UI_RECT_LEFT, res.ctrl_left);

        if (res.top_right <= 0 || res.top_bottom <= res.top_top || res.ctrl_left <= res.left_bar_right)
            return res;

        float sx = viewport_w > 0 ? static_cast<float>(viewport_w) / static_cast<float>(res.top_right) : 1.0f;
        int raw_avail = res.ctrl_left - res.left_bar_right;
        int raw_top_h = res.top_bottom - res.top_top;
        int btn_w_raw = std::clamp(static_cast<int>(raw_top_h * 2.25f), 88, std::max(88, raw_avail - 64));
        if (raw_avail < 120)
            btn_w_raw = std::max(72, raw_avail / 2);

        int ctrl_x = static_cast<int>(res.ctrl_left * sx);
        int btn_w = static_cast<int>(btn_w_raw * sx);
        int top_y0 = static_cast<int>(res.top_top * sx);
        int top_h = static_cast<int>(raw_top_h * sx);
        res.btn_x1 = ctrl_x - std::max(3, static_cast<int>(4.0f * sx));
        res.btn_x0 = res.btn_x1 - btn_w;
        res.btn_y0 = top_y0 + std::max(2, static_cast<int>(3.0f * sx));
        res.btn_y1 = top_y0 + top_h - std::max(2, static_cast<int>(3.0f * sx));
        res.valid = (res.btn_x1 > res.btn_x0 + 40 && res.btn_y1 > res.btn_y0 + 16);
        return res;
    }

    void trigger_snap_election() const {
        if (!exe_base) return;
        using TermFn = int(__cdecl*)();
        auto fn = reinterpret_cast<TermFn>(exe_base + RVA_ELECTION_TERM_TURNS);
        int term_turns = 16;
        __try { term_turns = fn(); } __except (EXCEPTION_EXECUTE_HANDLER) { term_turns = 16; }
        if (term_turns < 4) term_turns = 16;
        safe_write(exe_base + RVA_ELECTION_MGR, static_cast<int32_t>(term_turns));
        uint8_t due = 1;
        safe_write(exe_base + RVA_GAME + 0x24, due);
    }

    ElectionOutcomeInfo read_election_outcome() const {
        ElectionOutcomeInfo info;
        if (!exe_base) return info;
        const uintptr_t base = exe_base + RVA_ELECTION_RESULTS;
        safe_read(base + 0x18, info.player_votes);
        safe_read(base + 0x1C, info.opp_votes);
        safe_read(base + 0x30, info.total_votes);
        safe_read(base + 0x4C, info.outcome);
        safe_read(base + 0x58, info.coalition_loss);
        safe_read(base + 0x64, info.coalition_partner_ptr);
        return info;
    }

    bool override_election_continue(int32_t outcome_code, uintptr_t partner_ptr) const {
        if (!exe_base)
            return false;
        const uintptr_t base = exe_base + RVA_ELECTION_RESULTS;
        uint8_t loss_flag = 0;
        bool ok = safe_write(base + 0x4C, outcome_code);
        ok &= safe_write(base + 0x58, loss_flag);
        ok &= safe_write(base + 0x64, partner_ptr);
        // Nie fabrykujemy glosow gracza (wczesniej pv=ov+1) — baner "MAJORITY!
        // (X% of vote)" liczony z tych pol pokazywal wiecej niz 50% nawet po
        // przegranej. Uczciwy wynik zostaje, werdykt wyswietla overlay moda.
        return ok;
    }

    bool override_election_coalition(uintptr_t partner_ptr) const {
        if (partner_ptr < 0x10000)
            return false;
        return override_election_continue(2, partner_ptr);
    }

    float read_neuron_value(const std::string& name, float fallback = 0.5f) const {
        if (!exe_base || name.empty()) return fallback;
        uintptr_t vec_beg = 0, vec_end = 0;
        if (!safe_read(exe_base + RVA_NEURON_VEC_BEGIN, vec_beg) ||
            !safe_read(exe_base + RVA_NEURON_VEC_END, vec_end) ||
            vec_beg < 0x10000 || vec_end <= vec_beg)
            return fallback;
        // opti: cache nazwa->ptr (liniowy skan z alokacja MSVC-stringa per neuron
        // wykonywany raz na nazwe; mapa czyszczona, gdy wektor neuronow zmieni adres).
        static std::map<std::string, uintptr_t> neuron_ptr_cache;
        static std::mutex neuron_ptr_cache_mtx;
        static uintptr_t cache_vec_beg = 0, cache_vec_end = 0;
        {
            std::lock_guard<std::mutex> lk(neuron_ptr_cache_mtx);
            if (cache_vec_beg != vec_beg || cache_vec_end != vec_end) {
                neuron_ptr_cache.clear();
                cache_vec_beg = vec_beg;
                cache_vec_end = vec_end;
            }
            const auto it = neuron_ptr_cache.find(name);
            if (it != neuron_ptr_cache.end()) {
                float v = fallback;
                if (safe_read(it->second + off::NEURON_TARG, v) && v >= -1.0f && v <= 2.0f)
                    return std::clamp(v, 0.0f, 1.0f);
                return fallback;
            }
        }
        uintptr_t found = 0;
        size_t count = std::min<size_t>(2048, (vec_end - vec_beg) / 4);
        for (size_t i = 0; i < count; ++i) {
            uintptr_t np = 0;
            if (!safe_read(vec_beg + i * 4, np) || np < 0x10000) continue;
            std::string nname = read_msvc_string(np + 0x20);
            if (nname == name) { found = np; break; }
        }
        if (!found) return fallback;
        {
            std::lock_guard<std::mutex> lk(neuron_ptr_cache_mtx);
            neuron_ptr_cache[name] = found;
        }
        float v = fallback;
        if (safe_read(found + off::NEURON_TARG, v) && v >= -1.0f && v <= 2.0f)
            return std::clamp(v, 0.0f, 1.0f);
        return fallback;
    }

    bool write_neuron_value(const std::string& name, float val) const {
        if (!exe_base || name.empty()) return false;
        uintptr_t vec_beg = 0, vec_end = 0;
        if (!safe_read(exe_base + RVA_NEURON_VEC_BEGIN, vec_beg) ||
            !safe_read(exe_base + RVA_NEURON_VEC_END, vec_end) ||
            vec_beg < 0x10000 || vec_end <= vec_beg)
            return false;
        float clamped = std::clamp(val, 0.0f, 1.0f);
        size_t count = std::min<size_t>(2048, (vec_end - vec_beg) / 4);
        for (size_t i = 0; i < count; ++i) {
            uintptr_t np = 0;
            if (!safe_read(vec_beg + i * 4, np) || np < 0x10000) continue;
            std::string nname = read_msvc_string(np + 0x20);
            if (nname == name) {
                return safe_write(np + off::NEURON_TARG, clamped);
            }
        }
        return false;
    }

    // R2 (opti): log_recent=false dla przeplywow per-tura idacych przez akumulator
    // mostow (sync_budget_to_neurons) — bez zalewania logu S4 (cap 8) drobnymi deltami.
    bool apply_neuron_delta(const std::string& name, float delta, bool log_recent = true) const {
        if (std::fabs(delta) < 1e-4f) return false;
        float cur = read_neuron_value(name, -1.0f);
        if (cur < 0.0f) return false;
        if (log_recent) {
            // S4: log ostatnich zastosowanych delt dla zakladki STATYSTYKI.
            auto& log = recent_neuron_deltas();
            char entry[96];
            std::snprintf(entry, sizeof(entry), "%s %+.3f", name.c_str(), delta);
            log.insert(log.begin(), entry);
            if (log.size() > 8) log.resize(8);
        }
        return write_neuron_value(name, std::clamp(cur + delta, 0.0f, 1.0f));
    }

    void suspend_election_counter() const {
        if (!exe_base) return;
        safe_write(exe_base + RVA_ELECTION_MGR, static_cast<int32_t>(0));
    }

    bool write_max_pc(int32_t max_pc) const {
        if (!exe_base) return false;
        int32_t clamped = std::clamp(max_pc, 15, 99);
        return safe_write(exe_base + RVA_POL_CAP + off::POLCAP_MAX, clamped);
    }

    bool verify_pe_fingerprint(uint32_t& out_size_of_image, uint32_t& out_timestamp) const {
        out_size_of_image = 0;
        out_timestamp = 0;
        if (!exe_base) return false;
        __try {
            auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(exe_base);
            if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
            auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(exe_base + dos->e_lfanew);
            if (!nt || nt->Signature != IMAGE_NT_SIGNATURE) return false;
            out_size_of_image = nt->OptionalHeader.SizeOfImage;
            out_timestamp = nt->FileHeader.TimeDateStamp;
            return (out_size_of_image >= 0x400000);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};

} // namespace d4gse::engine
