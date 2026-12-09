#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <gl/GL.h>
#include <atomic>
#include <cmath>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include "d4gse_engine.hpp"
#include "d4gse_parliament.hpp"
#include "d4gse_ui.hpp"

namespace {

using namespace d4gse;

using SDL_PollEvent_Fn = int(__cdecl*)(void*);
using SDL_GL_SwapWindow_Fn = void(__cdecl*)(void*);
using SDL_GetWindowSize_Fn = void(__cdecl*)(void*, int*, int*);
using SDL_GL_GetDrawableSize_Fn = void(__cdecl*)(void*, int*, int*);

using FnApplyChanges = void(__cdecl*)();
using FnPolicyDetailsCommit = void(__cdecl*)();
using FnPolicyActivate = void(__fastcall*)(uintptr_t, void*);
using FnPolicySetActive = void(__fastcall*)(uintptr_t, void*, uint8_t);
using FnPolicySetTarg = void(__fastcall*)(uintptr_t, void*, float);
using FnPolicyCommitImp = void(__fastcall*)(uintptr_t, void*, float);
using FnPolicyMgrNextTurn = void(__fastcall*)(uintptr_t, void*);
using FnSimAdvanceTurn = void(__fastcall*)(uintptr_t, void*);
using FnTopStripLayout = void(__fastcall*)(uintptr_t, void*);
using FnVoterCastVote = void(__fastcall*)(uintptr_t, void*);
using FnElectionFinalise = void(__fastcall*)(uintptr_t, void*);
using FnElectionScreenFinish = void(__fastcall*)(uintptr_t, void*);

HMODULE g_instance = nullptr;
std::atomic<bool> g_running{true};
std::atomic<bool> g_bypass_hooks{false};
std::atomic<bool> g_turn_in_progress{false};
std::atomic<bool> g_need_post_turn_sync{false};
std::atomic<bool> g_pending_election_sync{false};
std::atomic<bool> g_election_screen_released{false};
std::atomic<uintptr_t> g_deferred_election_screen_ptr{0};

engine::GameBridge g_bridge;
parl::ParliamentEngine g_parl;
ui::NativeSejmUI g_ui;

struct PendingRamAction {
    bool is_veto = false;
    bool is_exec_veto = false;
    bool exec_veto_choice = false;
    bool is_pass = false;
    bool trigger_election = false;
    uintptr_t pol_ptr = 0;
    std::string policy_id;
    parl::BillType bill_type = parl::BillType::NEW_POLICY;
    float old_val = 0.0f;
    float target_val = 0.0f;
    int orig_impl_turns = 1;
    int pc_refund = 0;
};
std::vector<PendingRamAction> g_queued_turn_ram_actions;

engine::InlineHook g_hook_apply_changes;
engine::InlineHook g_hook_details_commit;
engine::InlineHook g_hook_activate;
engine::InlineHook g_hook_set_active;
engine::InlineHook g_hook_mgr_next_turn;
engine::InlineHook g_hook_adv_turn;
engine::InlineHook g_hook_top_layout;
engine::InlineHook g_hook_voter_cast;
engine::InlineHook g_hook_election_finalise;
engine::InlineHook g_hook_election_screen_finish;

SDL_PollEvent_Fn g_orig_poll_event = nullptr;
SDL_GL_SwapWindow_Fn g_orig_swap_window = nullptr;
SDL_GetWindowSize_Fn g_sdl_get_window_size = nullptr;
SDL_GL_GetDrawableSize_Fn g_sdl_get_drawable_size = nullptr;
void* g_sdl_window = nullptr;
int g_win_w = 1280, g_win_h = 720, g_draw_w = 1280, g_draw_h = 720;

void poll_command_queue_on_main_thread() {
    static const std::string qpath = []() {
        char tmp[MAX_PATH] = {};
        if (!GetTempPathA(MAX_PATH, tmp)) return std::string();
        return std::string(tmp) + "D4GSE\\d4gse_cmd_queue.jsonl";
    }();
    if (qpath.empty()) return;
    static ULONGLONG last_poll_ms = 0;
    const ULONGLONG now_ms = GetTickCount64();
    if (now_ms - last_poll_ms < 120) return;
    last_poll_ms = now_ms;
    if (GetFileAttributesA(qpath.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    std::ifstream f(qpath);
    if (!f) return;
    std::vector<std::string> lines;
    std::string ln;
    while (std::getline(f, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (!ln.empty()) lines.push_back(std::move(ln));
    }
    f.close();
    if (lines.empty()) return;
    DeleteFileA(qpath.c_str());

    std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
    for (const auto& cmd_line : lines) {
        size_t sep = cmd_line.find('|');
        std::string cmd = (sep == std::string::npos) ? cmd_line : cmd_line.substr(0, sep);
        std::string arg = (sep == std::string::npos) ? "" : cmd_line.substr(sep + 1);
        if (cmd == "sync_refresh") {
            g_parl.init_or_sync_from_game(g_bridge);
        } else if (cmd == "schedule_bill") {
            std::string msg;
            g_parl.schedule_bill_for_next_turn(std::atoi(arg.c_str()), msg);
        } else if (cmd == "urgent_bill") {
            std::string msg;
            g_parl.mark_bill_urgent(std::atoi(arg.c_str()), &g_bridge, msg);
        }
    }
    g_parl.save_state();
    g_ui.mark_dirty();
}

void log_line(const std::string& msg) {
    char tmp[MAX_PATH] = {};
    if (!GetTempPathA(MAX_PATH, tmp)) return;
    std::string dir = std::string(tmp) + "D4GSE";
    CreateDirectoryA(dir.c_str(), nullptr);
    std::ofstream f(dir + "\\d4gse_native.log", std::ios::app | std::ios::binary);
    if (f) f << msg << "\r\n";
}

// Pure C SEH trampoline wrappers (zero local C++ destructible objects so /EHsc compiles cleanly)
void safe_call_set_active(FnPolicySetActive fn, uintptr_t pol, uint8_t flag) noexcept {
    __try { if (fn) fn(pol, nullptr, flag); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void safe_call_set_targ(FnPolicySetTarg fn, uintptr_t pol, float v) noexcept {
    __try { if (fn) fn(pol, nullptr, v); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void safe_call_commit_imp(FnPolicyCommitImp fn, uintptr_t pol, float imp) noexcept {
    __try { if (fn) fn(pol, nullptr, imp); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void safe_call_activate(FnPolicyActivate fn, uintptr_t pol) noexcept {
    __try { if (fn) fn(pol, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void safe_call_set_rect(uintptr_t fn_addr, uintptr_t obj, float l, float t, float r, float b) noexcept {
    using SetRectFn = void(__fastcall*)(uintptr_t, void*, float, float, float, float);
    __try { reinterpret_cast<SetRectFn>(fn_addr)(obj, nullptr, l, t, r, b); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void safe_call_fast1(uintptr_t fn_addr, uintptr_t arg1) noexcept {
    using Fast1Fn = void(__fastcall*)(uintptr_t, void*);
    __try { if (fn_addr) reinterpret_cast<Fast1Fn>(fn_addr)(arg1, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

void refresh_policy_baselines_locked() {
    auto live = g_bridge.read_all_policies();
    for (const auto& lp : live) {
        auto& tr = g_parl.tracked[lp.name];
        if (tr.ptr != lp.ptr || tr.name.empty()) {
            tr.name = lp.name;
            tr.ptr = lp.ptr;
            tr.original_impl_turns = (lp.impl_turns > 0 && lp.impl_turns != 32)
                ? lp.impl_turns : g_parl.policy_base_impl(lp.name, lp.impl_turns);
            tr.committed_active = lp.active;
            tr.committed_val = lp.val;
            tr.committed_targ = lp.targ;
            tr.committed_imp = lp.imp;
            tr.pending_sejm = false;
        } else if (!tr.pending_sejm) {
            tr.committed_active = lp.active;
            tr.committed_val = lp.val;
            tr.committed_targ = lp.targ;
            tr.committed_imp = lp.imp;
        }
    }
}

uintptr_t resolve_policy_ptr(uintptr_t hint_ptr, const std::string& policy_id) {
    if (g_bridge.is_valid_policy_ptr(hint_ptr))
        return hint_ptr;
    if (!policy_id.empty()) {
        auto all = g_bridge.read_all_policies();
        for (const auto& lp : all) {
            if (lp.name == policy_id && g_bridge.is_valid_policy_ptr(lp.ptr))
                return lp.ptr;
        }
    }
    return 0;
}

void execute_ram_action_on_main_thread(const PendingRamAction& act) {
    g_bypass_hooks = true;
    auto set_active_fn = reinterpret_cast<FnPolicySetActive>(g_hook_set_active.trampoline()
        ? g_hook_set_active.trampoline() : reinterpret_cast<void*>(g_bridge.exe_base + engine::RVA_POLICY_SET_ACTIVE));
    auto set_targ_fn = reinterpret_cast<FnPolicySetTarg>(g_bridge.exe_base + engine::RVA_POLICY_SET_TARG);
    auto commit_imp_fn = reinterpret_cast<FnPolicyCommitImp>(g_bridge.exe_base + engine::RVA_POLICY_COMMIT_IMP);

    uintptr_t pol_ptr = resolve_policy_ptr(act.pol_ptr, act.policy_id);
    if (pol_ptr != 0) {
        engine::LivePolicy lp_cur;
        bool has_cur = g_bridge.read_policy(pol_ptr, lp_cur);
        uint8_t active_before = has_cur ? lp_cur.active : 0;
        if (act.is_pass) {
            int impl = std::max(1, act.orig_impl_turns);
            g_bridge.write_policy_impl_turns(pol_ptr, impl);
            if (act.bill_type == parl::BillType::REPEAL_POLICY) {
                if (!g_bridge.can_policy_be_cancelled(pol_ptr)) {
                    log_line("D4GSE Guard: skipped SetActive(1) on uncancellable policy " + act.policy_id);
                } else {
                    if (active_before == 0) engine::safe_write<uint8_t>(pol_ptr + engine::off::POLICY_ACTIVE, 1);
                    safe_call_set_active(set_active_fn, pol_ptr, 1);
                    safe_call_set_targ(set_targ_fn, pol_ptr, 0.0f);
                    g_bridge.write_policy_val(pol_ptr, 0.0f);
                    g_bridge.write_policy_imp(pol_ptr, 0.0f);
                }
            } else {
                if (act.bill_type == parl::BillType::NEW_POLICY && active_before == 0) {
                    auto act_fn = reinterpret_cast<FnPolicyActivate>(g_hook_activate.trampoline()
                        ? g_hook_activate.trampoline() : reinterpret_cast<void*>(g_bridge.exe_base + engine::RVA_POLICY_ACTIVATE));
                    safe_call_activate(act_fn, pol_ptr);
                }
                safe_call_set_targ(set_targ_fn, pol_ptr, act.target_val);
                g_bridge.write_policy_val(pol_ptr, act.target_val);
                if (act.bill_type == parl::BillType::NEW_POLICY) {
                    float first_step = std::min(1.0f, 1.0f / static_cast<float>(impl));
                    g_bridge.write_policy_imp(pol_ptr, first_step);
                    safe_call_commit_imp(commit_imp_fn, pol_ptr, first_step);
                } else {
                    float keep_imp = (has_cur && lp_cur.imp > 0.01f) ? lp_cur.imp : std::min(1.0f, 1.0f / static_cast<float>(impl));
                    g_bridge.write_policy_imp(pol_ptr, keep_imp);
                    safe_call_commit_imp(commit_imp_fn, pol_ptr, keep_imp);
                }
            }
        } else if (act.is_veto) {
            g_bridge.write_policy_impl_turns(pol_ptr, std::max(1, act.orig_impl_turns));
            if (act.bill_type == parl::BillType::NEW_POLICY) {
                // Sejm odrzucil nowa polityke: nie moze zostac wlaczona w grze.
                if (active_before != 0) {
                    safe_call_set_active(set_active_fn, pol_ptr, 1); // 1 = free cancel
                    engine::safe_write<uint8_t>(pol_ptr + engine::off::POLICY_ACTIVE, 0);
                }
                safe_call_set_targ(set_targ_fn, pol_ptr, 0.0f);
                g_bridge.write_policy_val(pol_ptr, 0.0f);
                g_bridge.write_policy_imp(pol_ptr, 0.0f);
            } else if (act.bill_type == parl::BillType::AMEND_POLICY) {
                float keep_imp = (has_cur && lp_cur.imp > 0.01f) ? lp_cur.imp : 1.0f;
                safe_call_set_targ(set_targ_fn, pol_ptr, act.old_val);
                g_bridge.write_policy_val(pol_ptr, act.old_val);
                safe_call_commit_imp(commit_imp_fn, pol_ptr, keep_imp);
            } else if (act.bill_type == parl::BillType::REPEAL_POLICY) {
                safe_call_set_targ(set_targ_fn, pol_ptr, act.old_val);
                g_bridge.write_policy_val(pol_ptr, act.old_val);
            }
            if (act.pc_refund > 0)
                g_bridge.spend_pc(static_cast<float>(-act.pc_refund));
        }
        g_bridge.recalc_finance();
        engine::LivePolicy lp_after;
        bool has_after = g_bridge.read_policy(pol_ptr, lp_after);
        log_line("VoteRAM: id=" + act.policy_id + " type=" + std::to_string(static_cast<int>(act.bill_type)) +
                 " pass=" + std::to_string(act.is_pass) + " veto=" + std::to_string(act.is_veto) +
                 " targ=" + std::to_string(act.target_val) +
                 " active=" + std::to_string(active_before) + "->" + std::to_string(has_after ? lp_after.active : 255) +
                 " val=" + std::to_string(has_after ? lp_after.val : -1.0f));
    } else if (!act.policy_id.empty()) {
        log_line("VoteRAM_SKIP_INVALID_PTR: id=" + act.policy_id + " hint=" + std::to_string(act.pol_ptr));
    }
    if (act.trigger_election)
        g_bridge.trigger_snap_election();

    g_bridge.refresh_top_strip();
    g_bypass_hooks = false;
}

// ================= Hook Callbacks =================

void __fastcall hooked_policy_activate(uintptr_t policy_ptr, void*) {
    auto orig = reinterpret_cast<FnPolicyActivate>(g_hook_activate.trampoline());
    if (g_bypass_hooks || !orig) {
        if (orig) orig(policy_ptr, nullptr);
        return;
    }
    float pc_before = g_bridge.get_pc();
    engine::LivePolicy before;
    bool ok_before = g_bridge.read_policy(policy_ptr, before);
    // Polityki-OSZUSTWA (popcheat/capcheat/moneycheat itp.) to wewnetrzne
    // mechanizmy gry, nie projekty ustaw. Nie tworzymy z nich billow.
    if (ok_before && parl::ParliamentEngine::is_cheat_policy(before.name)) {
        orig(policy_ptr, nullptr);
        return;
    }
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.init_or_sync_from_game(g_bridge);
        refresh_policy_baselines_locked();
        if (ok_before) {
            auto& tr = g_parl.tracked[before.name];
            tr.committed_active = 0;
            tr.committed_val = 0.0f;
            tr.committed_targ = 0.0f;
            tr.committed_imp = 0.0f;
            tr.pending_sejm = true;
        }
    }
    orig(policy_ptr, nullptr);
    float pc_after = g_bridge.get_pc();

    engine::LivePolicy after;
    if (ok_before && g_bridge.read_policy(policy_ptr, after)) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        auto& tr = g_parl.tracked[after.name];
        if (tr.original_impl_turns <= 0 || tr.original_impl_turns == 32)
            tr.original_impl_turns = (before.impl_turns > 0 && before.impl_turns != 32)
                ? before.impl_turns : g_parl.policy_base_impl(after.name, 2);
        tr.committed_active = 0;
        tr.committed_val = 0.0f;
        tr.committed_targ = 0.0f;
        tr.pending_sejm = true;

        g_bridge.write_policy_impl_turns(policy_ptr, 32);
        g_bridge.write_policy_imp(policy_ptr, 0.0f);
        g_bridge.write_policy_val(policy_ptr, 0.0f);
        // Nowa polityka ma byc tylko PROJEKTEM, a nie aktywna ustawa:
        // bez tego gra wlaczala ja od razu (skutek: "ustawy przechodza bez glosowania").
        if (before.active == 0) {
            auto set_active_fn = reinterpret_cast<FnPolicySetActive>(g_hook_set_active.trampoline()
                ? g_hook_set_active.trampoline() : reinterpret_cast<void*>(g_bridge.exe_base + engine::RVA_POLICY_SET_ACTIVE));
            g_bypass_hooks = true;
            // active_flag = 1 => "free cancel" (bez ponownego naliczania PC).
            safe_call_set_active(set_active_fn, policy_ptr, 1);
            engine::safe_write<uint8_t>(policy_ptr + engine::off::POLICY_ACTIVE, 0);
            g_bypass_hooks = false;
        }
        g_bridge.recalc_finance();

        int spent = std::max(0, static_cast<int>(std::lround(pc_before - pc_after)));
        g_parl.stage_or_queue_bill(after, parl::BillType::NEW_POLICY, 0.0f, after.targ, spent, false);
        g_parl.save_state();
        log_line("Activate: id=" + after.name + " targ=" + std::to_string(after.targ) + " spent=" + std::to_string(spent));
        g_parl.status_banner = "Przygotowano ustawe: " + g_parl.policy_title(after.name) +
                               " (opoznienie 32 tury; trafi pod obrady w kolejnej turze).";
        g_ui.mark_dirty();
    }
}

void __cdecl hooked_policy_details_commit() {
    auto orig = reinterpret_cast<FnPolicyDetailsCommit>(g_hook_details_commit.trampoline());
    if (g_bypass_hooks || !orig) {
        if (orig) orig();
        return;
    }
    uintptr_t details_win = 0;
    uintptr_t pol_ptr = 0;
    float old_slider = 0.0f;
    uint8_t dirty = 0;
    uint8_t newly_impl = 0;
    engine::safe_read(g_bridge.exe_base + engine::RVA_POLICY_DETAILS_PTR, details_win);
    if (details_win >= 0x10000) {
        engine::safe_read(details_win + engine::off::PDETAILS_POLICY_PTR, pol_ptr);
        engine::safe_read(details_win + engine::off::PDETAILS_OLD_TARG, old_slider);
        engine::safe_read(details_win + engine::off::PDETAILS_DIRTY, dirty);
        engine::safe_read(details_win + engine::off::PDETAILS_NEWLY_IMPL, newly_impl);
    }
    float pc_before = g_bridge.get_pc();
    orig();
    float pc_after = g_bridge.get_pc();

    engine::LivePolicy after;
    if (pol_ptr >= 0x10000 && g_bridge.read_policy(pol_ptr, after)) {
        if (parl::ParliamentEngine::is_cheat_policy(after.name))
            return; // mechanizm gry, nie ustawa
        auto set_targ_fn = reinterpret_cast<FnPolicySetTarg>(g_bridge.exe_base + engine::RVA_POLICY_SET_TARG);
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.init_or_sync_from_game(g_bridge);
        refresh_policy_baselines_locked();
        auto& tr = g_parl.tracked[after.name];
        int spent = std::max(0, static_cast<int>(std::lround(pc_before - pc_after)));

        bool already_draft = false;
        for (const auto& b : g_parl.bills)
            if (b.policy_id == after.name && b.type == parl::BillType::NEW_POLICY) { already_draft = true; break; }

        if (already_draft || tr.committed_active == 0) {
            if (tr.original_impl_turns <= 0 || tr.original_impl_turns == 32)
                tr.original_impl_turns = g_parl.policy_base_impl(after.name, 2);
            g_bridge.write_policy_impl_turns(pol_ptr, 32);
            g_bridge.write_policy_imp(pol_ptr, 0.0f);
            g_bridge.write_policy_val(pol_ptr, 0.0f);
            g_bridge.recalc_finance();
            tr.committed_active = 0;
            tr.pending_sejm = true;
            if (!already_draft || dirty != 0 || newly_impl != 0) {
                g_parl.stage_or_queue_bill(after, parl::BillType::NEW_POLICY, 0.0f, after.targ, spent, false);
                g_parl.save_state();
                g_parl.status_banner = "Przygotowano nowa ustawe: " + g_parl.policy_title(after.name) +
                                       " (cel " + std::to_string(static_cast<int>(std::lround(after.targ * 100.0f))) +
                                       "%, 32 tury; trafi do Sejmu w kolejnej turze).";
                g_ui.mark_dirty();
            }
        } else if ((dirty != 0 || newly_impl != 0) && std::fabs(after.targ - tr.committed_targ) >= 0.01f) {
            float chosen_targ = after.targ;
            g_bridge.write_policy_impl_turns(pol_ptr, 32);
            g_bridge.write_policy_val(pol_ptr, tr.committed_val);
            g_bypass_hooks = true;
            safe_call_set_targ(set_targ_fn, pol_ptr, tr.committed_targ);
            g_bypass_hooks = false;
            g_bridge.recalc_finance();
            tr.pending_sejm = true;
            float base_from = std::fabs(old_slider - tr.committed_targ) < 0.02f ? tr.committed_targ : old_slider;
            g_parl.stage_or_queue_bill(after, parl::BillType::AMEND_POLICY, base_from, chosen_targ, spent, false);
            g_parl.save_state();
            g_parl.status_banner = "Przygotowano nowelizacje: " + g_parl.policy_title(after.name) +
                                   " (32 tury; trafi do Sejmu w kolejnej turze).";
            g_ui.mark_dirty();
        } else if (dirty != 0) {
            // Reverted slider back to baseline before vote -> cancel amendment bill cleanly
            for (auto bit = g_parl.bills.begin(); bit != g_parl.bills.end(); ++bit) {
                if (bit->policy_id == after.name && bit->type == parl::BillType::AMEND_POLICY) {
                    g_parl.bills.erase(bit);
                    tr.pending_sejm = false;
                    g_bridge.write_policy_impl_turns(pol_ptr, std::max(1, tr.original_impl_turns));
                    g_parl.save_state();
                    g_parl.status_banner = "Wycofano projekt nowelizacji: " + g_parl.policy_title(after.name);
                    g_ui.mark_dirty();
                    break;
                }
            }
        }
    }
}

void __cdecl hooked_apply_changes() {
    auto orig = reinterpret_cast<FnApplyChanges>(g_hook_apply_changes.trampoline());
    if (g_bypass_hooks || !orig) {
        if (orig) orig();
        return;
    }
    // GUI_NewPolicyDetails::Implement calls FUN_0061d610 (hooked_policy_activate) and opens GUI_PolicyDetails.
    orig();
}

void __fastcall hooked_policy_set_active(uintptr_t policy_ptr, void*, uint8_t free_flag) {
    auto orig = reinterpret_cast<FnPolicySetActive>(g_hook_set_active.trampoline());
    if (g_bypass_hooks || !orig) {
        if (orig) orig(policy_ptr, nullptr, free_flag);
        return;
    }
    engine::LivePolicy before;
    bool ok = g_bridge.read_policy(policy_ptr, before);
    if (ok) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        auto it = g_parl.tracked.find(before.name);
        if (it != g_parl.tracked.end()) {
            // If player cancels a pending NEW_POLICY / AMEND before Sejm vote, let vanilla cancel cleanly
            for (auto bit = g_parl.bills.begin(); bit != g_parl.bills.end(); ++bit) {
                if (bit->policy_id == before.name && bit->type != parl::BillType::REPEAL_POLICY) {
                    g_parl.bills.erase(bit);
                    it->second.pending_sejm = false;
                    g_bridge.write_policy_impl_turns(policy_ptr, std::max(1, it->second.original_impl_turns));
                    orig(policy_ptr, nullptr, free_flag);
                    g_ui.mark_dirty();
                    return;
                }
            }
            // If cancelling an already active policy, queue REPEAL_POLICY in Sejm WITHOUT tearing down UI cards!
            if (it->second.committed_active == 1 && before.active == 1) {
                int cancel_pc = free_flag ? 0 : g_parl.policy_cancel_pc(before.name);
                if (cancel_pc > 0 && g_bridge.get_pc() >= static_cast<float>(cancel_pc))
                    g_bridge.spend_pc(static_cast<float>(cancel_pc));
                g_bridge.write_policy_impl_turns(policy_ptr, 32);
                it->second.pending_sejm = true;
                g_parl.stage_or_queue_bill(before, parl::BillType::REPEAL_POLICY, before.val, 0.0f, cancel_pc, false);
                g_parl.save_state();
                log_line("SetActive_QueueRepeal: id=" + before.name + " cancel_pc=" + std::to_string(cancel_pc));
                g_parl.status_banner = "Przygotowano wycofanie: " + g_parl.policy_title(before.name) +
                                       " (pozostaje aktywna do glosowania w kolejnej turze).";
                g_ui.mark_dirty();
                return;
            }
        }
    }
    orig(policy_ptr, nullptr, free_flag);
}

bool execute_bill_vote_at_index_locked(int target_idx, PendingRamAction& act) {
    if (target_idx < 0 || target_idx >= static_cast<int>(g_parl.bills.size()))
        return false;
    parl::Bill bill = g_parl.bills[target_idx];
    auto eff_rule = g_parl.required_rule_for_bill(bill);
    const bool needs_senate = g_parl.regime.upper_chamber_mode > 0 && g_parl.regime.senate_veto_mode > 0 &&
        !bill.is_veto_override && !bill.touches_presidential_office &&
        (bill.type == parl::BillType::NEW_POLICY || bill.type == parl::BillType::AMEND_POLICY ||
         bill.type == parl::BillType::REPEAL_POLICY || bill.type == parl::BillType::BUDGET_BILL ||
         bill.type == parl::BillType::STRATEGIC_PROJECT);
    const bool veto_was_pending = g_parl.pending_exec_veto.active;
    auto res = g_parl.execute_vote(bill, eff_rule, false);
    // Weto glowy panstwa rozpatrujemy DOPIERO po Senacie. execute_vote moglo
    // ustawic pending_exec_veto juz po Sejmie - cofamy to dla ustaw senackich.
    if (needs_senate && !veto_was_pending && g_parl.pending_exec_veto.active)
        g_parl.pending_exec_veto.active = false;

    act.pol_ptr = bill.sim_ptr;
    if (act.pol_ptr == 0 && !bill.policy_id.empty() &&
        (bill.type == parl::BillType::NEW_POLICY || bill.type == parl::BillType::AMEND_POLICY || bill.type == parl::BillType::REPEAL_POLICY)) {
        act.pol_ptr = resolve_policy_ptr(0, bill.policy_id);
    }
    act.policy_id = bill.policy_id;
    act.bill_type = bill.type;
    act.old_val = bill.current_slider;
    act.target_val = bill.target_slider;
    act.orig_impl_turns = std::max(1, bill.original_impl_turns);
    act.is_pass = res.passed;
    act.is_veto = (!res.passed && !bill.is_opposition_bill);
    act.pc_refund = bill.is_opposition_bill ? 0 : std::max(0, bill.pc_spent - 3);
    act.trigger_election = res.gov_collapsed;

    if (bill.type == parl::BillType::CONSTITUTIONAL_REFORM) {
        act.is_veto = false;
        act.pol_ptr = 0;
        if (res.passed && !bill.regime_action_id.empty()) {
            for (const auto& ra : g_parl.regime.available_actions) {
                if (ra.id == bill.regime_action_id && !ra.d4_policy_id.empty() && ra.d4_policy_targ >= 0.0f) {
                    act.policy_id = ra.d4_policy_id;
                    act.pol_ptr = resolve_policy_ptr(0, ra.d4_policy_id);
                    engine::LivePolicy lp_chk;
                    bool is_act = (act.pol_ptr != 0 && g_bridge.read_policy(act.pol_ptr, lp_chk) && lp_chk.active != 0);
                    act.bill_type = is_act ? parl::BillType::AMEND_POLICY : parl::BillType::NEW_POLICY;
                    act.target_val = ra.d4_policy_targ;
                    act.orig_impl_turns = 2;
                    auto& tr = g_parl.tracked[ra.d4_policy_id];
                    tr.name = ra.d4_policy_id;
                    tr.ptr = act.pol_ptr;
                    tr.committed_active = 1;
                    tr.committed_val = ra.d4_policy_targ;
                    tr.committed_targ = ra.d4_policy_targ;
                    break;
                }
            }
        } else {
            act.is_pass = false;
        }
    } else if (bill.type == parl::BillType::NEW_CONSTITUTION ||
               bill.type == parl::BillType::BUDGET_BILL ||
               bill.type == parl::BillType::STRATEGIC_PROJECT ||
               bill.type == parl::BillType::SNAP_ELECTION ||
               bill.type == parl::BillType::CONFIDENCE ||
               bill.type == parl::BillType::NO_CONFIDENCE ||
               bill.type == parl::BillType::MINISTER_NO_CONFIDENCE ||
               bill.type == parl::BillType::CONSTRUCTIVE_NO_CONFIDENCE ||
               bill.type == parl::BillType::IMPEACH_PRESIDENT ||
               bill.type == parl::BillType::IMPEACH_PM) {
        act.is_veto = false;
        act.pol_ptr = 0;
        act.is_pass = false;
    } else if (g_parl.pending_exec_veto.active) {
        act.is_pass = false;
        g_ui.panel_open = true;
    }

    // Ustawa przyjeta przez Sejm trafia najpierw do Senatu. Dopiero Senat
    // konczy procedure, wiec stan "committed" zapisujemy pozniej - inaczej
    // odrzucenie senatorskie zostawialoby polityke jako aktywna.
    if (res.passed && !g_parl.pending_exec_veto.active && !g_parl.pending_judicial_block.active &&
        needs_senate) {
        g_parl.bills[target_idx].stage = parl::BillStage::UPPER_HOUSE;
        g_parl.bills[target_idx].proposed_turn = g_parl.turn;
        act.is_pass = false;
        act.is_veto = false;
        g_parl.status_banner = "SEJM PRZYJAL: " + bill.title + " -> przekazano do SENATU (glosowanie senatorskie)!";
        // Po glosowaniu w Sejmie od razu pokaz Senat, aby glosowanie bylo plynne.
        g_ui.active_tab = 10;
        g_ui.leg_chamber_view = 1;
        g_parl.save_state();
        return true;
    }
    if (!bill.policy_id.empty() && bill.type != parl::BillType::CONSTITUTIONAL_REFORM) {
        auto& tr = g_parl.tracked[bill.policy_id];
        tr.pending_sejm = false;
        if (res.passed && !g_parl.pending_exec_veto.active && !g_parl.pending_judicial_block.active) {
            if (bill.type == parl::BillType::REPEAL_POLICY) {
                tr.committed_active = 0;
                tr.committed_val = 0.0f;
                tr.committed_targ = 0.0f;
            } else {
                tr.committed_active = 1;
                tr.committed_val = bill.target_slider;
                tr.committed_targ = bill.target_slider;
            }
        }
    }
    if (res.passed) {
        g_parl.status_banner = "PRZYJETA: " + bill.title + " (" + std::to_string(res.for_votes) + " ZA / " + std::to_string(res.against_votes) + " PRZECIW)!";
    } else if (bill.is_opposition_bill) {
        g_parl.status_banner = "ODRZUCONO PROJEKT OPOZYCJI: " + bill.title + " (" + std::to_string(res.for_votes) + "/" + std::to_string(res.against_votes) + ").";
    } else {
        g_parl.status_banner = "WETO SEJMU: " + bill.title + " | Usunieto z gry (zwrot " +
                               std::to_string(act.pc_refund) + " PC).";
    }
    if (!res.resigned_ministers.empty())
        g_parl.status_banner += " | Dymisje w rzadzie: " + std::to_string(res.resigned_ministers.size()) + "!";
    g_parl.bills.erase(g_parl.bills.begin() + target_idx);
    return true;
}

void __fastcall hooked_policy_mgr_next_turn(uintptr_t mgr, void*) {
    auto orig = reinterpret_cast<FnPolicyMgrNextTurn>(g_hook_mgr_next_turn.trampoline());
    struct HeldSnap { uintptr_t ptr; parl::BillType type; float hold_val; float target_targ; };
    std::vector<HeldSnap> held;
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.promote_scheduled_bills_for_voting();
        for (const auto& b : g_parl.bills) {
            if (b.sim_ptr >= 0x10000)
                held.push_back({b.sim_ptr, b.type, b.current_slider, b.target_slider});
        }
    }
    if (orig) orig(mgr, nullptr);
    auto set_targ_fn = reinterpret_cast<FnPolicySetTarg>(g_bridge.exe_base + engine::RVA_POLICY_SET_TARG);
    for (const auto& h : held) {
        if (!g_bridge.is_valid_policy_ptr(h.ptr)) continue;
        g_bridge.write_policy_impl_turns(h.ptr, 32);
        if (h.type == parl::BillType::NEW_POLICY) {
            g_bridge.write_policy_imp(h.ptr, 0.0f);
            g_bridge.write_policy_val(h.ptr, 0.0f);
        } else if (h.type == parl::BillType::AMEND_POLICY) {
            g_bridge.write_policy_val(h.ptr, h.hold_val);
            safe_call_set_targ(set_targ_fn, h.ptr, h.hold_val);
        } else if (h.type == parl::BillType::REPEAL_POLICY) {
            g_bridge.write_policy_val(h.ptr, h.hold_val);
            safe_call_set_targ(set_targ_fn, h.ptr, h.hold_val);
            g_bridge.write_policy_imp(h.ptr, 1.0f);
        }
    }
}

void __fastcall hooked_sim_advance_turn(uintptr_t sim_game, void*) {
    // Runs on background MultithreadNextTurn thread — NEVER call UI/OpenGL or heavy voter scans here!
    auto orig = reinterpret_cast<FnSimAdvanceTurn>(g_hook_adv_turn.trampoline());
    g_turn_in_progress = true;
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        int promoted = 0;
        for (auto& b : g_parl.bills) {
            if (b.staged_draft) {
                b.staged_draft = false;
                if (b.stage == parl::BillStage::DRAFT)
                    b.stage = parl::BillStage::NEGOTIATION;
                promoted++;
            }
        }
        if (promoted > 0) {
            g_parl.status_banner = "Nowe projekty (" + std::to_string(promoted) +
                                   ") trafily do Sejmu (opoznienie tymczasowe: 32 tury). Kliknij SEJM!";
        }
    }
    if (orig) orig(sim_game, nullptr);
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (g_parl.regime.current_def().election_mode == d4gse::regime::ElectionMode::ELECTIONS_SUSPENDED)
            g_bridge.suspend_election_counter();
    }
    g_need_post_turn_sync = true;
    g_turn_in_progress = false;
}

void __fastcall hooked_top_strip_layout(uintptr_t strip, void*) {
    auto orig = reinterpret_cast<FnTopStripLayout>(g_hook_top_layout.trampoline());
    if (orig) orig(strip, nullptr);
    if (!g_bridge.is_main_thread() || g_turn_in_progress) return;

    uintptr_t left_bar = 0, timeline = 0, ctrl_panel = 0;
    if (!engine::safe_read(strip + engine::off::TOPSTRIP_LEFT_BAR, left_bar) || left_bar < 0x10000) return;
    if (!engine::safe_read(strip + engine::off::TOPSTRIP_TIMELINE, timeline) || timeline < 0x10000) return;
    if (!engine::safe_read(strip + engine::off::TOPSTRIP_CTRL_PANEL, ctrl_panel) || ctrl_panel < 0x10000) return;

    int l_right = 0, c_left = 0, top_y = 0, bot_y = 0;
    engine::safe_read(left_bar + engine::off::UI_RECT_RIGHT, l_right);
    engine::safe_read(ctrl_panel + engine::off::UI_RECT_LEFT, c_left);
    engine::safe_read(strip + engine::off::UI_RECT_TOP, top_y);
    engine::safe_read(strip + engine::off::UI_RECT_BOTTOM, bot_y);

    int avail = c_left - l_right;
    int top_h = bot_y - top_y;
    int btn_w_raw = std::clamp(static_cast<int>(top_h * 2.25f), 88, std::max(88, avail - 64));
    if (avail < 120)
        btn_w_raw = std::max(72, avail / 2);
    if (avail >= btn_w_raw + 56) {
        uintptr_t vtbl = 0;
        if (engine::safe_read(timeline, vtbl) && vtbl >= 0x10000) {
            uintptr_t fn_setrect = 0;
            if (engine::safe_read(vtbl + 0x10, fn_setrect) && fn_setrect >= 0x10000) {
                safe_call_set_rect(fn_setrect, timeline,
                    static_cast<float>(l_right), static_cast<float>(top_y),
                    static_cast<float>(c_left - btn_w_raw - 6), static_cast<float>(bot_y));
            }
        }
    }
}

void __fastcall hooked_voter_cast_vote(uintptr_t voter_ptr, void*) {
    auto orig = reinterpret_cast<FnVoterCastVote>(g_hook_voter_cast.trampoline());
    if (!orig) return;
    if (!voter_ptr || voter_ptr < 0x10000) {
        orig(voter_ptr, nullptr);
        return;
    }

    float orig_h = 0.5f;
    bool has_h = engine::safe_read(voter_ptr + engine::off::VOTER_HAPPINESS, orig_h);
    if (has_h) {
        float pen = 0.0f;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            pen = std::clamp(g_parl.get_election_happiness_penalty(), 0.0f, 0.06f);
        }
        float h = std::clamp(orig_h - pen, 0.0f, 1.0f);
        engine::safe_write(voter_ptr + engine::off::VOTER_HAPPINESS, h);
    }

    safe_call_fast1(reinterpret_cast<uintptr_t>(orig), voter_ptr);

    if (has_h) {
        engine::safe_write(voter_ptr + engine::off::VOTER_HAPPINESS, orig_h);
    }

    // Multi-party opposition spread + Regime election control (One-Party / Managed / Banned)
    uintptr_t chosen_party = 0;
    if (engine::safe_read(voter_ptr + engine::off::VOTER_PARTY_PTR, chosen_party) && chosen_party >= 0x10000) {
        int em_mode = 0;
        int media_ctrl = 25, sec_ctrl = 45;
        bool is_banned = false;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            is_banned = (std::find(g_parl.banned_party_ptrs.begin(), g_parl.banned_party_ptrs.end(), chosen_party) != g_parl.banned_party_ptrs.end());
            em_mode = static_cast<int>(g_parl.regime.current_def().election_mode);
            media_ctrl = g_parl.regime.institutions[4].control;
            sec_ctrl = g_parl.regime.institutions[3].control;
        }
        if (is_banned) {
            int32_t old_v = 0;
            if (engine::safe_read(chosen_party + engine::off::PARTY_ELECTION_VOTES, old_v) && old_v > 0)
                engine::safe_write(chosen_party + engine::off::PARTY_ELECTION_VOTES, old_v - 1);
            // Nigdy nie piszemy 0 do VOTER_PARTY_PTR (D4 moze dereferencjonowac wskaznik!).
            // Przekieruj na legalna partie rzadzaca lub inna nie-zbanowana z pelna inkrementacja glosow.
            uintptr_t vec_b = 0, vec_e = 0;
            if (engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_BEGIN, vec_b) &&
                engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_END, vec_e) &&
                vec_b >= 0x10000 && vec_e > vec_b) {
                size_t cnt = (vec_e - vec_b) / 4;
                uintptr_t fallback_cand = 0;
                uintptr_t gov_cand = 0;
                for (size_t pi = 0; pi < cnt; ++pi) {
                    uintptr_t cand = 0;
                    int32_t cst = -1;
                    if (engine::safe_read(vec_b + pi * 4, cand) && cand >= 0x10000 && cand != chosen_party) {
                        bool cand_banned = false;
                        {
                            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                            cand_banned = (std::find(g_parl.banned_party_ptrs.begin(), g_parl.banned_party_ptrs.end(), cand) != g_parl.banned_party_ptrs.end());
                        }
                        if (cand_banned) continue;
                        if (!fallback_cand) fallback_cand = cand;
                        if (engine::safe_read(cand + engine::off::PARTY_STATUS, cst) && cst == 0) {
                            gov_cand = cand;
                            break;
                        }
                    }
                }
                uintptr_t target_cand = gov_cand ? gov_cand : fallback_cand;
                if (target_cand >= 0x10000) {
                    int32_t tv = 0;
                    if (engine::safe_read(target_cand + engine::off::PARTY_ELECTION_VOTES, tv))
                        engine::safe_write(target_cand + engine::off::PARTY_ELECTION_VOTES, tv + 1);
                    engine::safe_write(voter_ptr + engine::off::VOTER_PARTY_PTR, target_cand);
                }
            }
            return;
        }
        uintptr_t vec_beg = 0, vec_end = 0;
        if (engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_BEGIN, vec_beg) &&
            engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_END, vec_end) &&
            vec_beg >= 0x10000 && vec_end > vec_beg) {
            size_t cnt = (vec_end - vec_beg) / 4;
            int32_t st = 0;
            if (engine::safe_read(chosen_party + engine::off::PARTY_STATUS, st) && st != 0) {
                // Przekierowanie glosow opozycji w ustrojach Jednopartyjnych (twarde 0% dla opozycji) lub Hybrydowych
                int redir_pct = (em_mode == 2) ? 100 : ((em_mode == 1) ? std::clamp((media_ctrl + sec_ctrl) / 8, 5, 22) : 0);
                if (em_mode == 1) {
                    std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                    auto it_iec = g_parl.tracked.find("JudiciaryIndependence");
                    if (it_iec != g_parl.tracked.end() && it_iec->second.committed_active != 0)
                        redir_pct = std::max(0, redir_pct - 12);
                }
                if (redir_pct > 0 && static_cast<int>((voter_ptr >> 4) % 100) < redir_pct) {
                    uintptr_t gov_p = 0;
                    for (size_t pi = 0; pi < cnt; ++pi) {
                        uintptr_t cand = 0;
                        int32_t cst = -1;
                        if (engine::safe_read(vec_beg + pi * 4, cand) && cand >= 0x10000 &&
                            engine::safe_read(cand + engine::off::PARTY_STATUS, cst) && cst == 0) {
                            gov_p = cand;
                            break;
                        }
                    }
                    if (gov_p >= 0x10000 && gov_p != chosen_party) {
                        int32_t ov = 0, gv = 0;
                        if (engine::safe_read(chosen_party + engine::off::PARTY_ELECTION_VOTES, ov) && ov > 0 &&
                            engine::safe_read(gov_p + engine::off::PARTY_ELECTION_VOTES, gv)) {
                            engine::safe_write(chosen_party + engine::off::PARTY_ELECTION_VOTES, ov - 1);
                            engine::safe_write(gov_p + engine::off::PARTY_ELECTION_VOTES, gv + 1);
                            engine::safe_write(voter_ptr + engine::off::VOTER_PARTY_PTR, gov_p);
                            return;
                        }
                    }
                }
            }
            if (cnt > 2 && ((voter_ptr >> 4) % 100) < 55) {
                int32_t st2 = 0;
                if (engine::safe_read(chosen_party + engine::off::PARTY_STATUS, st2) && st2 != 0) {
                    size_t target_idx = 1 + ((voter_ptr >> 7) % (cnt - 1));
                    uintptr_t minor_p = 0;
                    if (engine::safe_read(vec_beg + target_idx * 4, minor_p) && minor_p >= 0x10000 && minor_p != chosen_party) {
                        bool minor_banned = false;
                        {
                            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                            minor_banned = (std::find(g_parl.banned_party_ptrs.begin(), g_parl.banned_party_ptrs.end(), minor_p) != g_parl.banned_party_ptrs.end());
                        }
                        if (!minor_banned) {
                            int32_t old_votes = 0, new_votes = 0;
                            if (engine::safe_read(chosen_party + engine::off::PARTY_ELECTION_VOTES, old_votes) && old_votes > 0 &&
                                engine::safe_read(minor_p + engine::off::PARTY_ELECTION_VOTES, new_votes)) {
                                engine::safe_write(chosen_party + engine::off::PARTY_ELECTION_VOTES, old_votes - 1);
                                engine::safe_write(minor_p + engine::off::PARTY_ELECTION_VOTES, new_votes + 1);
                                engine::safe_write(voter_ptr + engine::off::VOTER_PARTY_PTR, minor_p);
                            }
                        }
                    }
                }
            }
        }
    }
}

void __fastcall hooked_election_finalise(uintptr_t res_ptr, void*) {
    // Nowy cykl wyborczy: ekran wynikow jeszcze nie zostal zwolniony.
    g_election_screen_released = false;
    // B1: Wyzeruj glosy zdelegalizowanych partii przed finalizacja i w trybie Jednopartyjnym
    bool one_party = false;
    std::vector<uintptr_t> banned_ptrs;
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        one_party = (g_parl.regime.current_def().election_mode == d4gse::regime::ElectionMode::ELECTIONS_ONE_PARTY);
        banned_ptrs = g_parl.banned_party_ptrs;
    }
    if (g_bridge.exe_base) {
        uintptr_t vec_b = 0, vec_e = 0, gov_p = 0;
        if (engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_BEGIN, vec_b) &&
            engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_END, vec_e) &&
            vec_b >= 0x10000 && vec_e > vec_b) {
            size_t cnt = (vec_e - vec_b) / 4;
            int32_t reclaimed = 0;
            for (size_t pi = 0; pi < cnt; ++pi) {
                uintptr_t p = 0;
                int32_t st = -1;
                if (engine::safe_read(vec_b + pi * 4, p) && p >= 0x10000) {
                    engine::safe_read(p + engine::off::PARTY_STATUS, st);
                    if (st == 0 && !gov_p) gov_p = p;
                    bool is_ban = (std::find(banned_ptrs.begin(), banned_ptrs.end(), p) != banned_ptrs.end());
                    if ((is_ban || (one_party && st != 0))) {
                        int32_t pv = 0;
                        if (engine::safe_read(p + engine::off::PARTY_ELECTION_VOTES, pv) && pv > 0) {
                            reclaimed += pv;
                            engine::safe_write<int32_t>(p + engine::off::PARTY_ELECTION_VOTES, 0);
                        }
                    }
                }
            }
            if (reclaimed > 0 && gov_p >= 0x10000) {
                int32_t gv = 0;
                if (engine::safe_read(gov_p + engine::off::PARTY_ELECTION_VOTES, gv))
                    engine::safe_write<int32_t>(gov_p + engine::off::PARTY_ELECTION_VOTES, gv + reclaimed);
            }
        }
    }

    auto orig = reinterpret_cast<FnElectionFinalise>(g_hook_election_finalise.trampoline());
    if (orig) safe_call_fast1(reinterpret_cast<uintptr_t>(orig), res_ptr);

    bool all_opp_banned = one_party;
    if (!all_opp_banned && g_bridge.exe_base) {
        uintptr_t vec_b = 0, vec_e = 0;
        if (engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_BEGIN, vec_b) &&
            engine::safe_read(g_bridge.exe_base + engine::RVA_PARTY_VEC_END, vec_e) &&
            vec_b >= 0x10000 && vec_e > vec_b) {
            size_t cnt = (vec_e - vec_b) / 4;
            bool any_legal_opp = false;
            for (size_t pi = 0; pi < cnt; ++pi) {
                uintptr_t p = 0;
                int32_t st = -1;
                if (engine::safe_read(vec_b + pi * 4, p) && p >= 0x10000 &&
                    engine::safe_read(p + engine::off::PARTY_STATUS, st) && st != 0) {
                    if (std::find(banned_ptrs.begin(), banned_ptrs.end(), p) == banned_ptrs.end()) {
                        any_legal_opp = true;
                        break;
                    }
                }
            }
            if (!any_legal_opp && !banned_ptrs.empty()) all_opp_banned = true;
        }
    }

    if (g_bridge.exe_base) {
        const uintptr_t base = g_bridge.exe_base + engine::RVA_ELECTION_RESULTS;
        uintptr_t cpart = 0;
        if (engine::safe_read(base + 0x64, cpart) && cpart >= 0x10000 &&
            std::find(banned_ptrs.begin(), banned_ptrs.end(), cpart) != banned_ptrs.end()) {
            engine::safe_write<uintptr_t>(base + 0x64, 0);
            engine::safe_write<int32_t>(base + 0x58, 0);
        }
        if (all_opp_banned) {
            int32_t pv = 0, ov = 0;
            engine::safe_read(base + 0x18, pv);
            engine::safe_read(base + 0x1C, ov);
            if (ov > 0) {
                engine::safe_write<int32_t>(base + 0x18, pv + ov);
                engine::safe_write<int32_t>(base + 0x1C, 0);
                engine::safe_write<int32_t>(base + 0x30, pv + ov);
                engine::safe_write<int32_t>(base + 0x4C, 1); // RESULT_WIN (1=WIN, 2=COALITION, 3=LOSS)
            }
        }
    }

    auto info = g_bridge.read_election_outcome();
    g_pending_election_sync = true;
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.election_flow = parl::ElectionFlowState::PENDING_FINALISE;
        g_parl.election_flow_entered_ms = GetTickCount64();
        g_parl.election_flow_entered_turn = g_bridge.get_turn();
    }
    log_line("D4GSE Election Finalise: outcome=" + std::to_string(info.outcome) +
             " player=" + std::to_string(info.player_votes) +
             " total=" + std::to_string(info.total_votes) +
             " partner=" + std::to_string(info.coalition_partner_ptr));
}

void __fastcall hooked_election_screen_finish(uintptr_t gui_screen_ptr, void*) {
    auto orig = reinterpret_cast<FnElectionScreenFinish>(g_hook_election_screen_finish.trampoline());
    if (!orig) return;
    // Ekran wynikow zostal juz zwolniony przez overlay. Drugie wywolanie
    // natywnego zakonczenia przeniosloby gre o ekran dalej albo otworzylo
    // drugi modal formowania rzadu.
    if (g_election_screen_released) {
        log_line("D4GSE Election screen finish: duplicate call suppressed.");
        return;
    }
    // Modal formowania rzadu nadal trzyma ekran. Nie wolno oddac sterowania
    // natywnemu zakonczeniu, bo ekran przewinie sie pod modalem.
    if (g_deferred_election_screen_ptr != 0) {
        log_line("D4GSE Election screen finish: deferred screen still open; call suppressed.");
        return;
    }
    auto info = g_bridge.read_election_outcome();
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (g_parl.rescue_state == parl::RescueState::IDLE) {
            auto live_parties = g_bridge.read_parties_and_voters();
            if (g_parl.prepare_forming_government(live_parties, info, g_bridge.get_turn(), GetTickCount64())) {
                g_deferred_election_screen_ptr = gui_screen_ptr;
                g_ui.panel_open = true;
                g_ui.mark_dirty();
                log_line("D4GSE Forming Government modal opened (outcome=" + std::to_string(info.outcome) + "); screen deferred.");
                return;
            }
        }
    }
    safe_call_fast1(reinterpret_cast<uintptr_t>(orig), gui_screen_ptr);
}

ui::UiCallbacks make_callbacks() {
    ui::UiCallbacks cb;
    cb.on_vote_bill = [](int ready_idx) {
        PendingRamAction act;
        bool executed_vote = false;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            if (ready_idx < 0 || ready_idx >= static_cast<int>(g_parl.bills.size())) return;
            const auto& b = g_parl.bills[ready_idx];
            if (b.stage == parl::BillStage::VOTING || b.urgent_mode || b.type == parl::BillType::SNAP_ELECTION) {
                executed_vote = execute_bill_vote_at_index_locked(ready_idx, act);
            } else {
                std::string msg;
                if (g_parl.schedule_bill_for_next_turn(ready_idx, msg)) {
                    auto& nb = g_parl.bills[ready_idx];
                    // Komisja zostaje na jedna ture; zwykla ustawa glosowana jest od razu.
                    if (nb.stage == parl::BillStage::SCHEDULED || nb.stage == parl::BillStage::READING2) {
                        nb.stage = parl::BillStage::VOTING;
                        executed_vote = execute_bill_vote_at_index_locked(ready_idx, act);
                    }
                }
            }
            g_parl.save_state();
        }
        if (executed_vote)
            execute_ram_action_on_main_thread(act);
        g_ui.mark_dirty();
    };

    cb.on_urgent_bill = [](int ready_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (ready_idx < 0 || ready_idx >= static_cast<int>(g_parl.bills.size())) return;
        std::string msg;
        if (g_parl.mark_bill_urgent(ready_idx, &g_bridge, msg))
            g_parl.save_state();
        g_ui.mark_dirty();
    };

    cb.on_adjust_budget_cat = [](int cat_idx, float delta_pct) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (g_parl.economy.adjust_budget_category(cat_idx, delta_pct))
            g_parl.save_state();
        g_ui.mark_dirty();
    };

    cb.on_vote_confidence = [](bool is_no_confidence) {
        PendingRamAction act;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            parl::Bill b;
            b.bill_id = is_no_confidence ? ("NOCONF-" + std::to_string(g_parl.turn)) : ("CONF-" + std::to_string(g_parl.turn));
            b.title = is_no_confidence ? "Wotum Nieufnosci wobec Rzadu" : "Wotum Zaufania dla Rzadu";
            b.type = is_no_confidence ? parl::BillType::NO_CONFIDENCE : parl::BillType::CONFIDENCE;
            b.ideology = {0, 0, 0, 0, 0, 0};
            auto res = g_parl.execute_vote(b, parl::MajorityRule::ABS_MAJORITY, false);
            act.trigger_election = res.gov_collapsed;
            g_parl.status_banner = res.gov_collapsed
                ? "RZAD UPADL! Wybory przedterminowe — nacisnij Nastepna Tura."
                : ("Rzad utrzymal wiekszosc (" + std::to_string(res.for_votes) + " ZA / " + std::to_string(res.against_votes) + " PRZECIW).");
        }
        if (act.trigger_election)
            execute_ram_action_on_main_thread(act);
    };

    cb.on_toggle_coalition = [](int p_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.form_or_break_coalition(static_cast<size_t>(p_idx), g_bridge, msg);
    };

    cb.on_reroll_seats = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.reroll_seats_paid(g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_cycle_whip = [](int p_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (p_idx < 0 || p_idx >= static_cast<int>(g_parl.parties.size())) return;
        auto& p = g_parl.parties[p_idx];
        if (p.status != parl::PartyStatus::GOV_LEAD && p.status != parl::PartyStatus::COALITION) return;
        p.whip = (p.whip == parl::WhipLevel::THREE_LINE) ? parl::WhipLevel::TWO_LINE
               : (p.whip == parl::WhipLevel::TWO_LINE) ? parl::WhipLevel::ONE_LINE : parl::WhipLevel::THREE_LINE;
        g_parl.save_state();
        g_parl.status_banner = "Zmieniono dyscypline partii " + p.name;
    };

    cb.on_send_concession = [](int p_idx, parl::ConcessionType ctype) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.apply_concession(p_idx, ctype, g_bridge, msg);
    };

    cb.on_amend_bill = [](int ready_idx, int kind) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.apply_bill_amendment(ready_idx, kind, g_bridge, msg);
    };

    cb.on_sanction_rebels = [](int p_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.sanction_rebels(p_idx, g_bridge, msg);
    };

    cb.on_cancel_active_policy = [](const std::string& policy_id) {
        if (policy_id.empty()) return;
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        uintptr_t pol_ptr = resolve_policy_ptr(0, policy_id);
        engine::LivePolicy lp;
        if (!pol_ptr || !g_bridge.read_policy(pol_ptr, lp) || lp.active == 0) return;
        int cancel_pc = g_parl.policy_cancel_pc(lp.name);
        if (g_bridge.get_pc() < static_cast<float>(cancel_pc)) {
            g_parl.status_banner = "Za malo PC na wycofanie " + g_parl.policy_title(lp.name) + " (potrzeba " + std::to_string(cancel_pc) + " PC).";
            return;
        }
        if (cancel_pc > 0) g_bridge.spend_pc(static_cast<float>(cancel_pc));
        g_bridge.write_policy_impl_turns(pol_ptr, 32);
        auto& tr = g_parl.tracked[lp.name];
        if (tr.original_impl_turns <= 0 || tr.original_impl_turns == 32)
            tr.original_impl_turns = g_parl.policy_base_impl(lp.name, 2);
        tr.pending_sejm = true;
        g_parl.stage_or_queue_bill(lp, parl::BillType::REPEAL_POLICY, lp.val, 0.0f, cancel_pc, false);
        g_parl.save_state();
        g_parl.status_banner = "Przygotowano wycofanie (Cancel Policy): " + g_parl.policy_title(lp.name) +
                               " (trafi do Sejmu w kolejnej turze).";
    };

    cb.on_refresh = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.init_or_sync_from_game(g_bridge);
        refresh_policy_baselines_locked();
        g_parl.status_banner = "Zsynchronizowano " + std::to_string(g_parl.tracked.size()) + " polityk z pamiecia gry.";
    };

    cb.on_rescue_negotiate = [](int offer_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.attempt_rescue_coalition(static_cast<size_t>(std::max(0, offer_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_rescue_surrender = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.surrender_rescue_coalition();
        g_ui.mark_dirty();
    };

    cb.on_form_majority = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.form_single_party_majority();
        g_ui.mark_dirty();
    };

    cb.on_form_minority = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.form_minority_government();
        g_ui.mark_dirty();
    };

    cb.on_form_caretaker = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.form_caretaker_government();
        g_ui.mark_dirty();
    };

    cb.on_enter_opposition = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.enter_opposition_mode();
        g_ui.mark_dirty();
    };

    cb.on_set_bill_stance = [](int ready_idx, parl::VoteChoice stance) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (ready_idx >= 0 && ready_idx < static_cast<int>(g_parl.bills.size())) {
            auto& b = g_parl.bills[ready_idx];
            b.gov_stance = stance;
            g_parl.save_state();
            g_ui.mark_dirty();
        }
    };

    cb.on_block_opp_bill = [](int ready_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.block_opposition_bill(static_cast<size_t>(std::max(0, ready_idx)), msg);
    };

    cb.on_regime_reform = [](int action_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.stage_regime_reform_bill(static_cast<size_t>(std::max(0, action_idx)), g_bridge, msg);
    };

    cb.on_regime_decree = [](int action_idx) {
        std::string msg;
        PendingRamAction act;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            if (g_parl.enact_regime_decree(static_cast<size_t>(std::max(0, action_idx)), g_bridge, msg)) {
                const auto& ra = g_parl.regime.available_actions[static_cast<size_t>(action_idx)];
                if (!ra.d4_policy_id.empty() && ra.d4_policy_targ >= 0.0f) {
                    act.is_pass = true;
                    act.policy_id = ra.d4_policy_id;
                    act.pol_ptr = resolve_policy_ptr(0, ra.d4_policy_id);
                    engine::LivePolicy lp_chk;
                    bool is_act = (act.pol_ptr != 0 && g_bridge.read_policy(act.pol_ptr, lp_chk) && lp_chk.active != 0);
                    act.bill_type = is_act ? parl::BillType::AMEND_POLICY : parl::BillType::NEW_POLICY;
                    act.target_val = ra.d4_policy_targ;
                    act.orig_impl_turns = 2;
                    auto& tr = g_parl.tracked[ra.d4_policy_id];
                    tr.name = ra.d4_policy_id;
                    tr.ptr = act.pol_ptr;
                    tr.committed_active = 1;
                    tr.committed_val = ra.d4_policy_targ;
                    tr.committed_targ = ra.d4_policy_targ;
                }
            }
        }
        if (act.is_pass) execute_ram_action_on_main_thread(act);
    };

    cb.on_resolve_crisis = [](int choice) {
        bool trig_gameover = false;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            std::string msg;
            g_parl.resolve_regime_crisis(choice, g_bridge, msg, trig_gameover);
            if (!g_parl.regime.pending_crisis_modal)
                g_ui.mark_dirty();
        }
        if (trig_gameover) {
            g_bridge.trigger_snap_election();
        }
    };

    cb.on_ban_party = [](int p_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.ban_or_unban_party(static_cast<size_t>(std::max(0, p_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_resolve_demand = [](bool accept) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.resolve_coalition_demand(accept, g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_dissolve_parliament = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.dissolve_parliament(g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_appoint_pm = [](int p_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.appoint_prime_minister(static_cast<size_t>(std::max(0, p_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_toggle_emergency = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.toggle_emergency_state(g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_judicial_decision = [](bool ignore_court) {
        PendingRamAction act;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            std::string msg;
            bool apply_ram = false;
            auto blk = g_parl.pending_judicial_block;
            if (g_parl.resolve_judicial_block(ignore_court, g_bridge, msg, apply_ram) && apply_ram) {
                act.is_pass = true;
                act.policy_id = blk.policy_id;
                act.pol_ptr = resolve_policy_ptr(blk.sim_ptr, blk.policy_id);
                engine::LivePolicy lp_chk;
                bool is_act = (act.pol_ptr != 0 && g_bridge.read_policy(act.pol_ptr, lp_chk) && lp_chk.active != 0);
                act.bill_type = is_act ? parl::BillType::AMEND_POLICY : parl::BillType::NEW_POLICY;
                act.target_val = blk.target_slider;
                act.orig_impl_turns = std::max(1, blk.orig_impl_turns);
                g_parl.pending_judicial_block.active = false;
                auto& tr = g_parl.tracked[blk.policy_id];
                tr.name = blk.policy_id;
                tr.ptr = act.pol_ptr;
                tr.committed_active = 1;
                tr.committed_val = blk.target_slider;
                tr.committed_targ = blk.target_slider;
            }
            g_ui.mark_dirty();
        }
        if (act.is_pass) execute_ram_action_on_main_thread(act);
    };

    cb.on_exec_veto = [](bool veto) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (!g_parl.pending_exec_veto.active) return;
        std::string msg;
        bool apply_ram = false;
        if (g_parl.resolve_exec_veto(veto, g_bridge, msg, apply_ram)) {
            if (apply_ram) {
                const auto& b = g_parl.pending_exec_veto.bill;
                PendingRamAction pact;
                pact.is_pass = true;
                pact.policy_id = b.policy_id;
                pact.pol_ptr = resolve_policy_ptr(b.sim_ptr, b.policy_id);
                engine::LivePolicy lp_chk;
                bool is_act = (pact.pol_ptr != 0 && g_bridge.read_policy(pact.pol_ptr, lp_chk) && lp_chk.active != 0);
                pact.bill_type = is_act ? parl::BillType::AMEND_POLICY : parl::BillType::NEW_POLICY;
                pact.target_val = b.target_slider;
                pact.orig_impl_turns = std::max(1, b.original_impl_turns);
                auto& tr = g_parl.tracked[b.policy_id];
                tr.name = b.policy_id;
                tr.ptr = pact.pol_ptr;
                tr.committed_active = 1;
                tr.committed_val = b.target_slider;
                tr.committed_targ = b.target_slider;
                g_queued_turn_ram_actions.push_back(std::move(pact));
            }
            g_parl.pending_exec_veto.active = false;
            if (veto && !apply_ram && !g_parl.bills.empty() && g_parl.bills.back().is_veto_override)
                g_ui.active_tab = 0; // Przejdz do USTAWY, aby przeglosowac odrzucenie weta
            g_parl.save_state();
        }
        g_ui.mark_dirty();
    };

    cb.on_fast_track_bill = [](int ready_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.fast_track_bill(static_cast<size_t>(std::max(0, ready_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_assign_minister = [](int slot_idx, int party_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.assign_cabinet_minister(static_cast<size_t>(std::max(0, slot_idx)),
                                       static_cast<size_t>(std::max(0, party_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_change_electoral_system = [](int sys_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.electoral_system = static_cast<parl::ElectoralSystem>(std::clamp(sys_idx, 0, 2));
        auto live_parties = g_bridge.read_parties_and_voters();
        if (!live_parties.empty())
            g_parl.build_chamber_from_parties(live_parties, g_bridge.get_turn(), false, true, false, nullptr);
        g_parl.status_banner = "Zmieniono ordynacje wyborcza w Sejmie!";
        g_ui.mark_dirty();
    };

    cb.on_edit_const_draft = [](int field, int delta) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        auto& cd = g_parl.regime.const_draft;
        if (field == 0) {
            static const char* kRegOrder[] = {
                "PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY", "CONSTITUTIONAL_MONARCHY",
                "HYBRID_REGIME", "AUTHORITARIAN_REPUBLIC", "ONE_PARTY_STATE",
                "SOCIALIST_STATE", "COMMUNIST_STATE", "FASCIST_STATE",
                "MILITARY_JUNTA", "ABSOLUTE_MONARCHY", "DICTATORSHIP"
            };
            int cur = 0;
            for (int i = 0; i < 12; ++i) if (cd.target_regime_id == kRegOrder[i]) { cur = i; break; }
            cur = (cur + delta + 12) % 12;
            cd.target_regime_id = kRegOrder[cur];
        } else if (field == 1) cd.rule_social = (cd.rule_social + delta + 4) % 4;
        else if (field == 2) cd.rule_economic = (cd.rule_economic + delta + 4) % 4;
        else if (field == 3) cd.rule_security = (cd.rule_security + delta + 4) % 4;
        else if (field == 4) cd.rule_constitution = (cd.rule_constitution + delta + 4) % 4;
        else if (field == 5) cd.electoral_system = (cd.electoral_system + delta + 3) % 3;
        else if (field == 6) cd.judiciary_mode = (cd.judiciary_mode + delta + 3) % 3;
        else if (field == 7) {
            static const int kTerms[] = {12, 16, 20, 0};
            int cur = 1;
            for (int i = 0; i < 4; ++i) if (cd.term_length_turns == kTerms[i]) { cur = i; break; }
            cd.term_length_turns = kTerms[(cur + delta + 4) % 4];
        } else if (field == 8) cd.decree_mode = (cd.decree_mode + delta + 3) % 3;
        else if (field == 9) {
            static const int kThresh[] = {0, 3, 5, 8};
            int cur = 2;
            for (int i = 0; i < 4; ++i) if (cd.electoral_threshold_pct == kThresh[i]) { cur = i; break; }
            cd.electoral_threshold_pct = kThresh[(cur + delta + 4) % 4];
        } else if (field == 10) cd.veto_power = (cd.veto_power + delta + 3) % 3;
        else if (field == 11) cd.debt_limit_mode = (cd.debt_limit_mode + delta + 3) % 3;
        else if (field == 12) cd.rpp_constitutional = (cd.rpp_constitutional + delta + 3) % 3;
        else if (field == 13) cd.media_freedom_mode = (cd.media_freedom_mode + delta + 3) % 3;
        else if (field == 14) cd.local_autonomy_mode = (cd.local_autonomy_mode + delta + 3) % 3;
        else if (field == 15) cd.upper_chamber_mode = (cd.upper_chamber_mode + delta + 3) % 3;
        else if (field == 16) cd.emergency_approval = (cd.emergency_approval + delta + 3) % 3;
        else if (field == 17) cd.party_ban_clause = (cd.party_ban_clause + delta + 3) % 3;
        else if (field == 18) cd.default_bill_impl_turns = std::clamp(cd.default_bill_impl_turns + delta, 1, 6);
        else if (field == 19) {
            static const int kMaxB[] = {0, 3, 5, 8};
            int cur = 0;
            for (int i = 0; i < 4; ++i) if (cd.max_bills_per_turn == kMaxB[i]) { cur = i; break; }
            cd.max_bills_per_turn = kMaxB[(cur + delta + 4) % 4];
        } else if (field == 20) {
            static const int kQuorum[] = {25, 33, 50, 60};
            int cur = 2;
            for (int i = 0; i < 4; ++i) if (cd.quorum_pct == kQuorum[i]) { cur = i; break; }
            cd.quorum_pct = kQuorum[(cur + delta + 4) % 4];
        } else if (field == 21) cd.committee_role = (cd.committee_role + delta + 3) % 3;
        else if (field == 22) cd.president_selection = (cd.president_selection + delta + 3) % 3;
        else if (field == 23) {
            static const int kCivic[] = {0, 50000, 100000};
            int cur = cd.civic_initiative_threshold <= 0 ? 0 : (cd.civic_initiative_threshold <= 50000 ? 1 : 2);
            cd.civic_initiative_threshold = kCivic[(cur + delta + 3) % 3];
        } else if (field == 24) cd.mp_immunity = (cd.mp_immunity + delta + 3) % 3;
        else if (field == 25) {
            static const int kReview[] = {0, 40, 60, 90};
            int cur = cd.court_review_pct == 0 ? 0 : (cd.court_review_pct <= 40 ? 1 : (cd.court_review_pct <= 60 ? 2 : 3));
            cd.court_review_pct = kReview[(cur + delta + 4) % 4];
        } else if (field == 26) cd.union_rights = (cd.union_rights + delta + 3) % 3;
        else if (field == 27) cd.ownership_model = (cd.ownership_model + delta + 3) % 3;
        else if (field == 28) cd.legal_hierarchy = (cd.legal_hierarchy + delta + 3) % 3;
        else if (field == 29) cd.assembly_freedom = (cd.assembly_freedom + delta + 3) % 3;
        else if (field == 30) cd.senate_veto_mode = (cd.senate_veto_mode + delta + 3) % 3;
        else if (field == 31) cd.constitutional_ratification_mode = (cd.constitutional_ratification_mode + delta + 2) % 2;
        else if (field == 32) cd.presidential_veto_default = (cd.presidential_veto_default + delta + 2) % 2;
        else if (field == 33) cd.debt_brake_pct = (cd.debt_brake_pct == 60) ? 45 : 60;
        else if (field == 34) cd.central_bank_mandate = (cd.central_bank_mandate + delta + 2) % 2;
        else if (field == 35) cd.media_pluralism_guard = (cd.media_pluralism_guard + delta + 2) % 2;
        else if (field == 36) cd.emergency_term_limit = (cd.emergency_term_limit == 3) ? 6 : 3;
        else if (field == 37) cd.tribunal_term_years = (cd.tribunal_term_years == 12) ? 16 : 12;
        else if (field == 38) cd.coalition_stability_clause = (cd.coalition_stability_clause + delta + 2) % 2;
        else if (field == 39) cd.referendum_quorum_hard = (cd.referendum_quorum_hard == 50) ? 30 : 50;
        else if (field == 40) {
            static const int kRQ[] = {30, 40, 50};
            int cur = cd.referendum_quorum_hard <= 30 ? 0 : (cd.referendum_quorum_hard <= 40 ? 1 : 2);
            cd.referendum_quorum_hard = kRQ[(cur + delta + 3) % 3];
        } else if (field == 41) {
            static const int kMT[] = {2, 3, 0};
            int cur = cd.max_terms == 2 ? 0 : (cd.max_terms == 3 ? 1 : 2);
            cd.max_terms = kMT[(cur + delta + 3) % 3];
        } else if (field == 42) cd.veto_threshold_mode = (cd.veto_threshold_mode + delta + 2) % 2;
        else if (field == 43) cd.senate_budget_role = (cd.senate_budget_role + delta + 3) % 3;
        else if (field == 44) cd.const_amend_delay = (cd.const_amend_delay + delta + 2) % 2;
        else if (field == 45) {
            static const int kSz[] = {9, 15, 21};
            int cur = cd.supreme_court_size <= 9 ? 0 : (cd.supreme_court_size <= 15 ? 1 : 2);
            cd.supreme_court_size = kSz[(cur + delta + 3) % 3];
        } else if (field == 46) {
            static const int kTz[] = {9, 15, 21};
            int cur = cd.tribunal_size <= 9 ? 0 : (cd.tribunal_size <= 15 ? 1 : 2);
            cd.tribunal_size = kTz[(cur + delta + 3) % 3];
        } else if (field == 47) cd.head_dissolution_limit = (cd.head_dissolution_limit + delta + 3) % 3;
        else if (field == 48) cd.speech_protection = (cd.speech_protection + delta + 3) % 3;
        else if (field == 49) cd.fiscal_audit_chamber = (cd.fiscal_audit_chamber + delta + 2) % 2;
        g_ui.mark_dirty();
    };

    cb.on_reset_constitution = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.reset_constitution_procedure(msg);
        g_ui.mark_dirty();
    };

    cb.on_submit_constitution = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.stage_new_constitution(g_bridge, msg);
        g_ui.const_modal_open = false;
        g_ui.active_tab = 0;
        g_ui.mark_dirty();
    };

    cb.on_hold_referendum = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        float appr = g_bridge.read_neuron_value("_winning_", 0.52f);
        std::string msg;
        g_parl.hold_constitutional_referendum(appr, g_bridge, msg);
        g_ui.const_modal_open = false;
        g_ui.mark_dirty();
    };

    cb.on_stage_budget = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.stage_budget_bill(g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_stage_project = [](int proj_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.stage_strategic_project(static_cast<size_t>(std::max(0, proj_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_cycle_budget_priority = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        int next_p = (static_cast<int>(g_parl.economy.priority) + 1) % 5;
        g_parl.economy.priority = static_cast<d4gse::econ::BudgetPriority>(next_p);
        g_parl.status_banner = "Zmieniono priorytet budzetowy na: " + g_parl.economy.priority_name_pl() + ".";
        g_parl.save_state();
        g_ui.mark_dirty();
    };

    cb.on_sign_coalition_pact = [](int party_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.sign_coalition_pact(static_cast<size_t>(std::max(0, party_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_form_faction_pact = [](int party_idx, const std::string& faction_id) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.form_faction_pact(static_cast<size_t>(std::max(0, party_idx)), faction_id, g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_minister_no_confidence = [](int slot_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        if (g_parl.stage_minister_no_confidence(slot_idx, msg))
            g_ui.active_tab = 0;
        g_ui.mark_dirty();
    };

    cb.on_constructive_no_confidence = [](int party_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        if (g_parl.stage_constructive_no_confidence(static_cast<size_t>(std::max(0, party_idx)), msg))
            g_ui.active_tab = 0;
        g_ui.mark_dirty();
    };

    cb.on_start_inquiry = [](int slot_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.start_inquiry(slot_idx, g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_activate_doctrine = [](const std::string& doc_id) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (g_parl.regime.activate_doctrine(doc_id)) {
            g_parl.status_banner = "Aktywowano kierunek doktrynalny!";
            g_parl.save_state();
        }
        g_ui.mark_dirty();
    };

    cb.on_toggle_rpp = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.economy.rpp_independent = !g_parl.economy.rpp_independent;
        g_parl.status_banner = g_parl.economy.rpp_independent
            ? "RPP: Przywrocono niezaleznosc banku centralnego."
            : "RPP: Rzad przejal kontrole nad stopami procentowymi!";
        g_parl.save_state();
        g_ui.mark_dirty();
    };

    cb.on_toggle_secret_ballot = [](int ready_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (ready_idx >= 0 && ready_idx < static_cast<int>(g_parl.bills.size())) {
            auto& b = g_parl.bills[ready_idx];
            b.secret_ballot = !b.secret_ballot;
            g_parl.status_banner = b.secret_ballot
                ? "Zarzadzono GLOSOWANIE TAJNE (zniesiono bat klubowy)."
                : "Przywrocono glosowanie imienne.";
            g_parl.save_state();
        }
        g_ui.mark_dirty();
    };

    cb.on_dismiss_event = [](int choice) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.pending_event_modal.active = false;
        g_parl.save_state();
        g_ui.mark_dirty();
    };

    cb.on_president_action = [](int act_id) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.president_action(act_id, g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_presidential_election = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.run_presidential_election(&g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_remove_minister = [](int slot_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.remove_cabinet_minister(static_cast<size_t>(std::max(0, slot_idx)), msg);
        g_ui.mark_dirty();
    };

    cb.on_add_portfolio = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.add_cabinet_portfolio(msg);
        g_ui.mark_dirty();
    };

    cb.on_boost_cabinet_loyalty = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.boost_cabinet_loyalty(g_bridge, msg);
        g_ui.mark_dirty();
    };

    cb.on_court_send = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.send_bill_to_tribunal(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_court_appoint = [](int court_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.appoint_judge_action(court_idx, g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_court_appoint_typed = [](int court_idx, bool independent) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.appoint_judge_typed(court_idx, independent, g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_court_tribunal = [](int slot_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.tribunal_try_minister(slot_idx, g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_court_ignore = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.ignore_court_verdict(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_pres_campaign = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.campaign_for_president(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_head_initiative = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.head_legislative_initiative(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_head_initiative_for = [](const std::string& pid) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.head_legislative_initiative_for(pid, g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_diplomatic_mission = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.diplomatic_sanctions_mission(&g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_fx_intervention = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.intervene_currency_fx(&g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_project_phase2 = [](int proj_idx, int variant) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        if (g_parl.finalize_strategic_project_phase2(static_cast<size_t>(std::max(0, proj_idx)), variant, &g_bridge, msg)) {
            refresh_policy_baselines_locked();
        }
        g_ui.mark_dirty();
    };
    cb.on_gov_press_pres = [](int bill_idx, int dir) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.apply_gov_pressure_on_president(bill_idx, dir, &g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_gov_extra = [](int kind) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.run_gov_extra_action(kind, &g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_pres_extra = [](int kind, int bill_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.run_president_extra_action(kind, bill_idx, &g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_impeach_pres = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.stage_impeach_president(&g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_send_pres_ts = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.send_president_to_tribunal(&g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_impeach_pm = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.stage_impeach_pm(&g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_resolve_protest = [](int mode) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.resolve_protest(mode, &g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_satellite_party = [](int party_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.convert_to_satellite_party(party_idx, &g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_manage_inst = [](int inst_idx, int op) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.manage_institution_action(inst_idx, op, &g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_manage_region = [](int reg_idx, int op) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.manage_region_action(reg_idx, op, &g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_stab_pact = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.sign_stabilization_pact(&g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_convene_rbn = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.convene_rbn(&g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_head_pardon = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.head_pardon_action(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_swap_demand = [](int party_idx, int slot_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.swap_coalition_demand(party_idx, slot_idx, g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_gov_briefing = [](int slot_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.cabinet_briefing_action(static_cast<size_t>(std::max(0, slot_idx)), g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_gov_fast_program = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.accelerate_gov_bill(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_court_review_decree = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.court_review_decree_action(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_court_rule_now = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.court_fast_ruling_action(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_court_audit = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.court_rule_of_law_audit(g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_const_senate = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.advance_constitution_senate(g_bridge, msg);
        g_ui.const_modal_open = false;
        g_ui.active_tab = 0;
        g_ui.mark_dirty();
    };
    cb.on_const_sign = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.sign_new_constitution(g_bridge, msg);
        g_ui.const_modal_open = false;
        g_ui.mark_dirty();
    };
    cb.on_revoke_pres_veto = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.stage_revoke_presidential_veto(g_bridge, msg);
        g_ui.active_tab = 0;
        g_ui.mark_dirty();
    };
    cb.on_senate_amend = [](int bill_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.senate_amend_bill(bill_idx, g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_senate_vote = [](int bill_idx, bool force_reject) {
        PendingRamAction act;
        bool commit_ram = false;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            if (bill_idx < 0 || bill_idx >= static_cast<int>(g_parl.bills.size())) return;
            const auto bill = g_parl.bills[static_cast<size_t>(bill_idx)];
            std::string msg;
            bool passed_senate = false;
            if (!g_parl.senate_vote_bill(bill_idx, force_reject, msg, passed_senate)) return;
            if (passed_senate) {
                auto vr = g_parl.estimate_veto_risk(bill);
                const bool player_head = !g_parl.player_party_id.empty() && g_parl.regime.head_of_state_party_id == g_parl.player_party_id;
                uint32_t vh = 2166136261u ^ g_parl.campaign_seed ^ static_cast<uint32_t>(g_parl.turn * 16777619u);
                for (unsigned char ch : bill.policy_id) { vh ^= ch; vh *= 16777619u; }
                const int roll = static_cast<int>(vh % 100u);
                if (vr.prob_pct >= 20 && (player_head || roll < vr.prob_pct)) {
                    g_parl.pending_exec_veto.active = true;
                    g_parl.pending_exec_veto.bill = bill;
                    g_parl.pending_exec_veto.summary = g_parl.build_veto_summary(bill, vr, player_head);
                    g_ui.panel_open = true;
                } else {
                    act.pol_ptr = bill.sim_ptr;
    if (act.pol_ptr == 0 && !bill.policy_id.empty() &&
        (bill.type == parl::BillType::NEW_POLICY || bill.type == parl::BillType::AMEND_POLICY || bill.type == parl::BillType::REPEAL_POLICY)) {
        act.pol_ptr = resolve_policy_ptr(0, bill.policy_id);
    }
                    act.policy_id = bill.policy_id;
                    act.bill_type = bill.type;
                    act.old_val = bill.current_slider;
                    act.target_val = bill.target_slider;
                    act.orig_impl_turns = std::max(1, bill.original_impl_turns);
                    act.is_pass = true;
                    commit_ram = true;
                    auto& tr = g_parl.tracked[bill.policy_id];
                    tr.pending_sejm = false;
                    tr.committed_active = (bill.type == parl::BillType::REPEAL_POLICY) ? 0 : 1;
                    tr.committed_val = (bill.type == parl::BillType::REPEAL_POLICY) ? 0.0f : bill.target_slider;
                    tr.committed_targ = tr.committed_val;
                }
                g_parl.bills.erase(g_parl.bills.begin() + bill_idx);
            }
            g_parl.save_state();
        }
        if (commit_ram) execute_ram_action_on_main_thread(act);
        g_ui.mark_dirty();
    };
    cb.on_campaign_action = [](int kind) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.run_campaign_action(kind, g_bridge, msg);
        g_ui.mark_dirty();
    };
    // P2: inicjatywy obywatelskie (ACT_CIVIC_INITIATIVES_* w ui.hpp).
    cb.on_civic_support = [](int initiative_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        if (initiative_idx >= 0)
            g_parl.support_initiative(static_cast<size_t>(initiative_idx), g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_civic_defeat = [](int initiative_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        if (initiative_idx >= 0)
            g_parl.defeat_initiative(static_cast<size_t>(initiative_idx), g_bridge, msg);
        g_ui.mark_dirty();
    };
    // SP-3: debata plenarna (ACT_DEBATE_PLENARY=255, sub_index w ui.hpp).
    cb.on_debate_plenary_run = [](int strategy) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.on_debate_plenary_run(strategy, g_bridge, msg);
        g_ui.mark_dirty();
    };
    cb.on_debate_plenary_close = []() {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.on_debate_plenary_close();
        g_ui.mark_dirty();
    };
    // P5: referenda ustawowe (ACT_REFERENDUM_START=216 / BOOST=217 w ui.hpp).
    cb.on_referendum_start = [](int bill_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.start_bill_referendum(bill_idx, g_bridge, false, msg);
        g_parl.status_banner = msg;
        g_ui.mark_dirty();
    };
    cb.on_referendum_boost = [](int bill_idx) {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        std::string msg;
        g_parl.boost_bill_referendum(bill_idx, g_bridge, msg);
        g_parl.status_banner = msg;
        g_ui.mark_dirty();
    };
    return cb;
}

void scale_mouse_to_vp(int lx, int ly, int& out_x, int& out_y) {
    if (g_win_w > 0 && g_win_h > 0 && g_draw_w > 0 && g_draw_h > 0) {
        out_x = static_cast<int>(std::lround(static_cast<double>(lx) * g_draw_w / g_win_w));
        out_y = static_cast<int>(std::lround(static_cast<double>(ly) * g_draw_h / g_win_h));
    } else {
        out_x = lx;
        out_y = ly;
    }
}

int __cdecl hooked_poll_event(void* ev) {
    g_bridge.bind_main_thread();
    if (!g_orig_poll_event) return 0;
    int got = g_orig_poll_event(ev);
    if (!got || !ev || g_turn_in_progress) return got;

    uint32_t type = *reinterpret_cast<uint32_t*>(ev);

    if (type == 0x300 /* SDL_KEYDOWN */) {
        int32_t sym = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(ev) + 20);
        if (sym == 0x40000042 /* SDLK_F9 */) {
            if (g_bridge.is_in_campaign()) {
                g_ui.panel_open = !g_ui.panel_open;
                g_ui.mark_dirty();
            }
            return 0;
        }
        if (sym == 27 /* ESC */ && g_ui.panel_open) {
            // Nie zamykaj modala formowania rzadu: ekran gry jest wstrzymany
            // i gracz nie mialby zadnego przycisku kontynuacji.
            bool locked = (g_deferred_election_screen_ptr != 0);
            {
                std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                locked = locked || g_parl.rescue_state == parl::RescueState::NEGOTIATING ||
                         g_parl.regime.pending_crisis_modal;
            }
            if (!locked) {
                g_ui.panel_open = false;
                g_ui.mark_dirty();
            }
            return 0;
        }
        if (g_ui.panel_open) {
            bool modal_locked = (g_deferred_election_screen_ptr != 0);
            if (!modal_locked) {
                std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                modal_locked = g_parl.rescue_state == parl::RescueState::NEGOTIATING ||
                               g_parl.regime.pending_crisis_modal ||
                               g_parl.pending_judicial_block.active ||
                               g_parl.pending_exec_veto.active;
            }
            if (!modal_locked) {
                if (sym == 9 /* TAB */ || sym == 0x40000051 /* DOWN */) {
                    g_ui.active_tab = (g_ui.active_tab + 1) % 11;
                    g_ui.mark_dirty();
                } else if (sym == 0x40000052 /* UP */) {
                    g_ui.active_tab = (g_ui.active_tab + 10) % 11;
                    g_ui.mark_dirty();
                }
            }
            return 0;
        }
        return got;
    }

    if (type == 0x403 /* SDL_MOUSEWHEEL */) {
        if (g_ui.panel_open) {
            int32_t wheel_y = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(ev) + 20);
            g_ui.handle_mouse_wheel(wheel_y);
            return 0;
        }
        return got;
    }

    if (type != 0x400 && type != 0x401 && type != 0x402)
        return got;

    int lx = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(ev) + 20);
    int ly = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(ev) + 24);
    int vx = 0, vy = 0;
    scale_mouse_to_vp(lx, ly, vx, vy);

    if (g_ui.panel_open) {
        if (type == 0x400) {
            g_ui.handle_mouse_move(vx, vy);
        } else if (type == 0x401) {
            auto cb = make_callbacks();
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            if (g_ui.handle_click(vx, vy, g_parl, cb)) {
                g_parl.save_state();
            }
        }
        return 0;
    }

    if (g_bridge.is_in_campaign()) {
        auto tr = g_bridge.get_top_bar_rects(g_draw_w, g_draw_h);
        if (tr.valid) {
            bool over = (vx >= tr.btn_x0 && vx <= tr.btn_x1 && vy >= tr.btn_y0 && vy <= tr.btn_y1);
            if (over != g_ui.tile_hovered) {
                g_ui.tile_hovered = over;
                g_ui.tile_dirty = true;
            }
            if (over) {
                if (type == 0x401 /* SDL_MOUSEBUTTONDOWN */) {
                    {
                        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                        g_parl.init_or_sync_from_game(g_bridge);
                        refresh_policy_baselines_locked();
                    }
                    g_ui.panel_open = true;
                    g_ui.mark_dirty();
                }
                return 0;
            }
        }
    }
    return got;
}

// Wstrzymany ekran wynikow wyborow musi zostac zwolniony dokladnie raz,
// niezaleznie od tego, czy gra chwilowo raportuje kampanie. Ekran wynikow ma
// inny tryb GUI niz mapa/kampania, wiec warunek is_in_campaign() nie moze
// decydowac o tym, czy gracz dostanie przycisk dalej.
static void resolve_deferred_election_screen() {
    if (g_deferred_election_screen_ptr == 0) return;
    parl::RescueState rstate = parl::RescueState::IDLE;
    parl::GovernmentStatus gstatus = parl::GovernmentStatus::SINGLE_PARTY_MAJORITY;
    uintptr_t rpartner = 0;
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        rstate = g_parl.rescue_state;
        gstatus = g_parl.gov_status;
        rpartner = g_parl.rescue_partner_ptr;
    }
    // Dopoki ekran gry jest wstrzymany, modal musi byc widoczny.
    if (rstate == parl::RescueState::NEGOTIATING && !g_ui.panel_open) {
        g_ui.panel_open = true;
        g_ui.mark_dirty();
    }
    if (rstate != parl::RescueState::RESOLVED_WIN && rstate != parl::RescueState::RESOLVED_LOSS)
        return;
    uintptr_t scr = g_deferred_election_screen_ptr.exchange(0);
    if (rstate == parl::RescueState::RESOLVED_WIN) {
        if (gstatus == parl::GovernmentStatus::MAJORITY_COALITION && rpartner >= 0x10000) {
            g_bridge.override_election_coalition(rpartner);
            log_line("D4GSE FormingGov: Coalition WON! partner=" + std::to_string(rpartner));
        } else {
            // Ustaw outcome=1 (WIN) i partner=0: w FUN_004ffef0 outcome<=0 pomija pokazanie przycisku Kontynuuj.
            g_bridge.override_election_continue(1, 0);
            log_line("D4GSE FormingGov: Resolved by mod (status=" +
                     std::to_string(static_cast<int>(gstatus)) + "); native flow suppressed.");
        }
    } else {
        log_line("D4GSE FormingGov: Resigned -> Proceeding to Game Over.");
    }
    g_ui.panel_open = false;
    auto orig = reinterpret_cast<FnElectionScreenFinish>(g_hook_election_screen_finish.trampoline());
    g_election_screen_released = true;
    safe_call_fast1(reinterpret_cast<uintptr_t>(orig), scr);
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        g_parl.rescue_state = parl::RescueState::IDLE;
        g_parl.election_flow = parl::ElectionFlowState::IDLE;
    }
    g_need_post_turn_sync = true;
}

void __cdecl hooked_swap_window(void* window) {
    g_bridge.bind_main_thread();
    g_sdl_window = window;
    HMODULE sdl = GetModuleHandleA("SDL2.dll");
    if (sdl) {
        if (!g_sdl_get_window_size)
            g_sdl_get_window_size = reinterpret_cast<SDL_GetWindowSize_Fn>(GetProcAddress(sdl, "SDL_GetWindowSize"));
        if (!g_sdl_get_drawable_size)
            g_sdl_get_drawable_size = reinterpret_cast<SDL_GL_GetDrawableSize_Fn>(GetProcAddress(sdl, "SDL_GL_GetDrawableSize"));
    }
    if (g_sdl_window && g_sdl_get_window_size) g_sdl_get_window_size(g_sdl_window, &g_win_w, &g_win_h);
    if (g_sdl_window && g_sdl_get_drawable_size) g_sdl_get_drawable_size(g_sdl_window, &g_draw_w, &g_draw_h);
    if (g_draw_w <= 0 || g_draw_h <= 0) { g_draw_w = g_win_w; g_draw_h = g_win_h; }

    g_ui.init_gdiplus();

    static bool top_relayout_once = false;
    {
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        bool in_camp = g_bridge.is_in_campaign() || g_deferred_election_screen_ptr != 0;
        if (g_parl.check_election_flow_watchdog(GetTickCount64(), g_bridge.get_turn(), in_camp)) {
            // Nie zeruj wskaznika ekranu: zwolni go resolve_deferred_election_screen().
            // Wczesniejsze zerowanie zostawialo gracza na ekranie wynikow bez wyjscia.
            g_ui.mark_dirty();
        }
    }
    if (!g_turn_in_progress && (g_bridge.is_in_campaign() || g_deferred_election_screen_ptr != 0)) {
        if (g_bridge.is_in_campaign())
            poll_command_queue_on_main_thread();
        resolve_deferred_election_screen();
        std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
        if (g_bridge.is_in_campaign()) {
        if (g_pending_election_sync.exchange(false) && g_deferred_election_screen_ptr == 0) {
            auto live_parties = g_bridge.read_parties_and_voters();
            auto e_info = g_bridge.read_election_outcome();
            if (!live_parties.empty() && e_info.total_votes > 0) {
                g_parl.gov_collapsed = false;
                g_parl.failed_gov_bills = 0;
                g_parl.coalition_friction = 0;
                g_parl.build_chamber_from_parties(live_parties, g_bridge.get_turn(), false, true, true, &e_info);
                g_ui.mark_dirty();
            }
        }
        std::vector<PendingRamAction> post_turn_ram_acts;
        if (g_need_post_turn_sync.exchange(false)) {
            {
                std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                for (auto& qa : g_queued_turn_ram_actions)
                    post_turn_ram_acts.push_back(std::move(qa));
                g_queued_turn_ram_actions.clear();
                g_parl.init_or_sync_from_game(g_bridge);
            refresh_policy_baselines_locked();

            // Phase 3: read live D4 telemetry and step RegimeEngine + Opposition bills
            auto live_pols = g_bridge.read_all_policies();
            d4gse::regime::TurnTelemetry tel;
            tel.gdp = g_bridge.read_neuron_value("GDP", 0.55f);
            tel.unemployment = g_bridge.read_neuron_value("Unemployment", 0.20f);
            tel.crime = g_bridge.read_neuron_value("CrimeRate", 0.25f);
            tel.corruption = g_bridge.read_neuron_value("Corruption", 0.20f);
            tel.approval = g_bridge.read_neuron_value("_winning_", 0.52f);
            // Urealnienie poparcia 70-80%: miekki opor powyzej 62% (zmeczenie wladza + krytyka mediow)
            if (tel.approval > 0.62f) {
                const float media_factor = (g_parl.regime.media_freedom_mode == 0) ? 0.14f : 0.06f;
                const float drag = std::min(0.035f, (tel.approval - 0.62f) * media_factor);
                if (drag > 0.001f) g_bridge.apply_neuron_delta("_winning_", -drag);
            }
            for (const auto& lp : live_pols) {
                if (lp.name == "JudiciaryIndependence" && lp.active) tel.jud_indep_policy = lp.val;
                else if (lp.name == "PressFreedom" && lp.active) tel.press_free_policy = lp.val;
                else if (lp.name == "MilitarySpending" && lp.active) tel.mil_spending_policy = lp.val;
                else if ((lp.name == "ArmedPolice" || lp.name == "Curfews" || lp.name == "SecretCourts") && lp.active)
                    tel.sec_repression_policy = std::max(tel.sec_repression_policy, lp.val);
            }
            tel.gov_collapsed = g_parl.gov_collapsed;
            tel.failed_gov_bills = g_parl.failed_gov_bills;
            tel.coalition_stability = g_parl.evaluate_stability().score;
            tel.patriot_happy = g_bridge.read_neuron_value("Patriot", 0.50f);
            tel.union_happy = g_bridge.read_neuron_value("TradeUnionist", 0.50f);
            tel.cap_happy = g_bridge.read_neuron_value("Capitalist", 0.50f);
            tel.lib_happy = g_bridge.read_neuron_value("Liberal", 0.50f);
            g_parl.regime.step_turn(tel);
            g_parl.step_opposition_boycott();
            g_parl.step_protests(&g_bridge);
            g_parl.step_stability_and_pacts_extra();
            // Constitutional social/economic rules are small, recurring nudges to
            // confirmed Democracy 4 simulation groups, applied only on the game thread.
            if (g_parl.union_rights != 1)
                g_bridge.apply_neuron_delta("TradeUnionist", (g_parl.union_rights == 2 ? 0.0010f : -0.0010f));
            if (g_parl.ownership_model != 1) {
                const float market_delta = (g_parl.ownership_model == 0 ? 0.0007f : -0.0007f);
                g_bridge.apply_neuron_delta("Capitalist", market_delta);
                g_bridge.apply_neuron_delta("ForeignInvestment", market_delta);
            }
            if (g_parl.assembly_freedom != 2)
                g_bridge.apply_neuron_delta("Democracy", (g_parl.assembly_freedom == 1 ? -0.0010f : -0.0030f));
            if (g_parl.regime.pending_crisis_modal)
                g_ui.panel_open = true;
            g_parl.maybe_generate_opposition_bill(live_pols);
            g_parl.maybe_generate_government_and_opp_initiatives(live_pols);
            g_parl.step_ai_opposition_senate();
            {
                std::string ai_pid; uintptr_t ai_ptr = 0; float ai_targ = 0.0f;
                g_parl.step_ai_government_turn(live_pols, ai_pid, ai_ptr, ai_targ);
            }
            g_parl.maybe_generate_coalition_demand(live_pols);
            g_parl.maybe_trigger_scandal_and_crossbench(tel.corruption);
            g_parl.sync_bans_from_policies(live_pols);
            g_parl.spawn_civic_initiatives(g_parl.turn); // P2: spawn nie daje podpisow w turze wejscia
            g_parl.step_civic_initiatives(live_pols);
            g_parl.step_bill_referendums(g_bridge); // P5
            g_parl.step_debate_plenary(); // SP-3: wygaśnięcie debaty plenartej po głosowaniach tury
            g_parl.maybe_party_split();
            g_parl.step_lobbying();
            g_parl.step_inquiries_and_pacts(tel.corruption);
            g_parl.step_president_ai(g_parl.turn, live_pols, g_bridge); // P7
            for (const auto& eff : g_parl.courts.drain_neuron_effects())
                g_bridge.apply_neuron_delta(eff.first, eff.second);
            for (const auto& ruling : g_parl.courts.drain_policy_reversals()) {
                PendingRamAction reversal;
                reversal.policy_id = ruling.policy_id;
                reversal.pol_ptr = resolve_policy_ptr(0, ruling.policy_id);
                if (ruling.partial_strike && reversal.pol_ptr != 0) {
                    engine::LivePolicy lp_cur{};
                    float cur_v = g_bridge.read_policy(reversal.pol_ptr, lp_cur) ? lp_cur.val : 0.6f;
                    reversal.is_veto = false;
                    reversal.is_pass = true;
                    reversal.bill_type = parl::BillType::AMEND_POLICY;
                    reversal.old_val = cur_v;
                    reversal.target_val = std::max(0.10f, cur_v * 0.60f);
                    reversal.orig_impl_turns = 1;
                } else {
                    reversal.is_veto = true;
                    reversal.bill_type = static_cast<parl::BillType>(std::clamp(ruling.policy_bill_type, 0, 4));
                    reversal.old_val = ruling.previous_slider;
                }
                post_turn_ram_acts.push_back(std::move(reversal));
            }
            if (g_parl.consume_court_ordered_election()) {
                g_parl.save_state();
                g_bridge.trigger_snap_election();
                g_ui.mark_dirty();
            }
            if (g_parl.pending_event_modal.active)
                g_ui.panel_open = true;
            // Realny dlug z gry. PublicDebt/_effectivedebt_ sa zwykle znormalizowane
            // przez DEBT_TO_GDP_MAX (2.5); heurystyka rozpoznaje tez skale procentowa.
            const float ed = g_bridge.read_neuron_value("_effectivedebt_", -1.0f);
            const float pd = g_bridge.read_neuron_value("PublicDebt", -1.0f);
            float debt_ratio = -1.0f;
            if (pd >= 0.0f) debt_ratio = pd * 2.5f;
            else if (ed >= 0.0f) debt_ratio = ed * 2.5f;
            if (ed >= 0.0f && pd >= 0.0f && ed > pd * 1.6f)
                debt_ratio = ed; // _effectivedebt_ jest juz udzialem PKB
            if (debt_ratio < 0.0f) debt_ratio = 0.45f;
            float debt_v = std::clamp(debt_ratio, 0.0f, 2.5f);
            log_line("EconRead: _effectivedebt_=" + std::to_string(ed) + " PublicDebt=" + std::to_string(pd) +
                     " -> dlug/PKB=" + std::to_string(debt_v * 100.0f) + "%");
            float infl_v = g_bridge.read_neuron_value("Inflation", 0.20f);
            g_parl.economy.step_turn(tel.gdp, tel.unemployment, debt_v, infl_v,
                                     g_parl.regime.current_regime_id, g_parl.collect_active_policy_ids(),
                                     g_parl.regime.international_sanctions, g_parl.regime.regime_stability);
            {
                auto wb = g_parl.economy.compute_macro_writeback();
                g_bridge.apply_neuron_delta("GDP", wb.gdp_delta);
                g_bridge.apply_neuron_delta("Inflation", wb.inflation_delta);
                g_bridge.apply_neuron_delta("Unemployment", wb.unemployment_delta);
                // Paraliż budżetowy (Shutdown) po odrzuceniu budżetu
                if (!g_parl.economy.last_budget_passed) {
                    const float shut_pen = (g_parl.budget_shutdown_turns >= 2) ? -0.025f : -0.015f;
                    g_bridge.apply_neuron_delta("GDP", shut_pen);
                    g_bridge.apply_neuron_delta("Stability", -0.015f);
                    g_parl.regime.regime_legitimacy = std::max(0, g_parl.regime.regime_legitimacy - 3);
                }
                // Trwale podtrzymywanie offsetow ustrojowych co ture (aby silnik D4 nie nadpisal wplywu ustroju)
                if (g_parl.regime.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_FULL) {
                    g_bridge.apply_neuron_delta("Liberal", -0.004f);
                    g_bridge.apply_neuron_delta("Patriot", +0.004f);
                } else if (g_parl.regime.current_def().election_mode == d4gse::regime::ElectionMode::ELECTIONS_FREE) {
                    g_bridge.apply_neuron_delta("Liberal", +0.002f);
                }
                // Synchronizacja 14-kategorialnej matrycy budzetowej z neuronami D4
                const float health_d = (g_parl.economy.budget_alloc_pct[0] - 14.0f) * 0.0005f;
                const float edu_d = (g_parl.economy.budget_alloc_pct[1] - 12.0f) * 0.0005f;
                const float sec_d = (g_parl.economy.budget_alloc_pct[2] - 8.0f) * 0.0005f;
                if (std::fabs(health_d) > 0.0005f) g_bridge.apply_neuron_delta("Health", health_d);
                if (std::fabs(edu_d) > 0.0005f) g_bridge.apply_neuron_delta("Education", edu_d);
                if (std::fabs(sec_d) > 0.0005f) g_bridge.apply_neuron_delta("CrimeRate", -sec_d);

                // Wplyw afer ministerialnych i serii wet na natywne poparcie (_winning_) i korupcje w D4
                int active_scandals = 0;
                for (const auto& sl : g_parl.cabinet) {
                    if (sl.scandal_active) ++active_scandals;
                }
                if (active_scandals > 0) {
                    g_bridge.apply_neuron_delta("_winning_", -0.010f * static_cast<float>(active_scandals));
                    g_bridge.apply_neuron_delta("Corruption", +0.008f * static_cast<float>(active_scandals));
                    g_parl.regime.pm_approval = std::max(5, g_parl.regime.pm_approval - 2 * active_scandals);
                }
                if (g_parl.regime.exec_conflict.veto_streak > 0) {
                    float vs = static_cast<float>(std::min(5, g_parl.regime.exec_conflict.veto_streak));
                    g_bridge.apply_neuron_delta("_winning_", -0.005f * vs);
                    g_bridge.apply_neuron_delta("Stability", -0.005f * vs);
                }
            }
            if (g_parl.economy.budget_turns_left == 0 && !g_parl.economy.budget_bill_pending) {
                std::string bmsg;
                g_parl.stage_budget_bill(g_bridge, bmsg);
            }
            // Realne konsekwencje ustroju i sankcji na neurony Democracy 4
            {
                const auto& rdef_w = g_parl.regime.current_def();
                float dem_delta = 0.0f;
                if (rdef_w.election_mode == d4gse::regime::ElectionMode::ELECTIONS_FREE && g_parl.regime.institutions[1].independence() >= 55)
                    dem_delta += 0.008f;
                if (rdef_w.allows_party_ban || !g_parl.banned_party_ids.empty())
                    dem_delta -= 0.015f;
                if (rdef_w.election_mode == d4gse::regime::ElectionMode::ELECTIONS_SUSPENDED)
                    dem_delta -= 0.025f;
                if (std::fabs(dem_delta) > 1e-4f)
                    g_bridge.apply_neuron_delta("Democracy", dem_delta);

                if (g_parl.regime.international_sanctions > 25) {
                    float s_pen = -std::clamp((g_parl.regime.international_sanctions - 25) * 0.0005f, 0.0f, 0.03f);
                    g_bridge.apply_neuron_delta("ForeignRelations", s_pen);
                    g_bridge.apply_neuron_delta("InternationalTrade", s_pen);
                } else if (g_parl.regime.regime_legitimacy >= 75) {
                    g_bridge.apply_neuron_delta("Stability", 0.005f);
                }
            }
            if (!g_parl.economy.pending_completed_policies.empty()) {
                auto pols_to_act = g_parl.economy.pending_completed_policies;
                g_parl.economy.pending_completed_policies.clear();
                for (const auto& pid : pols_to_act) {
                    PendingRamAction pact;
                    pact.is_pass = true;
                    pact.policy_id = pid;
                    pact.pol_ptr = resolve_policy_ptr(0, pid);
                    if (pact.pol_ptr != 0) {
                        engine::LivePolicy lp_chk;
                        bool is_act = (g_bridge.read_policy(pact.pol_ptr, lp_chk) && lp_chk.active != 0);
                        pact.bill_type = is_act ? parl::BillType::AMEND_POLICY : parl::BillType::NEW_POLICY;
                        pact.target_val = 0.85f;
                        pact.orig_impl_turns = 2;
                        post_turn_ram_acts.push_back(std::move(pact));
                    }
                }
            }
            const auto& rdef = g_parl.regime.current_def();
            const bool opp_mode = (g_parl.gov_status == parl::GovernmentStatus::OPPOSITION_MODE);
            const int max_pc_eff = opp_mode ? std::max(14, ((40 + rdef.max_pc_bonus) * 60) / 100)
                                            : (40 + rdef.max_pc_bonus);
            g_bridge.write_max_pc(max_pc_eff);
            int doc_pc = g_parl.regime.current_doctrine() ? g_parl.regime.current_doctrine()->pc_bonus : 0;
            const auto act_pols = g_parl.collect_active_policy_ids();
            auto has_act_pol = [&](const std::string& pid) {
                return std::find(act_pols.begin(), act_pols.end(), pid) != act_pols.end();
            };
            if (has_act_pol("GovernmentSubsidiesForUnions")) {
                g_parl.regime.revolution_risk = std::max(0, g_parl.regime.revolution_risk - 3);
                g_parl.coalition_friction = std::max(0, g_parl.coalition_friction - 1);
            }
            if (has_act_pol("FreePressGuarantee")) {
                g_parl.regime.regime_legitimacy = std::min(100, g_parl.regime.regime_legitimacy + 2);
                g_parl.regime.international_sanctions = std::max(0, g_parl.regime.international_sanctions - 2);
            }
            if (has_act_pol("ParliamentaryInquiryTribunal")) {
                g_parl.regime.regime_legitimacy = std::min(100, g_parl.regime.regime_legitimacy + 1);
                g_parl.regime.institutional_resistance = std::max(0, g_parl.regime.institutional_resistance - 2);
            }
            // Realne efekty artykulow Konstytucji (hierarchia prawa, autonomia regionow)
            if (g_parl.legal_hierarchy == 0 && g_parl.regime.international_sanctions > 0) {
                g_parl.regime.international_sanctions = std::max(0, g_parl.regime.international_sanctions - 2);
            } else if (g_parl.legal_hierarchy == 2 && g_parl.regime.judiciary_mode > 0) {
                g_parl.regime.international_sanctions = std::min(100, g_parl.regime.international_sanctions + 1);
            }
            int egov_pc = has_act_pol("DigitalAdministrationPortal") ? 1 : 0;
            int pc_gain = 1 + rdef.pc_per_turn_bonus + doc_pc + egov_pc + (g_parl.economy.cycle == d4gse::econ::BusinessCycle::BOOM ? 1 : 0);
            if (opp_mode) {
                // Haczyk w Trybie Opozycji: ~40% mniejszy przyrost PC
                pc_gain = (pc_gain > 1) ? std::max(1, (pc_gain * 60) / 100) : ((g_parl.turn % 2 == 0) ? 1 : 0);
            }
            if (pc_gain > 0)
                g_bridge.spend_pc(static_cast<float>(-pc_gain));
            if (rdef.election_mode == d4gse::regime::ElectionMode::ELECTIONS_SUSPENDED && g_bridge.exe_base) {
                engine::safe_write<int32_t>(g_bridge.exe_base + engine::RVA_ELECTION_MGR, 0);
                engine::safe_write<uint8_t>(g_bridge.exe_base + engine::RVA_GAME + 0x24, 0);
            }

            g_parl.save_state();
            top_relayout_once = false;
            g_ui.mark_dirty();
            }
            for (auto& pact : post_turn_ram_acts) {
                if (pact.is_exec_veto) {
                    std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
                    std::string msg;
                    bool apply_ram = false;
                    if (g_parl.resolve_exec_veto(pact.exec_veto_choice, g_bridge, msg, apply_ram)) {
                        if (apply_ram) {
                            const auto& b = g_parl.pending_exec_veto.bill;
                            pact.is_pass = true;
                            pact.policy_id = b.policy_id;
                            pact.pol_ptr = resolve_policy_ptr(b.sim_ptr, b.policy_id);
                            engine::LivePolicy lp_chk;
                            bool is_act = (pact.pol_ptr != 0 && g_bridge.read_policy(pact.pol_ptr, lp_chk) && lp_chk.active != 0);
                            pact.bill_type = is_act ? parl::BillType::AMEND_POLICY : parl::BillType::NEW_POLICY;
                            pact.target_val = b.target_slider;
                            pact.orig_impl_turns = std::max(1, b.original_impl_turns);
                            auto& tr = g_parl.tracked[b.policy_id];
                            tr.name = b.policy_id;
                            tr.ptr = pact.pol_ptr;
                            tr.committed_active = 1;
                            tr.committed_val = b.target_slider;
                            tr.committed_targ = b.target_slider;
                        }
                        g_parl.pending_exec_veto.active = false;
                        g_parl.save_state();
                        g_ui.mark_dirty();
                    }
                    if (!pact.is_pass) continue;
                    pact.is_exec_veto = false;
                }
                if (pact.is_pass) execute_ram_action_on_main_thread(pact);
            }
        } else if (!g_parl.initialized) {
            g_parl.init_or_sync_from_game(g_bridge);
            refresh_policy_baselines_locked();
        }
        if (!top_relayout_once && g_hook_top_layout.trampoline()) {
            uintptr_t ts = 0;
            if (engine::safe_read(g_bridge.exe_base + engine::RVA_TOP_STRIP_PTR, ts) && ts >= 0x10000) {
                top_relayout_once = true;
                hooked_top_strip_layout(ts, nullptr);
            }
        }
        } // koniec bloku zaleznego od kampanii
        // Rysowanie musi dzialac takze na ekranie wynikow wyborow, gdzie gra
        // chwilowo nie raportuje kampanii, a modal formowania rzadu jest otwarty.
        auto rect = g_bridge.get_top_bar_rects(g_draw_w, g_draw_h);
        g_ui.draw_top_bar_tile(rect, g_parl, g_draw_w, g_draw_h);
        if (g_ui.panel_open)
            g_ui.draw_main_panel(g_parl, g_bridge.get_pc(), g_draw_w, g_draw_h);
    } else if (!g_turn_in_progress && !g_bridge.is_in_campaign() && g_deferred_election_screen_ptr == 0) {
        bool keep_open = false;
        {
            std::lock_guard<std::recursive_mutex> lk(g_parl.mtx);
            keep_open = (g_parl.rescue_state != parl::RescueState::IDLE) ||
                        g_parl.regime.pending_crisis_modal;
        }
        if (!keep_open) {
            top_relayout_once = false;
            if (g_ui.panel_open) g_ui.panel_open = false;
        }
    }

    if (g_orig_swap_window)
        g_orig_swap_window(window);
}

void patch_sdl_iat() {
    HMODULE main_mod = GetModuleHandleW(nullptr);
    if (!main_mod) return;
    auto* base = reinterpret_cast<uint8_t*>(main_mod);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    DWORD imp_rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!imp_rva) return;

    auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + imp_rva);
    for (; desc->Name; ++desc) {
        const char* mod_name = reinterpret_cast<const char*>(base + desc->Name);
        if (_stricmp(mod_name, "SDL2.dll") != 0) continue;
        auto* lookup = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + (desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk));
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + desc->FirstThunk);
        for (; lookup->u1.AddressOfData; ++lookup, ++iat) {
            if (IMAGE_SNAP_BY_ORDINAL32(lookup->u1.Ordinal)) continue;
            auto* imp = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + lookup->u1.AddressOfData);
            const char* fn = reinterpret_cast<const char*>(imp->Name);
            void* rep = nullptr;
            void** orig_out = nullptr;
            if (!g_orig_poll_event && strcmp(fn, "SDL_PollEvent") == 0) {
                rep = reinterpret_cast<void*>(hooked_poll_event);
                orig_out = reinterpret_cast<void**>(&g_orig_poll_event);
            } else if (!g_orig_swap_window && strcmp(fn, "SDL_GL_SwapWindow") == 0) {
                rep = reinterpret_cast<void*>(hooked_swap_window);
                orig_out = reinterpret_cast<void**>(&g_orig_swap_window);
            }
            if (rep) {
                DWORD oldp = 0;
                if (VirtualProtect(&iat->u1.Function, sizeof(DWORD), PAGE_READWRITE, &oldp)) {
                    *orig_out = reinterpret_cast<void*>(iat->u1.Function);
                    iat->u1.Function = static_cast<DWORD>(reinterpret_cast<uintptr_t>(rep));
                    DWORD ign = 0;
                    VirtualProtect(&iat->u1.Function, sizeof(DWORD), oldp, &ign);
                }
            }
        }
    }
}

void install_engine_hooks() {
    uintptr_t base = g_bridge.exe_base;
    if (!base) return;
    static const uint8_t p_558bec6aff[] = {0x55, 0x8B, 0xEC, 0x6A, 0xFF};
    static const uint8_t p_558bec83ec[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08};
    static const uint8_t p_56578b7904[] = {0x56, 0x57, 0x8B, 0x79, 0x04};

    bool h1 = g_hook_apply_changes.install(base + engine::RVA_APPLY_CHANGES, reinterpret_cast<void*>(hooked_apply_changes), 5, p_558bec6aff, 5);
    bool hd = g_hook_details_commit.install(base + engine::RVA_POLICY_DETAILS_COMMIT, reinterpret_cast<void*>(hooked_policy_details_commit), 5, p_558bec6aff, 5);
    bool h2 = g_hook_activate.install(base + engine::RVA_POLICY_ACTIVATE, reinterpret_cast<void*>(hooked_policy_activate), 5, p_558bec6aff, 5);
    bool h3 = g_hook_set_active.install(base + engine::RVA_POLICY_SET_ACTIVE, reinterpret_cast<void*>(hooked_policy_set_active), 5, p_558bec6aff, 5);
    bool h4 = g_hook_mgr_next_turn.install(base + engine::RVA_POLICY_MGR_NEXT_TURN, reinterpret_cast<void*>(hooked_policy_mgr_next_turn), 5, p_56578b7904, 5);
    bool h5 = g_hook_adv_turn.install(base + engine::RVA_SIM_ADVANCE_TURN, reinterpret_cast<void*>(hooked_sim_advance_turn), 5, p_558bec6aff, 5);
    bool h6 = g_hook_top_layout.install(base + engine::RVA_TOP_STRIP_LAYOUT, reinterpret_cast<void*>(hooked_top_strip_layout), 6, p_558bec83ec, 6);
    bool h7 = g_hook_voter_cast.install(base + engine::RVA_VOTER_CAST_VOTE, reinterpret_cast<void*>(hooked_voter_cast_vote), 5, p_558bec6aff, 5);
    bool h8 = g_hook_election_finalise.install(base + engine::RVA_ELECTION_FINALISE, reinterpret_cast<void*>(hooked_election_finalise), 5, p_558bec6aff, 5);
    bool h9 = g_hook_election_screen_finish.install(base + engine::RVA_ELECTION_SCREEN_FINISH, reinterpret_cast<void*>(hooked_election_screen_finish), 5, p_558bec6aff, 5);

    log_line("D4GSE Native Hooks installed: apply=" + std::to_string(h1) +
             " detailscommit=" + std::to_string(hd) +
             " act=" + std::to_string(h2) + " setact=" + std::to_string(h3) +
             " mgrturn=" + std::to_string(h4) + " simturn=" + std::to_string(h5) +
             " toplayout=" + std::to_string(h6) + " votercast=" + std::to_string(h7) +
             " efinal=" + std::to_string(h8) + " escreen=" + std::to_string(h9));
}

DWORD WINAPI init_worker(LPVOID) {
    g_bridge.init();
    uint32_t pe_sz = 0, pe_ts = 0;
    bool pe_ok = g_bridge.verify_pe_fingerprint(pe_sz, pe_ts);
    log_line(std::string("D4GSE PE fingerprint: ok=") + (pe_ok ? "1" : "0") +
             " SizeOfImage=0x" + [&]{ char b[16]; std::snprintf(b, sizeof(b), "%X", pe_sz); return std::string(b); }() +
             " TimeDateStamp=0x" + [&]{ char b[16]; std::snprintf(b, sizeof(b), "%X", pe_ts); return std::string(b); }());
    install_engine_hooks();
    while (g_running && (!g_orig_poll_event || !g_orig_swap_window)) {
        patch_sdl_iat();
        Sleep(100);
    }
    log_line("D4GSE SDL IAT hooked cleanly.");
    return 0;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_instance = inst;
        DisableThreadLibraryCalls(inst);
        HANDLE th = CreateThread(nullptr, 0, init_worker, nullptr, 0, nullptr);
        if (th) CloseHandle(th);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_running = false;
        g_hook_election_screen_finish.remove();
        g_hook_election_finalise.remove();
        g_hook_voter_cast.remove();
        g_hook_top_layout.remove();
        g_hook_adv_turn.remove();
        g_hook_mgr_next_turn.remove();
        g_hook_set_active.remove();
        g_hook_activate.remove();
        g_hook_details_commit.remove();
        g_hook_apply_changes.remove();
        g_ui.shutdown_gdiplus();
    }
    return TRUE;
}
