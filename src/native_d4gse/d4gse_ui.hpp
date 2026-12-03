#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <gl/GL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "d4gse_parliament.hpp"

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "opengl32.lib")

namespace d4gse::ui {

constexpr GLenum D4_GL_BGRA = 0x80E1;

inline std::wstring utf8_w(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return std::wstring(s.begin(), s.end());
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

class DIBSurface {
public:
    ~DIBSurface() { release(); }

    bool resize(int w, int h) {
        if (w <= 0 || h <= 0) return false;
        if (w == width_ && h == height_ && bits_ != nullptr) return true;
        release();
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = -h; // top-down BGRA
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        HDC screen = GetDC(nullptr);
        mem_dc_ = CreateCompatibleDC(screen);
        ReleaseDC(nullptr, screen);
        dib_ = CreateDIBSection(mem_dc_, &bmi, DIB_RGB_COLORS, &bits_, nullptr, 0);
        if (!dib_ || !bits_) {
            release();
            return false;
        }
        old_bmp_ = SelectObject(mem_dc_, dib_);
        width_ = w;
        height_ = h;
        return true;
    }

    void upload_texture() {
        if (!bits_ || width_ <= 0 || height_ <= 0 || !wglGetCurrentContext()) return;
        if (!tex_) glGenTextures(1, &tex_);
        glBindTexture(GL_TEXTURE_2D, tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        if (tex_w_ != width_ || tex_h_ != height_) {
            tex_w_ = width_;
            tex_h_ = height_;
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width_, height_, 0, D4_GL_BGRA, GL_UNSIGNED_BYTE, bits_);
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width_, height_, D4_GL_BGRA, GL_UNSIGNED_BYTE, bits_);
        }
    }

    HDC dc() const { return mem_dc_; }
    void* bits() const { return bits_; }
    int width() const { return width_; }
    int height() const { return height_; }
    GLuint texture() const { return tex_; }

    void release() {
        if (tex_) {
            if (wglGetCurrentContext()) glDeleteTextures(1, &tex_);
            tex_ = 0;
        }
        if (mem_dc_) {
            if (old_bmp_) { SelectObject(mem_dc_, old_bmp_); old_bmp_ = nullptr; }
            DeleteDC(mem_dc_);
            mem_dc_ = nullptr;
        }
        if (dib_) { DeleteObject(dib_); dib_ = nullptr; }
        bits_ = nullptr;
        width_ = height_ = tex_w_ = tex_h_ = 0;
    }

private:
    HDC mem_dc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ old_bmp_ = nullptr;
    void* bits_ = nullptr;
    int width_ = 0, height_ = 0;
    GLuint tex_ = 0;
    int tex_w_ = 0, tex_h_ = 0;
};

struct Hitbox {
    float x0, y0, x1, y1;
    int action = 0;
    int index = 0;
    int sub_index = 0;
    bool contains(float x, float y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

enum HitAction {
    ACT_NONE = 0,
    ACT_CLOSE = 1,
    ACT_TAB = 2,
    ACT_SELECT_BILL = 3,
    ACT_CYCLE_RULE = 4,
    ACT_VOTE_BILL = 5,
    ACT_HEMICYCLE_MODE = 6,
    ACT_SELECT_MP = 7,
    ACT_SELECT_PARTY = 8,
    ACT_TOGGLE_COALITION = 9,
    ACT_REROLL_SEATS = 10,
    ACT_CYCLE_WHIP = 11,
    ACT_CYCLE_CONCESSION = 12,
    ACT_SEND_CONCESSION = 13,
    ACT_MP_FILTER = 14,
    ACT_MP_PAGE_PREV = 15,
    ACT_MP_PAGE_NEXT = 16,
    ACT_VOTE_NOCONF = 17,
    ACT_VOTE_CONF = 18,
    ACT_REFRESH = 19,
    ACT_APPLY_AI_DEAL = 20,
    ACT_AMEND_BILL = 21,
    ACT_SANCTION_REBELS = 22,
    ACT_CYCLE_REPEAL_POL = 23,
    ACT_CANCEL_ACTIVE_POL = 24,
    ACT_RESCUE_NEGOTIATE = 25,
    ACT_RESCUE_SURRENDER = 26,
    ACT_SET_BILL_STANCE = 27,
    ACT_BLOCK_OPP_BILL = 28,
    ACT_REGIME_REFORM = 29,
    ACT_REGIME_DECREE = 30,
    ACT_RESOLVE_CRISIS = 31,
    ACT_REGIME_CAT = 32,
    ACT_BAN_PARTY = 33,
    ACT_RESOLVE_DEMAND = 34,
    ACT_DISSOLVE_PARL = 35,
    ACT_APPOINT_PM = 36,
    ACT_TOGGLE_EMERGENCY = 37,
    ACT_REGIME_PAGE = 38,
    ACT_JUDICIAL_DECISION = 39,
    ACT_EXEC_VETO = 40,
    ACT_FAST_TRACK = 41,
    ACT_ASSIGN_MINISTER = 42,
    ACT_ELECTORAL_SYS = 43,
    ACT_CONST_MODAL = 44,
    ACT_CONST_EDIT = 45,
    ACT_CONST_SUBMIT = 46,
    ACT_CONST_REF = 47,
    ACT_BUDGET_STAGE = 48,
    ACT_PROJECT_STAGE = 49,
    ACT_BILL_PAGE = 50,
    ACT_ECON_PRIORITY = 51,
    ACT_ECON_PAGE = 52,
    ACT_SIGN_PACT = 53,
    ACT_FACTION_PACT = 54,
    ACT_MINISTER_NOCONF = 55,
    ACT_CONSTRUCTIVE_NOCONF = 56,
    ACT_START_INQUIRY = 57,
    ACT_ACTIVATE_DOCTRINE = 58,
    ACT_TOGGLE_RPP = 59,
    ACT_TOGGLE_SECRET = 60,
    ACT_CONST_PAGE = 61,
    ACT_FORM_MAJORITY = 62,
    ACT_FORM_MINORITY = 63,
    ACT_FORM_CARETAKER = 64,
    ACT_ENTER_OPPOSITION = 65,
    ACT_URGENT_BILL = 66,
    ACT_BUDGET_CAT_ADJ = 68,
    ACT_TOGGLE_ECON_VIEW = 69,
    ACT_DISMISS_EVENT = 70,
    ACT_PRESIDENT_ACT = 71,
    ACT_PRES_ELECTION = 72,
    ACT_CAB_REMOVE = 73,
    ACT_CAB_ADD = 74,
    ACT_CAB_LOYALTY = 75,
    ACT_COURT_SEND = 76,
    ACT_COURT_APPOINT = 77,
    ACT_COURT_TRIBUNAL = 78,
    ACT_COURT_IGNORE = 79,
    ACT_GOV_SUBVIEW = 80,
    ACT_CABINET_SELECT = 81,
    ACT_PRES_CAMPAIGN = 82,
    ACT_HEAD_INITIATIVE = 83,
    ACT_HEAD_PARDON = 84,
    ACT_SWAP_DEMAND = 85,
    ACT_COURT_FILTER = 86,
    ACT_COURT_SELECT_CASE = 87,
    ACT_DENSITY_MODE = 88,
    ACT_GOV_BRIEFING = 89,
    ACT_GOV_FAST_PROGRAM = 90,
    ACT_COURT_REVIEW_DECREE = 91,
    ACT_COURT_RULE_NOW = 92,
    ACT_COURT_AUDIT = 93,
    ACT_CONST_SENATE = 94,
    ACT_CONST_SIGN = 95,
    ACT_REVOKE_PRES_VETO = 96,
    ACT_SENATE_VOTE = 97,
    ACT_SENATE_AMEND = 98,
    ACT_CAMPAIGN_RALLY = 99,
    ACT_LEG_CHAMBER = 100,
    ACT_SENATE_INITIATIVE = 101,
    ACT_BREAK_FILIBUSTER = 102,
    ACT_ANSWER_INTERP = 103,
    ACT_FACTION_CONCEDE = 104,
    ACT_MP_DISCIPLINE = 105,
    ACT_ECON_TARIFF = 106,
    ACT_ECON_TRADE_DEAL = 107,
    ACT_ECON_EMBARGO = 108,
    ACT_SELECT_INST = 109,
    ACT_MANAGE_INST = 110,
    ACT_SELECT_REGION = 111,
    ACT_MANAGE_REGION = 112,
    ACT_APPOINT_MARSHAL = 113,
    ACT_CONST_RESET = 114,
    ACT_COURT_APPEAL = 115,
    ACT_COURT_CHALLENGE_POL = 116,
    ACT_COURT_CYCLE_POL = 117,
    ACT_COURT_TS_TRIAL = 118,
    ACT_SENATE_JOINT_COMM = 119,
    ACT_SENATE_COMM_CYCLE = 120,
    ACT_SENATE_MARSHAL_VOTE = 121,
    ACT_MEDIA_ACTION = 122,
    ACT_PRES_SELECT_PARTY = 123,
    ACT_COURT_NOM_TYPE = 124,
    ACT_REGIME_PATH = 125,
    ACT_COURT_EVIDENCE = 126,
    ACT_COAL_COMMIT = 127,
    ACT_ELECTION_CALC = 128,
    ACT_PRES_CYCLE_POL = 129,
    ACT_DIPLOMATIC_MISSION = 130,
    ACT_FX_INTERVENTION = 131,
    ACT_PROJECT_PHASE2 = 132,
    ACT_REGIME_TREE_TOGGLE = 133,
    ACT_REGIME_TREE_NODE = 134,
    ACT_GOV_PRESS_PRES = 135,
    ACT_GOV_EXTRA = 136,
    ACT_PRES_EXTRA = 137,
    ACT_IMPEACH_PRES = 138,
    ACT_SEND_PRES_TS = 139,
    ACT_IMPEACH_PM = 140,
    ACT_REGIME_NODE_CLOSE = 141,
    ACT_RESOLVE_PROTEST = 142,
    ACT_SATELLITE_PARTY = 143,
    ACT_NEGOT_MODAL_TOGGLE = 144,
    ACT_STAB_PACT = 145,
    ACT_CONVENE_RBN = 146,
};

struct UiCallbacks {
    std::function<void(int bill_idx)> on_vote_bill;
    std::function<void(int bill_idx, int kind)> on_amend_bill;
    std::function<void(bool is_no_confidence)> on_vote_confidence;
    std::function<void(int party_idx)> on_toggle_coalition;
    std::function<void()> on_reroll_seats;
    std::function<void(int party_idx)> on_cycle_whip;
    std::function<void(int party_idx)> on_sanction_rebels;
    std::function<void(int party_idx, parl::ConcessionType type)> on_send_concession;
    std::function<void(const std::string& policy_id)> on_cancel_active_policy;
    std::function<void()> on_refresh;
    std::function<void(int offer_idx)> on_rescue_negotiate;
    std::function<void()> on_rescue_surrender;
    std::function<void(int bill_idx, parl::VoteChoice stance)> on_set_bill_stance;
    std::function<void(int bill_idx)> on_block_opp_bill;
    std::function<void(int action_idx)> on_regime_reform;
    std::function<void(int action_idx)> on_regime_decree;
    std::function<void(int choice)> on_resolve_crisis;
    std::function<void(int party_idx)> on_ban_party;
    std::function<void(bool accept)> on_resolve_demand;
    std::function<void()> on_dissolve_parliament;
    std::function<void(int party_idx)> on_appoint_pm;
    std::function<void()> on_toggle_emergency;
    std::function<void(bool ignore_court)> on_judicial_decision;
    std::function<void(bool veto)> on_exec_veto;
    std::function<void(int bill_idx)> on_fast_track_bill;
    std::function<void(int slot_idx, int party_idx)> on_assign_minister;
    std::function<void(int sys_idx)> on_change_electoral_system;
    std::function<void(int field, int delta)> on_edit_const_draft;
    std::function<void()> on_submit_constitution;
    std::function<void()> on_hold_referendum;
    std::function<void()> on_stage_budget;
    std::function<void(int proj_idx)> on_stage_project;
    std::function<void()> on_cycle_budget_priority;
    std::function<void(int party_idx)> on_sign_coalition_pact;
    std::function<void(int party_idx, const std::string& faction_id)> on_form_faction_pact;
    std::function<void(int slot_idx)> on_minister_no_confidence;
    std::function<void(int party_idx)> on_constructive_no_confidence;
    std::function<void(int slot_idx)> on_start_inquiry;
    std::function<void(const std::string& doc_id)> on_activate_doctrine;
    std::function<void()> on_toggle_rpp;
    std::function<void(int bill_idx)> on_toggle_secret_ballot;
    std::function<void()> on_form_majority;
    std::function<void()> on_form_minority;
    std::function<void()> on_form_caretaker;
    std::function<void()> on_enter_opposition;
    std::function<void(int bill_idx)> on_urgent_bill;
    std::function<void(int cat_idx, float delta_pct)> on_adjust_budget_cat;
    std::function<void()> on_dismiss_event;
    std::function<void(int act_id)> on_president_action;
    std::function<void()> on_presidential_election;
    std::function<void(int slot_idx)> on_remove_minister;
    std::function<void()> on_add_portfolio;
    std::function<void()> on_boost_cabinet_loyalty;
    std::function<void()> on_court_send;
    std::function<void(int court_idx)> on_court_appoint;
    std::function<void(int court_idx, bool independent)> on_court_appoint_typed;
    std::function<void(int slot_idx)> on_court_tribunal;
    std::function<void()> on_court_ignore;
    std::function<void()> on_pres_campaign;
    std::function<void()> on_head_initiative;
    std::function<void(const std::string& pid)> on_head_initiative_for;
    std::function<void()> on_diplomatic_mission;
    std::function<void()> on_fx_intervention;
    std::function<void(int proj_idx, int variant)> on_project_phase2;
    std::function<void(int bill_idx, int dir)> on_gov_press_pres;
    std::function<void(int kind)> on_gov_extra;
    std::function<void(int kind, int bill_idx)> on_pres_extra;
    std::function<void()> on_impeach_pres;
    std::function<void()> on_send_pres_ts;
    std::function<void()> on_impeach_pm;
    std::function<void(int mode)> on_resolve_protest;
    std::function<void(int party_idx)> on_satellite_party;
    std::function<void(int inst_idx, int op)> on_manage_inst;
    std::function<void(int reg_idx, int op)> on_manage_region;
    std::function<void()> on_stab_pact;
    std::function<void()> on_convene_rbn;
    std::function<void()> on_head_pardon;
    std::function<void(int slot_idx)> on_swap_demand;
    std::function<void(int slot_idx)> on_gov_briefing;
    std::function<void()> on_gov_fast_program;
    std::function<void()> on_court_review_decree;
    std::function<void()> on_court_rule_now;
    std::function<void()> on_court_audit;
    std::function<void()> on_const_senate;
    std::function<void()> on_const_sign;
    std::function<void()> on_reset_constitution;
    std::function<void()> on_revoke_pres_veto;
    std::function<void(int bill_idx, bool force_reject)> on_senate_vote;
    std::function<void(int bill_idx)> on_senate_amend;
    std::function<void(int kind)> on_campaign_action;
};

class NativeSejmUI {
public:
    static constexpr int PANEL_W = 1280;
    static constexpr int PANEL_H = 760;

    bool panel_open = false;
    bool ui_dirty = true;
    bool tile_dirty = true;
    int active_tab = 0; // 0:Ustawy, 1:Koalicja, 2:Dyscyplina, 3:Poslowie, 4:Wotum, 5:Historia
    int government_view = 0; // 0: gabinete, 1: wotum i odpowiedzialnosc
    int selected_cabinet_slot = 0;
    int selected_bill = 0;
    // Mapa: wiersz listy sejmowej -> indeks w parl.bills. Senat ma osobna liste,
    // wiec ustawy w Senacie nie mieszaja sie z projektami Sejmu.
    std::vector<int> bill_rows_;
    int bill_row_to_index(int row) const {
        if (row >= 0 && row < static_cast<int>(bill_rows_.size()))
            return bill_rows_[static_cast<size_t>(row)];
        return row;
    }
    int selected_party = 0;
    int selected_mp = 0;
    int hovered_mp = -1;
    int concession_idx = 0;
    int mp_filter = 0; // 0:Wszyscy, 1:Buntownicy, 2:Ministrowie
    int mp_page = 0;
    int repeal_sel_idx = 0;
    int regime_cat = 0; // 0..5
    int regime_page = 0;
    bool regime_tree_view = true;
    int selected_tree_node = 0;
    int bill_page = 0;
    int econ_page = 0;
    int const_page = 0;
    int leg_chamber_view = 0; // 0=SEJM, 1=SENAT
    int selected_institution = 0;
    int selected_region = 0;
    int court_filter = 0; // 0=Wszystkie, 1=TK, 2=SN, 3=TS
    int selected_court_case = 0;
    int court_policy_idx = 0;
    int pres_policy_idx = 0;
    uint32_t election_calc_mask = 1u;
    int ui_density = 1; // 0=Podsumowanie, 1=Decyzje, 2=Historia
    bool econ_budget_view = false;
    bool const_modal_open = false;
    bool regime_node_modal_open = false;
    bool negotiation_modal_open = false;
    bool color_by_votes = true;
    bool tile_hovered = false;
    int hovered_hitbox = -1;
    std::vector<std::string> cached_active_policies;

    float panel_vx = 0, panel_vy = 0, panel_vw = 1240, panel_vh = 740;

    void init_gdiplus() {
        if (!gdip_started_) {
            Gdiplus::GdiplusStartupInput input;
            if (Gdiplus::GdiplusStartup(&gdip_token_, &input, nullptr) == Gdiplus::Ok)
                gdip_started_ = true;
        }
    }

    void release_ui_fonts() {
        f_tag_.reset();
        f_badge_.reset();
        f_small_.reset();
        f_body_.reset();
        f_h2_.reset();
        f_h1_.reset();
        f_btn_.reset();
        sf_center_.reset();
        ff_segoe_.reset();
    }

    void ensure_ui_fonts() {
        if (!gdip_started_ || ff_segoe_) return;
        ff_segoe_ = std::make_unique<Gdiplus::FontFamily>(L"Segoe UI");
        f_btn_   = std::make_unique<Gdiplus::Font>(ff_segoe_.get(), 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        f_h1_    = std::make_unique<Gdiplus::Font>(ff_segoe_.get(), 18.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        f_h2_    = std::make_unique<Gdiplus::Font>(ff_segoe_.get(), 14.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        f_body_  = std::make_unique<Gdiplus::Font>(ff_segoe_.get(), 13.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        f_small_ = std::make_unique<Gdiplus::Font>(ff_segoe_.get(), 12.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        f_badge_ = std::make_unique<Gdiplus::Font>(ff_segoe_.get(), 10.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        f_tag_   = std::make_unique<Gdiplus::Font>(ff_segoe_.get(), 9.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        sf_center_ = std::make_unique<Gdiplus::StringFormat>();
        sf_center_->SetAlignment(Gdiplus::StringAlignmentCenter);
        sf_center_->SetLineAlignment(Gdiplus::StringAlignmentCenter);
    }

    void shutdown_gdiplus() {
        release_ui_fonts();
        tile_surf_.release();
        panel_surf_.release();
        if (gdip_started_) {
            Gdiplus::GdiplusShutdown(gdip_token_);
            gdip_started_ = false;
        }
    }

    void mark_dirty() {
        ui_dirty = true;
        tile_dirty = true;
    }

    struct GlGuard {
        using UseProgramFn = void(__stdcall*)(GLuint);
        using ActiveTexFn = void(__stdcall*)(GLenum);
        using BindBufFn = void(__stdcall*)(GLenum, GLuint);
        UseProgramFn p_glUseProgram = nullptr;
        ActiveTexFn p_glActiveTexture = nullptr;
        BindBufFn p_glBindBuffer = nullptr;
        GLint prev_prog = 0;
        GLint prev_active_tex = 0x84C0;
        GlGuard() {
            glPushAttrib(GL_ALL_ATTRIB_BITS);
            glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
            glDisable(GL_SCISSOR_TEST);
            p_glUseProgram = reinterpret_cast<UseProgramFn>(wglGetProcAddress("glUseProgram"));
            p_glActiveTexture = reinterpret_cast<ActiveTexFn>(wglGetProcAddress("glActiveTexture"));
            p_glBindBuffer = reinterpret_cast<BindBufFn>(wglGetProcAddress("glBindBuffer"));
            if (p_glUseProgram) {
                glGetIntegerv(0x8B8D /* GL_CURRENT_PROGRAM */, &prev_prog);
                if (prev_prog) p_glUseProgram(0);
            }
            if (p_glActiveTexture) {
                glGetIntegerv(0x84E0 /* GL_ACTIVE_TEXTURE */, &prev_active_tex);
                if (prev_active_tex != 0x84C0) p_glActiveTexture(0x84C0);
            }
            if (p_glBindBuffer) p_glBindBuffer(0x8892 /* GL_ARRAY_BUFFER */, 0);
        }
        ~GlGuard() {
            if (p_glActiveTexture && prev_active_tex != 0x84C0)
                p_glActiveTexture(static_cast<GLenum>(prev_active_tex));
            if (p_glUseProgram && prev_prog)
                p_glUseProgram(static_cast<GLuint>(prev_prog));
            glPopClientAttrib();
            glPopAttrib();
        }
    };

    void draw_top_bar_tile(const d4gse::engine::TopBarRects& rect, const parl::ParliamentEngine& parl, int vp_w, int vp_h) {
        if (!rect.valid || !gdip_started_ || !wglGetCurrentContext()) return;
        const int w = std::max(40, rect.btn_x1 - rect.btn_x0);
        const int h = std::max(24, rect.btn_y1 - rect.btn_y0);
        const int pend = static_cast<int>(parl.pending_count());
        const int gov = parl.government_seats();
        const int tot = std::max(1, parl.total_seats);

        if (tile_surf_.width() != w || tile_surf_.height() != h)
            tile_dirty = true;

        if (tile_dirty || last_tile_pend_ != pend || last_tile_gov_ != gov ||
            last_tile_tot_ != tot || last_tile_hover_ != tile_hovered || last_tile_open_ != panel_open) {
            if (tile_surf_.resize(w, h)) {
                render_tile_bitmap(w, h, gov, tot, pend, parl.gov_collapsed);
                tile_dirty = false;
                // Upload inside GlGuard so active texture unit & bindings are clean
                GlGuard guard;
                tile_surf_.upload_texture();
                last_tile_pend_ = pend;
                last_tile_gov_ = gov;
                last_tile_tot_ = tot;
                last_tile_hover_ = tile_hovered;
                last_tile_open_ = panel_open;
            }
        }

        if (!tile_surf_.texture()) return;
        draw_textured_rect(static_cast<float>(rect.btn_x0), static_cast<float>(rect.btn_y0),
                           static_cast<float>(rect.btn_x1), static_cast<float>(rect.btn_y1),
                           tile_surf_.texture(), vp_w, vp_h);
    }

    void draw_main_panel(parl::ParliamentEngine& parl, float pc_in_game, int vp_w, int vp_h) {
        if (!panel_open || !gdip_started_ || !wglGetCurrentContext()) return;

        float scale = std::min(static_cast<float>(vp_w - 40) / PANEL_W, static_cast<float>(vp_h - 40) / PANEL_H);
        scale = std::clamp(scale, 0.50f, 1.35f);
        panel_vw = PANEL_W * scale;
        panel_vh = PANEL_H * scale;
        panel_vx = (vp_w - panel_vw) * 0.5f;
        panel_vy = (vp_h - panel_vh) * 0.5f;

        int render_w = std::clamp(static_cast<int>(std::lround(panel_vw)), PANEL_W, 2560);
        int render_h = std::clamp(static_cast<int>(std::lround(panel_vh)), PANEL_H, 1520);

        if (panel_surf_.width() != render_w || panel_surf_.height() != render_h)
            ui_dirty = true;

        if (ui_dirty) {
            if (panel_surf_.resize(render_w, render_h)) {
                render_panel_bitmap(parl, pc_in_game, render_w, render_h);
                ui_dirty = false;
                GlGuard guard;
                panel_surf_.upload_texture();
            }
        }

        if (!panel_surf_.texture()) return;
        GlGuard guard;
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0.0, vp_w, vp_h, 0.0, -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);

        glDisable(GL_TEXTURE_2D);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.02f, 0.03f, 0.06f, 0.72f);
        glBegin(GL_QUADS);
        glVertex2f(0, 0);
        glVertex2f(static_cast<float>(vp_w), 0);
        glVertex2f(static_cast<float>(vp_w), static_cast<float>(vp_h));
        glVertex2f(0, static_cast<float>(vp_h));
        glEnd();

        glEnable(GL_TEXTURE_2D);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D, panel_surf_.texture());
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(panel_vx, panel_vy);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(panel_vx + panel_vw, panel_vy);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(panel_vx + panel_vw, panel_vy + panel_vh);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(panel_vx, panel_vy + panel_vh);
        glEnd();

        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
    }

    void handle_mouse_move(int vx, int vy) {
        if (!panel_open) return;
        float lx = (vx - panel_vx) * (PANEL_W / std::max(1.0f, panel_vw));
        float ly = (vy - panel_vy) * (PANEL_H / std::max(1.0f, panel_vh));
        int found = -1;
        int new_hmp = -1;
        for (int i = static_cast<int>(hitboxes_.size()) - 1; i >= 0; --i) {
            if (hitboxes_[i].contains(lx, ly)) {
                found = i;
                if (hitboxes_[i].action == ACT_SELECT_MP) new_hmp = hitboxes_[i].index;
                break;
            }
        }
        if (found != hovered_hitbox || new_hmp != hovered_mp) {
            hovered_hitbox = found;
            hovered_mp = new_hmp;
            ui_dirty = true;
        }
    }

    void handle_mouse_wheel(int delta) {
        if (!panel_open) return;
        const int step = (delta < 0) ? 1 : -1;
        if (active_tab == 0) bill_page = std::max(0, bill_page + step);
        else if (active_tab == 3) mp_page = std::max(0, mp_page + step);
        else if (active_tab == 6) regime_page = std::max(0, regime_page + step);
        else if (active_tab == 7) econ_page = std::max(0, econ_page + step);
        else if (active_tab == 9) selected_court_case = std::max(0, selected_court_case + step);
        else return;
        ui_dirty = true;
    }

    bool handle_click(int vx, int vy, parl::ParliamentEngine& parl, UiCallbacks& cb) {
        if (!panel_open) return false;
        float lx = (vx - panel_vx) * (PANEL_W / std::max(1.0f, panel_vw));
        float ly = (vy - panel_vy) * (PANEL_H / std::max(1.0f, panel_vh));
        if (lx < 0 || ly < 0 || lx > PANEL_W || ly > PANEL_H) {
            if (parl.rescue_state == parl::RescueState::NEGOTIATING || parl.regime.pending_crisis_modal)
                return true;
            panel_open = false;
            mark_dirty();
            return true;
        }
        for (int i = static_cast<int>(hitboxes_.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes_[i];
            if (!h.contains(lx, ly)) continue;
            switch (h.action) {
                case ACT_CLOSE:
                    if (parl.rescue_state == parl::RescueState::NEGOTIATING) {
                        if (cb.on_rescue_surrender) cb.on_rescue_surrender();
                    } else if (!parl.regime.pending_crisis_modal) {
                        panel_open = false;
                    }
                    break;
                case ACT_TAB:
                    active_tab = h.index;
                    hovered_hitbox = -1;
                    break;
                case ACT_GOV_SUBVIEW:
                    government_view = std::clamp(h.index, 0, 2);
                    break;
                case ACT_CABINET_SELECT:
                    selected_cabinet_slot = std::clamp(h.index, 0, 6);
                    break;
                case ACT_SELECT_BILL:
                    selected_bill = h.index;
                    break;
                case ACT_CYCLE_RULE:
                    parl.selected_rule = static_cast<parl::MajorityRule>((static_cast<int>(parl.selected_rule) + 1) % 4);
                    break;
                case ACT_VOTE_BILL:
                    if (cb.on_vote_bill) cb.on_vote_bill(bill_row_to_index(selected_bill));
                    color_by_votes = true;
                    break;
                case ACT_HEMICYCLE_MODE:
                    color_by_votes = !color_by_votes;
                    break;
                case ACT_SELECT_MP:
                    selected_mp = h.index;
                    break;
                case ACT_SELECT_PARTY:
                    selected_party = h.index;
                    break;
                case ACT_TOGGLE_COALITION:
                    if (cb.on_toggle_coalition) cb.on_toggle_coalition(selected_party);
                    break;
                case ACT_REROLL_SEATS:
                    if (cb.on_reroll_seats) cb.on_reroll_seats();
                    break;
                case ACT_CYCLE_WHIP:
                    if (cb.on_cycle_whip) cb.on_cycle_whip(selected_party);
                    break;
                case ACT_CYCLE_CONCESSION:
                    concession_idx = (concession_idx + 1) % 4;
                    break;
                case ACT_SEND_CONCESSION:
                    if (cb.on_send_concession)
                        cb.on_send_concession(selected_party, static_cast<parl::ConcessionType>(concession_idx));
                    break;
                case ACT_APPLY_AI_DEAL:
                    if (cb.on_send_concession)
                        cb.on_send_concession(h.index, static_cast<parl::ConcessionType>(h.sub_index));
                    break;
                case ACT_MP_FILTER:
                    mp_filter = h.index;
                    mp_page = 0;
                    break;
                case ACT_MP_PAGE_PREV:
                    if (mp_page > 0) mp_page--;
                    break;
                case ACT_MP_PAGE_NEXT:
                    mp_page++;
                    break;
                case ACT_VOTE_NOCONF:
                    if (cb.on_vote_confidence) cb.on_vote_confidence(true);
                    color_by_votes = true;
                    active_tab = 0;
                    break;
                case ACT_VOTE_CONF:
                    if (cb.on_vote_confidence) cb.on_vote_confidence(false);
                    color_by_votes = true;
                    active_tab = 0;
                    break;
                case ACT_REFRESH:
                    if (cb.on_refresh) cb.on_refresh();
                    break;
                case ACT_AMEND_BILL:
                    if (cb.on_amend_bill) cb.on_amend_bill(bill_row_to_index(selected_bill), h.index);
                    break;
                case ACT_SANCTION_REBELS:
                    if (cb.on_sanction_rebels) cb.on_sanction_rebels(selected_party);
                    break;
                case ACT_CYCLE_REPEAL_POL:
                    if (!cached_active_policies.empty())
                        repeal_sel_idx = (repeal_sel_idx + 1) % static_cast<int>(cached_active_policies.size());
                    break;
                case ACT_CANCEL_ACTIVE_POL:
                    if (cb.on_cancel_active_policy && !cached_active_policies.empty()) {
                        int idx = std::clamp(repeal_sel_idx, 0, static_cast<int>(cached_active_policies.size()) - 1);
                        cb.on_cancel_active_policy(cached_active_policies[idx]);
                    }
                    break;
                case ACT_RESCUE_NEGOTIATE:
                    if (cb.on_rescue_negotiate) cb.on_rescue_negotiate(h.index);
                    break;
                case ACT_RESCUE_SURRENDER:
                    if (cb.on_rescue_surrender) cb.on_rescue_surrender();
                    break;
                case ACT_FORM_MAJORITY:
                    if (cb.on_form_majority) cb.on_form_majority();
                    break;
                case ACT_FORM_MINORITY:
                    if (cb.on_form_minority) cb.on_form_minority();
                    break;
                case ACT_FORM_CARETAKER:
                    if (cb.on_form_caretaker) cb.on_form_caretaker();
                    break;
                case ACT_ENTER_OPPOSITION:
                    if (cb.on_enter_opposition) cb.on_enter_opposition();
                    break;
                case ACT_URGENT_BILL:
                    if (cb.on_urgent_bill) cb.on_urgent_bill(bill_row_to_index(selected_bill));
                    break;
                case ACT_BUDGET_CAT_ADJ:
                    if (cb.on_adjust_budget_cat) cb.on_adjust_budget_cat(h.index, h.sub_index > 0 ? 1.0f : -1.0f);
                    break;
                case ACT_TOGGLE_ECON_VIEW:
                    econ_budget_view = !econ_budget_view;
                    break;
                case ACT_SET_BILL_STANCE:
                    if (cb.on_set_bill_stance)
                        cb.on_set_bill_stance(bill_row_to_index(selected_bill), static_cast<parl::VoteChoice>(std::clamp(h.index, 0, 2)));
                    break;
                case ACT_BLOCK_OPP_BILL:
                    if (cb.on_block_opp_bill) cb.on_block_opp_bill(bill_row_to_index(selected_bill));
                    break;
                case ACT_REGIME_REFORM:
                    if (cb.on_regime_reform) cb.on_regime_reform(h.index);
                    break;
                case ACT_REGIME_DECREE:
                    if (cb.on_regime_decree) cb.on_regime_decree(h.index);
                    break;
                case ACT_RESOLVE_CRISIS:
                    if (cb.on_resolve_crisis) cb.on_resolve_crisis(h.index);
                    break;
                case ACT_REGIME_CAT:
                    regime_cat = std::clamp(h.index, 0, 5);
                    regime_page = 0;
                    regime_tree_view = false;
                    break;
                case ACT_REGIME_PAGE:
                    regime_page = std::max(0, regime_page + h.index);
                    break;
                case ACT_REGIME_TREE_TOGGLE:
                    regime_tree_view = !regime_tree_view;
                    break;
                case ACT_REGIME_TREE_NODE:
                    selected_tree_node = std::clamp(h.index, 0, 4);
                    regime_node_modal_open = true;
                    break;
                case ACT_REGIME_NODE_CLOSE:
                    regime_node_modal_open = false;
                    break;
                case ACT_JUDICIAL_DECISION:
                    if (cb.on_judicial_decision) cb.on_judicial_decision(h.index != 0);
                    break;
                case ACT_EXEC_VETO:
                    if (cb.on_exec_veto) cb.on_exec_veto(h.index != 0);
                    break;
                case ACT_FAST_TRACK:
                    if (cb.on_fast_track_bill) cb.on_fast_track_bill(bill_row_to_index(selected_bill));
                    break;
                case ACT_ASSIGN_MINISTER:
                    if (cb.on_assign_minister) cb.on_assign_minister(h.index, selected_party);
                    break;
                case ACT_ELECTORAL_SYS:
                    if (cb.on_change_electoral_system) cb.on_change_electoral_system(h.index);
                    break;
                case ACT_CONST_MODAL:
                    const_modal_open = (h.index != 0);
                    break;
                case ACT_CONST_EDIT:
                    if (cb.on_edit_const_draft) cb.on_edit_const_draft(h.index, h.sub_index);
                    break;
                case ACT_CONST_SUBMIT:
                    if (cb.on_submit_constitution) cb.on_submit_constitution();
                    break;
                case ACT_CONST_REF:
                    if (cb.on_hold_referendum) cb.on_hold_referendum();
                    break;
                case ACT_BUDGET_STAGE:
                    if (cb.on_stage_budget) cb.on_stage_budget();
                    break;
                case ACT_PROJECT_STAGE:
                    if (cb.on_stage_project) cb.on_stage_project(h.index);
                    break;
                case ACT_DISMISS_EVENT:
                    if (cb.on_dismiss_event) cb.on_dismiss_event();
                    break;
                case ACT_PRESIDENT_ACT:
                    if (cb.on_president_action) cb.on_president_action(h.index);
                    break;
                case ACT_PRES_ELECTION:
                    if (cb.on_presidential_election) cb.on_presidential_election();
                    break;
                case ACT_CAB_REMOVE:
                    if (cb.on_remove_minister) cb.on_remove_minister(h.index);
                    break;
                case ACT_CAB_ADD:
                    if (cb.on_add_portfolio) cb.on_add_portfolio();
                    break;
                case ACT_CAB_LOYALTY:
                    if (cb.on_boost_cabinet_loyalty) cb.on_boost_cabinet_loyalty();
                    break;
                case ACT_COURT_SEND:
                    if (cb.on_court_send) cb.on_court_send();
                    break;
                case ACT_COURT_APPOINT:
                    if (cb.on_court_appoint) cb.on_court_appoint(h.index);
                    break;
                case ACT_COURT_TRIBUNAL:
                    if (cb.on_court_tribunal) cb.on_court_tribunal(h.index);
                    break;
                case ACT_COURT_IGNORE:
                    if (cb.on_court_ignore) cb.on_court_ignore();
                    break;
                case ACT_PRES_CAMPAIGN:
                    if (cb.on_pres_campaign) cb.on_pres_campaign();
                    break;
                case ACT_HEAD_INITIATIVE:
                    if (cb.on_head_initiative_for && !parl.tracked.empty()) {
                        const int n = static_cast<int>(parl.tracked.size());
                        int idx = ((pres_policy_idx % n) + n) % n;
                        auto it = parl.tracked.begin();
                        std::advance(it, idx);
                        cb.on_head_initiative_for(it->first);
                    } else if (cb.on_head_initiative) cb.on_head_initiative();
                    break;
                case ACT_PRES_CYCLE_POL:
                    if (!parl.tracked.empty()) {
                        const int n = static_cast<int>(parl.tracked.size());
                        pres_policy_idx = (pres_policy_idx + h.sub_index + n) % n;
                    }
                    break;
                case ACT_HEAD_PARDON:
                    if (cb.on_head_pardon) cb.on_head_pardon();
                    break;
                case ACT_SWAP_DEMAND:
                    if (cb.on_swap_demand) cb.on_swap_demand(h.index);
                    break;
                case ACT_COURT_FILTER:
                    court_filter = std::clamp(h.index, 0, 3);
                    selected_court_case = 0;
                    break;
                case ACT_COURT_SELECT_CASE:
                    selected_court_case = std::max(0, h.index);
                    break;
                case ACT_DENSITY_MODE:
                    ui_density = std::clamp(h.index, 0, 2);
                    break;
                case ACT_GOV_BRIEFING:
                    if (cb.on_gov_briefing) cb.on_gov_briefing(h.index);
                    break;
                case ACT_GOV_FAST_PROGRAM:
                    if (cb.on_gov_fast_program) cb.on_gov_fast_program();
                    break;
                case ACT_COURT_REVIEW_DECREE:
                    if (cb.on_court_review_decree) cb.on_court_review_decree();
                    break;
                case ACT_COURT_RULE_NOW:
                    if (cb.on_court_rule_now) cb.on_court_rule_now();
                    break;
                case ACT_COURT_AUDIT:
                    if (cb.on_court_audit) cb.on_court_audit();
                    break;
                case ACT_CONST_SENATE:
                    if (cb.on_const_senate) cb.on_const_senate();
                    break;
                case ACT_CONST_SIGN:
                    if (cb.on_const_sign) cb.on_const_sign();
                    break;
                case ACT_REVOKE_PRES_VETO:
                    if (cb.on_revoke_pres_veto) cb.on_revoke_pres_veto();
                    break;
                case ACT_SENATE_VOTE:
                    if (cb.on_senate_vote) cb.on_senate_vote(h.index, h.sub_index != 0);
                    break;
                case ACT_SENATE_AMEND:
                    if (cb.on_senate_amend) cb.on_senate_amend(h.index);
                    break;
                case ACT_CAMPAIGN_RALLY:
                    if (cb.on_campaign_action) cb.on_campaign_action(h.index);
                    break;
                case ACT_LEG_CHAMBER:
                    leg_chamber_view = std::clamp(h.index, 0, 1);
                    break;
                case ACT_SENATE_INITIATIVE:
                    parl.propose_senate_initiative();
                    break;
                case ACT_BREAK_FILIBUSTER:
                    parl.break_filibuster(static_cast<size_t>(std::max(0, h.index)));
                    break;
                case ACT_ANSWER_INTERP:
                    parl.answer_interpellation(static_cast<size_t>(std::max(0, h.index)), h.sub_index != 0);
                    break;
                case ACT_FACTION_CONCEDE:
                    parl.concede_to_faction(static_cast<size_t>(std::max(0, h.index)), static_cast<size_t>(std::max(0, h.sub_index)));
                    break;
                case ACT_MP_DISCIPLINE:
                    parl.discipline_party_mps(static_cast<size_t>(std::max(0, h.index)), h.sub_index);
                    break;
                case ACT_ECON_TARIFF:
                    parl.economy.cycle_tariff();
                    parl.status_banner = "Polityka celna: " + parl.economy.tariff_name_pl();
                    break;
                case ACT_ECON_TRADE_DEAL:
                    if (parl.economy.sign_trade_deal())
                        parl.status_banner = "Podpisano nowa umowe handlowa (+0.65% bilans, +4 mld FX)!";
                    else
                        parl.status_banner = "Osiagnieto limit umow handlowych (8).";
                    break;
                case ACT_ECON_EMBARGO:
                    parl.economy.toggle_embargo();
                    parl.status_banner = parl.economy.embargo_active ? "Nalozono embargo handlowe!" : "Zniesiono embargo handlowe.";
                    break;
                case ACT_SELECT_INST:
                    selected_institution = std::clamp(h.index, 0, 6);
                    break;
                case ACT_MANAGE_INST:
                    if (cb.on_manage_inst) cb.on_manage_inst(h.index, h.sub_index);
                    else { parl.status_banner = parl.regime.manage_institution(h.index, h.sub_index); parl.save_state(); }
                    break;
                case ACT_SELECT_REGION:
                    selected_region = std::clamp(h.index, 0, 4);
                    break;
                case ACT_MANAGE_REGION:
                    if (cb.on_manage_region) cb.on_manage_region(h.index, h.sub_index);
                    else { parl.status_banner = parl.regime.manage_region(h.index, h.sub_index); parl.save_state(); }
                    break;
                case ACT_APPOINT_MARSHAL:
                    parl.appoint_marshal(h.sub_index != 0, static_cast<size_t>(std::max(0, h.index)));
                    break;
                case ACT_BILL_PAGE:
                    bill_page = std::max(0, bill_page + h.index);
                    selected_bill = 0;
                    break;
                case ACT_ECON_PRIORITY:
                    if (cb.on_cycle_budget_priority) cb.on_cycle_budget_priority();
                    break;
                case ACT_ECON_PAGE:
                    econ_page = std::max(0, econ_page + h.index);
                    break;
                case ACT_BAN_PARTY:
                    if (cb.on_ban_party) cb.on_ban_party(h.index);
                    break;
                case ACT_RESOLVE_DEMAND:
                    if (cb.on_resolve_demand) cb.on_resolve_demand(h.index != 0);
                    break;
                case ACT_DISSOLVE_PARL:
                    if (cb.on_dissolve_parliament) cb.on_dissolve_parliament();
                    break;
                case ACT_APPOINT_PM:
                    if (cb.on_appoint_pm) cb.on_appoint_pm(selected_party);
                    break;
                case ACT_TOGGLE_EMERGENCY:
                    if (cb.on_toggle_emergency) cb.on_toggle_emergency();
                    break;
                case ACT_SIGN_PACT:
                    if (cb.on_sign_coalition_pact) cb.on_sign_coalition_pact(h.index);
                    break;
                case ACT_FACTION_PACT:
                    if (cb.on_form_faction_pact) cb.on_form_faction_pact(h.index, "");
                    break;
                case ACT_MINISTER_NOCONF:
                    if (cb.on_minister_no_confidence) cb.on_minister_no_confidence(h.index);
                    break;
                case ACT_CONSTRUCTIVE_NOCONF:
                    if (cb.on_constructive_no_confidence) cb.on_constructive_no_confidence(h.index);
                    break;
                case ACT_START_INQUIRY:
                    if (cb.on_start_inquiry) cb.on_start_inquiry(h.index);
                    break;
                case ACT_ACTIVATE_DOCTRINE:
                    if (cb.on_activate_doctrine) {
                        auto docs = parl.regime.doctrines_for_current_regime();
                        if (h.index >= 0 && h.index < static_cast<int>(docs.size()))
                            cb.on_activate_doctrine(docs[h.index]->id);
                    }
                    break;
                case ACT_TOGGLE_RPP:
                    if (cb.on_toggle_rpp) cb.on_toggle_rpp();
                    break;
                case ACT_TOGGLE_SECRET:
                    if (cb.on_toggle_secret_ballot) cb.on_toggle_secret_ballot(bill_row_to_index(selected_bill));
                    break;
                case ACT_CONST_PAGE:
                    const_page = std::clamp(h.index, 0, 4);
                    break;
                case ACT_CONST_RESET:
                    if (cb.on_reset_constitution) cb.on_reset_constitution();
                    break;
                case ACT_COURT_APPEAL:
                    parl.appeal_court_case_ui(h.index);
                    break;
                case ACT_COURT_CYCLE_POL:
                    if (!parl.tracked.empty()) {
                        const int n = static_cast<int>(parl.tracked.size());
                        court_policy_idx = (court_policy_idx + h.sub_index + n) % n;
                    }
                    break;
                case ACT_COURT_CHALLENGE_POL:
                    if (!parl.tracked.empty()) {
                        const int n = static_cast<int>(parl.tracked.size());
                        int idx = ((court_policy_idx % n) + n) % n;
                        auto it = parl.tracked.begin();
                        std::advance(it, idx);
                        parl.send_policy_to_tribunal_ui(it->first);
                    }
                    break;
                case ACT_COURT_TS_TRIAL:
                    parl.open_state_tribunal_trial_ui(h.index);
                    break;
                case ACT_SENATE_JOINT_COMM:
                    parl.joint_committee_bill(static_cast<size_t>(std::max(0, h.index)));
                    break;
                case ACT_SENATE_COMM_CYCLE:
                    parl.cycle_senate_committee();
                    break;
                case ACT_SENATE_MARSHAL_VOTE:
                    if (h.sub_index == 1) parl.cycle_senate_marshal_party();
                    else parl.vote_senate_marshal_confidence(true);
                    break;
                case ACT_MEDIA_ACTION:
                    parl.run_media_action(h.index, h.sub_index);
                    break;
                case ACT_PRES_SELECT_PARTY:
                    if (!parl.parties.empty()) {
                        int cur = -1;
                        for (int pi = 0; pi < static_cast<int>(parl.parties.size()); ++pi) {
                            if (parl.parties[static_cast<size_t>(pi)].id == parl.regime.head_of_state_party_id) { cur = pi; break; }
                        }
                        int nxt = (cur + 1) % static_cast<int>(parl.parties.size());
                        parl.regime.head_of_state_party_id = parl.parties[static_cast<size_t>(nxt)].id;
                        parl.head_of_state_name.clear();
                        parl.ensure_head_of_state_assigned();
                        parl.status_banner = "Glowa Panstwa: " + parl.head_of_state_name + " (" + parl.parties[static_cast<size_t>(nxt)].name + ").";
                    }
                    break;
                case ACT_COURT_NOM_TYPE:
                    if (cb.on_court_appoint_typed) cb.on_court_appoint_typed(h.index, h.sub_index != 0);
                    break;
                case ACT_REGIME_PATH: {
                    static const char* kPathRegimes[4] = {
                        "PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY",
                        "CONSTITUTIONAL_MONARCHY", "AUTHORITARIAN_REPUBLIC"
                    };
                    static const int kTreeNodeMap[4] = {0, 2, 1, 3};
                    const int pidx = std::clamp(h.index, 0, 3);
                    parl.regime.const_draft.target_regime_id = kPathRegimes[pidx];
                    selected_tree_node = kTreeNodeMap[pidx];
                    std::string miss;
                    bool ok = parl.regime.is_path_unlocked(kPathRegimes[pidx], miss);
                    parl.status_banner = ok
                        ? (std::string("Sciezka ustroju ") + kPathRegimes[pidx] + " ODBLOKOWANA — otworz Konstytucje i wprowadz zmiane!")
                        : (std::string("Sciezka ustroju ") + kPathRegimes[pidx] + " wymaga: " + miss);
                    if (ok) const_modal_open = true;
                    else regime_node_modal_open = true;
                    break;
                }
                case ACT_COURT_EVIDENCE:
                    parl.submit_court_evidence_ui(h.index);
                    break;
                case ACT_COAL_COMMIT:
                    parl.stage_coalition_commitment_bill();
                    break;
                case ACT_ELECTION_CALC:
                    if (h.index >= 0 && h.index < 16)
                        election_calc_mask ^= (1u << static_cast<unsigned>(h.index));
                    break;
                case ACT_DIPLOMATIC_MISSION:
                    if (cb.on_diplomatic_mission) cb.on_diplomatic_mission();
                    break;
                case ACT_FX_INTERVENTION:
                    if (cb.on_fx_intervention) cb.on_fx_intervention();
                    break;
                case ACT_PROJECT_PHASE2:
                    if (cb.on_project_phase2) cb.on_project_phase2(h.index, h.sub_index);
                    break;
                case ACT_GOV_PRESS_PRES:
                    if (cb.on_gov_press_pres) cb.on_gov_press_pres(bill_row_to_index(selected_bill), h.index);
                    break;
                case ACT_GOV_EXTRA:
                    if (cb.on_gov_extra) cb.on_gov_extra(h.index);
                    break;
                case ACT_PRES_EXTRA:
                    if (cb.on_pres_extra) cb.on_pres_extra(h.index, bill_row_to_index(selected_bill));
                    break;
                case ACT_IMPEACH_PRES:
                    if (cb.on_impeach_pres) cb.on_impeach_pres();
                    break;
                case ACT_SEND_PRES_TS:
                    if (cb.on_send_pres_ts) cb.on_send_pres_ts();
                    break;
                case ACT_IMPEACH_PM:
                    if (cb.on_impeach_pm) cb.on_impeach_pm();
                    break;
                case ACT_RESOLVE_PROTEST:
                    if (cb.on_resolve_protest) cb.on_resolve_protest(h.index);
                    break;
                case ACT_SATELLITE_PARTY:
                    if (cb.on_satellite_party) cb.on_satellite_party(h.index);
                    break;
                case ACT_NEGOT_MODAL_TOGGLE:
                    negotiation_modal_open = (h.index != 0);
                    break;
                case ACT_STAB_PACT:
                    if (cb.on_stab_pact) cb.on_stab_pact();
                    break;
                case ACT_CONVENE_RBN:
                    if (cb.on_convene_rbn) cb.on_convene_rbn();
                    break;
                default:
                    break;
            }
            mark_dirty();
            return true;
        }
        return true;
    }

private:
    ULONG_PTR gdip_token_ = 0;
    bool gdip_started_ = false;
    DIBSurface tile_surf_, panel_surf_;
    std::unique_ptr<Gdiplus::FontFamily> ff_segoe_;
    std::unique_ptr<Gdiplus::Font> f_btn_, f_h1_, f_h2_, f_body_, f_small_, f_badge_, f_tag_;
    std::unique_ptr<Gdiplus::StringFormat> sf_center_;
    std::vector<Hitbox> hitboxes_;
    int last_tile_pend_ = -1, last_tile_gov_ = -1, last_tile_tot_ = -1;
    bool last_tile_hover_ = false, last_tile_open_ = false;

    void draw_textured_rect(float x0, float y0, float x1, float y1, GLuint tex, int vp_w, int vp_h) {
        GlGuard guard;
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0.0, vp_w, vp_h, 0.0, -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glEnable(GL_TEXTURE_2D);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D, tex);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(x0, y0);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(x1, y0);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(x1, y1);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(x0, y1);
        glEnd();
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
    }

    static void fill_round_rect(Gdiplus::Graphics& g, Gdiplus::Brush& br, float x, float y, float w, float h, float r) {
        if (w <= 0.0f || h <= 0.0f) return;
        if (r <= 0.5f) {
            g.FillRectangle(&br, x, y, w, h);
            return;
        }
        Gdiplus::GraphicsPath p;
        float d = std::min(r * 2.0f, std::min(w, h));
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        g.FillPath(&br, &p);
    }

    static void draw_round_rect(Gdiplus::Graphics& g, Gdiplus::Pen& pen, float x, float y, float w, float h, float r) {
        if (w <= 0.0f || h <= 0.0f) return;
        if (r <= 0.5f) {
            g.DrawRectangle(&pen, x, y, w, h);
            return;
        }
        Gdiplus::GraphicsPath p;
        float d = std::min(r * 2.0f, std::min(w, h));
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        g.DrawPath(&pen, &p);
    }

    static void fill_grad_rect(Gdiplus::Graphics& g, Gdiplus::Color top_c, Gdiplus::Color bot_c,
                               float x, float y, float w, float h, float r) {
        Gdiplus::LinearGradientBrush lgb(Gdiplus::PointF(x, y), Gdiplus::PointF(x, y + std::max(1.0f, h)), top_c, bot_c);
        fill_round_rect(g, lgb, x, y, w, h, r);
    }

    static void draw_dome_icon(Gdiplus::Graphics& g, float ix, float cy, Gdiplus::Color col) {
        Gdiplus::SolidBrush ico_br(col);
        Gdiplus::PointF roof[3] = {
            {ix + 11.0f, cy - 11.0f},
            {ix,         cy - 4.0f},
            {ix + 22.0f, cy - 4.0f}
        };
        g.FillPolygon(&ico_br, roof, 3);
        for (int i = 0; i < 4; ++i)
            g.FillRectangle(&ico_br, ix + 2.5f + i * 5.2f, cy - 3.0f, 2.2f, 10.0f);
        g.FillRectangle(&ico_br, ix - 1.0f, cy + 7.5f, 24.0f, 2.5f);
    }

    static void draw_official_portrait(Gdiplus::Graphics& g, float x, float y, float size, unsigned seed) {
        const Gdiplus::Color backs[] = {Gdiplus::Color(255, 18, 83, 106), Gdiplus::Color(255, 46, 67, 117),
            Gdiplus::Color(255, 113, 70, 42), Gdiplus::Color(255, 65, 92, 75), Gdiplus::Color(255, 100, 54, 82)};
        const Gdiplus::Color skins[] = {Gdiplus::Color(255, 238, 194, 157), Gdiplus::Color(255, 198, 142, 106),
            Gdiplus::Color(255, 152, 103, 78), Gdiplus::Color(255, 226, 174, 129)};
        Gdiplus::SolidBrush back(backs[seed % 5]);
        g.FillEllipse(&back, x, y, size, size);
        Gdiplus::SolidBrush jacket((seed % 2) ? Gdiplus::Color(255, 28, 40, 62) : Gdiplus::Color(255, 45, 54, 73));
        g.FillEllipse(&jacket, x + size * .14f, y + size * .59f, size * .72f, size * .55f);
        Gdiplus::SolidBrush shirt(Gdiplus::Color(255, 226, 231, 236));
        Gdiplus::PointF collar[3] = {{x + size * .39f, y + size * .62f}, {x + size * .61f, y + size * .62f},
            {x + size * .50f, y + size * .92f}};
        g.FillPolygon(&shirt, collar, 3);
        Gdiplus::SolidBrush skin(skins[(seed / 3) % 4]);
        g.FillRectangle(&skin, x + size * .43f, y + size * .49f, size * .14f, size * .18f);
        g.FillEllipse(&skin, x + size * .29f, y + size * .16f, size * .42f, size * .46f);
        Gdiplus::SolidBrush hair(Gdiplus::Color(255, 42 + (seed % 3) * 12, 34, 31));
        g.FillEllipse(&hair, x + size * .28f, y + size * .12f, size * .44f, size * .23f);
        Gdiplus::SolidBrush face_shadow(Gdiplus::Color(90, 40, 30, 25));
        g.FillEllipse(&face_shadow, x + size * .32f, y + size * .43f, size * .36f, size * .13f);
        Gdiplus::Pen outline(Gdiplus::Color(170, 226, 232, 240), std::max(1.0f, size * .025f));
        g.DrawEllipse(&outline, x, y, size, size);
    }

    void render_tile_bitmap(int w, int h, int gov, int tot, int pend, bool collapsed) {
        Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(tile_surf_.bits()));
        Gdiplus::Graphics g(&bmp);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.SetTextContrast(0);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));

        Gdiplus::Color top_c = panel_open ? Gdiplus::Color(255, 24, 92, 148)
            : (tile_hovered ? Gdiplus::Color(255, 28, 52, 84) : Gdiplus::Color(248, 18, 30, 50));
        Gdiplus::Color bot_c = panel_open ? Gdiplus::Color(255, 14, 58, 96)
            : (tile_hovered ? Gdiplus::Color(255, 16, 32, 54) : Gdiplus::Color(248, 10, 18, 32));
        fill_grad_rect(g, top_c, bot_c, 1.0f, 1.0f, static_cast<float>(w - 2), static_cast<float>(h - 2), 7.0f);

        Gdiplus::Color border = pend > 0 ? Gdiplus::Color(255, 245, 178, 42)
            : (panel_open ? Gdiplus::Color(255, 72, 198, 255) : Gdiplus::Color(230, 68, 118, 170));
        Gdiplus::Pen b_pen(border, pend > 0 ? 1.8f : 1.2f);
        draw_round_rect(g, b_pen, 1.0f, 1.0f, static_cast<float>(w - 2), static_cast<float>(h - 2), 7.0f);

        float cy = h * 0.5f;
        draw_dome_icon(g, 10.0f, cy, pend > 0 ? Gdiplus::Color(255, 248, 200, 88) : Gdiplus::Color(255, 215, 232, 250));

        ensure_ui_fonts();
        const Gdiplus::FontFamily& ff = *ff_segoe_;
        float title_sz = std::clamp(h * 0.25f, 10.5f, 14.5f);
        float sub_sz = std::clamp(h * 0.21f, 9.0f, 12.0f);
        Gdiplus::Font f_title(&ff, title_sz, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font f_sub(&ff, sub_sz, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush txt_br(Gdiplus::Color(255, 240, 246, 255));
        bool has_maj = gov > (tot / 2) && !collapsed;
        Gdiplus::SolidBrush sub_br(collapsed ? Gdiplus::Color(255, 255, 105, 97)
            : (has_maj ? Gdiplus::Color(255, 86, 224, 150) : Gdiplus::Color(255, 250, 190, 75)));

        float tx = 38.0f;
        g.DrawString(L"SEJM", -1, &f_title, Gdiplus::PointF(tx, cy - title_sz - 1.0f), &txt_br);
        std::wstring sub = collapsed ? L"UPADEK RZ\u0104DU" : utf8_w(std::to_string(gov) + "/" + std::to_string(tot));
        g.DrawString(sub.c_str(), -1, &f_sub, Gdiplus::PointF(tx, cy + 1.0f), &sub_br);

        if (pend > 0) {
            float br = std::clamp(h * 0.26f, 9.0f, 12.0f);
            float bx = w - br * 2.0f - 8.0f;
            float by = (h - br * 2.0f) * 0.5f;
            Gdiplus::SolidBrush badge_br(Gdiplus::Color(255, 235, 72, 66));
            g.FillEllipse(&badge_br, bx, by, br * 2.0f, br * 2.0f);
            Gdiplus::Font f_b(&ff, br * 1.1f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
            Gdiplus::StringFormat sf;
            sf.SetAlignment(Gdiplus::StringAlignmentCenter);
            sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            std::wstring bw = std::to_wstring(pend);
            g.DrawString(bw.c_str(), -1, &f_b, Gdiplus::RectF(bx, by, br * 2.0f, br * 2.0f), &sf, &txt_br);
        }
    }

    int add_hitbox(float x, float y, float w, float h, int action, int index = 0, int sub_index = 0) {
        hitboxes_.push_back({x, y, x + w, y + h, action, index, sub_index});
        return static_cast<int>(hitboxes_.size()) - 1;
    }

    void draw_btn(Gdiplus::Graphics& g, float x, float y, float w, float h, const std::wstring& label,
                  int action, int index = 0, bool primary = false, bool enabled = true, bool active = false, int sub_index = 0) {
        int id = enabled ? add_hitbox(x, y, w, h, action, index, sub_index) : -1;
        bool hov = (id >= 0 && hovered_hitbox == id);
        Gdiplus::Color top_c = !enabled ? Gdiplus::Color(255, 28, 38, 56)
            : active ? Gdiplus::Color(255, 245, 158, 11)
            : primary ? (hov ? Gdiplus::Color(255, 34, 211, 238) : Gdiplus::Color(255, 6, 182, 212))
            : (hov ? Gdiplus::Color(255, 51, 65, 85) : Gdiplus::Color(255, 36, 50, 74));
        Gdiplus::Color bot_c = !enabled ? Gdiplus::Color(255, 20, 29, 44)
            : active ? Gdiplus::Color(255, 217, 119, 6)
            : primary ? (hov ? Gdiplus::Color(255, 8, 145, 178) : Gdiplus::Color(255, 8, 145, 178))
            : (hov ? Gdiplus::Color(255, 36, 50, 74) : Gdiplus::Color(255, 30, 41, 59));
        fill_grad_rect(g, top_c, bot_c, x, y, w, h, 6.0f);
        Gdiplus::Pen pen(enabled ? (active ? Gdiplus::Color(255, 251, 191, 36)
                                           : (hov ? Gdiplus::Color(255, 245, 158, 11) : Gdiplus::Color(255, 51, 65, 85)))
                                 : Gdiplus::Color(255, 42, 52, 70), 1.2f);
        draw_round_rect(g, pen, x, y, w, h, 6.0f);

        ensure_ui_fonts();
        Gdiplus::Color txt_col = !enabled ? Gdiplus::Color(255, 100, 116, 139)
            : (active || primary ? Gdiplus::Color(255, 10, 15, 28) : Gdiplus::Color(255, 248, 250, 252));
        Gdiplus::SolidBrush tbr(txt_col);
        g.DrawString(label.c_str(), -1, f_btn_.get(), Gdiplus::RectF(x + 4, y, w - 8, h), sf_center_.get(), &tbr);
    }

    static std::wstring sys_name(parl::ElectoralSystem s) {
        if (s == parl::ElectoralSystem::FPTP) return L"FPTP (JOW)";
        if (s == parl::ElectoralSystem::SAINTE_LAGUE) return L"Sainte-Lagu\u00eb";
        return L"D'Hondt";
    }

    void render_panel_bitmap(parl::ParliamentEngine& parl, float pc_in_game, int rw_px, int rh_px) {
        ensure_ui_fonts();
        hitboxes_.clear();
        hitboxes_.reserve(96);
        Gdiplus::Bitmap bmp(rw_px, rh_px, rw_px * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(panel_surf_.bits()));
        Gdiplus::Graphics g(&bmp);
        g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.SetTextContrast(0);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        g.ScaleTransform(static_cast<float>(rw_px) / static_cast<float>(PANEL_W),
                         static_cast<float>(rh_px) / static_cast<float>(PANEL_H));

        // Web-dashboard Slate-Navy shell (#0f172a -> #1e293b)
        fill_grad_rect(g, Gdiplus::Color(252, 15, 23, 42), Gdiplus::Color(252, 12, 19, 36), 2, 2, PANEL_W - 4, PANEL_H - 4, 10.0f);
        Gdiplus::Pen shell_pen(Gdiplus::Color(255, 51, 65, 85), 1.8f);
        draw_round_rect(g, shell_pen, 2, 2, PANEL_W - 4, PANEL_H - 4, 10.0f);

        // Header bar (#1e293b) with D4GSE OVERHAUL gold pill badge
        fill_grad_rect(g, Gdiplus::Color(255, 30, 41, 59), Gdiplus::Color(255, 24, 34, 50), 4, 4, PANEL_W - 8, 54.0f, 8.0f);
        Gdiplus::Pen hdr_line(Gdiplus::Color(255, 51, 65, 85), 1.0f);
        g.DrawLine(&hdr_line, 4.0f, 58.0f, PANEL_W - 4.0f, 58.0f);

        const Gdiplus::Font& f_h1 = *f_h1_;
        const Gdiplus::Font& f_h2 = *f_h2_;
        const Gdiplus::Font& f_body = *f_body_;
        const Gdiplus::Font& f_small = *f_small_;
        const Gdiplus::Font& f_badge = *f_badge_;
        Gdiplus::SolidBrush c_white(Gdiplus::Color(255, 248, 250, 252));
        Gdiplus::SolidBrush c_gold(Gdiplus::Color(255, 245, 158, 11));
        Gdiplus::SolidBrush c_muted(Gdiplus::Color(255, 148, 163, 184));
        Gdiplus::SolidBrush c_green(Gdiplus::Color(255, 16, 185, 129));
        Gdiplus::SolidBrush c_red(Gdiplus::Color(255, 239, 68, 68));

        Gdiplus::StringFormat sf_c;
        sf_c.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf_c.SetLineAlignment(Gdiplus::StringAlignmentCenter);

        fill_grad_rect(g, Gdiplus::Color(255, 245, 158, 11), Gdiplus::Color(255, 217, 119, 6), 18.0f, 18.0f, 118.0f, 24.0f, 5.0f);
        g.DrawString(L"D4GSE v5.0", -1, &f_badge, Gdiplus::RectF(18.0f, 18.0f, 118.0f, 24.0f), &sf_c, &Gdiplus::SolidBrush(Gdiplus::Color(255, 10, 15, 28)));

        std::wstring title = L"IZBA PARLAMENTARNA  \u2022  " + utf8_w(parl.country);
        g.DrawString(title.c_str(), -1, &f_h1, Gdiplus::PointF(148.0f, 18.0f), &c_white);

        // Turn + Electoral system pill in header
        std::wstring meta_pill = L"Tura " + std::to_wstring(parl.turn) + L"  \u2022  " + sys_name(parl.electoral_system);
        Gdiplus::SolidBrush pill_bg(Gdiplus::Color(255, 36, 50, 74));
        fill_round_rect(g, pill_bg, 500.0f, 17.0f, 240.0f, 26.0f, 6.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 51, 65, 85), 1.0f), 500.0f, 17.0f, 240.0f, 26.0f, 6.0f);
        g.DrawString(meta_pill.c_str(), -1, &f_small, Gdiplus::RectF(500.0f, 17.0f, 240.0f, 26.0f), &sf_c, &c_gold);

        // Regime & Risk KPI Pill in header (x = 750..1110)
        int max_risk = std::max(parl.regime.coup_risk, parl.regime.revolution_risk);
        std::wstring reg_pill = utf8_w(parl.regime.current_def().name_pl) + L"  \u2022  Ryzyko: " + std::to_wstring(max_risk) + L"%";
        Gdiplus::Color reg_col = max_risk >= 70 ? Gdiplus::Color(255, 130, 32, 38) : (max_risk >= 45 ? Gdiplus::Color(255, 110, 74, 24) : Gdiplus::Color(255, 28, 44, 68));
        fill_round_rect(g, Gdiplus::SolidBrush(reg_col), 750.0f, 17.0f, 360.0f, 26.0f, 6.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 68, 88, 122), 1.0f), 750.0f, 17.0f, 360.0f, 26.0f, 6.0f);
        g.DrawString(reg_pill.c_str(), -1, &f_small, Gdiplus::RectF(750.0f, 17.0f, 360.0f, 26.0f), &sf_c, &c_white);

        draw_btn(g, PANEL_W - 156.0f, 14.0f, 94.0f, 34.0f, L"OD\u015aWIE\u017b", ACT_REFRESH);
        draw_btn(g, PANEL_W - 54.0f, 14.0f, 36.0f, 34.0f, L"X", ACT_CLOSE);

        // Top KPI strip (4 cards with accent bar & mini progress gauges)
        const float kpi_y = 66.0f;
        const float kpi_h = 58.0f;
        const float kpi_w = (PANEL_W - 40.0f - 30.0f) / 4.0f;
        int gov = parl.government_seats();
        int tot = std::max(1, parl.total_seats);
        int maj_req = tot / 2 + 1;
        bool has_maj = (gov >= maj_req) && !parl.gov_collapsed;
        auto stab = parl.evaluate_stability();
        int pend_n = static_cast<int>(parl.pending_count());

        const std::wstring kpi_lbls[4] = { L"MANDATY RZ\u0104DU / OPOZYCJI", L"STABILNO\u015a\u0106 KOALICJI", L"KAPITA\u0141 POLITYCZNY", L"PROJEKTY W SEJMIE" };
        const std::wstring kpi_vals[4] = {
            std::to_wstring(gov) + L" / " + std::to_wstring(parl.opposition_seats()) + (has_maj ? L" (Wi\u0119kszo\u015b\u0107)" : L" (Mniejszo\u015b\u0107!)"),
            std::to_wstring(stab.score) + L"/100  \u2022  " + utf8_w(stab.label),
            std::to_wstring(static_cast<int>(pc_in_game)) + L" PC",
            std::to_wstring(pend_n) + L" do g\u0142osowania"
        };
        const Gdiplus::Color accents[4] = {
            has_maj ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 244, 86, 86),
            stab.score >= 70 ? Gdiplus::Color(255, 62, 214, 132) : (stab.score >= 45 ? Gdiplus::Color(255, 245, 184, 56) : Gdiplus::Color(255, 244, 86, 86)),
            Gdiplus::Color(255, 56, 189, 248),
            pend_n > 0 ? Gdiplus::Color(255, 245, 184, 56) : Gdiplus::Color(255, 96, 120, 152)
        };
        for (int i = 0; i < 4; ++i) {
            float kx = 20.0f + i * (kpi_w + 10.0f);
            fill_grad_rect(g, Gdiplus::Color(255, 22, 32, 50), Gdiplus::Color(255, 16, 24, 38), kx, kpi_y, kpi_w, kpi_h, 8.0f);
            Gdiplus::Pen kp(Gdiplus::Color(255, 42, 62, 92), 1.0f);
            draw_round_rect(g, kp, kx, kpi_y, kpi_w, kpi_h, 8.0f);
            Gdiplus::SolidBrush acc(accents[i]);
            g.FillRectangle(&acc, kx + 2.0f, kpi_y + 8.0f, 3.5f, kpi_h - 16.0f);

            g.DrawString(kpi_lbls[i].c_str(), -1, &f_small, Gdiplus::PointF(kx + 14.0f, kpi_y + 7.0f), &c_muted);
            const Gdiplus::SolidBrush* val_br = &c_white;
            if (i == 0 && !has_maj) val_br = &c_red;
            else if (i == 1) val_br = stab.score >= 70 ? &c_green : (stab.score >= 45 ? &c_gold : &c_red);
            else if (i == 3 && pend_n > 0) val_br = &c_gold;
            g.DrawString(kpi_vals[i].c_str(), -1, &f_h2, Gdiplus::PointF(kx + 14.0f, kpi_y + 25.0f), val_br);

            if (i == 0 || i == 1) {
                float pct = (i == 0) ? std::clamp(static_cast<float>(gov) / tot, 0.0f, 1.0f) : (stab.score / 100.0f);
                Gdiplus::SolidBrush trk(Gdiplus::Color(255, 12, 18, 30));
                g.FillRectangle(&trk, kx + 14.0f, kpi_y + kpi_h - 8.0f, kpi_w - 26.0f, 4.0f);
                g.FillRectangle(&acc, kx + 14.0f, kpi_y + kpi_h - 8.0f, (kpi_w - 26.0f) * pct, 4.0f);
            }
        }

        // Zakladka urzedu zmienia nazwe zgodnie z ustrojem; w monarchii nie udaje prezydenta.
        const bool monarchy_tab = parl.regime.current_regime_id == "CONSTITUTIONAL_MONARCHY" ||
                                  parl.regime.current_regime_id == "ABSOLUTE_MONARCHY";
        const std::string& regime_id = parl.regime.current_regime_id;
        const wchar_t* head_tab = monarchy_tab ? L"MONARCHA" :
            ((regime_id == "PARLIAMENTARY_DEMOCRACY" || regime_id == "PRESIDENTIAL_DEMOCRACY" || regime_id == "HYBRID_REGIME") ? L"PREZYDENT" :
            (regime_id == "MILITARY_JUNTA" ? L"RADA" :
            (regime_id == "DICTATORSHIP" ? L"DYKTATOR" :
            (regime_id == "CORPORATIST_STATE" ? L"KANCLERZ" :
            (regime_id == "THEOCRATIC_STATE" ? L"ZWIERZCHNIK" : L"PRZYW\u00d3DCA")))));
        const bool has_senate = true; // Senat domyslnie dostepny dla kazdego kraju
        const int tab_count = 11;
        const wchar_t* tabs[11] = { L"USTAWY", L"KOALICJA", L"DYSCYPLINA", L"POS\u0141OWIE",
                                    L"RZ\u0104D", L"HISTORIA", L"USTR\u00d3J", L"GOSPOD.",
                                    head_tab, L"S\u0104DY I TK",
                                    parl.regime.upper_chamber_mode == 2 ? L"RADA KOR." : L"SENAT" };
        int sen_pend = 0;
        for (const auto& b : parl.bills) if (b.stage == parl::BillStage::UPPER_HOUSE) ++sen_pend;
        // Pionowy pasek nawigacji od gory na dol (11 zakladek w 4 grupach tematycznych)
        const float nav_x = 18.0f, nav_w = 136.0f;
        const float nav_y0 = 132.0f, nav_step = 49.0f, nav_h = 43.0f;
        Gdiplus::Pen sep_pen(Gdiplus::Color(110, 148, 163, 184), 1.0f);
        float extra_gap = 0.0f;
        for (int t = 0; t < tab_count; ++t) {
            if (t == 1 || t == 5 || t == 8) {
                float sy = nav_y0 + t * nav_step + extra_gap - 3.0f;
                g.DrawLine(&sep_pen, nav_x + 8.0f, sy, nav_x + nav_w - 8.0f, sy);
                extra_gap += 6.0f;
            }
            float ty = nav_y0 + t * nav_step + extra_gap;
            std::wstring tlbl = tabs[t];
            if (t == 0 && pend_n > 0) tlbl += L" (" + std::to_wstring(pend_n) + L")";
            if (t == 10 && sen_pend > 0) tlbl += L" (" + std::to_wstring(sen_pend) + L")";
            draw_btn(g, nav_x, ty, nav_w, nav_h, tlbl, ACT_TAB, t, false, true, active_tab == t);
        }

        const float body_y = 132.0f;
        const float body_h = parl.protest_active ? 542.0f : 576.0f;
        const float left_x = 164.0f, left_w = 572.0f;
        const float right_x = left_x + left_w + 12.0f, right_w = PANEL_W - right_x - 20.0f;

        Gdiplus::SolidBrush pane_bg(Gdiplus::Color(255, 16, 24, 39));
        Gdiplus::Pen pane_pen(Gdiplus::Color(255, 42, 62, 92), 1.1f);
        fill_round_rect(g, pane_bg, left_x, body_y, left_w, body_h, 9.0f);
        draw_round_rect(g, pane_pen, left_x, body_y, left_w, body_h, 9.0f);
        fill_round_rect(g, pane_bg, right_x, body_y, right_w, body_h, 9.0f);
        draw_round_rect(g, pane_pen, right_x, body_y, right_w, body_h, 9.0f);

        if (parl.rescue_state == parl::RescueState::NEGOTIATING) {
            render_rescue_coalition_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        } else if (parl.pending_judicial_block.active) {
            const float mx = 160.0f, my = 220.0f, mw = PANEL_W - 320.0f, mh = 340.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 22, 36)), mx, my, mw, mh, 12.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 244, 86, 86), 2.2f), mx, my, mw, mh, 12.0f);
            g.DrawString(L"WYROK TRYBUNA\u0141U KONSTYTUCYJNEGO", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 24), &c_red);
            g.DrawString(utf8_w("Ustawa: " + parl.pending_judicial_block.bill_title).c_str(), -1, &f_body, Gdiplus::PointF(mx + 26, my + 62), &c_white);
            g.DrawString(utf8_w(parl.pending_judicial_block.reason).c_str(), -1, &f_small, Gdiplus::PointF(mx + 26, my + 98), &c_gold);
            draw_btn(g, mx + 26, my + 240, 420, 48, L"USZANUJ WYROK TK (+4 Legitymizacji, zwrot 50% PC)", ACT_JUDICIAL_DECISION, 0, true, true);
            draw_btn(g, mx + 466, my + 240, 460, 48, L"ZIGNORUJ WYROK (-12 PC, -20 Legitymizacji!)", ACT_JUDICIAL_DECISION, 1, false, pc_in_game >= 12.0f);
        } else if (parl.pending_exec_veto.active) {
            const float mx = 160.0f, my = 220.0f, mw = PANEL_W - 320.0f, mh = 340.0f;
            const bool player_head = !parl.player_party_id.empty() && parl.regime.head_of_state_party_id == parl.player_party_id;
            const bool ai_veto = !player_head && (parl.pending_exec_veto.summary.find("WETO AI") != std::string::npos);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 26, 42)), mx, my, mw, mh, 12.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 184, 56), 2.2f), mx, my, mw, mh, 12.0f);
            g.DrawString(ai_veto ? L"WETO PREZYDENTA AI (UZASADNIENIE)" : L"PODPIS G\u0141OWY PA\u0143STWA / PRAWO WETA",
                         -1, &f_h2, Gdiplus::PointF(mx + 26, my + 24), ai_veto ? &c_red : &c_gold);
            g.DrawString(utf8_w(parl.pending_exec_veto.bill.title).c_str(), -1, &f_body, Gdiplus::PointF(mx + 26, my + 62), &c_white);
            g.DrawString(utf8_w(parl.pending_exec_veto.summary).c_str(), -1, &f_small, Gdiplus::RectF(mx + 26, my + 98, mw - 52, 110.0f), nullptr, &c_gold);
            if (ai_veto) {
                draw_btn(g, mx + 26, my + 240, 886, 48,
                         L"PRZEKA\u017b DO SEJMU JAKO USTAW\u0118 O ODRZUCENIE WETA (3/5 lub 2/3)", ACT_EXEC_VETO, 1, true, true);
            } else {
                draw_btn(g, mx + 26, my + 240, 420, 48, L"PODPISZ USTAW\u0118 (Wchodzi do gry)", ACT_EXEC_VETO, 0, true, true);
                draw_btn(g, mx + 466, my + 240, 460, 48, L"ZAWETUJ (-6 PC -> Sejm glosuje 3/5)", ACT_EXEC_VETO, 1, false, pc_in_game >= 6.0f);
            }
        } else if (const_modal_open) {
            render_constitution_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        } else if (regime_node_modal_open) {
            render_regime_node_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        } else if (negotiation_modal_open) {
            render_negotiation_table_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        } else if (parl.regime.pending_crisis_modal) {
            render_regime_crisis_modal(g, parl, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        } else if (parl.pending_event_modal.active) {
            const float mx = 180.0f, my = 220.0f, mw = PANEL_W - 360.0f, mh = 310.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 28, 46)), mx, my, mw, mh, 12.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.2f), mx, my, mw, mh, 12.0f);
            g.DrawString((L"WYDARZENIE POLITYCZNE (TURA " + std::to_wstring(parl.pending_event_modal.turn) + L")").c_str(),
                         -1, &f_h2, Gdiplus::PointF(mx + 26, my + 24), &c_gold);
            g.DrawString(utf8_w(parl.pending_event_modal.title_pl).c_str(),
                         -1, &f_h2, Gdiplus::PointF(mx + 26, my + 62), &c_white);
            g.DrawString(utf8_w("Warunek: " + parl.pending_event_modal.trigger_expr).c_str(),
                         -1, &f_small, Gdiplus::PointF(mx + 26, my + 100), &c_muted);
            g.DrawString(utf8_w("Skutki: " + parl.pending_event_modal.effects_summary).c_str(),
                         -1, &f_body, Gdiplus::RectF(mx + 26, my + 132, mw - 52, 70.0f), nullptr, &c_green);
            draw_btn(g, mx + 26, my + 230, mw - 52, 46, L"PRZYJMUJ\u0118 DO WIADOMO\u015aCI (ZAMKNIJ)", ACT_DISMISS_EVENT, 0, true, true);
        } else if (active_tab == 0) render_tab_legislation(g, parl, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 1) render_tab_coalition(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 2) render_tab_discipline(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted);
        else if (active_tab == 3) render_tab_mps(g, parl, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 4 && government_view != 1) render_tab_government(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 4) render_tab_noconf(g, parl, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 5) render_tab_history(g, parl, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 6) render_tab_regime(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 7) render_tab_economy(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 8) render_tab_president(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 9) render_tab_courts(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 10 && has_senate) render_tab_senate(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else render_tab_government(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);

        if (parl.protest_active) {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 68, 22, 28)), 20.0f, 682.0f, PANEL_W - 40.0f, 30.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 239, 68, 68), 1.2f), 20.0f, 682.0f, PANEL_W - 40.0f, 30.0f, 6.0f);
            std::wstring pr_txt = L"PROTEST (" + std::to_wstring(parl.protest_turns) + L"t): " + utf8_w(parl.protest_reason);
            g.DrawString(pr_txt.c_str(), -1, &f_small, Gdiplus::RectF(30.0f, 687.0f, PANEL_W - 310.0f, 20.0f), nullptr, &c_white);
            draw_btn(g, PANEL_W - 266.0f, 685.0f, 114.0f, 24.0f, L"DIALOG (-3 PC)", ACT_RESOLVE_PROTEST, 0, true, pc_in_game >= 3.0f);
            draw_btn(g, PANEL_W - 144.0f, 685.0f, 116.0f, 24.0f, L"ROZP\u0118D\u0179 (-2 PC)", ACT_RESOLVE_PROTEST, 1, false, pc_in_game >= 2.0f);
        }
        // Bottom Status Toast Strip (y = 716..748)
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 21, 34)), 20.0f, 716.0f, PANEL_W - 40.0f, 30.0f, 6.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 36, 52, 78), 1.0f), 20.0f, 716.0f, PANEL_W - 40.0f, 30.0f, 6.0f);
        std::wstring sb = parl.status_banner.empty()
            ? L"Wskaz\u00f3wka: Wprowad\u017a lub zmie\u0144 ustaw\u0119 w grze, przejd\u017a do kolejnej tury i przeg\u0142osuj j\u0105 tutaj (F9)."
            : utf8_w(parl.status_banner);
        g.DrawString(sb.c_str(), -1, &f_small, Gdiplus::PointF(30.0f, 723.0f), parl.status_banner.empty() ? &c_muted : &c_gold);
    }

    void render_rescue_coalition_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                       const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                       const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                       const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                       const Gdiplus::SolidBrush& c_red) {
        const float mx = 90.0f, my = 156.0f, mw = PANEL_W - 180.0f, mh = 560.0f;
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 21, 36)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 2.0f), mx, my, mw, mh, 12.0f);

        const wchar_t* title = parl.forming_has_majority
            ? L"NOC WYBORCZA — WYGRANA WI\u0118KSZO\u015aCIOWA (WYBIERZ OPCJ\u0118)"
            : (parl.election_was_loss
                ? L"NOC WYBORCZA — UTRACONO WI\u0118KSZO\u015a\u0106 (WYBIERZ OPCJ\u0118)"
                : L"NOC WYBORCZA — BRAK WI\u0118KSZO\u015aCI (WYBIERZ OPCJ\u0118, ABY KONTYNUOWA\u0106)");
        g.DrawString(title, -1, &f_h2, Gdiplus::PointF(mx + 24.0f, my + 16.0f), &c_gold);

        char info_buf[192];
        std::snprintf(info_buf, sizeof(info_buf),
            "Wynik wyborow: %.1f%% | Twoje mandaty: %d/%d (wiekszosc > %d) | Proby koalicyjne: %d | PC: %.0f",
            parl.last_player_vote_pct, parl.government_seats(), parl.total_seats,
            parl.total_seats / 2, parl.rescue_attempts_left, pc_in_game);
        g.DrawString(utf8_w(info_buf).c_str(), -1, &f_body, Gdiplus::PointF(mx + 24.0f, my + 44.0f), &c_white);

        int calc_seats = 0;
        const size_t n_calc = std::min<size_t>(4, parl.parties.size());
        const float cw_calc = (mw - 48.0f - 200.0f) / std::max<size_t>(1, n_calc);
        for (size_t pi = 0; pi < n_calc; ++pi) {
            const bool sel_c = (election_calc_mask & (1u << static_cast<unsigned>(pi))) != 0;
            if (sel_c) calc_seats += parl.parties[pi].seats;
            std::string clbl = parl.parties[pi].name.substr(0, 10) + ": " + std::to_string(parl.parties[pi].seats);
            draw_btn(g, mx + 24.0f + static_cast<float>(pi) * (cw_calc + 4.0f), my + 64.0f, cw_calc, 20.0f,
                     utf8_w(clbl), ACT_ELECTION_CALC, static_cast<int>(pi), false, true, sel_c);
        }
        char calc_tot[64];
        std::snprintf(calc_tot, sizeof(calc_tot), "Kalkulator: %d/%d", calc_seats, parl.total_seats);
        g.DrawString(utf8_w(calc_tot).c_str(), -1, &f_small, Gdiplus::PointF(mx + mw - 190.0f, my + 67.0f),
                     (calc_seats * 2 > parl.total_seats) ? &c_green : &c_gold);

        long long elapsed_s = (parl.election_flow_entered_ms > 0)
            ? std::max<long long>(0, (static_cast<long long>(GetTickCount64()) - static_cast<long long>(parl.election_flow_entered_ms)) / 1000LL)
            : 0LL;
        long long rem_s = std::max<long long>(0, 300LL - elapsed_s);
        char wd_buf[160];
        std::snprintf(wd_buf, sizeof(wd_buf),
            "Bez decyzji za %llds zostanie powolany rzad mniejszosciowy (bezpiecznik).", rem_s);
        g.DrawString(utf8_w(wd_buf).c_str(), -1, &f_small, Gdiplus::PointF(mx + 24.0f, my + 86.0f), &c_muted);

        float cy = my + 106.0f;
        if (parl.forming_has_majority) {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 46, 36)), mx + 24.0f, cy, mw - 48.0f, 54.0f, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 34, 197, 94), 1.4f), mx + 24.0f, cy, mw - 48.0f, 54.0f, 8.0f);
            g.DrawString(L"Samodzielna wi\u0119kszo\u015b\u0107 parlamentarna — mo\u017cesz od razu obj\u0105\u0107 rz\u0105dy.", -1, &f_body,
                         Gdiplus::PointF(mx + 38.0f, cy + 16.0f), &c_green);
            draw_btn(g, mx + mw - 260.0f, cy + 9.0f, 220.0f, 36.0f, L"UTW\u00d3RZ RZ\u0104D WI\u0118KSZO\u015aCIOWY",
                     ACT_FORM_MAJORITY, 0, true, true);
            cy += 64.0f;
        }

        int shown = 0;
        for (size_t i = 0; i < parl.rescue_offers.size() && shown < 4; ++i, ++shown) {
            const auto& off = parl.rescue_offers[i];
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 23, 33, 54)), mx + 24.0f, cy, mw - 48.0f, 60.0f, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(off.failed ? Gdiplus::Color(255, 185, 28, 28) : Gdiplus::Color(255, 51, 70, 102), 1.1f),
                            mx + 24.0f, cy, mw - 48.0f, 60.0f, 8.0f);

            g.DrawString(utf8_w(off.label).c_str(), -1, &f_body, Gdiplus::PointF(mx + 38.0f, cy + 8.0f), &c_white);
            char det[192];
            std::snprintf(det, sizeof(det),
                "Mandaty razem: %d/%d  |  Koszt: %d PC  |  Szansa: %d%%  |  Kara stab.: -%d",
                off.combined_seats, parl.total_seats, off.pc_cost, off.success_pct, off.start_stability_penalty);
            g.DrawString(utf8_w(det).c_str(), -1, &f_small, Gdiplus::PointF(mx + 38.0f, cy + 34.0f),
                         off.failed ? &c_red : &c_green);

            bool can_try = !off.attempted && parl.rescue_attempts_left > 0 && pc_in_game >= 4.0f;
            draw_btn(g, mx + mw - 230.0f, cy + 12.0f, 190.0f, 36.0f,
                     off.failed ? L"ODRZUCILI" : L"NEGOCJUJ KOALICJ\u0118",
                     ACT_RESCUE_NEGOTIATE, static_cast<int>(i), true, can_try);
            cy += 68.0f;
        }

        // Bottom 4 alternative exits (Minority, Caretaker, Opposition Mode, Resign/Game Over)
        const float by = my + mh - 54.0f;
        const float bw = (mw - 48.0f - 30.0f) / 4.0f;
        draw_btn(g, mx + 24.0f, by, bw, 36.0f,
                 parl.forming_has_majority ? L"RZ\u0104D MNIEJSZO\u015aCIOWY" : L"KONTYNUUJ (MNIEJSZO\u015aCIOWY)",
                 ACT_FORM_MINORITY, 0, !parl.forming_has_majority, true);
        draw_btn(g, mx + 24.0f + (bw + 10.0f), by, bw, 36.0f, L"RZ\u0104D TYMCZASOWY (1T)", ACT_FORM_CARETAKER, 0, false, true);
        draw_btn(g, mx + 24.0f + (bw + 10.0f) * 2.0f, by, bw, 36.0f, L"TRYB OPOZYCJI", ACT_ENTER_OPPOSITION, 0, false, true);
        draw_btn(g, mx + 24.0f + (bw + 10.0f) * 3.0f, by, bw, 36.0f, L"REZYGNACJA (KONIEC)", ACT_RESCUE_SURRENDER, 0, false, true);
    }

    void draw_hemicycle(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                        float x, float y, float w, float h,
                        const Gdiplus::Font& f_small, const Gdiplus::SolidBrush& c_white,
                        const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_gold) {
        if (parl.mps.empty()) return;
        // Hemicycle arena container (#1e2d48 -> #141f33)
        float arena_h = h - 54.0f;
        fill_grad_rect(g, Gdiplus::Color(255, 30, 45, 72), Gdiplus::Color(255, 20, 31, 51), x, y, w, arena_h, 8.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 51, 65, 85), 1.0f), x, y, w, arena_h, 8.0f);

        float bar_y = y + 8.0f;
        float cx_bar = x + 10.0f;
        float bar_tot_w = w - 20.0f;
        int tot_with_vac = std::max<int>(1, static_cast<int>(parl.mps.size()) + parl.vacant_seats);
        for (const auto& party : parl.parties) {
            float seg = bar_tot_w * static_cast<float>(party.seats) / static_cast<float>(tot_with_vac);
            if (seg > 0.5f) {
                Gdiplus::SolidBrush pb(Gdiplus::Color(255, party.r, party.g, party.b));
                g.FillRectangle(&pb, cx_bar, bar_y, seg, 8.0f);
                cx_bar += seg;
            }
        }
        if (parl.vacant_seats > 0) {
            float vseg = bar_tot_w * static_cast<float>(parl.vacant_seats) / static_cast<float>(tot_with_vac);
            if (vseg > 0.5f) {
                Gdiplus::SolidBrush vb(Gdiplus::Color(255, 75, 85, 99));
                g.FillRectangle(&vb, cx_bar, bar_y, vseg, 8.0f);
            }
        }

        const float cx = x + w * 0.5f;
        const float baseline = y + h - 92.0f;
        const float r_max = std::min(w * 0.44f, (h - 108.0f) * 0.92f);
        const float r_min = r_max * 0.30f;
        const int rows = 8;
        const int active_total = static_cast<int>(parl.mps.size());
        const int total = active_total + std::max(0, parl.vacant_seats);
        const float dot_r = std::clamp(r_max * 0.025f, 3.5f, 5.2f);

        // Subtle concentric arc guide rings
        Gdiplus::Pen arc_pen(Gdiplus::Color(42, 86, 130, 186), 1.0f);
        for (int r = 0; r < rows; r += 2) {
            float rad = r_min + (r_max - r_min) * (static_cast<float>(r) / std::max(1, rows - 1));
            float rx_a = rad;
            float ry_a = rad * 0.84f;
            g.DrawArc(&arc_pen, cx - rx_a, baseline - ry_a, rx_a * 2.0f, ry_a * 2.0f, 180.0f, 180.0f);
        }

        // Distribute seats across 8 arcs proportional to radius, then sort Left->Right by angle (wedge seating!)
        struct SeatSlot { float angle; float rad; };
        std::vector<SeatSlot> slots;
        slots.reserve(total);
        float rad_sum = 0.0f;
        std::vector<float> row_rads(rows);
        for (int r = 0; r < rows; ++r) {
            row_rads[r] = r_min + (r_max - r_min) * (static_cast<float>(r) / std::max(1, rows - 1));
            rad_sum += row_rads[r];
        }
        int assigned = 0;
        std::vector<int> row_counts(rows, 0);
        for (int r = 0; r < rows; ++r) {
            row_counts[r] = std::max(1, static_cast<int>(std::floor(total * (row_rads[r] / rad_sum))));
            assigned += row_counts[r];
        }
        for (int r = rows - 1; assigned < total; r = (r == 0 ? rows - 1 : r - 1)) {
            row_counts[r]++;
            assigned++;
        }
        for (int r = rows - 1; assigned > total; r = (r == 0 ? rows - 1 : r - 1)) {
            if (row_counts[r] > 1) { row_counts[r]--; assigned--; }
        }
        for (int r = 0; r < rows; ++r) {
            int cnt = row_counts[r];
            for (int c = 0; c < cnt; ++c) {
                float angle = 3.14159265f - ((c + 0.5f) / cnt) * 3.14159265f;
                slots.push_back({angle, row_rads[r]});
            }
        }
        std::sort(slots.begin(), slots.end(), [](const SeatSlot& a, const SeatSlot& b) {
            if (std::fabs(a.angle - b.angle) > 1e-4f) return a.angle > b.angle; // 180 deg (Left) -> 0 deg (Right)
            return a.rad < b.rad;
        });

        bool show_votes = color_by_votes && parl.last_result.valid;
        std::map<std::string, const parl::Party*> pmap;
        for (const auto& p : parl.parties) pmap[p.id] = &p;

        int za_c = 0, ag_c = 0, ab_c = 0;
        for (int i = 0; i < total && i < static_cast<int>(slots.size()); ++i) {
            float angle = slots[i].angle;
            float rad = slots[i].rad;
            float px = cx + std::cos(angle) * rad;
            float py = baseline - std::sin(angle) * rad * 0.84f;

            if (i >= active_total) {
                // B2: Ciemnoszary pusty okrag dla wakujacych mandatow (zbanowane partie)
                Gdiplus::Pen vpen(Gdiplus::Color(255, 75, 85, 99), 1.3f);
                g.DrawEllipse(&vpen, px - dot_r, py - dot_r, dot_r * 2.0f, dot_r * 2.0f);
                continue;
            }

            const auto& mp = parl.mps[i];
            Gdiplus::Color dc(255, 130, 140, 155);
            if (show_votes) {
                if (mp.last_vote == parl::VoteChoice::FOR) { dc = Gdiplus::Color(255, 42, 214, 118); za_c++; }
                else if (mp.last_vote == parl::VoteChoice::AGAINST) { dc = Gdiplus::Color(255, 238, 68, 68); ag_c++; }
                else { dc = Gdiplus::Color(255, 196, 156, 56); ab_c++; }
            } else {
                auto it = pmap.find(mp.party_id);
                if (it != pmap.end())
                    dc = Gdiplus::Color(255, it->second->r, it->second->g, it->second->b);
            }
            Gdiplus::SolidBrush dbr(dc);
            g.FillEllipse(&dbr, px - dot_r, py - dot_r, dot_r * 2.0f, dot_r * 2.0f);
            if (mp.is_minister) {
                Gdiplus::Pen mpen(Gdiplus::Color(255, 255, 215, 40), 1.3f);
                g.DrawEllipse(&mpen, px - dot_r - 1.1f, py - dot_r - 1.1f, dot_r * 2.0f + 2.2f, dot_r * 2.0f + 2.2f);
            }
            if (show_votes && mp.last_rebel) {
                Gdiplus::Pen rpen(Gdiplus::Color(255, 255, 255, 255), 1.5f);
                g.DrawEllipse(&rpen, px - dot_r - 1.4f, py - dot_r - 1.4f, dot_r * 2.0f + 2.8f, dot_r * 2.0f + 2.8f);
            }
            if (i == selected_mp || i == hovered_mp) {
                Gdiplus::Pen spen(Gdiplus::Color(255, 100, 220, 255), 2.0f);
                g.DrawEllipse(&spen, px - dot_r - 2.0f, py - dot_r - 2.0f, dot_r * 2.0f + 4.0f, dot_r * 2.0f + 4.0f);
            }
            add_hitbox(px - dot_r - 1.5f, py - dot_r - 1.5f, dot_r * 2.0f + 3.0f, dot_r * 2.0f + 3.0f, ACT_SELECT_MP, i);
        }

        // Legend row
        float ly = y + h - 76.0f;
        if (show_votes) {
            std::wstring leg = L"G\u0141OSY:  ZA " + std::to_wstring(za_c) +
                               L"   |   PRZECIW " + std::to_wstring(ag_c) +
                               L"   |   WSTRZ. " + std::to_wstring(ab_c) +
                               L"   |   Bia\u0142a obw\u00f3dka: Bunt   |   Z\u0142ota: Minister";
            g.DrawString(leg.c_str(), -1, &f_small, Gdiplus::PointF(x + 4, ly + 2.0f), &c_white);
        } else {
            float lx = x;
            for (const auto& p : parl.parties) {
                if (p.seats <= 0) continue;
                Gdiplus::SolidBrush pb(Gdiplus::Color(255, p.r, p.g, p.b));
                g.FillRectangle(&pb, lx, ly + 4.0f, 10.0f, 10.0f);
                std::wstring lbl = utf8_w(p.name.substr(0, 14) + " (" + std::to_string(p.seats) + ")");
                g.DrawString(lbl.c_str(), -1, &f_small, Gdiplus::PointF(lx + 13.0f, ly + 1.0f), &c_muted);
                lx += 148.0f;
                if (lx > x + w - 120.0f) { lx = x; ly += 16.0f; }
            }
            if (parl.vacant_seats > 0) {
                Gdiplus::Pen vp(Gdiplus::Color(255, 100, 116, 139), 1.4f);
                g.DrawEllipse(&vp, lx, ly + 4.0f, 10.0f, 10.0f);
                std::wstring vlbl = L"WAKATY (" + std::to_wstring(parl.vacant_seats) + L")";
                g.DrawString(vlbl.c_str(), -1, &f_small, Gdiplus::PointF(lx + 13.0f, ly + 1.0f), &c_muted);
            }
        }

        // MP inspector strip along bottom of Hemicycle pane
        int show_idx = (hovered_mp >= 0 && hovered_mp < active_total) ? hovered_mp : ((selected_mp >= 0 && selected_mp < active_total) ? selected_mp : -1);
        if (show_idx >= 0) {
            const auto& mp = parl.mps[show_idx];
            float iy = y + h - 44.0f;
            fill_grad_rect(g, Gdiplus::Color(255, 24, 38, 62), Gdiplus::Color(255, 17, 26, 44), x, iy, w, 40.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 52, 82, 122), 1.0f), x, iy, w, 40.0f, 6.0f);
            std::string pname = mp.party_id;
            auto pit = pmap.find(mp.party_id);
            if (pit != pmap.end()) pname = pit->second->name;
            std::wstring info = utf8_w(mp.name + "  [" + pname + " \u2022 " + mp.constituency + "]  Lojalno\u015b\u0107: " +
                                       std::to_string(static_cast<int>(mp.loyalty * 100.0f)) + "%");
            if (mp.is_minister) info += L"  |  " + utf8_w(mp.portfolio);
            g.DrawString(info.c_str(), -1, &f_small, Gdiplus::PointF(x + 10, iy + 4), &c_gold);
            std::wstring sub = parl.last_result.valid
                ? utf8_w(mp.faction + "  \u2022  " + mp.last_reason)
                : utf8_w(mp.faction + "  \u2022  Kliknij kropke posla, aby zobaczyc szczegoly.");
            g.DrawString(sub.c_str(), -1, &f_small, Gdiplus::PointF(x + 10, iy + 21), &c_muted);
        }
    }

    void render_tab_legislation(Gdiplus::Graphics& g, parl::ParliamentEngine& parl,
                                float lx, float by, float lw, float bh, float rx, float rw,
                                const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                const Gdiplus::SolidBrush& c_red) {
        // Przelacznik izb w jednym, stalym miejscu (gorny prawy rog panelu),
        // niezaleznie od tego, ktora izba jest aktualnie wyswietlana.
        draw_btn(g, lx + lw - 352, by + 8, 68, 28, L"SEJM", ACT_LEG_CHAMBER, 0, false, true, leg_chamber_view == 0);
        draw_btn(g, lx + lw - 278, by + 8, 70, 28, L"SENAT", ACT_LEG_CHAMBER, 1, false, true, leg_chamber_view == 1);
        if (leg_chamber_view == 1) {
            render_tab_senate(g, parl, 99.0f, lx, by, lw, bh - 40.0f, rx, rw, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return;
        }
        g.DrawString(L"SALA SEJMOWA (HEMICYKL)", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        draw_btn(g, lx + lw - 202, by + 8, 186, 28,
            color_by_votes ? L"Widok: WYNIK G\u0141OSOWANIA" : L"Widok: PARTIE", ACT_HEMICYCLE_MODE);
        draw_hemicycle(g, parl, lx + 16, by + 42, lw - 32, bh - 92, f_small, c_white, c_muted, c_gold);
        g.DrawString(utf8_w(parl.leader_of_opposition_label() + "  |  " + parl.sejm_marshal_label()).c_str(),
                     -1, &f_small, Gdiplus::PointF(lx + 16, by + bh - 46), &c_gold);
        if (!parl.pending_interpellations.empty()) {
            g.DrawString(utf8_w(parl.pending_interpellations[0]).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + bh - 23), &c_white);
            draw_btn(g, lx + lw - 166, by + bh - 26, 74, 22, L"ODPOW.", ACT_ANSWER_INTERP, 0, true, true, false, 1);
            draw_btn(g, lx + lw - 86, by + bh - 26, 74, 22, L"ODRZU\u0106", ACT_ANSWER_INTERP, 0, false, true, false, 0);
        } else {
            g.DrawString(utf8_w(parl.opposition_stance_summary()).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + bh - 23), &c_muted);
        }

        g.DrawString(L"PROJEKTY USTAW W SEJMIE", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        cached_active_policies.clear();
        for (const auto& kv : parl.tracked) {
            if (kv.second.committed_active == 1 && !kv.second.pending_sejm)
                cached_active_policies.push_back(kv.first);
        }
        if (repeal_sel_idx >= static_cast<int>(cached_active_policies.size()))
            repeal_sel_idx = 0;

        bill_rows_.clear();
        for (int i = 0; i < static_cast<int>(parl.bills.size()); ++i) {
            const auto st = parl.bills[static_cast<size_t>(i)].stage;
            if (st == parl::BillStage::UPPER_HOUSE) continue; // Senat ma wlasna liste
            bill_rows_.push_back(i);
        }

        if (selected_bill >= static_cast<int>(bill_rows_.size()))
            selected_bill = std::max(0, static_cast<int>(bill_rows_.size()) - 1);

        if (bill_rows_.empty()) {
            g.DrawString(L"Brak ustaw czekaj\u0105cych na g\u0142osowanie.\n\n"
                         L"Wprowad\u017a ustaw\u0119, zmie\u0144 suwak lub kliknij Cancel Policy\n"
                         L"w grze \u2014 projekt pojawi si\u0119 tutaj natychmiast (Tura N).",
                         -1, &f_body, Gdiplus::PointF(rx + 18, by + 54), &c_muted);

            // Cancel Policy (REPEAL_POLICY) quick panel when no bills are blocking
            if (!cached_active_policies.empty()) {
                float cy_box = by + 206.0f;
                fill_grad_rect(g, Gdiplus::Color(255, 24, 34, 52), Gdiplus::Color(255, 18, 26, 42),
                               rx + 14, cy_box, rw - 28, 126.0f, 7.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 58, 86, 124), 1.0f),
                                rx + 14, cy_box, rw - 28, 126.0f, 7.0f);
                g.DrawString(L"WYCOFAJ AKTYWN\u0104 POLITYK\u0118 (CANCEL POLICY)", -1, &f_small, Gdiplus::PointF(rx + 24, cy_box + 10), &c_gold);
                const std::string& pid = cached_active_policies[repeal_sel_idx];
                std::wstring ptitle = utf8_w(parl.policy_title(pid));
                int cpc = parl.policy_cancel_pc(pid);
                draw_btn(g, rx + 24, cy_box + 34, rw - 48, 34, L"Polityka: " + ptitle + L"  \u25B6", ACT_CYCLE_REPEAL_POL);
                draw_btn(g, rx + 24, cy_box + 76, rw - 48, 36,
                         L"CANCEL POLICY \u2014 ZG\u0141O\u015a WYCOFANIE (-" + std::to_wstring(cpc) + L" PC)",
                         ACT_CANCEL_ACTIVE_POL, 0, true);
            }
        } else {
            const int b_per_page = 3;
            int b_total_pages = std::max(1, (static_cast<int>(bill_rows_.size()) + b_per_page - 1) / b_per_page);
            int b_cur_page = std::clamp(bill_page, 0, b_total_pages - 1);
            if (b_total_pages > 1) {
                draw_btn(g, rx + rw - 118.0f, by + 10.0f, 24.0f, 22.0f, L"<", ACT_BILL_PAGE, -1, false, b_cur_page > 0);
                std::wstring bp_lbl = std::to_wstring(b_cur_page + 1) + L"/" + std::to_wstring(b_total_pages);
                g.DrawString(bp_lbl.c_str(), -1, &f_small, Gdiplus::PointF(rx + rw - 88.0f, by + 13.0f), &c_white);
                draw_btn(g, rx + rw - 44.0f, by + 10.0f, 24.0f, 22.0f, L">", ACT_BILL_PAGE, +1, false, b_cur_page + 1 < b_total_pages);
            }
            float ry = by + 38.0f;
            int start_row = b_cur_page * b_per_page;
            int end_row = std::min(static_cast<int>(bill_rows_.size()), start_row + b_per_page);
            for (int row = start_row; row < end_row; ++row) {
                const auto& bill = parl.bills[bill_rows_[row]];
                bool sel = (row == selected_bill);
                fill_grad_rect(g, sel ? Gdiplus::Color(255, 36, 58, 92) : Gdiplus::Color(255, 22, 33, 52),
                               sel ? Gdiplus::Color(255, 26, 44, 72) : Gdiplus::Color(255, 17, 26, 42),
                               rx + 14, ry, rw - 28, 38.0f, 6.0f);
                Gdiplus::Pen rp(sel ? Gdiplus::Color(255, 64, 178, 255) : Gdiplus::Color(255, 44, 64, 92), 1.2f);
                draw_round_rect(g, rp, rx + 14, ry, rw - 28, 38.0f, 6.0f);
                add_hitbox(rx + 14, ry, rw - 28, 38.0f, ACT_SELECT_BILL, row);

                const wchar_t* btag = (bill.type == parl::BillType::REPEAL_POLICY) ? L"WYCOF."
                    : (bill.type == parl::BillType::IMPEACH_PRESIDENT || bill.type == parl::BillType::IMPEACH_PM ? L"IMPEACH"
                    : (bill.type == parl::BillType::NEW_CONSTITUTION ? L"KONST."
                    : (bill.type == parl::BillType::BUDGET_BILL ? L"BUD\u017bET"
                    : (bill.type == parl::BillType::STRATEGIC_PROJECT ? L"PROJEKT"
                    : (bill.type == parl::BillType::CONSTITUTIONAL_REFORM ? L"USTR\u00d3J"
                    : (bill.type == parl::BillType::AMEND_POLICY ? L"ZMIANA" : L"NOWA"))))));
                Gdiplus::Color tag_col = (bill.type == parl::BillType::REPEAL_POLICY ||
                                          bill.type == parl::BillType::IMPEACH_PRESIDENT ||
                                          bill.type == parl::BillType::IMPEACH_PM) ? Gdiplus::Color(255, 210, 62, 62)
                    : (bill.type == parl::BillType::NEW_CONSTITUTION || bill.type == parl::BillType::CONSTITUTIONAL_REFORM ? Gdiplus::Color(255, 168, 85, 247)
                    : (bill.type == parl::BillType::AMEND_POLICY ? Gdiplus::Color(255, 36, 136, 206) : Gdiplus::Color(255, 34, 174, 106)));
                fill_round_rect(g, Gdiplus::SolidBrush(tag_col), rx + 20, ry + 4, 62.0f, 16.0f, 4.0f);
                g.DrawString(btag, -1, f_tag_.get(), Gdiplus::RectF(rx + 20, ry + 4, 62.0f, 16.0f), sf_center_.get(), &c_white);

                std::wstring stg_badge = (bill.staged_draft || bill.stage == parl::BillStage::DRAFT)
                    ? (L"PROJEKT / TURA " + std::to_wstring(bill.proposed_turn))
                    : (bill.stage == parl::BillStage::VOTING ? L"DO G\u0141OSOWANIA"
                    : (bill.stage == parl::BillStage::COMMITTEE ? L"W KOMISJI"
                    : (bill.stage == parl::BillStage::SCHEDULED ? L"ZAPLANOWANE" : L"OBRADY")));

                std::wstring bt = utf8_w(bill.title);
                g.DrawString(bt.c_str(), -1, &f_body, Gdiplus::PointF(rx + 88, ry + 3), &c_white);
                std::string bsub_s = "Cel: " + std::to_string(static_cast<int>(std::lround(bill.target_slider * 100.0f))) +
                                     "% | " + std::to_string(bill.original_impl_turns) + "t | " +
                                     std::to_string(bill.pc_spent) + " PC";
                if (!bill.amendment_note.empty())
                    bsub_s += " | " + bill.amendment_note;
                std::wstring bsub_w = stg_badge + L"  \u2022  " + utf8_w(bsub_s);
                g.DrawString(bsub_w.c_str(), -1, &f_small, Gdiplus::PointF(rx + 22, ry + 21), &c_gold);
                ry += 41.0f;
            }

            // Amendment stage OR Opposition Bill Stance selector
            const auto& sel_b = parl.bills[bill_rows_[selected_bill]];
            auto eff_rule = parl.required_rule_for_bill(sel_b);
            auto prev = parl.execute_vote(sel_b, eff_rule, true);
            const bool has_block_card = (prev.blocked_by_constitution || prev.blocked_by_judiciary || prev.blocked_by_veto_risk || prev.blocked_by_family);

            // Compute before/after vote forecast diff for -10% and +10% slider amendments
            auto b_m10 = sel_b;
            b_m10.ideology[0] = std::clamp(b_m10.ideology[0] - 0.25f, -1.0f, 1.0f);
            b_m10.ideology[4] = std::clamp(b_m10.ideology[4] + 0.25f, -1.0f, 1.0f);
            auto prev_m10 = parl.execute_vote(b_m10, eff_rule, true);
            int diff_m10 = prev_m10.for_votes - prev.for_votes;

            auto b_p10 = sel_b;
            b_p10.ideology[0] = std::clamp(b_p10.ideology[0] + 0.28f, -1.0f, 1.0f);
            b_p10.ideology[2] = std::clamp(b_p10.ideology[2] + 0.16f, -1.0f, 1.0f);
            b_p10.ideology[4] = std::clamp(b_p10.ideology[4] - 0.12f, -1.0f, 1.0f);
            auto prev_p10 = parl.execute_vote(b_p10, eff_rule, true);
            int diff_p10 = prev_p10.for_votes - prev.for_votes;

            float amy = by + 178.0f;
            auto pgs = parl.compute_pressure_groups(sel_b);
            std::string pg_line = "Grupy nacisku: ";
            for (const auto& pg : pgs) {
                pg_line += pg.name + (pg.stance > 0 ? "[ZA] " : (pg.stance < 0 ? "[PRZECIW] " : "[NEUT] "));
            }
            g.DrawString(utf8_w(pg_line).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, amy - 16.0f), &c_muted);

            {
                float sw = (rw - 32.0f - 18.0f) / 4.0f;
                draw_btn(g, rx + 16, amy - 2, sw, 20, L"ZA", ACT_SET_BILL_STANCE, 0, false, true, sel_b.gov_stance == parl::VoteChoice::FOR);
                draw_btn(g, rx + 16 + sw + 6, amy - 2, sw, 20, L"WSTRZ.", ACT_SET_BILL_STANCE, 2, false, true, sel_b.gov_stance == parl::VoteChoice::ABSTAIN);
                draw_btn(g, rx + 16 + (sw + 6) * 2, amy - 2, sw, 20, L"PRZECIW", ACT_SET_BILL_STANCE, 1, false, true, sel_b.gov_stance == parl::VoteChoice::AGAINST);
                if (sel_b.is_opposition_bill)
                    draw_btn(g, rx + 16 + (sw + 6) * 3, amy - 2, sw, 20, L"BLOKUJ", ACT_BLOCK_OPP_BILL, 0, false, true);
                amy += 22.0f;
            }
            {
                std::wstring am_hdr = L"POPRAWKI (-2 PC, " + std::to_wstring(sel_b.amendments_applied) + L"/3)  |  Prognoza: -10% (" +
                    (diff_m10 >= 0 ? L"+" : L"") + std::to_wstring(diff_m10) + L" ZA)  |  +10% (" +
                    (diff_p10 >= 0 ? L"+" : L"") + std::to_wstring(diff_p10) + L" ZA)";
                g.DrawString(am_hdr.c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, amy), &c_gold);
                float aw = (rw - 32.0f - 25.0f) / 6.0f;
                bool can_am = (sel_b.amendments_applied < 3);
                draw_btn(g, rx + 16, amy + 15, aw, 22, L"-10%", ACT_AMEND_BILL, 0, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5), amy + 15, aw, 22, L"-5%", ACT_AMEND_BILL, 1, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 2, amy + 15, aw, 22, L"Komp.", ACT_AMEND_BILL, 2, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 3, amy + 15, aw, 22, L"+5%", ACT_AMEND_BILL, 3, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 4, amy + 15, aw, 22, L"+10%", ACT_AMEND_BILL, 4, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 5, amy + 15, aw, 22, sel_b.fast_track ? L"PILNA[OK]" : L"PILNA(-3)", ACT_FAST_TRACK, 0, true, !sel_b.fast_track);
            }

            // Inline Negotiations inside Tab 0 (USTAWY) OR Block Card
            float ngy = amy + 40.0f;
            if (has_block_card) {
                fill_grad_rect(g, Gdiplus::Color(255, 76, 26, 22), Gdiplus::Color(255, 58, 28, 16), rx + 14, ngy, rw - 28, 48.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 1.6f), rx + 14, ngy, rw - 28, 48.0f, 6.0f);
                std::wstring blk_w = utf8_w(prev.block_reason);
                Gdiplus::StringFormat sf_blk;
                sf_blk.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
                g.DrawString(blk_w.c_str(), -1, &f_small, Gdiplus::RectF(rx + 22, ngy + 4, rw - 44, 40.0f), &sf_blk, &c_gold);
            } else {
                auto deals = parl.suggest_deals_for_bill(sel_b);
                g.DrawString(L"NEGOCJACJE (UST\u0118PSTWA DLA WYBRANEJ USTAWY):", -1, &f_small, Gdiplus::PointF(rx + 16, ngy), &c_muted);
                if (deals.empty()) {
                    g.DrawString(L"Brak pilnych ofert dla tej ustawy (wi\u0119cej opcji w zak\u0142adce DYSCYPLINA).", -1, &f_small, Gdiplus::PointF(rx + 16, ngy + 16), &c_muted);
                } else {
                    float dw = (rw - 36.0f) * 0.5f;
                    for (int di = 0; di < std::min(2, static_cast<int>(deals.size())); ++di) {
                        const auto& d = deals[di];
                        draw_btn(g, rx + 16 + di * (dw + 6.0f), ngy + 15.0f, dw, 28.0f, utf8_w(d.label), ACT_APPLY_AI_DEAL,
                                 d.party_idx, false, true, false, static_cast<int>(d.type));
                    }
                }
            }

            // Prog liczony od glosow oddanych (ZA+PRZECIW+WSTRZ), nie od wszystkich
            // miejsc. Ustawa o urzedzie Prezydenta wymaga 4/5, niezaleznie od etykiety.
            const bool pres_office = sel_b.touches_presidential_office;
            float need_frac = 0.50f;
            const wchar_t* rtxt = L"Zwyk\u0142a (>50% g\u0142os\u00f3w)";
            if (pres_office) {
                need_frac = 0.80f;
                rtxt = L"4/5 Sejmu (ustawa o urz\u0119dzie Prezydenta)";
            } else if (eff_rule == parl::MajorityRule::TWO_THIRDS) {
                need_frac = 2.0f / 3.0f;
                rtxt = L"Konstytucyjna 2/3";
            } else if (eff_rule == parl::MajorityRule::THREE_FIFTHS) {
                need_frac = 0.60f;
                rtxt = L"Kwalifikowana 3/5";
            } else if (eff_rule == parl::MajorityRule::ABS_MAJORITY) {
                rtxt = L"Bezwzgl\u0119dna (>50% Sejmu)";
            }
            float bar_x = rx + 16.0f, bar_w = rw - 32.0f;
            float pby = by + bh - 208.0f;
            auto vrisk = parl.estimate_veto_risk(sel_b);
            if (vrisk.prob_pct > 0) {
                std::wstring vwarn = L"WETO GP (" + std::to_wstring(vrisk.prob_pct) + L"%): " + utf8_w(vrisk.reason);
                Gdiplus::StringFormat sf_vw;
                sf_vw.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
                g.DrawString(vwarn.c_str(), -1, &f_small, Gdiplus::RectF(rx + 16, pby - 62.0f, rw - 32.0f, 42.0f), &sf_vw,
                             vrisk.prob_pct >= 50 ? &c_red : &c_gold);
            }
            g.DrawString((std::wstring(L"Pr\u00f3g wg Konstytucji: ") + rtxt).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, pby - 18.0f), &c_gold);
            const bool prev_ok = prev.passed && !prev.blocked_by_constitution && !prev.blocked_by_judiciary && !prev.blocked_by_family;
            Gdiplus::Color oc_top = prev_ok ? Gdiplus::Color(255, 18, 52, 46) : Gdiplus::Color(255, 58, 24, 34);
            Gdiplus::Color oc_bot = prev_ok ? Gdiplus::Color(255, 15, 38, 38) : Gdiplus::Color(255, 42, 18, 28);
            fill_grad_rect(g, oc_top, oc_bot, rx + 14, pby, rw - 28, 62.0f, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(prev_ok ? Gdiplus::Color(255, 16, 185, 129) : Gdiplus::Color(255, 239, 68, 68), 1.5f),
                            rx + 14, pby, rw - 28, 62.0f, 8.0f);

            std::wstring verdict_w;
            if (prev.blocked_by_constitution) verdict_w = L"\u2717 BLOKADA KONST.!";
            else if (prev.blocked_by_judiciary) verdict_w = L"\u2717 BLOKADA TK!";
            else if (prev.blocked_by_family) verdict_w = L"\u2717 WYMAGA ODBLOKOWANIA!";
            else if (prev.passed) verdict_w = L"\u2713 PRZEJDZIE";
            else verdict_w = L"\u2717 " + utf8_w(parl.vote_failure_reason(sel_b, prev));
            std::wstring ptxt = L"PROGNOZA: " + std::to_wstring(prev.for_votes) + L" ZA / " +
                                std::to_wstring(prev.against_votes) + L" PRZEC. / " + std::to_wstring(prev.abstain_votes) +
                                L" WSTRZ. / " + std::to_wstring(prev.absent_count) + L" NB  \u2192  " + verdict_w;
            Gdiplus::StringFormat sf_pt;
            sf_pt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_pt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(ptxt.c_str(), -1, &f_small, Gdiplus::RectF(bar_x + 4, pby + 5, rw - 36.0f, 16.0f), &sf_pt, prev_ok ? &c_green : &c_red);

            const int cast_total = std::max(1, prev.for_votes + prev.against_votes + prev.abstain_votes);
            const float totf = static_cast<float>(cast_total);
            const float w_for = bar_w * (static_cast<float>(prev.for_votes) / totf);
            const float w_abs = bar_w * (static_cast<float>(prev.abstain_votes) / totf);
            const float w_agn = std::max(0.0f, bar_w - w_for - w_abs);
            float gy = pby + 25.0f;
            Gdiplus::SolidBrush br_f(Gdiplus::Color(255, 16, 185, 129));
            Gdiplus::SolidBrush br_a(Gdiplus::Color(255, 100, 116, 139));
            Gdiplus::SolidBrush br_n(Gdiplus::Color(255, 239, 68, 68));
            Gdiplus::StringFormat sf_seg;
            sf_seg.SetAlignment(Gdiplus::StringAlignmentCenter);
            sf_seg.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            if (w_for > 0) {
                g.FillRectangle(&br_f, bar_x, gy, w_for, 20.0f);
                if (w_for > 44.0f) {
                    std::wstring sf_lbl = std::to_wstring(static_cast<int>(std::lround(100.0f * prev.for_votes / totf))) + L"%";
                    g.DrawString(sf_lbl.c_str(), -1, &f_small, Gdiplus::RectF(bar_x, gy, w_for, 20.0f), &sf_seg, &c_white);
                }
            }
            if (w_abs > 0) g.FillRectangle(&br_a, bar_x + w_for, gy, w_abs, 20.0f);
            if (w_agn > 0) {
                g.FillRectangle(&br_n, bar_x + w_for + w_abs, gy, w_agn, 20.0f);
                if (w_agn > 44.0f) {
                    std::wstring sa_lbl = std::to_wstring(static_cast<int>(std::lround(100.0f * prev.against_votes / totf))) + L"%";
                    g.DrawString(sa_lbl.c_str(), -1, &f_small, Gdiplus::RectF(bar_x + w_for + w_abs, gy, w_agn, 20.0f), &sf_seg, &c_white);
                }
            }
            int need_votes = static_cast<int>(std::ceil(static_cast<float>(cast_total) * need_frac));
            if (!pres_office && eff_rule == parl::MajorityRule::ABS_MAJORITY)
                need_votes = (prev.total_seats / 2) + 1;
            else if (!pres_office && eff_rule == parl::MajorityRule::SIMPLE)
                need_votes = cast_total / 2 + 1;
            const float thr_frac = std::clamp(static_cast<float>(need_votes) / totf, 0.0f, 1.0f);
            float mx = bar_x + bar_w * thr_frac;
            Gdiplus::Pen tpen(Gdiplus::Color(255, 255, 255, 255), 2.2f);
            g.DrawLine(&tpen, mx, gy - 3.0f, mx, gy + 23.0f);
            g.DrawString(L"Pr\u00f3g", -1, &f_small, Gdiplus::PointF(mx - 12, gy + 21.0f), &c_white);
        }

        if (parl.last_result.valid) {
            float rbox_y = by + bh - 116.0f;
            Gdiplus::SolidBrush lb(Gdiplus::Color(255, 22, 32, 48));
            fill_round_rect(g, lb, rx + 14, rbox_y, rw - 28, 52.0f, 6.0f);
            std::wstring res_t = L"Ostatnie: " + utf8_w(parl.last_result.title);
            std::wstring res_s = utf8_w(parl.last_result.summary);
            Gdiplus::StringFormat sf_lr;
            sf_lr.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_lr.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(res_t.c_str(), -1, &f_small, Gdiplus::RectF(rx + 22, rbox_y + 5, rw - 44, 18.0f), &sf_lr, &c_muted);
            g.DrawString(res_s.c_str(), -1, &f_body, Gdiplus::RectF(rx + 22, rbox_y + 24, rw - 44, 24.0f), &sf_lr,
                         parl.last_result.passed ? &c_green : &c_red);
        }

        bool has_sel_bill = (!bill_rows_.empty() && selected_bill >= 0 && selected_bill < static_cast<int>(bill_rows_.size()));
        bool is_sec = (has_sel_bill && parl.bills[bill_rows_[selected_bill]].secret_ballot);
        bool is_voting_now = (has_sel_bill && (parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::VOTING ||
                                                parl.bills[bill_rows_[selected_bill]].urgent_mode ||
                                                parl.bills[bill_rows_[selected_bill]].type == parl::BillType::SNAP_ELECTION));
        bool is_committeed = (has_sel_bill && parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::COMMITTEE);
        bool is_scheduled = (has_sel_bill && (parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::SCHEDULED ||
            parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::COMMITTEE ||
            parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::READING2 ||
            parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::UPPER_HOUSE));
        std::wstring vote_lbl = is_committeed
            ? L"KOMISJA (G\u0141OSOWANIE N+1)"
            : L"PRZEG\u0141OSUJ W SEJMIE";
        if (has_sel_bill) {
            const auto& sb_ref = parl.bills[bill_rows_[selected_bill]];
            g.DrawString(utf8_w(parl::ParliamentEngine::committee_name(sb_ref.committee_id)).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 18, by + bh - 137.0f), &c_muted);
            if (sb_ref.filibustered) {
                draw_btn(g, rx + rw - 178.0f, by + bh - 141.0f, 162.0f, 22.0f,
                         L"PRZERWIJ FILIBUSTER", ACT_BREAK_FILIBUSTER, bill_rows_[selected_bill], true, true);
            }
        }
        draw_btn(g, rx + 14, by + bh - 58, 155, 42, is_sec ? L"TAJNE: TAK" : L"TAJNE: NIE",
                 ACT_TOGGLE_SECRET, 0, is_sec, has_sel_bill);
        draw_btn(g, rx + 177, by + bh - 58, 165, 42, L"TRYB PILNY (-3 PC)",
                 ACT_URGENT_BILL, 0, is_voting_now, has_sel_bill && !is_voting_now);
        draw_btn(g, rx + 350, by + bh - 58, rw - 364, 42, vote_lbl,
                 ACT_VOTE_BILL, 0, !is_committeed, has_sel_bill && !is_committeed);
    }

    void render_tab_coalition(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                              float lx, float by, float lw, float bh, float rx, float rw,
                              const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                              const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                              const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                              const Gdiplus::SolidBrush& c_red) {
        g.DrawString(L"PARTIE POLITYCZNE W SEJMIE", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        draw_btn(g, lx + lw - 436, by + 8, 200, 30, L"ROZWI\u0104\u017b SEJM (WYBORY)", ACT_DISSOLVE_PARL, 0, false, true);
        draw_btn(g, lx + lw - 226, by + 8, 210, 30, L"LOSUJ MANDATY SEJMU (-8 PC, 1x/kad.)", ACT_REROLL_SEATS);
        float ow = (lw - 44.0f) / 3.0f;
        draw_btn(g, lx + 14, by + bh - 34, ow, 26, L"D'HONDT (5%)", ACT_ELECTORAL_SYS, 0, parl.electoral_system == parl::ElectoralSystem::DHONDT, true);
        draw_btn(g, lx + 22 + ow, by + bh - 34, ow, 26, L"SAINTE-LAGU\u00cb (5%)", ACT_ELECTORAL_SYS, 1, parl.electoral_system == parl::ElectoralSystem::SAINTE_LAGUE, true);
        draw_btn(g, lx + 30 + 2 * ow, by + bh - 34, ow, 26, L"JOW (FPTP)", ACT_ELECTORAL_SYS, 2, parl.electoral_system == parl::ElectoralSystem::FPTP, true);
        const float cw4 = (lw - 52.0f) / 4.0f;
        draw_btn(g, lx + 14, by + bh - 64, cw4, 24,
                 utf8_w("DEBATA (-2, +" + std::to_string(static_cast<int>(parl.election_campaign_momentum * 100.0f)) + "%)"),
                 ACT_CAMPAIGN_RALLY, 0, false, pc_in_game >= 2.0f);
        draw_btn(g, lx + 22 + cw4, by + bh - 64, cw4, 24,
                 L"WIEC (-2 PC)", ACT_CAMPAIGN_RALLY, 1, true, pc_in_game >= 2.0f);
        draw_btn(g, lx + 30 + 2.0f * cw4, by + bh - 64, cw4, 24,
                 L"PROPAGANDA (-4 PC)", ACT_CAMPAIGN_RALLY, 2, false, pc_in_game >= 4.0f);
        draw_btn(g, lx + 38 + 3.0f * cw4, by + bh - 64, cw4, 24,
                 L"TRIKI (-5PC,-3FX)", ACT_CAMPAIGN_RALLY, 3, false, pc_in_game >= 5.0f && parl.economy.fx_reserves_mld >= 3.0f);

        float py = by + 48.0f;
        for (int i = 0; i < static_cast<int>(parl.parties.size()) && i < 8; ++i) {
            const auto& p = parl.parties[i];
            bool sel = (i == selected_party);
            fill_grad_rect(g, sel ? Gdiplus::Color(255, 36, 58, 92) : Gdiplus::Color(255, 22, 33, 52),
                           sel ? Gdiplus::Color(255, 26, 44, 72) : Gdiplus::Color(255, 17, 26, 42),
                           lx + 14, py, lw - 28, 50.0f, 7.0f);
            Gdiplus::Pen rp(sel ? Gdiplus::Color(255, 64, 178, 255) : Gdiplus::Color(255, 44, 64, 92), 1.2f);
            draw_round_rect(g, rp, lx + 14, py, lw - 28, 50.0f, 7.0f);
            add_hitbox(lx + 14, py, lw - 28, 50.0f, ACT_SELECT_PARTY, i);

            Gdiplus::SolidBrush cbr(Gdiplus::Color(255, p.r, p.g, p.b));
            g.FillEllipse(&cbr, lx + 24, py + 17, 14.0f, 14.0f);
            g.DrawEllipse(&Gdiplus::Pen(Gdiplus::Color(180, 255, 255, 255), 1.0f), lx + 24, py + 17, 14.0f, 14.0f);
            std::wstring pn = utf8_w(p.name + "  \u2022  " + std::to_string(p.seats) + " mandat\u00f3w");
            std::wstring ps = p.status == parl::PartyStatus::GOV_LEAD ? L"RZ\u0104DZ\u0104CA"
                : (p.status == parl::PartyStatus::COALITION ? L"KOALICJANT"
                : (p.status == parl::PartyStatus::BANNED ? L"ZDELEGALIZOWANA" : L"OPOZYCJA"));
            ps += L"  |  " + utf8_w(p.ideology_label);
            g.DrawString(pn.c_str(), -1, &f_body, Gdiplus::PointF(lx + 46, py + 6), &c_white);
            g.DrawString(ps.c_str(), -1, &f_small, Gdiplus::PointF(lx + 46, py + 26),
                         p.status == parl::PartyStatus::BANNED ? &c_red
                         : (p.status == parl::PartyStatus::OPPOSITION ? &c_muted : &c_green));
            py += 56.0f;
        }

        if (parl.active_demand.active) {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 48, 30, 16)), lx + 14, by + bh - 68, lw - 28, 58.0f, 7.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 184, 56), 1.4f), lx + 14, by + bh - 68, lw - 28, 58.0f, 7.0f);
            std::wstring dtxt = utf8_w("ULTIMATUM (" + parl.active_demand.party_name + ", " +
                std::to_string(parl.active_demand.turns_remaining) + " t.): " + parl.active_demand.policy_title_pl);
            g.DrawString(dtxt.c_str(), -1, &f_small, Gdiplus::PointF(lx + 24, by + bh - 60), &c_gold);
            draw_btn(g, lx + lw - 228, by + bh - 40, 98, 26, L"SPE\u0141NIJ", ACT_RESOLVE_DEMAND, 1, true, true);
            draw_btn(g, lx + lw - 122, by + bh - 40, 98, 26, L"ODRZU\u0106", ACT_RESOLVE_DEMAND, 0, false, true);
        }

        if (parl.coalition_pact.active) {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 34, 52)), rx + 18, by + 340, rw - 36, 134.0f, 7.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 58, 132, 198), 1.1f), rx + 18, by + 340, rw - 36, 134.0f, 7.0f);
            char kpi_hdr[160];
            std::snprintf(kpi_hdr, sizeof(kpi_hdr),
                "STOL KOALICYJNY (%s) | Satysfakcja: %d%% | Przeglad za %dt",
                parl.coalition_pact.partner_name.c_str(),
                parl.coalition_pact.partner_satisfaction,
                parl.coalition_pact.review_countdown);
            g.DrawString(utf8_w(kpi_hdr).c_str(), -1, &f_small, Gdiplus::PointF(rx + 28, by + 346), &c_gold);
            g.DrawString(utf8_w("TWARDE: " + parl.coalition_pact.hard_demand).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 28, by + 366), &c_white);
            draw_btn(g, rx + rw - 174, by + 362, 148, 22, L"SPE\u0141NIJ / PROJEKT", ACT_COAL_COMMIT, 0, true, true);
            for (int si = 0; si < 2; ++si) {
                const float sy = by + 386.0f + si * 28.0f;
                g.DrawString(utf8_w("Wymienne #" + std::to_string(si + 1) + ": " + parl.coalition_pact.swappable_demands[si]).c_str(),
                             -1, &f_small, Gdiplus::PointF(rx + 28, sy + 4), &c_muted);
                draw_btn(g, rx + rw - 134, sy, 108, 24, L"ZAMIEN (-1 PC)", ACT_SWAP_DEMAND, si, false, pc_in_game >= 1.0f);
            }
            g.DrawString(utf8_w(parl.coalition_pact.last_kpi_note).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 28, by + 446), &c_green);
            std::string all_c;
            for (const auto& cp : parl.parties) {
                if (cp.status == parl::PartyStatus::COALITION) {
                    if (!all_c.empty()) all_c += " | ";
                    all_c += cp.name.substr(0, 12) + " (rel " + std::to_string(cp.relationship) + "%)";
                }
            }
            if (!all_c.empty())
                g.DrawString(utf8_w("Koalicjanci: " + all_c).c_str(), -1, &f_small, Gdiplus::PointF(rx + 28, by + 460), &c_muted);
        } else {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 28, 44)), rx + 18, by + 350, rw - 36, 56.0f, 7.0f);
            g.DrawString(L"ST\u00d3\u0141 KOALICYJNY: brak aktywnego paktu. Kliknij ZAWI\u0104\u017b KOALICJ\u0118 po lewej, aby negocjowa\u0107 warunki.",
                         -1, &f_small, Gdiplus::RectF(rx + 28, by + 362, rw - 56, 36.0f), nullptr, &c_muted);
        }

        if (selected_party >= 0 && selected_party < static_cast<int>(parl.parties.size())) {
            const auto& p = parl.parties[selected_party];
            g.DrawString(utf8_w(p.name).c_str(), -1, &f_h2, Gdiplus::PointF(rx + 18, by + 16), &c_white);
            g.DrawString(utf8_w(p.ideology_label).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 44), &c_gold);
            const wchar_t* axes[6] = { L"Socjalizm", L"Liberalizm", L"Ekologia", L"Narodowo\u015b\u0107", L"Konserwatyzm fisk.", L"Prawo i porz\u0105dek" };
            for (int k = 0; k < 6; ++k) {
                float ay = by + 84.0f + k * 42.0f;
                float val = p.ideology[k];
                g.DrawString(axes[k], -1, &f_small, Gdiplus::PointF(rx + 18, ay), &c_muted);
                float bx = rx + 18, bw = rw - 92;
                Gdiplus::SolidBrush track(Gdiplus::Color(255, 28, 40, 62));
                g.FillRectangle(&track, bx, ay + 18, bw, 10.0f);
                float mid = bx + bw * 0.5f;
                float end = mid + val * (bw * 0.5f);
                Gdiplus::SolidBrush bar(val >= 0 ? Gdiplus::Color(255, 44, 196, 128) : Gdiplus::Color(255, 232, 82, 74));
                g.FillRectangle(&bar, std::min(mid, end), ay + 18, std::max(3.0f, std::fabs(end - mid)), 10.0f);
                wchar_t vbuf[16];
                swprintf_s(vbuf, L"%+.2f", val);
                g.DrawString(vbuf, -1, &f_small, Gdiplus::PointF(bx + bw + 8, ay + 14), &c_white);
            }

            int cost = std::clamp(8 + p.seats / 12, 10, 22);
            bool can_join = p.status == parl::PartyStatus::OPPOSITION && pc_in_game >= cost;
            bool is_coal = p.status == parl::PartyStatus::COALITION;
            bool is_banned = p.status == parl::PartyStatus::BANNED;
            if (p.status == parl::PartyStatus::GOV_LEAD) {
                g.DrawString(L"Twoja w\u0142asna partia przewodzi rz\u0105dowi.", -1, &f_body, Gdiplus::PointF(rx + 18, by + bh - 92), &c_green);
            } else {
                std::wstring info = is_banned
                    ? L"Partia zdelegalizowana — nie bierze udzia\u0142u w wyborach ani Sejmie."
                    : (is_coal ? L"Partia nale\u017cy do koalicji rz\u0105dowej."
                    : (L"Koszt koalicji: " + std::to_wstring(cost) + L" PC (w grze: " + std::to_wstring(static_cast<int>(pc_in_game)) + L" PC)"));
                g.DrawString(info.c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + bh - 114), is_banned ? &c_red : (can_join || is_coal ? &c_white : &c_red));
                float hw = (rw - 46) * 0.5f;
                draw_btn(g, rx + 18, by + bh - 58, hw, 42,
                    is_coal ? L"ZERWIJ KOALICJ\u0118" : (L"KOALICJA (-" + std::to_wstring(cost) + L" PC)"),
                    ACT_TOGGLE_COALITION, selected_party, !is_coal, !is_banned && (is_coal || can_join));
                const bool show_sat = (!p.is_satellite && !is_banned);
                const float bw_top = show_sat ? ((rw - 48.0f) / 3.0f) : ((rw - 42.0f) * 0.5f);
                draw_btn(g, rx + 18, by + bh - 92, bw_top, 26, L"ST\u00d3\u0141 NEGOCJACJI",
                         ACT_NEGOT_MODAL_TOGGLE, 1, true, !is_banned);
                draw_btn(g, rx + 24 + bw_top, by + bh - 92, bw_top, 26,
                         parl.stabilization_pact_turns > 0 ? (L"PAKT (" + std::to_wstring(parl.stabilization_pact_turns) + L"t)") : L"PAKT STAB. (-4)",
                         ACT_STAB_PACT, 0, false, parl.stabilization_pact_turns == 0 && pc_in_game >= 4.0f);
                if (show_sat) {
                    draw_btn(g, rx + 30 + bw_top * 2.0f, by + bh - 92, bw_top, 26, L"SATELITA (-5 PC)",
                             ACT_SATELLITE_PARTY, selected_party, false, pc_in_game >= 5.0f);
                }
                bool can_ban = is_banned || (parl.regime.current_def().allows_party_ban && pc_in_game >= 14.0f);
                draw_btn(g, rx + 28 + hw, by + bh - 58, hw, 42,
                    is_banned ? L"ZALEGALIZUJ PARTI\u0118" : L"ZBANUJ (-14 PC)",
                    ACT_BAN_PARTY, selected_party, is_banned, can_ban);
            }
        }
    }

    void render_tab_discipline(Gdiplus::Graphics& g, parl::ParliamentEngine& parl, float pc_in_game,
                               float lx, float by, float lw, float bh, float rx, float rw,
                               const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                               const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                               const Gdiplus::SolidBrush& c_muted) {
        g.DrawString(L"DYSCYPLINA PARTYJNA I FRAKCJE", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        float py = by + 48.0f;
        for (int i = 0; i < static_cast<int>(parl.parties.size()) && i < 8; ++i) {
            const auto& p = parl.parties[i];
            bool sel = (i == selected_party);
            Gdiplus::SolidBrush rb(sel ? Gdiplus::Color(255, 34, 54, 84) : Gdiplus::Color(255, 22, 33, 52));
            fill_round_rect(g, rb, lx + 14, py, lw - 28, 50.0f, 6.0f);
            add_hitbox(lx + 14, py, lw - 28, 50.0f, ACT_SELECT_PARTY, i);
            const wchar_t* wname = p.whip == parl::WhipLevel::THREE_LINE ? L"3-liniowa (Rygor)"
                : (p.whip == parl::WhipLevel::TWO_LINE ? L"2-liniowa (Zwyk\u0142a)" : L"1-liniowa (Wolna)");
            std::wstring fline = wname + std::wstring(L"  |  Autorytet bata: ") +
                                 std::to_wstring(static_cast<int>(std::lround(p.whip_authority * 100.0f))) + L"%";
            if (p.factions.size() >= 4) {
                fline += L"  \u2022  Frakcje: " + std::to_wstring(p.factions[0].member_count) + L"/" +
                         std::to_wstring(p.factions[1].member_count) + L"/" +
                         std::to_wstring(p.factions[2].member_count) + L"/" +
                         std::to_wstring(p.factions[3].member_count);
            }
            g.DrawString(utf8_w(p.name).c_str(), -1, &f_body, Gdiplus::PointF(lx + 26, py + 5), &c_white);
            g.DrawString(fline.c_str(), -1, &f_small, Gdiplus::PointF(lx + 26, py + 25), &c_gold);
            py += 56.0f;
        }

        // Dolna sekcja lewego panelu: 6 Ministerstw (obsada / wotum / komisja) + Pakt Koalicyjny
        if (!parl.cabinet.empty()) {
            float cy = by + bh - 156.0f;
            std::wstring pact_info = parl.coalition_pact.active
                ? utf8_w("PAKT KOALICYJNY: " + parl.coalition_pact.partner_name + " (" + std::to_string(parl.coalition_pact.turns_remaining) + " t.)")
                : L"PAKT KOALICYJNY: Brak aktywnego paktu";
            g.DrawString(pact_info.c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, cy - 18.0f), parl.coalition_pact.active ? &c_gold : &c_muted);
            if (!parl.inquiries.empty()) {
                int act_iq = 0;
                for (const auto& iq : parl.inquiries) if (iq.active) act_iq++;
                std::wstring iq_s = L"Komisje \u015bledcze aktywne: " + std::to_wstring(act_iq);
                g.DrawString(iq_s.c_str(), -1, &f_small, Gdiplus::PointF(lx + lw - 190.0f, cy - 18.0f), &c_white);
            }
            int vacancies = 0, scandals = 0;
            for (const auto& sl : parl.cabinet) {
                if (sl.party_id == "WAKAT" || sl.minister_name.empty()) vacancies++;
                if (sl.scandal_active) scandals++;
            }
            g.DrawString(L"GABINET  |  OBSADA I MINISTROWIE: zakladka RZAD", -1, &f_small,
                         Gdiplus::PointF(lx + 16, cy), &c_gold);
            g.DrawString(utf8_w("Resorty: " + std::to_string(parl.cabinet.size() - vacancies) + "/" +
                std::to_string(parl.cabinet.size()) + " obsadzone  |  Wakaty: " + std::to_string(vacancies) +
                "  |  Afery: " + std::to_string(scandals)).c_str(), -1, &f_small,
                Gdiplus::PointF(lx + 16, cy + 22), scandals ? &c_gold : &c_muted);
            int done_pl = 0;
            for (const auto& pl : parl.pledges) if (pl.fulfilled) done_pl++;
            std::wstring pl_txt = L"Manifest Wyborczy: " + std::to_wstring(done_pl) + L"/" + std::to_wstring(parl.pledges.size()) + L" obietnic spe\u0142nionych";
            g.DrawString(pl_txt.c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + bh - 24.0f), &c_muted);
        }

        if (selected_party >= 0 && selected_party < static_cast<int>(parl.parties.size())) {
            const auto& p = parl.parties[selected_party];
            bool is_gov = (p.status == parl::PartyStatus::GOV_LEAD || p.status == parl::PartyStatus::COALITION);
            g.DrawString(utf8_w(p.name).c_str(), -1, &f_h2, Gdiplus::PointF(rx + 18, by + 16), &c_white);
            float half_w = (rw - 44.0f) * 0.5f;
            draw_btn(g, rx + 18, by + 48, half_w, 32, L"ZMIE\u0143 WHIP", ACT_CYCLE_WHIP, selected_party, false, is_gov);
            draw_btn(g, rx + 26 + half_w, by + 48, half_w, 32, L"SANKCJE (-6 PC)", ACT_SANCTION_REBELS, selected_party, false, is_gov && pc_in_game >= 6.0f);
            draw_btn(g, rx + 18, by + 84, half_w, 28, L"PAKT KOALICYJNY (-3 PC)", ACT_SIGN_PACT, selected_party, false, p.status == parl::PartyStatus::COALITION && pc_in_game >= 3.0f);
            draw_btn(g, rx + 26 + half_w, by + 84, half_w, 28, L"PAKT Z FRAKCJ\u0104 (-2 PC)", ACT_FACTION_PACT, selected_party, false, pc_in_game >= 2.0f);
            draw_btn(g, rx + 18, by + 116, half_w, 28, L"ZAWIE\u015a BUNTOWNIK\u00d3W", ACT_MP_DISCIPLINE, selected_party, false, is_gov, false, 0);
            draw_btn(g, rx + 26 + half_w, by + 116, half_w, 28, L"AWANS DO KOMISJI", ACT_MP_DISCIPLINE, selected_party, true, is_gov, false, 1);

            // AI Deal Advisor + Individual Factions
            g.DrawString(L"DORADCA KOALICYJNY AI", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 150), &c_gold);
            const parl::Bill* active_b = nullptr;
            if (!parl.bills.empty()) {
                int sidx = bill_row_to_index(selected_bill);
                sidx = std::clamp(sidx, 0, static_cast<int>(parl.bills.size()) - 1);
                active_b = &parl.bills[sidx];
            }
            if (active_b) {
                auto deals = parl.suggest_deals_for_bill(*active_b);
                if (deals.empty()) {
                    g.DrawString(L"Brak op\u0142acalnych ofert dla wybranej ustawy.", -1, &f_small, Gdiplus::PointF(rx + 18, by + 174), &c_muted);
                } else {
                    float dy = by + 174.0f;
                    for (size_t di = 0; di < deals.size() && di < 2; ++di) {
                        const auto& d = deals[di];
                        draw_btn(g, rx + 18, dy, rw - 36, 30, utf8_w(d.label), ACT_APPLY_AI_DEAL,
                                 d.party_idx, false, pc_in_game >= d.cost_pc, false, static_cast<int>(d.type));
                        dy += 34.0f;
                    }
                }
            } else {
                g.DrawString(L"Doradca uaktywni si\u0119, gdy pojawi\u0105 si\u0119 projekty ustaw.", -1, &f_small, Gdiplus::PointF(rx + 18, by + 174), &c_muted);
            }

            g.DrawString(L"FRAKCJE WEWN\u0118TRZNE PARTII (UST\u0118PSTWA)", -1, &f_small, Gdiplus::PointF(rx + 18, by + 246), &c_gold);
            float fy = by + 266.0f;
            for (size_t fi = 0; fi < p.factions.size() && fi < 4; ++fi) {
                const auto& f = p.factions[fi];
                int reb_pct = static_cast<int>(std::lround(f.rebellion_propensity * 100.0f));
                std::wstring ft = utf8_w(f.name + " (" + std::to_string(f.member_count) + " pos., bunt " + std::to_string(reb_pct) + "%)");
                g.DrawString(ft.c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, fy + 4), &c_white);
                draw_btn(g, rx + rw - 118, fy, 100, 22, L"UST\u0118PSTWO", ACT_FACTION_CONCEDE, selected_party, false, true, false, static_cast<int>(fi));
                fy += 26.0f;
            }

            g.DrawString(L"UST\u0118PSTWA R\u0118CZNE DLA WYBRANEJ PARTII", -1, &f_h2, Gdiplus::PointF(rx + 18, by + bh - 156), &c_gold);
            const wchar_t* ctypes[4] = { L"Poprawka programowa (-12 PC)", L"Obietnica bud\u017cetowa (-15 PC)",
                                         L"Teka ministerialna (-18 PC)", L"Zwolnienie z dyscypliny (-10 PC)" };
            const int costs[4] = { 12, 15, 18, 10 };
            draw_btn(g, rx + 18, by + bh - 122, rw - 36, 40, ctypes[concession_idx % 4], ACT_CYCLE_CONCESSION);
            int c_cost = costs[concession_idx % 4];
            draw_btn(g, rx + 18, by + bh - 58, rw - 36, 42,
                L"WY\u015aLIJ OFERT\u0118 DO PARTII (-" + std::to_wstring(c_cost) + L" PC)",
                ACT_SEND_CONCESSION, selected_party, true, pc_in_game >= c_cost);
        }
    }

    void render_tab_mps(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                        float lx, float by, float lw, float bh, float rx, float rw,
                        const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                        const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                        const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                        const Gdiplus::SolidBrush& c_red) {
        g.DrawString(L"LISTA POS\u0141\u00d3W", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        draw_btn(g, lx + 148, by + 8, 86, 28, L"Wszyscy", ACT_MP_FILTER, 0, false, true, mp_filter == 0);
        draw_btn(g, lx + 240, by + 8, 104, 28, L"Buntownicy", ACT_MP_FILTER, 1, false, true, mp_filter == 1);
        draw_btn(g, lx + 350, by + 8, 96, 28, L"Ministrowie", ACT_MP_FILTER, 2, false, true, mp_filter == 2);
        draw_btn(g, lx + 452, by + 8, 114, 28, L"Wstrzymuj\u0105cy", ACT_MP_FILTER, 3, false, true, mp_filter == 3);

        std::vector<int> indices;
        for (int i = 0; i < static_cast<int>(parl.mps.size()); ++i) {
            const auto& mp = parl.mps[i];
            if (mp_filter == 1 && !mp.last_rebel) continue;
            if (mp_filter == 2 && !mp.is_minister) continue;
            if (mp_filter == 3 && mp.last_vote != parl::VoteChoice::ABSTAIN) continue;
            indices.push_back(i);
        }
        int pages = std::max(1, (static_cast<int>(indices.size()) + 7) / 8);
        if (mp_page >= pages) mp_page = pages - 1;

        float ry = by + 48.0f;
        for (int r = 0; r < 8 && mp_page * 8 + r < static_cast<int>(indices.size()); ++r) {
            int idx = indices[mp_page * 8 + r];
            const auto& mp = parl.mps[idx];
            bool sel = (idx == selected_mp);
            Gdiplus::SolidBrush rb(sel ? Gdiplus::Color(255, 34, 54, 84) : Gdiplus::Color(255, 22, 33, 52));
            fill_round_rect(g, rb, lx + 14, ry, lw - 28, 46.0f, 5.0f);
            add_hitbox(lx + 14, ry, lw - 28, 46.0f, ACT_SELECT_MP, idx);
            std::string badge = mp.last_resigned ? " [DYMISJA!]" : (mp.is_minister ? " [MINISTER]" : (mp.last_rebel ? " [BUNT]" : ""));
            g.DrawString(utf8_w(mp.name + badge).c_str(), -1, &f_body, Gdiplus::PointF(lx + 24, ry + 4),
                         mp.last_resigned ? &c_red : &c_white);
            g.DrawString(utf8_w(mp.party_id + "  \u2022  " + mp.constituency + "  \u2022  " + mp.faction).c_str(), -1, &f_small, Gdiplus::PointF(lx + 24, ry + 24), &c_muted);
            ry += 51.0f;
        }
        draw_btn(g, lx + 14, by + bh - 50, 130, 36, L"< POPRZEDNIA", ACT_MP_PAGE_PREV, 0, false, mp_page > 0);
        g.DrawString((L"Strona " + std::to_wstring(mp_page + 1) + L" / " + std::to_wstring(pages)).c_str(),
                     -1, &f_body, Gdiplus::PointF(lx + 275, by + bh - 42), &c_muted);
        draw_btn(g, lx + lw - 144, by + bh - 50, 130, 36, L"NAST\u0118PNA >", ACT_MP_PAGE_NEXT, 0, false, mp_page + 1 < pages);

        if (selected_mp >= 0 && selected_mp < static_cast<int>(parl.mps.size())) {
            const auto& mp = parl.mps[selected_mp];
            g.DrawString(utf8_w(mp.name).c_str(), -1, &f_h2, Gdiplus::PointF(rx + 18, by + 16), &c_white);
            g.DrawString((L"Partia: " + utf8_w(mp.party_id)).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 50), &c_muted);
            g.DrawString((L"Okr\u0119g: " + utf8_w(mp.constituency)).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 76), &c_white);
            g.DrawString((L"Frakcja: " + utf8_w(mp.faction)).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 102), &c_muted);
            g.DrawString((L"Lojalno\u015b\u0107: " + std::to_wstring(static_cast<int>(mp.loyalty * 100.0f)) + L"%").c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 128), &c_gold);
            if (mp.is_minister)
                g.DrawString((L"Teka: " + utf8_w(mp.portfolio)).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 154), &c_green);
            else if (mp.last_resigned)
                g.DrawString(L"Wymuszona dymisja za sprzeciw wobec rz\u0105du!", -1, &f_body, Gdiplus::PointF(rx + 18, by + 154), &c_red);
            if (parl.last_result.valid) {
                const wchar_t* vtxt = mp.last_vote == parl::VoteChoice::FOR ? L"Ostatni g\u0142os: ZA"
                    : (mp.last_vote == parl::VoteChoice::AGAINST ? L"Ostatni g\u0142os: PRZECIW" : L"Ostatni g\u0142os: WSTRZYMA\u0141 SI\u0118");
                g.DrawString(vtxt, -1, &f_h2, Gdiplus::PointF(rx + 18, by + 188),
                             mp.last_vote == parl::VoteChoice::FOR ? &c_green : (mp.last_vote == parl::VoteChoice::AGAINST ? &c_red : &c_gold));
                g.DrawString(utf8_w(mp.last_reason).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 216), &c_muted);
            }
        }
    }

    void render_tab_noconf(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                           float lx, float by, float lw, float bh, float rx, float rw,
                           const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                           const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                           const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                           const Gdiplus::SolidBrush& c_red) {
        const float sub_w = (lw - 52.0f) / 3.0f;
        draw_btn(g, lx + 16, by + 8, sub_w, 28, L"SKLAD GABINETU", ACT_GOV_SUBVIEW, 0, false, true, government_view == 0);
        draw_btn(g, lx + 24 + sub_w, by + 8, sub_w, 28, L"WOTUM I ODPOWIEDZIALNOSC", ACT_GOV_SUBVIEW, 1, false, true, government_view == 1);
        draw_btn(g, lx + 32 + 2.0f * sub_w, by + 8, sub_w, 28, L"PROGRAM RZADU", ACT_GOV_SUBVIEW, 2, false, true, government_view == 2);
        g.DrawString(L"WOTUM NIEUFNO\u015aCI / WOTUM ZAUFANIA", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 42), &c_gold);
        int gov = parl.government_seats();
        int opp = parl.opposition_seats();
        auto stab = parl.evaluate_stability();
        std::wstring risk_txt;
        for (const auto& r : stab.risks) risk_txt += L"\u2022 " + utf8_w(r) + L"\n";
        if (risk_txt.empty()) risk_txt = L"\u2022 Brak istotnych zagro\u017ce\u0144 dla koalicji.";

        g.DrawString((L"Si\u0142y rz\u0105dowe: " + std::to_wstring(gov) + L" mandat\u00f3w  |  Opozycja: " + std::to_wstring(opp) + L" mandat\u00f3w\n"
                      L"Indeks stabilno\u015bci: " + std::to_wstring(stab.score) + L"/100 (" + utf8_w(stab.label) + L")\n"
                      L"Czynniki ryzyka:\n" + risk_txt).c_str(),
                     -1, &f_small, Gdiplus::PointF(lx + 18, by + 78), &c_white);

        // Komisje Sledcze (Parliamentary Inquiries)
        float iqy = by + 196.0f;
        g.DrawString(L"KOMISJE \u015aLEDCZE SEJMU:", -1, &f_small, Gdiplus::PointF(lx + 18, iqy), &c_gold);
        if (parl.inquiries.empty()) {
            g.DrawString(L"Brak powo\u0142anych komisji (powo\u0142aj w zak\u0142adce DYSCYPLINA).", -1, &f_small, Gdiplus::PointF(lx + 18, iqy + 18), &c_muted);
        } else {
            float cy_i = iqy + 18.0f;
            for (int ii = 0; ii < std::min(3, static_cast<int>(parl.inquiries.size())); ++ii) {
                const auto& iq = parl.inquiries[ii];
                std::string st = iq.active ? ("w toku: " + std::to_string(iq.turns_left) + "t") : (iq.concluded ? "zakonczona" : "oczekuje");
                std::string line = "\u2022 " + iq.target_portfolio + " (" + st + ", dowody: " + std::to_string(iq.corruption_evidence) + "%)";
                g.DrawString(utf8_w(line).c_str(), -1, &f_small, Gdiplus::PointF(lx + 18, cy_i), iq.active ? &c_red : &c_muted);
                cy_i += 17.0f;
            }
        }

        // Gabinet Cieni mirrors the seven Democracy 4 policy departments.
        float scy = by + 274.0f;
        g.DrawString(L"GABINET CIENI OPOZYCJI (7 OBSZAR\u00d3W D4):", -1, &f_small, Gdiplus::PointF(lx + 18, scy), &c_gold);
        if (!parl.shadow_cabinet.empty()) {
            float sw = (lw - 44.0f) * 0.5f;
            for (int si = 0; si < static_cast<int>(parl.shadow_cabinet.size()) && si < 7; ++si) {
                const auto& sc = parl.shadow_cabinet[si];
                float sx = lx + 18.0f + (si % 2) * (sw + 8.0f);
                float sy = scy + 20.0f + (si / 2) * 34.0f;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), sx, sy, sw, 30.0f, 5.0f);
                std::string slbl = sc.key + ": " + sc.party_name.substr(0, 14);
                g.DrawString(utf8_w(slbl).c_str(), -1, &f_small, Gdiplus::PointF(sx + 8, sy + 7), &c_white);
            }
        }

        draw_btn(g, lx + 18, by + bh - 114, lw - 36, 42, L"KONSTRUKTYWNE WOTUM NIEUFNO\u015aCI (NOWY PREMIER)", ACT_CONSTRUCTIVE_NOCONF, selected_party, false, !parl.gov_collapsed);
        draw_btn(g, lx + 18, by + bh - 62, lw - 36, 44, L"G\u0141OSUJ NAD WOTUM NIEUFNO\u015aCI (OPOZYCJA)", ACT_VOTE_NOCONF, 0, true, !parl.gov_collapsed);

        g.DrawString(L"KONSTYTUCYJNE WOTUM ZAUFANIA", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 46), &c_gold);
        g.DrawString(L"Wniosek premiera o potwierdzenie wi\u0119kszo\u015bci.\nUpadek rz\u0105du uruchamia wybory przedterminowe.",
                     -1, &f_small, Gdiplus::PointF(rx + 18, by + 80), &c_muted);

        // Obietnice Wyborcze (Election Pledges)
        float ply = by + 134.0f;
        g.DrawString(L"OBIETNICE WYBORCZE (+4 Legit. / +4% Zaufania za spe\u0142nienie):", -1, &f_small, Gdiplus::PointF(rx + 18, ply), &c_gold);
        float py_pl = ply + 20.0f;
        for (int pi = 0; pi < static_cast<int>(parl.pledges.size()) && pi < 6; ++pi) {
            const auto& pl = parl.pledges[pi];
            fill_round_rect(g, Gdiplus::SolidBrush(pl.fulfilled ? Gdiplus::Color(255, 18, 52, 42) : Gdiplus::Color(255, 22, 33, 52)),
                            rx + 18, py_pl, rw - 36, 36.0f, 5.0f);
            std::wstring st_w = pl.fulfilled ? L"[SPE\u0141NIONA +4]" : L"[W TOKU]";
            g.DrawString((utf8_w(pl.title_pl) + L"  " + st_w).c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, py_pl + 4),
                         pl.fulfilled ? &c_green : &c_white);
            g.DrawString(utf8_w("Polityka: " + parl.policy_title(pl.policy_id)).c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, py_pl + 19), &c_muted);
            py_pl += 40.0f;
        }

        if (parl.gov_collapsed)
            g.DrawString(L"RZ\u0104D UPAD\u0141! Kliknij Nast\u0119pna Tura w grze,\naby przeprowadzi\u0107 przy\u015bpieszone wybory.", -1, &f_h2, Gdiplus::PointF(rx + 18, by + bh - 114), &c_red);
        draw_btn(g, rx + 18, by + bh - 62, rw - 36, 44, L"ZG\u0141O\u015a WOTUM ZAUFANIA DLA RZ\u0104DU", ACT_VOTE_CONF, 0, false, !parl.gov_collapsed);
    }

    void render_tab_history(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                            float lx, float by, float lw, float bh, float rx, float rw,
                            const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                            const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                            const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                            const Gdiplus::SolidBrush& c_red) {
        (void)bh; (void)rw;
        g.DrawString(L"HISTORIA G\u0141OSOWA\u0143 I STATYSTYKI KADENCJI", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        char tsbuf[192];
        std::snprintf(tsbuf, sizeof(tsbuf),
            "Kadencja #%d (%s): Przyjete: %d | Odrzucone: %d | Bunty: %d | Dekrety: %d | Dymisje: %d",
            parl.current_term_stats.term_number,
            parl.regime.current_def().name_pl.c_str(),
            parl.current_term_stats.bills_passed,
            parl.current_term_stats.bills_rejected,
            parl.current_term_stats.rebels_total,
            parl.current_term_stats.decrees_issued,
            parl.current_term_stats.minister_resignations);
        g.DrawString(utf8_w(tsbuf).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 34), &c_white);
        if (parl.history.empty()) {
            g.DrawString(L"Nie odby\u0142o si\u0119 jeszcze \u017cadne g\u0142osowanie w tej kampanii.", -1, &f_body, Gdiplus::PointF(lx + 18, by + 64), &c_muted);
        } else {
            float ry = by + 58.0f;
            for (int i = 0; i < static_cast<int>(parl.history.size()) && i < 8; ++i) {
                const auto& h = parl.history[i];
                fill_grad_rect(g, Gdiplus::Color(255, 22, 33, 52), Gdiplus::Color(255, 17, 25, 40), lx + 14, ry, lw - 28, 50.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 42, 60, 88), 1.0f), lx + 14, ry, lw - 28, 50.0f, 6.0f);
                Gdiplus::SolidBrush acc(h.passed ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 244, 86, 86));
                g.FillRectangle(&acc, lx + 16, ry + 7, 3.5f, 36.0f);
                g.DrawString(utf8_w("Tura " + std::to_string(h.turn) + "  \u2022  " + h.title).c_str(), -1, &f_body, Gdiplus::PointF(lx + 28, ry + 5), &c_white);
                g.DrawString(utf8_w(h.summary).c_str(), -1, &f_small, Gdiplus::PointF(lx + 28, ry + 26), h.passed ? &c_green : &c_red);
                ry += 55.0f;
            }
        }
        if (!parl.past_terms.empty()) {
            std::string pt_line = "Poprzednie kadencje: ";
            int ptn = 0;
            for (auto it = parl.past_terms.rbegin(); it != parl.past_terms.rend() && ptn < 2; ++it, ++ptn) {
                if (ptn > 0) pt_line += " | ";
                pt_line += "#" + std::to_string(it->term_number) + " (+" + std::to_string(it->bills_passed) + "/-" +
                           std::to_string(it->bills_rejected) + ", bunty:" + std::to_string(it->rebels_total) + ")";
            }
            g.DrawString(utf8_w(pt_line).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + bh - 26), &c_muted);
        }

        float py = by + 14.0f;
        if (parl.last_result.valid) {
            g.DrawString(L"PODZIA\u0141 KLUB\u00d3W (OSTATNIE)", -1, &f_h2, Gdiplus::PointF(rx + 18, py), &c_gold);
            py += 30.0f;
            for (const auto& pt : parl.last_result.party_tallies) {
                if (pt.for_votes + pt.against_votes + pt.abstain_votes == 0) continue;
                std::wstring line = utf8_w(pt.party_name.substr(0, 20)) + L":  +" + std::to_wstring(pt.for_votes) +
                                    L" / -" + std::to_wstring(pt.against_votes) + L" / ~" + std::to_wstring(pt.abstain_votes);
                if (pt.rebels > 0) line += L"  (" + std::to_wstring(pt.rebels) + L" bunt)";
                g.DrawString(line.c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, py), &c_white);
                py += 22.0f;
            }
            if (!parl.last_result.resigned_ministers.empty()) {
                py += 6.0f;
                g.DrawString(L"DYMISJE MINISTR\u00d3W:", -1, &f_small, Gdiplus::PointF(rx + 18, py), &c_red);
                py += 20.0f;
                for (const auto& rm : parl.last_result.resigned_ministers) {
                    g.DrawString(utf8_w("\u2022 " + rm).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, py), &c_red);
                    py += 18.0f;
                }
            }
            py += 12.0f;
        }
        g.DrawString(L"HISTORIA WYDARZE\u0143 (EVENTS)", -1, &f_h2, Gdiplus::PointF(rx + 18, py), &c_gold);
        py += 28.0f;
        const float media_reserve = parl.media_outlets.empty() ? 46.0f : 185.0f;
        if (parl.event_history.empty()) {
            g.DrawString(L"Brak zarejestrowanych wydarze\u0144 politycznych.", -1, &f_small, Gdiplus::PointF(rx + 18, py), &c_muted);
        } else {
            for (int ei = 0; ei < static_cast<int>(parl.event_history.size()) && py < by + bh - media_reserve; ++ei) {
                const auto& ev = parl.event_history[ei];
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), rx + 16, py, rw - 32, 38.0f, 5.0f);
                g.DrawString(utf8_w("T" + std::to_string(ev.turn) + ": " + ev.title_pl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 24, py + 4), &c_white);
                g.DrawString(utf8_w(ev.effects_summary).c_str(), -1, &f_small, Gdiplus::PointF(rx + 24, py + 20), &c_gold);
                py += 42.0f;
            }
        }
        if (!parl.media_outlets.empty()) {
            float my = by + bh - 148.0f;
            g.DrawString(L"MEDIA I OPINIA PUBLICZNA", -1, &f_h2, Gdiplus::PointF(rx + 18, my), &c_gold);
            my += 26.0f;
            for (int mi = 0; mi < static_cast<int>(parl.media_outlets.size()) && mi < 3; ++mi) {
                const auto& mo = parl.media_outlets[static_cast<size_t>(mi)];
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), rx + 16, my, rw - 32, 34.0f, 5.0f);
                char mlbl[128];
                std::snprintf(mlbl, sizeof(mlbl), "%s (%.0f%% zas., nast. %+.2f)", mo.name_pl.c_str(), static_cast<float>(mo.reach_pct), mo.bias);
                g.DrawString(utf8_w(mlbl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 22, my + 8), &c_white);
                const float mbw = 64.0f;
                draw_btn(g, rx + rw - 222.0f, my + 4, mbw, 26.0f, L"WYWIAD", ACT_MEDIA_ACTION, mi, true, true, false, 0);
                draw_btn(g, rx + rw - 154.0f, my + 4, mbw, 26.0f, L"PRESJA", ACT_MEDIA_ACTION, mi, false, true, false, 1);
                draw_btn(g, rx + rw - 86.0f, my + 4, mbw, 26.0f, L"GRANT", ACT_MEDIA_ACTION, mi, false, true, false, 2);
                my += 38.0f;
            }
        }
    }

    void render_tab_regime(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                           float lx, float by, float lw, float bh, float rx, float rw,
                           const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                           const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                           const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                           const Gdiplus::SolidBrush& c_red) {
        const auto& reg = parl.regime;
        const auto& def = reg.current_def();

        g.DrawString(L"USTR\u00d3J PA\u0143STWA I 7 INSTYTUCJI (7\u00d73)", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        std::wstring hdr = utf8_w(def.name_pl + "  |  G\u0142owa Pa\u0144stwa: " + reg.head_of_state_role);
        g.DrawString(hdr.c_str(), -1, &f_body, Gdiplus::PointF(lx + 16, by + 36), &c_white);

        std::wstring pm_line = utf8_w("Szef Rz\u0105du: " + reg.prime_minister_name +
            "  |  Zaufanie: " + std::to_string(reg.pm_approval) + "%  |  Weto: " +
            (reg.executive_veto_active ? "TAK" : "NIE"));
        g.DrawString(pm_line.c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 58), &c_gold);

        char stats[192];
        std::snprintf(stats, sizeof(stats),
            "Legit: %d | Stab: %d | Zamach: %d%% | Rew: %d%% | Opor: %d%% | Sankcje: %d%%",
            reg.regime_legitimacy, reg.regime_stability, reg.coup_risk, reg.revolution_risk,
            reg.institutional_resistance, reg.international_sanctions);
        g.DrawString(utf8_w(stats).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 76),
                     (reg.coup_risk >= 70 || reg.revolution_risk >= 70 || reg.international_sanctions >= 60) ? &c_red : &c_green);

        // Pasek Relacji Wladz (Glowa Panstwa <-> Premier <-> Sejm) + 2 Kierunki Doktrynalne
        char rel_buf[192];
        std::snprintf(rel_buf, sizeof(rel_buf),
            "Relacje Wladz: GP-PM %d%% | GP-Sejm %d%% | PM-Sejm %d%% %s",
            100 - reg.exec_conflict.head_vs_pm, 100 - reg.exec_conflict.head_vs_sejm, 100 - reg.exec_conflict.pm_vs_sejm,
            reg.exec_conflict.cohabitation_active ? "[KOHABITACJA]" : "");
        g.DrawString(utf8_w(rel_buf).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 94),
                     reg.exec_conflict.cohabitation_active ? &c_red : &c_muted);

        // Appointment of the prime minister lives in the Government panel, where eligibility and cost are shown.
        float eb_w = (lw - 44.0f) / 3.0f;
        draw_btn(g, lx + 16.0f, by + 112.0f, eb_w, 24.0f,
                 reg.emergency_state == d4gse::regime::EmergencyState::NONE ? L"STAN WYJ\u0104TKOWY" : L"ZNIE\u015a STAN WYJ.",
                 ACT_TOGGLE_EMERGENCY, 0, reg.emergency_state != d4gse::regime::EmergencyState::NONE, true);
        draw_btn(g, lx + 22.0f + eb_w, by + 112.0f, eb_w, 24.0f, L"ROZWI\u0104\u017b SEJM", ACT_DISSOLVE_PARL, 0, false, true);
        draw_btn(g, lx + 28.0f + 2.0f * eb_w, by + 112.0f, eb_w, 24.0f, L"NOWA KONSTYTUCJA", ACT_CONST_MODAL, 1, true, true);

        // 2 Kierunki Doktrynalne dla biezacego ustroju
        auto docs = reg.doctrines_for_current_regime();
        float dw = (lw - 40.0f) * 0.5f;
        for (int di = 0; di < static_cast<int>(docs.size()) && di < 2; ++di) {
            bool is_cur = (reg.current_doctrine() && reg.current_doctrine()->id == docs[di]->id);
            draw_btn(g, lx + 16.0f + di * (dw + 8.0f), by + 140.0f, dw, 24.0f,
                     utf8_w("Doktryna: " + docs[di]->name_pl), ACT_ACTIVATE_DOCTRINE, di, is_cur, true);
        }

        float iy = by + 168.0f;
        for (int idx_i = 0; idx_i < 7; ++idx_i) {
            const auto& inst = reg.institutions[static_cast<size_t>(idx_i)];
            const bool is_sel = (idx_i == selected_institution);
            fill_round_rect(g, Gdiplus::SolidBrush(is_sel ? Gdiplus::Color(255, 30, 48, 76) : Gdiplus::Color(255, 22, 33, 52)), lx + 16, iy, lw - 32, 35.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(is_sel ? Gdiplus::Color(255, 64, 178, 255) : Gdiplus::Color(255, 44, 64, 92), is_sel ? 1.5f : 1.0f), lx + 16, iy, lw - 32, 35.0f, 6.0f);
            add_hitbox(lx + 16, iy, lw - 32, 35.0f, ACT_SELECT_INST, idx_i);
            std::wstring ilbl = utf8_w(inst.name_pl + " (" + std::to_string(inst.independence()) + "%)");
            g.DrawString(ilbl.c_str(), -1, &f_small, Gdiplus::PointF(lx + 26, iy + 1), &c_white);

            const char* ax_n[3] = {"Kontr.", "Lojal.", "Zauf."};
            const int ax_v[3] = {inst.control, inst.loyalty, inst.legitimacy};
            const Gdiplus::Color ax_c[3] = {
                Gdiplus::Color(255, 56, 189, 248),
                Gdiplus::Color(255, 245, 184, 56),
                Gdiplus::Color(255, 62, 214, 132)
            };
            float bx0 = lx + 26.0f;
            float bw = (lw - 64.0f) / 3.0f;
            for (int k = 0; k < 3; ++k) {
                float xk = bx0 + k * (bw + 8.0f);
                std::wstring al = utf8_w(std::string(ax_n[k]) + ": " + std::to_string(ax_v[k]) + "%");
                g.DrawString(al.c_str(), -1, f_tag_.get(), Gdiplus::PointF(xk, iy + 15), &c_muted);
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)), xk, iy + 28, bw - 6.0f, 3.5f);
                g.FillRectangle(&Gdiplus::SolidBrush(ax_c[k]), xk, iy + 28, (bw - 6.0f) * (ax_v[k] / 100.0f), 3.5f);
            }
            iy += 37.0f;
        }
        const float ibw = (lw - 48.0f) / 3.0f;
        draw_btn(g, lx + 16, iy + 2.0f, ibw, 22.0f, L"INST: POWO\u0141AJ (-1 PC)", ACT_MANAGE_INST, selected_institution, true, pc_in_game >= 1.0f, false, 0);
        draw_btn(g, lx + 24 + ibw, iy + 2.0f, ibw, 22.0f, L"INST: REFORMA (-1 PC)", ACT_MANAGE_INST, selected_institution, false, pc_in_game >= 1.0f, false, 1);
        draw_btn(g, lx + 32 + 2.0f * ibw, iy + 2.0f, ibw, 22.0f, L"INST: CZYSTKA (-1 PC)", ACT_MANAGE_INST, selected_institution, false, pc_in_game >= 1.0f, false, 2);

        const wchar_t* rcodes[5] = { L"C", L"N", L"S", L"E", L"W" };
        for (int r = 0; r < 5; ++r) {
            std::wstring rl = std::wstring(rcodes[r]) + L":" + std::to_wstring(reg.region_loyalty[r]) + L"%";
            draw_btn(g, lx + 16 + r * 52.0f, iy + 28.0f, 48.0f, 22.0f, rl, ACT_SELECT_REGION, r, false, true, r == selected_region);
        }
        const float rx0 = lx + 280.0f;
        const float rbw = (lw - 304.0f) / 3.0f;
        draw_btn(g, rx0, iy + 28.0f, rbw, 22.0f, L"DOTACJA (-1)", ACT_MANAGE_REGION, selected_region, true, pc_in_game >= 1.0f, false, 0);
        draw_btn(g, rx0 + rbw + 4.0f, iy + 28.0f, rbw, 22.0f, L"AUTONOM. (-1)", ACT_MANAGE_REGION, selected_region, false, pc_in_game >= 1.0f, false, 1);
        draw_btn(g, rx0 + 2.0f * (rbw + 4.0f), iy + 28.0f, rbw, 22.0f, L"STAN WYJ. (-1)", ACT_MANAGE_REGION, selected_region, false, pc_in_game >= 1.0f, false, 2);

        std::string info_line = !reg.active_resistance_event.empty()
            ? ("OPOR: " + reg.active_resistance_event)
            : reg.transformation_summary();
        g.DrawString(utf8_w(info_line).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, iy + 54.0f),
                     !reg.active_resistance_event.empty() ? &c_red : &c_gold);

        static const char* kPathIds[4] = {"PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY", "CONSTITUTIONAL_MONARCHY", "AUTHORITARIAN_REPUBLIC"};
        static const wchar_t* kPathShort[4] = {L"PARL.", L"PREZ.", L"MON.", L"AUT."};
        const float pbw = (lw - 56.0f) / 4.0f;
        for (int pi = 0; pi < 4; ++pi) {
            std::string miss;
            const bool unl = reg.is_path_unlocked(kPathIds[pi], miss);
            std::wstring plbl = std::wstring(kPathShort[pi]) + (unl ? L" [OK]" : L" [X]");
            draw_btn(g, lx + 16 + pi * (pbw + 8.0f), by + bh - 34.0f, pbw, 24.0f, plbl, ACT_REGIME_PATH, pi, unl, true,
                     reg.const_draft.target_regime_id == kPathIds[pi]);
        }

        // Right pane: Constitutional Reforms & Decrees (6 categories + pagination) + hover requirement box
        g.DrawString(L"REFORMY, USTAWY PA\u0143STWOWE I DEKRETY", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        const wchar_t* cat_names[6] = { L"1.USTR\u00d3J", L"2.INSTYT.", L"3.OPOZ.", L"4.GOSP.", L"5.PA\u0143STWO", L"6.IDEOL." };
        float cw = (rw - 58.0f) / 6.0f;
        for (int c = 0; c < 6; ++c) {
            draw_btn(g, rx + 14.0f + c * (cw + 6.0f), by + 38.0f, cw, 25.0f,
                     cat_names[c], ACT_REGIME_CAT, c, regime_cat == c, true);
        }

        const auto target_cat = static_cast<d4gse::regime::ActionCategory>(std::clamp(regime_cat, 0, 5));
        std::vector<int> cat_indices;
        for (size_t i = 0; i < reg.available_actions.size(); ++i) {
            if (reg.available_actions[i].category == target_cat)
                cat_indices.push_back(static_cast<int>(i));
        }
        const int per_page = 6;
        int total_pages = std::max(1, (static_cast<int>(cat_indices.size()) + per_page - 1) / per_page);
        int cur_page = std::clamp(regime_page, 0, total_pages - 1);

        // Przelacznik widoku Graf / Lista + Paginacja w prawym gornym rogu
        draw_btn(g, rx + rw - 224.0f, by + 10.0f, 76.0f, 22.0f,
                 regime_tree_view ? L"GRAF [ON]" : L"GRAF", ACT_REGIME_TREE_TOGGLE, 0, regime_tree_view, true);
        draw_btn(g, rx + rw - 142.0f, by + 10.0f, 28.0f, 22.0f, L"<", ACT_REGIME_PAGE, -1, false, !regime_tree_view && cur_page > 0);
        std::wstring pg_lbl = std::to_wstring(cur_page + 1) + L"/" + std::to_wstring(total_pages);
        g.DrawString(pg_lbl.c_str(), -1, &f_small, Gdiplus::PointF(rx + rw - 108.0f, by + 13.0f), &c_white);
        draw_btn(g, rx + rw - 52.0f, by + 10.0f, 28.0f, 22.0f, L">", ACT_REGIME_PAGE, +1, false, !regime_tree_view && cur_page + 1 < total_pages);

        if (regime_tree_view) {
            struct TreeNodeInfo {
                const char* id;
                const wchar_t* label;
                const wchar_t* sub;
                float nx, ny; // uklad wzgledny 0..1
            };
            static const TreeNodeInfo kNodes[5] = {
                {"PARLIAMENTARY_DEMOCRACY", L"DEM. PARLAMENTARNA", L"Rzad Sejmu | Prog 1/2",   0.50f, 0.14f},
                {"CONSTITUTIONAL_MONARCHY", L"MONARCHIA KONST.",   L"Korona + Premier",       0.19f, 0.48f},
                {"PRESIDENTIAL_DEMOCRACY",  L"DEM. PREZYDENCKA",   L"Silny Prezydent + Weto", 0.81f, 0.48f},
                {"AUTHORITARIAN_REPUBLIC",  L"REP. AUTORYTARNA",   L"Dekrety | Kontrola",     0.72f, 0.83f},
                {"ONE_PARTY_STATE",         L"JEDNOPARTYJNY",      L"Monopol | Bez wyborow",  0.28f, 0.83f},
            };
            static const int kEdges[6][2] = {
                {0, 1}, {0, 2}, {2, 3}, {0, 3}, {3, 4}, {4, 0}
            };
            const float gx = rx + 14.0f, gy = by + 68.0f, gw = rw - 28.0f, gh = bh - 156.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 21, 34)), gx, gy, gw, gh, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 44, 64, 92), 1.0f), gx, gy, gw, gh, 8.0f);

            const auto active_pols = parl.collect_active_policy_ids();
            bool node_unlocked[5] = {};
            bool node_current[5] = {};
            std::string node_err[5];
            for (int ni = 0; ni < 5; ++ni) {
                node_current[ni] = (reg.current_regime_id == kNodes[ni].id);
                node_unlocked[ni] = node_current[ni] || reg.check_regime_prerequisites(kNodes[ni].id, active_pols, node_err[ni]);
            }

            const float nw = 166.0f, nh = 58.0f;
            auto node_cx = [&](int ni) { return gx + kNodes[ni].nx * gw; };
            auto node_cy = [&](int ni) { return gy + kNodes[ni].ny * gh; };

            for (int ei = 0; ei < 6; ++ei) {
                int a = kEdges[ei][0], b = kEdges[ei][1];
                Gdiplus::Color ecol = (node_current[a] && node_unlocked[b]) ? Gdiplus::Color(255, 62, 214, 132)
                    : (node_unlocked[b] ? Gdiplus::Color(255, 245, 158, 11) : Gdiplus::Color(255, 58, 72, 96));
                Gdiplus::Pen epen(ecol, (node_current[a] && node_unlocked[b]) ? 2.4f : 1.5f);
                g.DrawLine(&epen, node_cx(a), node_cy(a), node_cx(b), node_cy(b));
            }

            for (int ni = 0; ni < 5; ++ni) {
                float x0 = node_cx(ni) - nw * 0.5f;
                float y0 = node_cy(ni) - nh * 0.5f;
                bool sel = (selected_tree_node == ni);
                Gdiplus::Color bg = node_current[ni] ? Gdiplus::Color(255, 22, 60, 88)
                    : (node_unlocked[ni] ? Gdiplus::Color(255, 18, 52, 42) : Gdiplus::Color(255, 26, 34, 52));
                Gdiplus::Color brd = sel ? Gdiplus::Color(255, 251, 191, 36)
                    : (node_current[ni] ? Gdiplus::Color(255, 56, 189, 248)
                    : (node_unlocked[ni] ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 71, 85, 105)));
                fill_round_rect(g, Gdiplus::SolidBrush(bg), x0, y0, nw, nh, 7.0f);
                draw_round_rect(g, Gdiplus::Pen(brd, sel ? 2.2f : 1.3f), x0, y0, nw, nh, 7.0f);
                add_hitbox(x0, y0, nw, nh, ACT_REGIME_TREE_NODE, ni);
                g.DrawString(kNodes[ni].label, -1, &f_small, Gdiplus::PointF(x0 + 8.0f, y0 + 6.0f), &c_white);
                g.DrawString(kNodes[ni].sub, -1, f_tag_.get(), Gdiplus::PointF(x0 + 8.0f, y0 + 25.0f), &c_muted);
                const wchar_t* st_txt = node_current[ni] ? L"[AKTYWNY]" : (node_unlocked[ni] ? L"[DOST\u0118PNY]" : L"[WYMAGA REFORM]");
                g.DrawString(st_txt, -1, f_tag_.get(), Gdiplus::PointF(x0 + 8.0f, y0 + 40.0f),
                             node_current[ni] ? &c_gold : (node_unlocked[ni] ? &c_green : &c_red));
            }

            // Dolny box wybranego wezla drzewka + akcja bezposrednia
            const int sn = std::clamp(selected_tree_node, 0, 4);
            const float bx_y = by + bh - 80.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 24, 38)), rx + 14.0f, bx_y, rw - 28.0f, 72.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(node_unlocked[sn] ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 244, 86, 86), 1.2f),
                            rx + 14.0f, bx_y, rw - 28.0f, 72.0f, 6.0f);
            g.DrawString(kNodes[sn].label, -1, &f_body, Gdiplus::PointF(rx + 24.0f, bx_y + 8.0f), &c_gold);
            std::string req_str = node_current[sn] ? "Obecnie obowiazujacy ustroj panstwa."
                : (node_unlocked[sn] ? "Wszystkie warunki spelnione \xe2\x80\x94 mozesz zmienic ustroj!" : ("Brak: " + node_err[sn]));
            Gdiplus::StringFormat sf_req;
            sf_req.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(utf8_w(req_str).c_str(), -1, &f_small, Gdiplus::RectF(rx + 24.0f, bx_y + 32.0f, rw - 166.0f, 36.0f), &sf_req,
                         node_unlocked[sn] ? &c_green : &c_red);

            int match_act = -1;
            for (size_t ai = 0; ai < reg.available_actions.size(); ++ai) {
                if (reg.available_actions[ai].target_regime_id == kNodes[sn].id) { match_act = static_cast<int>(ai); break; }
            }
            if (match_act >= 0 && !node_current[sn]) {
                const auto& mact = reg.available_actions[static_cast<size_t>(match_act)];
                int mcost = std::max(4, static_cast<int>(std::lround(mact.pc_cost * def.pc_cost_mult)));
                draw_btn(g, rx + rw - 134.0f, bx_y + 18.0f, 108.0f, 34.0f,
                         L"REFORMA (" + std::to_wstring(mcost) + L")",
                         ACT_REGIME_REFORM, match_act, true, node_unlocked[sn] && pc_in_game >= static_cast<float>(mcost));
            }
            return;
        }

        float ay = by + 70.0f;
        const float list_bottom = by + bh - 82.0f;
        int hovered_act_idx = -1;
        if (hovered_hitbox >= 0 && hovered_hitbox < static_cast<int>(hitboxes_.size())) {
            const auto& hh = hitboxes_[hovered_hitbox];
            if (hh.action == ACT_REGIME_REFORM || hh.action == ACT_REGIME_DECREE)
                hovered_act_idx = hh.index;
        }
        int first_in_cat = cat_indices.empty() ? -1 : cat_indices[cur_page * per_page];
        int end_k = std::min<int>(static_cast<int>(cat_indices.size()), (cur_page + 1) * per_page);
        for (int k = cur_page * per_page; k < end_k; ++k) {
            size_t i = static_cast<size_t>(cat_indices[k]);
            const auto& act = reg.available_actions[i];
            if (ay + 48.0f > list_bottom) break;

            bool is_active_pol = false;
            if (!act.d4_policy_id.empty()) {
                auto it_tr = parl.tracked.find(act.d4_policy_id);
                if (it_tr != parl.tracked.end() && it_tr->second.committed_active != 0)
                    is_active_pol = true;
            }

            fill_round_rect(g, Gdiplus::SolidBrush(is_active_pol ? Gdiplus::Color(255, 20, 46, 38) : Gdiplus::Color(255, 22, 33, 52)),
                            rx + 14, ay, rw - 28, 46.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(is_active_pol ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 44, 64, 92), 1.0f),
                            rx + 14, ay, rw - 28, 46.0f, 6.0f);

            std::string raw_title = act.title_pl;
            if (act.id == "REVOKE_VETO" && !reg.executive_veto_active)
                raw_title = "Przywroc Prawo Weta Prezydenta";
            std::string title_str = raw_title + (is_active_pol ? " [AKTYWNA]" : "");
            g.DrawString(utf8_w(title_str).c_str(), -1, &f_body, Gdiplus::PointF(rx + 24, ay + 3),
                         is_active_pol ? &c_green : &c_white);
            g.DrawString(utf8_w(act.desc_pl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 24, ay + 23), &c_muted);

            int cost = std::max(4, static_cast<int>(std::lround(act.pc_cost * def.pc_cost_mult)));
            bool has_pc = (pc_in_game >= static_cast<float>(cost));
            bool can_decree = (def.decree_mode != d4gse::regime::DecreeMode::DECREE_NONE) && (pc_in_game >= static_cast<float>(cost + 4));
            draw_btn(g, rx + rw - 214, ay + 7, 92, 32, L"SEJM (" + std::to_wstring(cost) + L")", ACT_REGIME_REFORM, static_cast<int>(i), true, has_pc);
            draw_btn(g, rx + rw - 116, ay + 7, 92, 32, L"DEKRET", ACT_REGIME_DECREE, static_cast<int>(i), false, can_decree);
            ay += 51.0f;
        }

        // Dolny panel szczegolow i wymagan (po najechaniu na reforme / dekret)
        int det_idx = (hovered_act_idx >= 0 && hovered_act_idx < static_cast<int>(reg.available_actions.size()))
            ? hovered_act_idx : first_in_cat;
        if (det_idx >= 0 && det_idx < static_cast<int>(reg.available_actions.size())) {
            const auto& dact = reg.available_actions[det_idx];
            std::string prereq_err;
            bool prereq_ok = reg.check_regime_prerequisites(dact.target_regime_id, parl.collect_active_policy_ids(), prereq_err);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 24, 38)), rx + 14, list_bottom + 4.0f, rw - 28, 70.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(prereq_ok ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 244, 86, 86), 1.2f),
                            rx + 14, list_bottom + 4.0f, rw - 28, 70.0f, 6.0f);
            g.DrawString(utf8_w("WYMAGANIA: " + dact.title_pl).c_str(), -1, &f_body,
                         Gdiplus::PointF(rx + 24, list_bottom + 10.0f), &c_gold);
            std::string req_msg = prereq_ok ? ("[SPELNIONE] " + dact.req_desc_pl) : ("[BRAK] " + prereq_err);
            g.DrawString(utf8_w(req_msg).c_str(), -1, &f_small,
                         Gdiplus::PointF(rx + 24, list_bottom + 36.0f), prereq_ok ? &c_green : &c_red);
        }
    }

    void render_negotiation_table_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                        const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                        const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                        const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                        const Gdiplus::SolidBrush& c_red) {
        const float mx = 110.0f, my = 110.0f, mw = PANEL_W - 220.0f, mh = 570.0f;
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 22, 38)), mx, my, mw, mh, 14.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.2f), mx, my, mw, mh, 14.0f);

        g.DrawString(L"ST\u00d3\u0141 NEGOCJACJI KOALICYJNYCH", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 18), &c_gold);
        draw_btn(g, mx + mw - 130, my + 14, 104, 28, L"ZAMKNIJ", ACT_NEGOT_MODAL_TOGGLE, 0, false, true);

        const int p_idx = std::clamp(selected_party, 0, std::max(0, static_cast<int>(parl.parties.size()) - 1));
        const parl::Party* gov_p = parl.parties.empty() ? nullptr : &parl.parties[0];
        for (const auto& pp : parl.parties) if (pp.status == parl::PartyStatus::GOV_LEAD) { gov_p = &pp; break; }
        const parl::Party* part_p = parl.parties.empty() ? nullptr : &parl.parties[static_cast<size_t>(p_idx)];

        // Grafika stolu negocjacyjnego po srodku + portrety obu liderow
        const float tx = mx + 220.0f, ty = my + 78.0f, tw = mw - 440.0f, th = 148.0f;
        Gdiplus::SolidBrush table_wood(Gdiplus::Color(255, 58, 38, 28));
        Gdiplus::SolidBrush table_felt(Gdiplus::Color(255, 20, 56, 48));
        Gdiplus::Pen table_rim(Gdiplus::Color(255, 245, 158, 11), 2.2f);
        g.FillEllipse(&table_wood, tx, ty, tw, th);
        g.FillEllipse(&table_felt, tx + 16.0f, ty + 14.0f, tw - 32.0f, th - 28.0f);
        g.DrawEllipse(&table_rim, tx, ty, tw, th);

        if (gov_p) {
            draw_official_portrait(g, mx + 42.0f, my + 82.0f, 88.0f, static_cast<unsigned>(std::hash<std::string>{}(gov_p->id)));
            g.DrawString(utf8_w(gov_p->name).c_str(), -1, &f_body, Gdiplus::PointF(mx + 34.0f, my + 178.0f), &c_green);
            g.DrawString(utf8_w(std::to_string(gov_p->seats) + " mand.").c_str(), -1, &f_small, Gdiplus::PointF(mx + 34.0f, my + 200.0f), &c_white);
        }
        if (part_p) {
            draw_official_portrait(g, mx + mw - 130.0f, my + 82.0f, 88.0f, static_cast<unsigned>(std::hash<std::string>{}(part_p->id)));
            g.DrawString(utf8_w(part_p->name).c_str(), -1, &f_body, Gdiplus::PointF(mx + mw - 188.0f, my + 178.0f), &c_gold);
            g.DrawString(utf8_w(std::to_string(part_p->seats) + " mand. | rel " + std::to_string(part_p->relationship) + "%").c_str(),
                         -1, &f_small, Gdiplus::PointF(mx + mw - 188.0f, my + 200.0f), &c_white);
        }

        // Srodek stolu: suma mandatow i status paktu
        int comb_seats = parl.government_seats() + ((part_p && part_p->status == parl::PartyStatus::OPPOSITION) ? part_p->seats : 0);
        int req_maj = parl.total_seats / 2 + 1;
        std::string mid_lbl = "Razem: " + std::to_string(comb_seats) + " / " + std::to_string(req_maj) + " do wiekszosci";
        g.DrawString(utf8_w(mid_lbl).c_str(), -1, &f_body, Gdiplus::RectF(tx + 24.0f, ty + 48.0f, tw - 48.0f, 24.0f), sf_center_.get(),
                     comb_seats >= req_maj ? &c_green : &c_gold);
        if (parl.coalition_pact.active) {
            std::string sat_lbl = "Satysfakcja Paktu: " + std::to_string(parl.coalition_pact.partner_satisfaction) + "%";
            g.DrawString(utf8_w(sat_lbl).c_str(), -1, &f_small, Gdiplus::RectF(tx + 24.0f, ty + 78.0f, tw - 48.0f, 22.0f), sf_center_.get(), &c_white);
        }

        // Karty wymiany ustępstw pod stołem
        float cy = my + 252.0f;
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), mx + 26, cy, mw - 52, 236.0f, 8.0f);
        g.DrawString(L"WYMIANA WARUNK\u00d3W I UST\u0118PSTW PRZY STOLE:", -1, &f_body, Gdiplus::PointF(mx + 40, cy + 12), &c_gold);
        if (parl.coalition_pact.active) {
            g.DrawString(utf8_w("Twarde zobowiazanie: " + parl.coalition_pact.hard_demand).c_str(), -1, &f_body, Gdiplus::PointF(mx + 40, cy + 44), &c_white);
            draw_btn(g, mx + mw - 230, cy + 38, 186, 30, L"ZGLOS PROJEKT Z PAKTU", ACT_COAL_COMMIT, 0, true, true);
            for (int si = 0; si < 2; ++si) {
                float sy = cy + 84.0f + si * 44.0f;
                g.DrawString(utf8_w("Karta #" + std::to_string(si + 1) + ": " + parl.coalition_pact.swappable_demands[si]).c_str(),
                             -1, &f_small, Gdiplus::PointF(mx + 40, sy + 8), &c_muted);
                draw_btn(g, mx + mw - 230, sy, 186, 32, L"WYMIE\u0143 WARUNEK (-1 PC)", ACT_SWAP_DEMAND, si, false, pc_in_game >= 1.0f);
            }
            g.DrawString(utf8_w(parl.coalition_pact.last_kpi_note).c_str(), -1, &f_small, Gdiplus::PointF(mx + 40, cy + 184), &c_green);
        } else if (part_p && part_p->status != parl::PartyStatus::GOV_LEAD) {
            int cost = std::clamp(8 + part_p->seats / 12, 10, 22);
            g.DrawString(L"Brak aktywnego paktu z ta partia. Zawiaz koalicje, aby uruchomic wymiane warunkow i wspolny budzet.",
                         -1, &f_small, Gdiplus::PointF(mx + 40, cy + 54), &c_muted);
            draw_btn(g, mx + 40, cy + 96, 320, 42,
                     L"ZAWI\u0104\u017b KOALICJ\u0118 PRZY STOLE (-" + std::to_wstring(cost) + L" PC)",
                     ACT_TOGGLE_COALITION, p_idx, true, pc_in_game >= static_cast<float>(cost));
            draw_btn(g, mx + 378, cy + 96, 260, 42, L"PRZEKSZTA\u0141\u0106 W SATELIT\u0118 (-5 PC)",
                     ACT_SATELLITE_PARTY, p_idx, false, !part_p->is_satellite && pc_in_game >= 5.0f);
        }
        draw_btn(g, mx + 26, my + mh - 54, mw - 52, 36, L"WR\u00d3\u0106 DO PANELU KOALICJI", ACT_NEGOT_MODAL_TOGGLE, 0, false, true);
    }

    void render_regime_node_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                  const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                  const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                  const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                  const Gdiplus::SolidBrush& c_red) {
        static const char* kNodeIds[5] = {
            "PARLIAMENTARY_DEMOCRACY", "CONSTITUTIONAL_MONARCHY", "PRESIDENTIAL_DEMOCRACY",
            "AUTHORITARIAN_REPUBLIC", "ONE_PARTY_STATE"
        };
        static const wchar_t* kNodeTitles[5] = {
            L"DEMOKRACJA PARLAMENTARNA", L"MONARCHIA KONSTYTUCYJNA", L"DEMOKRACJA PREZYDENCKA",
            L"REPUBLIKA AUTORYTARNA", L"SYSTEM JEDNOPARTYJNY"
        };
        const int sn = std::clamp(selected_tree_node, 0, 4);
        const std::string target_id = kNodeIds[sn];
        const auto& reg = parl.regime;
        const auto& def = reg.current_def();
        const auto active_pols = parl.collect_active_policy_ids();
        std::string prereq_err;
        const bool is_cur = (reg.current_regime_id == target_id);
        const bool unlocked = is_cur || reg.check_regime_prerequisites(target_id, active_pols, prereq_err);

        const float mx = 160.0f, my = 125.0f, mw = PANEL_W - 320.0f, mh = 540.0f;
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 24, 40)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(unlocked ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 245, 158, 11), 2.0f), mx, my, mw, mh, 12.0f);

        g.DrawString((std::wstring(L"\u015aCIE\u017bKA USTROJU: ") + kNodeTitles[sn]).c_str(), -1, &f_h2, Gdiplus::PointF(mx + 24, my + 18), &c_gold);
        draw_btn(g, mx + mw - 120, my + 14, 96, 28, L"ZAMKNIJ", ACT_REGIME_NODE_CLOSE, 0, false, true);

        std::string status_txt = is_cur ? "Ten ustroj jest obecnie aktywny."
            : (unlocked ? "Wszystkie wymagane ustawy sa wprowadzone! Mozesz zmienic ustroj."
                        : ("Wymagania przed zmiana: " + prereq_err));
        g.DrawString(utf8_w(status_txt).c_str(), -1, &f_small, Gdiplus::RectF(mx + 24, my + 50, mw - 48, 34.0f), nullptr,
                     is_cur ? &c_gold : (unlocked ? &c_green : &c_red));

        g.DrawString(L"POWI\u0104ZANE USTAWY I REFORMY DO WPROWADZENIA:", -1, &f_body, Gdiplus::PointF(mx + 24, my + 90), &c_white);

        // Zbierz reformy prowadzace lub przygotowujace ten ustroj
        std::vector<int> list_idx;
        int main_change_idx = -1;
        for (size_t i = 0; i < reg.available_actions.size(); ++i) {
            const auto& a = reg.available_actions[i];
            if (a.target_regime_id == target_id) {
                if (main_change_idx < 0) main_change_idx = static_cast<int>(i);
                list_idx.push_back(static_cast<int>(i));
                continue;
            }
            if ((sn == 3 || sn == 4) &&
                (a.category == d4gse::regime::ActionCategory::INSTITUTIONS ||
                 a.category == d4gse::regime::ActionCategory::OPPOSITION)) {
                list_idx.push_back(static_cast<int>(i));
            } else if ((sn == 0 || sn == 1 || sn == 2) && a.category == d4gse::regime::ActionCategory::REGIME) {
                list_idx.push_back(static_cast<int>(i));
            }
        }
        float ry = my + 118.0f;
        int shown = 0;
        for (int idx_a : list_idx) {
            if (shown >= 6) break;
            const auto& a = reg.available_actions[static_cast<size_t>(idx_a)];
            bool act_ok = !a.d4_policy_id.empty() &&
                std::find(active_pols.begin(), active_pols.end(), a.d4_policy_id) != active_pols.end();
            bool in_sejm = false;
            for (const auto& b : parl.bills) {
                if (b.regime_action_id == a.id || (!a.d4_policy_id.empty() && b.policy_id == a.d4_policy_id)) {
                    in_sejm = true; break;
                }
            }
            fill_round_rect(g, Gdiplus::SolidBrush(act_ok ? Gdiplus::Color(255, 18, 46, 36) : Gdiplus::Color(255, 24, 34, 54)),
                            mx + 24, ry, mw - 48, 52.0f, 6.0f);
            std::wstring tl = utf8_w(a.title_pl + (act_ok ? " [WPROWADZONA]" : (in_sejm ? " [W SEJMIE]" : "")));
            g.DrawString(tl.c_str(), -1, &f_body, Gdiplus::PointF(mx + 34, ry + 5), act_ok ? &c_green : &c_white);
            g.DrawString(utf8_w(a.req_desc_pl.empty() ? a.desc_pl : a.req_desc_pl).c_str(), -1, &f_small, Gdiplus::PointF(mx + 34, ry + 26), &c_muted);
            int cost = std::max(4, static_cast<int>(std::lround(a.pc_cost * def.pc_cost_mult)));
            draw_btn(g, mx + mw - 166, ry + 9, 130, 34,
                     act_ok ? L"AKTYWNA" : (in_sejm ? L"W SEJMIE" : (L"WPROWAD\u0179 (" + std::to_wstring(cost) + L")")),
                     ACT_REGIME_REFORM, idx_a, !act_ok && !in_sejm, !act_ok && !in_sejm && pc_in_game >= static_cast<float>(cost));
            ry += 58.0f;
            shown++;
        }

        if (main_change_idx >= 0 && !is_cur) {
            const auto& ma = reg.available_actions[static_cast<size_t>(main_change_idx)];
            int mcost = std::max(4, static_cast<int>(std::lround(ma.pc_cost * def.pc_cost_mult)));
            draw_btn(g, mx + 24, my + mh - 54, mw - 48, 38,
                     L"ZATWIERD\u0179 ZMIAN\u0118 USTROJU (-" + std::to_wstring(mcost) + L" PC)",
                     ACT_REGIME_REFORM, main_change_idx, true, unlocked && pc_in_game >= static_cast<float>(mcost));
        }
    }

    void render_regime_crisis_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                    const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                    const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                    const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                    const Gdiplus::SolidBrush& c_red) {
        const auto& reg = parl.regime;
        const float mx = 120.0f, my = 190.0f, mw = PANEL_W - 240.0f, mh = 490.0f;
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 22, 36)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 239, 68, 68), 2.2f), mx, my, mw, mh, 12.0f);

        std::wstring title = reg.crisis_stage == d4gse::regime::CrisisStage::COUP_OR_REVOLUTION
            ? L"PRZEWR\u00d3T / REWOLUCJA — DECYZJA USTROJOWA"
            : (reg.crisis_is_coup ? L"KRYZYS WOJSKOWY — ZAGRO\u017bENIE ZAMACHEM STANU" : L"KRYZYS SPO\u0141ECZNY — ZAGRO\u017bENIE REWOLUCJ\u0104");
        g.DrawString(title.c_str(), -1, &f_h2, Gdiplus::PointF(mx + 26, my + 22), &c_red);

        char det[192];
        std::snprintf(det, sizeof(det),
            "Ustroj: %s  |  Legitymizacja: %d/100  |  Zamach: %d%%  |  Rewolucja: %d%%  |  Lojalnosc Armii: %d%%",
            reg.current_def().name_pl.c_str(), reg.regime_legitimacy, reg.coup_risk, reg.revolution_risk, reg.institutions[2].loyalty);
        g.DrawString(utf8_w(det).c_str(), -1, &f_body, Gdiplus::PointF(mx + 26, my + 56), &c_white);
        g.DrawString(L"Wybierz reakcj\u0119 pa\u0144stwa (przed nieodwracalnym dzia\u0142aniem stan zostaje automatycznie zapisany):",
                     -1, &f_small, Gdiplus::PointF(mx + 26, my + 84), &c_muted);

        draw_btn(g, mx + 26, my + 128, mw - 52, 56,
                 L"1. UST\u0118PSTWA I DIALOG (Z\u0142agodzenie kryzysu, +12 legitymizacji, -25% ryzyka)",
                 ACT_RESOLVE_CRISIS, 0, true, true);
        draw_btn(g, mx + 26, my + 198, mw - 52, 56,
                 L"2. STAN WOJENNY I PACYFIKACJA (Test lojalno\u015bci Armii/S\u0142u\u017cb; pora\u017cka wywo\u0142uje przewr\u00f3t!)",
                 ACT_RESOLVE_CRISIS, 1, false, true);
        draw_btn(g, mx + 26, my + 268, mw - 52, 56,
                 L"3. CZYSTKA W DOW\u00d3DZTWIE (+20 kontroli armii, obni\u017ca ryzyko zamachu, szok kadr)",
                 ACT_RESOLVE_CRISIS, 2, false, true);

        if (reg.crisis_stage == d4gse::regime::CrisisStage::COUP_OR_REVOLUTION || reg.pending_gameover_confirm) {
            draw_btn(g, mx + 26, my + 356, mw - 52, 56,
                     reg.pending_gameover_confirm
                         ? L"POTWIERD\u0179 KONIEC GRY (GAME OVER — ROZPISZ PRZEGRAN\u0104)"
                         : L"4. PODDAJ W\u0141ADZ\u0118 (GAME OVER — wymaga drugiego klikni\u0119cia)",
                     ACT_RESOLVE_CRISIS, 3, false, true);
        }
    }

    void render_constitution_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                   const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                   const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                   const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                   const Gdiplus::SolidBrush& c_red) {
        const auto& cd = parl.regime.const_draft;
        const float mx = 70.0f, my = 166.0f, mw = PANEL_W - 140.0f, mh = 556.0f;
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 22, 36)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 184, 56), 2.0f), mx, my, mw, mh, 12.0f);
        g.DrawString(L"KREATOR: NOWA KONSTYTUCJA (50 PRZEPIS\u00d3W, 5 STRON)", -1, &f_h2, Gdiplus::PointF(mx + 24, my + 14), &c_gold);
        draw_btn(g, mx + mw - 520, my + 12, 46, 26, L"1", ACT_CONST_PAGE, 0, const_page == 0, true);
        draw_btn(g, mx + mw - 468, my + 12, 46, 26, L"2", ACT_CONST_PAGE, 1, const_page == 1, true);
        draw_btn(g, mx + mw - 416, my + 12, 46, 26, L"3", ACT_CONST_PAGE, 2, const_page == 2, true);
        draw_btn(g, mx + mw - 364, my + 12, 46, 26, L"4", ACT_CONST_PAGE, 3, const_page == 3, true);
        draw_btn(g, mx + mw - 312, my + 12, 46, 26, L"5", ACT_CONST_PAGE, 4, const_page == 4, true);
        draw_btn(g, mx + mw - 246, my + 12, 114, 26, L"RESET PROCEDURY", ACT_CONST_RESET, 0, false, parl.const_ratification_stage != parl::ConstRatificationStage::NONE || !parl.bills.empty());
        draw_btn(g, mx + mw - 120, my + 12, 96, 26, L"ZAMKNIJ", ACT_CONST_MODAL, 0, false, true);

        const char* rnames[4] = {"Zwykla (>50%)", "Bezwzgledna (>50% Sejmu)", "Kwalifikowana 3/5", "Konstytucyjna 2/3"};
        const char* enames[3] = {"D'Hondt", "Sainte-Lague", "JOW (FPTP)"};
        const char* jnames[3] = {"Niezalezny TK", "Ograniczony TK", "Podporzadkowane Sady"};
        const char* dnames[3] = {"Brak Dekretow", "Tylko Stan Wyjatkowy", "Pelne Dekrety"};
        const char* vnames[3] = {"Brak Weta", "Zawieszajace (3/5)", "Weto Absolutne"};
        const char* dl_names[3] = {"Brak Reguly", "Limit 60% PKB", "Twarda Regula 45% PKB"};
        const char* rpp_names[3] = {"Niezalezna RPP", "Koordynowana", "Podlegla Rzadowi"};
        const char* med_names[3] = {"Wolne Media", "KRRiT (Regulacja)", "Cenzura Panstwowa"};
        const char* loc_names[3] = {"Silny Samorzad", "Mieszany", "Centralizacja"};
        const char* up_names[3] = {"Jednoizbowy", "Senat", "Rada Koronna/Panstwa"};
        const char* em_names[3] = {"Zgoda Sejmu", "Dekret z Kontrola", "Samowladny Dekret"};
        const char* pb_names[3] = {"Chronione", "Orzeczenie TK", "Decyzja Rzadu"};
        const char* ref_names[2] = {"Opcjonalne", "Obowiazkowe"};
        std::string tname = (cd.term_length_turns == 0) ? "Bezterminowa (Zawieszone)"
            : (std::to_string(cd.term_length_turns) + " tur (" + std::to_string(cd.term_length_turns / 4) + " l.)");
        auto it_r = parl.regime.registry.find(cd.target_regime_id);
        std::string reg_name = (it_r != parl.regime.registry.end()) ? it_r->second.name_pl : cd.target_regime_id;

        struct Row { int field; std::string label; std::string val; };
        const char* committee_names[3] = {"Pominiete", "Opiniodawcze", "Pelny przeglad"};
        const char* president_names[3] = {"Powszechne", "Przez Sejm", "Nominacja ustrojowa"};
        const char* civic_names[3] = {"Brak", "50 tys. podpisow", "100 tys. podpisow"};
        const char* immunity_names[3] = {"Brak", "Uchylenie przez SN", "Bezwzgledny"};
        const char* review_names[4] = {"Brak", "Ograniczona (40)", "Umiarkowana (60)", "Silna (90)"};
        const char* right_names[3] = {"Ograniczone", "Standardowe", "Silne"};
        const char* owner_names[3] = {"Rynkowy", "Mieszany", "Panstwowy"};
        const char* law_names[3] = {"Prawo krajowe", "Rownowaga", "Miedzynarodowe"};
        const char* assembly_names[3] = {"Zakaz", "Koncesjonowane", "Wolne"};
        const int qvalues[4] = {25, 33, 50, 60};
        std::string quorum_name = std::to_string(cd.quorum_pct) + "% obecnych";
        const char* senate_names[3] = {"Jednoizbowy", "Poprawki (Zwykla)", "Silny Senat (3/5)"};
        const char* rat_names[2] = {"Szybka", "Pelna (Sejm-Senat-Sejm-Ref-Podpis)"};
        const char* pveto_names[2] = {"Odwolane (4/5)", "Domyslne Aktywne"};
        const char* cbm_names[2] = {"Cel Inflacyjny RPP", "Podwojny Mandat"};
        const char* mpg_names[2] = {"Rada Mediow", "Ochrona Pluralizmu"};
        const char* coal_cl_names[2] = {"Zwykle Wotum", "Konstruktywne Wotum"};
        const char* sb_names[3] = {"Doradczy", "Poprawki", "Weto Budzetu"};
        const char* dl_del[2] = {"Natychmiast", "Od nast. kadencji"};
        const char* hd_names[3] = {"Zakaz", "1x na kadencje", "Pelne"};
        const char* sp_names[3] = {"Ograniczona", "Standard", "Silna (I Popr.)"};
        const char* nik_names[2] = {"Slaba kontrola", "Niezalezna NIK"};
        std::string max_t_str = (cd.max_terms == 0) ? "Bez limitu" : (std::to_string(cd.max_terms) + " kadencje");
        Row all_rows[50] = {
            {0,  "1. Docelowy Ustroj Panstwa:", reg_name},
            {1,  "2. Prog: Ustawy Spoleczne:", rnames[std::clamp(cd.rule_social, 0, 3)]},
            {2,  "3. Prog: Gospodarka / Budzet:", rnames[std::clamp(cd.rule_economic, 0, 3)]},
            {3,  "4. Prog: Bezpieczenstwo / MSZ:", rnames[std::clamp(cd.rule_security, 0, 3)]},
            {4,  "5. Prog: Zmiana Konstytucji:", rnames[std::clamp(cd.rule_constitution, 0, 3)]},
            {5,  "6. Ordynacja Wyborcza:", enames[std::clamp(cd.electoral_system, 0, 2)]},
            {6,  "7. Pozycja Sadow i TK:", jnames[std::clamp(cd.judiciary_mode, 0, 2)]},
            {7,  "8. Kadencja Sejmu i Wybory:", tname},
            {8,  "9. Uprawnienia Dekretowe:", dnames[std::clamp(cd.decree_mode, 0, 2)]},
            {9,  "10. Prog Wyborczy:", std::to_string(cd.electoral_threshold_pct) + "%"},
            {10, "11. Prawo Weta Glowy Panstwa:", vnames[std::clamp(cd.veto_power, 0, 2)]},
            {11, "12. Konstytucyjna Regula Dlugu:", dl_names[std::clamp(cd.debt_limit_mode, 0, 2)]},
            {12, "13. Status RPP / Banku Centr.:", rpp_names[std::clamp(cd.rpp_constitutional, 0, 2)]},
            {13, "14. Wolnosc Mediow i Prasy:", med_names[std::clamp(cd.media_freedom_mode, 0, 2)]},
            {14, "15. Samorzadnosc Terytorialna:", loc_names[std::clamp(cd.local_autonomy_mode, 0, 2)]},
            {15, "16. Izba Wyzsza Parlamentu:", up_names[std::clamp(cd.upper_chamber_mode, 0, 2)]},
            {16, "17. Tryb Stanu Wyjatkowego:", em_names[std::clamp(cd.emergency_approval, 0, 2)]},
            {17, "18. Delegalizacja Partii:", pb_names[std::clamp(cd.party_ban_clause, 0, 2)]},
            {18, "19. Domyslny Czas Ustawy:", std::to_string(cd.default_bill_impl_turns) + " tur"},
            {19, "20. Limit Ustaw na Ture:", cd.max_bills_per_turn == 0 ? "Bez limitu" : std::to_string(cd.max_bills_per_turn)},
            {20, "21. Kworum Sejmu:", quorum_name},
            {21, "22. Rola Komisji:", committee_names[std::clamp(cd.committee_role, 0, 2)]},
            {22, "23. Wybor Glowy Panstwa:", president_names[std::clamp(cd.president_selection, 0, 2)]},
            {23, "24. Inicjatywa Obywatelska:", civic_names[std::clamp(cd.civic_initiative_threshold / 50000, 0, 2)]},
            {24, "25. Immunitet Poselski:", immunity_names[std::clamp(cd.mp_immunity, 0, 2)]},
            {25, "26. Kontrola Konstytucyjna:", review_names[cd.court_review_pct == 0 ? 0 : (cd.court_review_pct <= 40 ? 1 : (cd.court_review_pct <= 60 ? 2 : 3))]},
            {26, "27. Prawa Zwiazkowe:", right_names[std::clamp(cd.union_rights, 0, 2)]},
            {27, "28. Model Wlasnosci:", owner_names[std::clamp(cd.ownership_model, 0, 2)]},
            {28, "29. Hierarchia Prawa:", law_names[std::clamp(cd.legal_hierarchy, 0, 2)]},
            {29, "30. Wolnosc Zgromadzen:", assembly_names[std::clamp(cd.assembly_freedom, 0, 2)]},
            {30, "31. Rola Senatu (Poprawki):", senate_names[std::clamp(cd.senate_veto_mode, 0, 2)]},
            {31, "32. Tryb Ratyfikacji Konst.:", rat_names[std::clamp(cd.constitutional_ratification_mode, 0, 1)]},
            {32, "33. Domyslne Weto Prezydenta:", pveto_names[std::clamp(cd.presidential_veto_default, 0, 1)]},
            {33, "34. Twarda Kotwica Dlugu PKB:", std::to_string(cd.debt_brake_pct) + "% PKB"},
            {34, "35. Mandat Banku Centralnego:", cbm_names[std::clamp(cd.central_bank_mandate, 0, 1)]},
            {35, "36. Ochrona Pluralizmu Mediow:", mpg_names[std::clamp(cd.media_pluralism_guard, 0, 1)]},
            {36, "37. Limit Stanu Wyjatkowego:", std::to_string(cd.emergency_term_limit) + " tur"},
            {37, "38. Kadencja Sedziow TK/SN:", std::to_string(cd.tribunal_term_years) + " tur"},
            {38, "39. Klauzula Stabilnosci Rzadu:", coal_cl_names[std::clamp(cd.coalition_stability_clause, 0, 1)]},
            {39, "40. Status Referendum:", ref_names[std::clamp(cd.referendum_required, 0, 1)]},
            {40, "41. Prog Frekwencji Referendum:", std::to_string(cd.referendum_quorum_hard) + "% frekw."},
            {41, "42. Limit Kadencji Prezydenta:", max_t_str},
            {42, "43. Prog Odrzucenia Weta:", cd.veto_threshold_mode ? "2/3 Sejmu" : "3/5 Sejmu"},
            {43, "44. Rola Senatu w Budzecie:", sb_names[std::clamp(cd.senate_budget_role, 0, 2)]},
            {44, "45. Wejscie Zmian Ustroju:", dl_del[std::clamp(cd.const_amend_delay, 0, 1)]},
            {45, "46. Sklad Sadu Najwyzszego:", std::to_string(cd.supreme_court_size) + " sedziow"},
            {46, "47. Sklad Trybunalu Konst.:", std::to_string(cd.tribunal_size) + " sedziow"},
            {47, "48. Prawo Rozwiazania Sejmu GP:", hd_names[std::clamp(cd.head_dissolution_limit, 0, 2)]},
            {48, "49. Ochrona Wolnosci Slowa:", sp_names[std::clamp(cd.speech_protection, 0, 2)]},
            {49, "50. Kontrola Budzetu (NIK):", nik_names[std::clamp(cd.fiscal_audit_chamber, 0, 1)]},
        };
        (void)qvalues;

        int start_i = std::clamp(const_page, 0, 4) * 10;
        float ry = my + 48.0f;
        for (int k = 0; k < 10; ++k) {
            const auto& r = all_rows[start_i + k];
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), mx + 24, ry, mw - 48, 34.0f, 5.0f);
            g.DrawString(utf8_w(r.label).c_str(), -1, &f_small, Gdiplus::PointF(mx + 34, ry + 8), &c_muted);
            g.DrawString(utf8_w(r.val).c_str(), -1, &f_body, Gdiplus::PointF(mx + 420, ry + 7), &c_white);
            draw_btn(g, mx + mw - 120, ry + 4, 36, 26, L"<", ACT_CONST_EDIT, r.field, false, true, false, -1);
            draw_btn(g, mx + mw - 76, ry + 4, 36, 26, L">", ACT_CONST_EDIT, r.field, false, true, false, +1);
            ry += 38.0f;
        }

        const char* stage_lbl = "Brak aktywnej procedury";
        if (parl.const_ratification_stage == parl::ConstRatificationStage::SEJM_FIRST) stage_lbl = "Etap 1/5: Glosowanie w Sejmie";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::SENATE_AMENDMENTS) stage_lbl = "Etap 2/5: Poprawki Senatu";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::SEJM_SECOND) stage_lbl = "Etap 3/5: II Glosowanie Sejmu";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::REFERENDUM) stage_lbl = "Etap 4/5: Referendum";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::HEAD_SIGNATURE) stage_lbl = "Etap 5/5: Podpis Glowy Panstwa";
        std::string old_rule_str = std::string("Strona ") + std::to_string(const_page + 1) + "/5  |  " + parl.constitution.status_line() + "  |  Ratyfikacja: " + stage_lbl;
        g.DrawString(utf8_w(old_rule_str).c_str(), -1, &f_small, Gdiplus::PointF(mx + 24, my + 436), &c_green);

        const bool has_senate_const = (parl.regime.upper_chamber_mode > 0);
        const float bw4 = (mw - 76.0f) / 4.0f;
        std::string path_miss;
        const bool path_ok = parl.regime.is_path_unlocked(parl.regime.const_draft.target_regime_id, path_miss);
        if (!path_ok) {
            g.DrawString(utf8_w("SCIEZKA USTROJOWA ZABLOKOWANA: " + path_miss).c_str(), -1, &f_small, Gdiplus::PointF(mx + 24, my + 454), &c_red);
        }
        draw_btn(g, mx + 24, my + 474, bw4, 46, L"1. ZGLOS DO SEJMU (-4 PC)", ACT_CONST_SUBMIT, 0, true, path_ok);
        draw_btn(g, mx + 32 + bw4, my + 474, bw4, 46,
                 has_senate_const ? L"2. OPINIA SENATU (-1 PC)" : L"2. JEDNOIZBOWY (BEZ SENATU)",
                 ACT_CONST_SENATE, 0, false,
                 has_senate_const && pc_in_game >= 1.0f && parl.const_ratification_stage == parl::ConstRatificationStage::SENATE_AMENDMENTS);
        draw_btn(g, mx + 40 + 2.0f * bw4, my + 474, bw4, 46, L"3. REFERENDUM (-4 PC)", ACT_CONST_REF, 0, false,
                 pc_in_game >= 4.0f && parl.const_ratification_stage == parl::ConstRatificationStage::REFERENDUM);
        draw_btn(g, mx + 48 + 3.0f * bw4, my + 474, bw4, 46, L"4. PODPIS GP (0 PC)", ACT_CONST_SIGN, 0, true,
                 parl.const_ratification_stage == parl::ConstRatificationStage::HEAD_SIGNATURE);
    }

    void render_tab_economy(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                            float lx, float by, float lw, float bh, float rx, float rw,
                            const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                            const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                            const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                            const Gdiplus::SolidBrush& c_red) {
        const auto& ec = parl.economy;
        g.DrawString(L"FAZA 4: GOSPODARKA STRATEGICZNA, RATING I SUROWCE", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        char mline[256];
        std::snprintf(mline, sizeof(mline),
            "Rating: %s | Rez. FX: %.0f mld | Handel: %+.1f%% | Stopy: %.1f%% | Bilans: %+.1f%%",
            ec.credit_rating_str().c_str(), ec.fx_reserves_mld, ec.trade_balance_pct,
            ec.interest_rate_pct, ec.budget_balance_pct);
        g.DrawString(utf8_w(mline).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 36),
                     ec.credit_rating <= 2 ? &c_green : (ec.credit_rating >= 5 ? &c_red : &c_gold));

        char c_line[160];
        std::snprintf(c_line, sizeof(c_line),
            "Cykl: %s  |  PKB: %d%%  |  Bezrob: %d%%  |  Dlug: %d%%  |  RPP: %s",
            ec.cycle_name_pl().c_str(), static_cast<int>(ec.d4_gdp * 100),
            static_cast<int>(ec.d4_unemployment * 100), static_cast<int>(ec.d4_debt * 100),
            ec.rpp_independent ? "Niezalezna" : "Rzadowa");
        g.DrawString(utf8_w(c_line).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 54), &c_white);

        const char* s_names[4] = {"1. Przemysl", "2. Energetyka", "3. Infrastruktura", "4. Technologie"};
        const char* res_names[4] = {"Ziemie Rzadkie", "Gaz i Ropa", "Lit i Baterie", "Polprzewodniki"};
        float sy = by + 76.0f;
        float half_lw = (lw - 40.0f) * 0.5f;
        for (int s = 0; s < 4; ++s) {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), lx + 16, sy, half_lw, 48.0f, 6.0f);
            std::wstring sl = utf8_w(std::string(s_names[s]) + ": " + std::to_string(ec.sectors[s]) + "/100");
            g.DrawString(sl.c_str(), -1, &f_small, Gdiplus::PointF(lx + 24, sy + 6), &c_white);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)), lx + 24, sy + 28, half_lw - 16, 8.0f);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 56, 189, 248)), lx + 24, sy + 28, (half_lw - 16) * (ec.sectors[s] / 100.0f), 8.0f);

            float rx2 = lx + 24 + half_lw;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), rx2, sy, half_lw, 48.0f, 6.0f);
            std::wstring rl = utf8_w(std::string(res_names[s]) + ": " + std::to_string(ec.resources[s]) + "/100");
            g.DrawString(rl.c_str(), -1, &f_small, Gdiplus::PointF(rx2 + 8, sy + 6), &c_gold);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)), rx2 + 8, sy + 28, half_lw - 16, 8.0f);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 245, 184, 56)), rx2 + 8, sy + 28, (half_lw - 16) * (ec.resources[s] / 100.0f), 8.0f);
            sy += 54.0f;
        }

        const float tw3 = (lw - 48.0f) / 3.0f;
        draw_btn(g, lx + 16, by + 300, tw3, 28, utf8_w("C\u0142a: " + ec.tariff_name_pl().substr(0, 10)), ACT_ECON_TARIFF, 0, false, true);
        draw_btn(g, lx + 24 + tw3, by + 300, tw3, 28, utf8_w("UMOWA HANDL. (" + std::to_string(ec.trade_deals_count) + "/8)"), ACT_ECON_TRADE_DEAL, 0, true, ec.trade_deals_count < 8);
        draw_btn(g, lx + 32 + 2.0f * tw3, by + 300, tw3, 28, ec.embargo_active ? L"EMBARGO: AKTYWNE" : L"EMBARGO: BRAK", ACT_ECON_EMBARGO, 0, ec.embargo_active, true);
        Gdiplus::StringFormat sf_econ;
        sf_econ.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_econ.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        g.DrawString(utf8_w(ec.budget_impact_summary()).c_str(), -1, &f_small,
                     Gdiplus::RectF(lx + 16, by + 334, lw - 32, 20.0f), &sf_econ, &c_muted);

        const bool dip_ok = parl.regime.international_sanctions > 0 &&
                            (parl.regime.judiciary_mode == 0 || parl.regime.media_freedom_mode == 0) &&
                            pc_in_game >= 4.0f;
        draw_btn(g, lx + 16, by + 358, half_lw, 32,
                 L"MISJA DYPLOMATYCZNA (-4 PC, -12 Sankcji)", ACT_DIPLOMATIC_MISSION, 0, true, dip_ok);
        draw_btn(g, lx + 24 + half_lw, by + 358, half_lw, 32,
                 L"INTERWENCJA FX (-3 PC, -5 mld FX)", ACT_FX_INTERVENTION, 0, false,
                 ec.fx_reserves_mld >= 10.0f && pc_in_game >= 3.0f);

        draw_btn(g, lx + 16, by + bh - 126, half_lw, 32,
                 utf8_w("Priorytet: " + ec.priority_name_pl()), ACT_ECON_PRIORITY, 0, false, true);
        draw_btn(g, lx + 24 + half_lw, by + bh - 126, half_lw, 32,
                 ec.rpp_independent ? L"RPP: Niezale\u017cna (Zmie\u0144)" : L"RPP: Rz\u0105dowa (Zmie\u0144)", ACT_TOGGLE_RPP, 0, !ec.rpp_independent, true);

        std::string bstatus = "Moc Przem.: " + std::to_string(ec.industrial_power()) +
                              "/100 | Budzet: " + std::to_string(ec.budget_turns_left) + "t (" +
                              (ec.last_budget_passed ? "OK)" : "ODRZUCONY!)");
        if (ec.active_econ_crisis != d4gse::econ::EconCrisisId::NONE)
            bstatus += " | KRYZYS: " + std::string(d4gse::econ::EconomyEngine::econ_crisis_name(ec.active_econ_crisis));
        g.DrawString(utf8_w(bstatus).c_str(), -1, &f_small,
                     Gdiplus::RectF(lx + 16, by + bh - 84, lw - 32, 28.0f), &sf_econ,
                     (ec.last_budget_passed && ec.active_econ_crisis == d4gse::econ::EconCrisisId::NONE) ? &c_green : &c_red);
        draw_btn(g, lx + 16, by + bh - 50, lw - 32, 36, L"ZG\u0141O\u015a USTAW\u0118 BUD\u017bETOW\u0104 DO SEJMU", ACT_BUDGET_STAGE, 0, true, !ec.budget_bill_pending);

        g.DrawString(econ_budget_view ? L"BUD\u017bET (14 KAT.) I 12 SEKTOR\u00d3W" : L"PROJEKTY INWESTYCYJNE (12)", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        draw_btn(g, rx + rw - 236.0f, by + 10.0f, 110.0f, 22.0f, econ_budget_view ? L"PROJEKTY" : L"BUD\u017bET 14", ACT_TOGGLE_ECON_VIEW, 0, econ_budget_view, true);
        if (econ_budget_view) {
            float by_cat = by + 44.0f;
            float col_w = (rw - 36.0f) * 0.5f;
            for (int c = 0; c < 14; ++c) {
                float cx = rx + 14.0f + (c >= 7 ? col_w + 8.0f : 0.0f);
                float cy = by_cat + (c % 7) * 34.0f;
                char clbl[64];
                std::snprintf(clbl, sizeof(clbl), "%s: %.1f%%", d4gse::econ::EconomyEngine::budget_category_name(c), ec.budget_alloc_pct[c]);
                g.DrawString(utf8_w(clbl).c_str(), -1, &f_small, Gdiplus::PointF(cx, cy + 6), &c_white);
                if (c < 13) {
                    draw_btn(g, cx + col_w - 58.0f, cy + 2.0f, 26.0f, 24.0f, L"-", ACT_BUDGET_CAT_ADJ, c, false, true, false, -1);
                    draw_btn(g, cx + col_w - 28.0f, cy + 2.0f, 26.0f, 24.0f, L"+", ACT_BUDGET_CAT_ADJ, c, false, true, false, +1);
                }
            }
            float sy12 = by_cat + 7 * 34.0f + 8.0f;
            g.DrawString(L"Macierz 12 Sektor\u00f3w (0-100):", -1, &f_small, Gdiplus::PointF(rx + 14, sy12), &c_gold);
            char s12[256];
            std::snprintf(s12, sizeof(s12),
                "Przem:%d Ener:%d Infr:%d Tech:%d Roln:%d Hand:%d | Fin:%d Zbr:%d Zdr:%d Edu:%d Log:%d Sur:%d",
                ec.sectors_12[0], ec.sectors_12[1], ec.sectors_12[2], ec.sectors_12[3],
                ec.sectors_12[4], ec.sectors_12[5], ec.sectors_12[6], ec.sectors_12[7],
                ec.sectors_12[8], ec.sectors_12[9], ec.sectors_12[10], ec.sectors_12[11]);
            g.DrawString(utf8_w(s12).c_str(), -1, &f_small, Gdiplus::PointF(rx + 14, sy12 + 20), &c_muted);
            g.DrawString(utf8_w(ec.budget_impact_summary()).c_str(), -1, &f_small, Gdiplus::PointF(rx + 14, sy12 + 42), &c_green);
            return;
        }
        const int e_per_page = 5;
        int e_total_pages = std::max(1, (static_cast<int>(ec.projects.size()) + e_per_page - 1) / e_per_page);
        int e_cur_page = std::clamp(econ_page, 0, e_total_pages - 1);
        draw_btn(g, rx + rw - 118.0f, by + 10.0f, 24.0f, 22.0f, L"<", ACT_ECON_PAGE, -1, false, e_cur_page > 0);
        std::wstring ep_lbl = std::to_wstring(e_cur_page + 1) + L"/" + std::to_wstring(e_total_pages);
        g.DrawString(ep_lbl.c_str(), -1, &f_small, Gdiplus::PointF(rx + rw - 88.0f, by + 13.0f), &c_white);
        draw_btn(g, rx + rw - 44.0f, by + 10.0f, 24.0f, 22.0f, L">", ACT_ECON_PAGE, +1, false, e_cur_page + 1 < e_total_pages);

        float py = by + 48.0f;
        int e_start = e_cur_page * e_per_page;
        int e_end = std::min<int>(static_cast<int>(ec.projects.size()), e_start + e_per_page);
        for (int i = e_start; i < e_end; ++i) {
            const auto& pr = ec.projects[i];
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), rx + 14, py, rw - 28, 72.0f, 6.0f);
            g.DrawString(utf8_w(pr.title_pl).c_str(), -1, &f_body, Gdiplus::PointF(rx + 24, py + 8), &c_white);
            std::string st;
            if (pr.completed || pr.phase == 4) {
                st = "FAZA 1 -> BUDOWA -> FAZA 2 -> UKONCZONY (Aktywna polityka D4)";
            } else if (pr.phase == 3) {
                st = "FAZA 2 (PRZELOM): Wybierz wariant finalizacji i efektu w D4!";
            } else if (pr.active || pr.phase == 2) {
                st = "FAZA 1 [OK] -> BUDOWA (" + std::to_string(pr.progress_turns) + "/" + std::to_string(pr.total_turns) + " t.) -> FAZA 2";
            } else if (pr.phase == 1) {
                st = "FAZA 1: Oczekuje na glosowanie w Sejmie";
            } else {
                st = "Sektor: " + pr.sector_name + " | Czas: " + std::to_string(pr.total_turns) + " t. | Koszt: " + std::to_string(pr.pc_cost) + " PC";
            }
            g.DrawString(utf8_w(st).c_str(), -1, &f_small, Gdiplus::PointF(rx + 24, py + 32),
                         (pr.completed || pr.phase == 4) ? &c_green : (pr.phase == 3 ? &c_gold : &c_muted));
            if (pr.phase == 3 && !pr.completed) {
                draw_btn(g, rx + rw - 252, py + 18, 74, 34, L"FINA\u0141", ACT_PROJECT_PHASE2, static_cast<int>(i), true, true, false, 1);
                draw_btn(g, rx + rw - 172, py + 18, 74, 34, L"+FX(4)", ACT_PROJECT_PHASE2, static_cast<int>(i), false, ec.fx_reserves_mld >= 4.0f, false, 2);
                draw_btn(g, rx + rw - 92,  py + 18, 66, 34, L"+EKO", ACT_PROJECT_PHASE2, static_cast<int>(i), false, pc_in_game >= 2.0f, false, 3);
            } else {
                draw_btn(g, rx + rw - 134, py + 18, 108, 34,
                         (pr.completed || pr.phase == 4) ? L"GOTOWE" : ((pr.active || pr.phase > 0) ? L"TRWA..." : L"DO SEJMU"),
                         ACT_PROJECT_STAGE, static_cast<int>(i), !pr.active && !pr.completed && pr.phase == 0,
                         !pr.active && !pr.completed && pr.phase == 0 && pc_in_game >= pr.pc_cost);
            }
            py += 80.0f;
        }
    }

    void render_tab_president(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                              float lx, float by, float lw, float bh, float rx, float rw,
                              const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                              const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                              const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                              const Gdiplus::SolidBrush& c_red) {
        const auto& reg = parl.regime;
        const auto& pres = reg.institutions[5];
        const auto prof = reg.active_profile(parl.president_selection);
        const bool monarchy = (prof.head_kind == d4gse::regime::HeadOfStateKind::MONARCH);
        const bool elections_suspended = !prof.has_elections;
        g.DrawString(utf8_w(prof.head_title_pl + " [" + prof.display_name_pl + "]").c_str(),
                     -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        std::string head_party_name = "Niezalezny";
        for (const auto& party : parl.parties)
            if (!reg.head_of_state_party_id.empty() && party.id == reg.head_of_state_party_id) { head_party_name = party.name; break; }
        std::string head_name = (!parl.head_of_state_name.empty() ? parl.head_of_state_name : std::string("Glowa Panstwa")) + " [" + head_party_name + "]";
        const unsigned head_seed = static_cast<unsigned>(std::hash<std::string>{}(reg.head_of_state_party_id));
        draw_official_portrait(g, lx + 18, by + 44, 104, head_seed);
        g.DrawString(utf8_w(head_name).c_str(), -1, &f_h2, Gdiplus::PointF(lx + 138, by + 48), &c_white);
        if (!monarchy && !parl.parties.empty()) {
            draw_btn(g, lx + lw - 146, by + 44, 130, 24, L"ZMIE\u0143 PARTI\u0118 GP", ACT_PRES_SELECT_PARTY, 0, false, true);
        }
        char prof_meta[192];
        std::snprintf(prof_meta, sizeof(prof_meta), "Profil: %s | Sila urzedu: %d%% | Zrodlo: %s (%s)",
                      prof.profile_id.c_str(), prof.executive_power, prof.data_source.c_str(), prof.confidence.c_str());
        g.DrawString(utf8_w(prof_meta).c_str(), -1, &f_small, Gdiplus::PointF(lx + 138, by + 77), &c_gold);

        char pinfo[192];
        if (monarchy) {
            std::snprintf(pinfo, sizeof(pinfo),
                "Neutralnosc Korony: %d%% | Lojalnosc: %d%% | Nastepca: %s",
                reg.crown_neutrality, pres.loyalty, reg.successor_title_pl.c_str());
        } else {
            std::snprintf(pinfo, sizeof(pinfo),
                "Kontrola: %d%% | Lojalnosc: %d%% | Kohabitacja: %s",
                pres.control, pres.loyalty, reg.exec_conflict.cohabitation_active ? "TAK" : "NIE");
        }
        g.DrawString(utf8_w(pinfo).c_str(), -1, &f_small, Gdiplus::PointF(lx + 138, by + 101),
                     reg.exec_conflict.cohabitation_active ? &c_red : &c_green);
        char election_clock[128];
        if (monarchy)
            std::snprintf(election_clock, sizeof(election_clock), "Objecie urzedu: sukcesja | wyborow prezydenckich: nie dotyczy");
        else if (elections_suspended)
            std::snprintf(election_clock, sizeof(election_clock), "Tryb wyboru: wybory zawieszone | brak kadencji wyborczej");
        else
            std::snprintf(election_clock, sizeof(election_clock), "Kadencja do wyboru: %dt | Blokada przyspieszenia: %dt",
                reg.presidential_election_turns_left, reg.presidential_election_cooldown_turns_left);
        g.DrawString(utf8_w(election_clock).c_str(), -1, &f_small, Gdiplus::PointF(lx + 138, by + 120), &c_muted);

        char conf[192];
        std::snprintf(conf, sizeof(conf),
            monarchy ? "Tarcia Wladz: Korona <-> Premier: %d%% | Korona <-> Sejm: %d%% | Seria wet: %d"
                     : "Tarcia Wladz: GP <-> Premier: %d%% | GP <-> Sejm: %d%% | Seria wet: %d",
            reg.exec_conflict.head_vs_pm, reg.exec_conflict.head_vs_sejm, reg.exec_conflict.veto_streak);
        g.DrawString(utf8_w(conf).c_str(), -1, &f_small, Gdiplus::PointF(lx + 138, by + 139), &c_muted);

        if (monarchy) {
            g.DrawString(L"Urzad dziala przez sukcesje; nie odbywaja sie wybory prezydenckie.", -1, &f_small,
                         Gdiplus::PointF(lx + 138, by + 158), &c_muted);
        } else if (!parl.presidential_election_history.empty()) {
            const auto& result = parl.presidential_election_history.back();
            std::string result_name = result.party_id;
            for (const auto& party : parl.parties)
                if (party.id == result.party_id) { result_name = party.name; break; }
            const char* method = result.selection_method == 0 ? "powszechne" : (result.selection_method == 1 ? "Sejm" : "nominacja");
            char result_line[256];
            if (result.selection_method == 2)
                std::snprintf(result_line, sizeof(result_line), "Ostatni wynik t%d: %s | tryb: %s", result.turn, result_name.c_str(), method);
            else
                std::snprintf(result_line, sizeof(result_line), "Ostatni wynik t%d: %s | tryb: %s | baza: %d.%d%%",
                    result.turn, result_name.c_str(), method, result.support_permille / 10, result.support_permille % 10);
            g.DrawString(utf8_w(result_line).c_str(), -1, &f_small, Gdiplus::PointF(lx + 138, by + 158), &c_gold);
        } else {
            g.DrawString(L"Brak zapisanego wyniku wyboru glowy panstwa.", -1, &f_small, Gdiplus::PointF(lx + 138, by + 158), &c_muted);
        }

        const bool player_controls_head = !parl.player_party_id.empty() && reg.head_of_state_party_id == parl.player_party_id;
        const bool is_aut = (reg.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_FULL);
        const wchar_t* act0 = monarchy ? L"RADA KORONNA (-2 PC)"
            : (is_aut ? L"DEKRET WYKONAWCZY (-2 PC)"
            : (player_controls_head ? L"MEDIACJA W\u0141ADZ (-2 PC)" : L"KONSULTACJE Z RZ\u0104DEM (-2 PC)"));
        const wchar_t* act1 = monarchy ? L"OR\u0118DZIE KORONNE (-2 PC)" : L"OR\u0118DZIE DO NARODU (-2 PC)";
        const wchar_t* act_titles[4] = {
            act0,
            act1,
            L"WNIOSEK DO TK: KONTROLA (-3 PC)",
            L"SP\u00d3R KOMPETENCYJNY DO SN (-5 PC)"
        };
        const int act_costs[4] = {2, 2, 3, 5};
        float ay = by + 178.0f;
        for (int i = 0; i < 4; ++i) {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), lx + 16, ay, lw - 32, 58.0f, 8.0f);
            const bool available = (pc_in_game >= act_costs[i]);
            draw_btn(g, lx + 26, ay + 10, lw - 52, 38.0f, act_titles[i], ACT_PRESIDENT_ACT, i, i == 0 || i == 3, available);
            ay += 66.0f;
        }
        const wchar_t* election_action = monarchy ? L"ODNOWIENIE AKTU SUKCESJI (-2 PC)" :
            (!prof.has_elections ? L"ZATWIERDZENIE MANDATU URZ\u0118DU (-2 PC)" :
            (parl.president_selection == 0 ? L"PRZYSPIESZONE WYBORY POWSZECHNE (-2 PC)" :
            (parl.president_selection == 1 ? L"PRZYSPIESZONE GLOSOWANIE W SEJMIE (-2 PC)" : L"PRZYSPIESZONA NOMINACJA (-2 PC)")));
        const bool election_btn_ok = (pc_in_game >= 2.0f);
        draw_btn(g, lx + 16, by + bh - 50, lw - 32, 36, election_action, ACT_PRES_ELECTION, 0, true, election_btn_ok);

        g.DrawString(monarchy ? L"UPRAWNIENIA KORONY" : L"UPRAWNIENIA G\u0141OWY PA\u0143STWA", -1, &f_h2,
                     Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        char powers[256];
        std::snprintf(powers, sizeof(powers),
            "Weto: %s  |  Dekrety: %s  |  Stan Wyjatkowy: %s\nSankcje Miedzynarodowe: %d%%  |  Opor Instytucji: %d%%",
            reg.veto_power == 0 ? "Brak" : (reg.veto_power == 1 ? "Zawieszajace (3/5)" : "Silne (2/3)"),
            reg.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_FULL ? "Pelne" :
                (reg.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_EMERGENCY ? "Kryzysowe" : "Brak"),
            reg.emergency_state == d4gse::regime::EmergencyState::NONE ? "Normalny" : "Aktywny!",
            reg.international_sanctions, reg.institutional_resistance);
        g.DrawString(utf8_w(powers).c_str(), -1, &f_body, Gdiplus::RectF(rx + 16, by + 46, rw - 32, 76.0f), nullptr, &c_white);

        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), rx + 16, by + 130, rw - 32, 128.0f, 8.0f);
        g.DrawString(monarchy ? L"KONTROLA USTAW PRZEZ KORONĘ:" : L"KOLEJKA WETA GŁOWY PAŃSTWA:",
                     -1, &f_small, Gdiplus::PointF(rx + 26, by + 140), &c_gold);
        if (parl.pending_exec_veto.active) {
            g.DrawString(utf8_w(parl.pending_exec_veto.bill.title).c_str(), -1, &f_body, Gdiplus::PointF(rx + 26, by + 164), &c_white);
            draw_btn(g, rx + 26, by + 204, (rw - 64) * 0.5f, 36, L"PODPISZ USTAW\u0118", ACT_EXEC_VETO, 0, true, true);
            draw_btn(g, rx + 34 + (rw - 64) * 0.5f, by + 204, (rw - 64) * 0.5f, 36, L"ZAWETUJ (-3 PC)", ACT_EXEC_VETO, 1, false, pc_in_game >= 3.0f);
        } else {
            g.DrawString(L"Brak ustaw oczekuj\u0105cych na podpis lub weto G\u0142owy Pa\u0144stwa.", -1, &f_small, Gdiplus::PointF(rx + 26, by + 166), &c_muted);
            if (reg.executive_veto_active && !monarchy) {
                draw_btn(g, rx + 26, by + 204, rw - 52, 34,
                         L"ODWO\u0141AJ WETO PREZYDENTA (4/5 Sejmu, bez weta GP, -4 PC)",
                         ACT_REVOKE_PRES_VETO, 0, false, pc_in_game >= 4.0f);
            }
        }

        if (prof.can_dissolve_parliament)
            draw_btn(g, rx + 16, by + 266, rw - 32, 28, L"ROZWI\u0104\u017b SEJM (PRZEDTERMINOWE WYBORY)", ACT_DISSOLVE_PARL, 0, false, true);
        else
            g.DrawString(L"Rozwiazanie Sejmu: brak kompetencji glowy panstwa w tym ustroju.", -1, &f_small,
                         Gdiplus::PointF(rx + 20, by + 272), &c_muted);
        if (prof.has_legislative_initiative && !parl.tracked.empty()) {
            const int np = static_cast<int>(parl.tracked.size());
            const int pidx = ((pres_policy_idx % np) + np) % np;
            auto it = parl.tracked.begin();
            std::advance(it, pidx);
            draw_btn(g, rx + 24 + (rw - 40) * 0.5f, by + 298, 22, 22, L"<", ACT_PRES_CYCLE_POL, 0, false, true, false, -1);
            draw_btn(g, rx + 50 + (rw - 40) * 0.5f, by + 298, 22, 22, L">", ACT_PRES_CYCLE_POL, 0, false, true, false, +1);
            g.DrawString(utf8_w(it->first).c_str(), -1, &f_small, Gdiplus::RectF(rx + 78 + (rw - 40) * 0.5f, by + 301, (rw - 40) * 0.5f - 58, 18.0f), nullptr, &c_gold);
        }
        if (prof.can_declare_emergency)
            draw_btn(g, rx + 16, by + 324, (rw - 40) * 0.5f, 30,
                     reg.emergency_state == d4gse::regime::EmergencyState::NONE ? L"OG\u0141O\u015a STAN WYJ\u0104TKOWY" : L"ZNIE\u015a STAN WYJ\u0104TKOWY",
                     ACT_TOGGLE_EMERGENCY, 0, reg.emergency_state != d4gse::regime::EmergencyState::NONE, true);
        else
            g.DrawString(L"Stan wyjatkowy: wymaga uchwaly Sejmu.", -1, &f_small,
                         Gdiplus::PointF(rx + 20, by + 332), &c_muted);
        if (prof.has_legislative_initiative) {
            draw_btn(g, rx + 24 + (rw - 40) * 0.5f, by + 324, (rw - 40) * 0.5f, 30,
                     parl.head_initiative_cooldown == 0 ? L"INICJATYWA USTAWY (-3 PC)" : L"INICJATYWA (COOLDOWN)",
                     ACT_HEAD_INITIATIVE, 0, false, parl.head_initiative_cooldown == 0 && pc_in_game >= 3.0f);
        }
        if (prof.has_presidential_campaign && !parl.presidential_candidates.empty()) {
            std::string cand_line = "Sondaz kandydatow: ";
            for (size_t ci = 0; ci < parl.presidential_candidates.size() && ci < 3; ++ci) {
                if (ci > 0) cand_line += " | ";
                cand_line += parl.presidential_candidates[ci].name + " " +
                    std::to_string(static_cast<int>(parl.presidential_candidates[ci].poll_pct)) + "%";
            }
            g.DrawString(utf8_w(cand_line).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 358), &c_gold);
            draw_btn(g, rx + 16, by + 376, rw - 32, 26,
                     parl.presidential_campaign_cooldown == 0 ? L"KAMPANIA KANDYDATA (-2 PC)" : L"KAMPANIA (COOLDOWN)",
                     ACT_PRES_CAMPAIGN, 0, true, parl.presidential_campaign_cooldown == 0 && pc_in_game >= 2.0f);
        }
        if (prof.can_pardon) {
            draw_btn(g, rx + 16, by + 406, rw - 32, 26,
                     parl.pardon_cooldown == 0 ? L"PRAWO LASKI / U\u0141ASKAWIENIE TS (-3 PC)" : L"PRAWO LASKI (COOLDOWN)",
                     ACT_HEAD_PARDON, 0, false, parl.pardon_cooldown == 0 && pc_in_game >= 3.0f);
        }
        const float px3 = (rw - 44.0f) / 3.0f;
        draw_btn(g, rx + 16, by + 436, px3, 24, L"OR\u0118DZIE (-2 PC)", ACT_PRES_EXTRA, 0, false, pc_in_game >= 2.0f);
        draw_btn(g, rx + 22 + px3, by + 436, px3, 24, L"RADA GAB. (-2 PC)", ACT_PRES_EXTRA, 1, false, pc_in_game >= 2.0f);
        draw_btn(g, rx + 28 + 2.0f * px3, by + 436, px3, 24, L"PRE-TK (-2 PC)", ACT_PRES_EXTRA, 2, false, pc_in_game >= 2.0f && !parl.bills.empty());
        if (!monarchy) {
            const float hw2 = (rw - 40.0f) * 0.5f;
            draw_btn(g, rx + 16, by + 464, hw2, 24, L"IMPEACH. PREMIERA (3/5)", ACT_IMPEACH_PM, 0, false, pc_in_game >= 3.0f);
            draw_btn(g, rx + 24 + hw2, by + 464, hw2, 24, L"ZWO\u0141AJ RBN (-3 PC)", ACT_CONVENE_RBN, 0, true, pc_in_game >= 3.0f);
        } else {
            draw_btn(g, rx + 16, by + 464, rw - 32, 24, L"ZWO\u0141AJ RAD\u0118 BEZPIECZE\u0143STWA (-3 PC)", ACT_CONVENE_RBN, 0, true, pc_in_game >= 3.0f);
        }

        g.DrawString(monarchy ? L"CIĄGŁOŚĆ URZĘDU:" : L"HISTORIA WYBOR\u00d3W G\u0141OWY PA\u0143STWA:",
                     -1, &f_small, Gdiplus::PointF(rx + 16, by + 492), &c_gold);
        float hist_y = by + 510;
        int history_rows = 0;
        if (monarchy) {
            g.DrawString(L"Sukcesja monarchiczna; wybory i ich historia nie dotycza tego urzedu.", -1, &f_small,
                         Gdiplus::PointF(rx + 22, hist_y), &c_muted);
        } else for (auto it = parl.presidential_election_history.rbegin();
             it != parl.presidential_election_history.rend() && history_rows < 4; ++it, ++history_rows) {
            std::string party_name = it->party_id;
            for (const auto& party : parl.parties)
                if (party.id == it->party_id) { party_name = party.name; break; }
            const char* method = it->selection_method == 0 ? "powszechne" :
                (it->selection_method == 1 ? "Sejm" : "nominacja");
            char row[192];
            if (it->selection_method == 2)
                std::snprintf(row, sizeof(row), "T%d | %s | %s%s", it->turn, party_name.c_str(), method,
                              it->cohabitation ? " | kohabitacja" : "");
            else
                std::snprintf(row, sizeof(row), "T%d | %s | %s | %d.%d%%%s", it->turn, party_name.c_str(), method,
                              it->support_permille / 10, it->support_permille % 10,
                              it->cohabitation ? " | kohabitacja" : "");
            g.DrawString(utf8_w(row).c_str(), -1, &f_small,
                         Gdiplus::PointF(rx + 22, hist_y), &c_muted);
            hist_y += 19;
        }
        if (!monarchy && history_rows == 0)
            g.DrawString(L"Brak zapisanych wynik\u00f3w.", -1, &f_small,
                         Gdiplus::PointF(rx + 22, hist_y), &c_muted);
    }

    void render_tab_courts(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                           float lx, float by, float lw, float bh, float rx, float rw,
                           const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                           const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                           const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                           const Gdiplus::SolidBrush& c_red) {
        const auto& ce = parl.courts;
        g.DrawString(L"S\u0104DY I TRYBUNA\u0141 KONSTYTUCYJNY", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);

        char summ[256];
        std::snprintf(summ, sizeof(summ),
            "Niezaleznosc systemu: %.0f%%  |  Sprawy w toku: %d  |  Rozstrzygniecia: %d",
            ce.avg_independence_all(),
            static_cast<int>(std::count_if(ce.docket.begin(), ce.docket.end(), [](const d4gse::courts::CourtCase& c) {
                return c.status == d4gse::courts::CaseStatus::OPEN || c.status == d4gse::courts::CaseStatus::IN_PROGRESS;
            })),
            static_cast<int>(ce.docket.size()));
        g.DrawString(utf8_w(summ).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 40), &c_white);

        float cy = by + 64.0f;
        for (int ct = 0; ct < 3; ++ct) {
            auto type = static_cast<d4gse::courts::CourtType>(ct);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), lx + 16, cy, lw - 32, 102.0f, 8.0f);
            char ch[192];
            std::snprintf(ch, sizeof(ch), "%s  (%d/%d sedziow, niezaleznosc %.0f%%)",
                          d4gse::courts::CourtEngine::court_name(type), ce.judge_count(type),
                          ce.authorized_seats_dyn(type), ce.avg_independence(type));
            g.DrawString(utf8_w(ch).c_str(), -1, &f_h2, Gdiplus::PointF(lx + 26, cy + 7), &c_gold);
            std::string names;
            int shown = 0;
            for (const auto& j : ce.judges) {
                if (j.court != type) continue;
                if (shown >= 3) break;
                if (!names.empty()) names += "   ";
                names += j.name + " (" + std::to_string(static_cast<int>(j.independence)) + "%)";
                ++shown;
            }
            Gdiplus::StringFormat sf_ct;
            sf_ct.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_ct.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(utf8_w(names).c_str(), -1, &f_small, Gdiplus::RectF(lx + 26, cy + 32, lw - 52, 24.0f), &sf_ct, &c_white);
            const auto ctype = static_cast<d4gse::courts::CourtType>(ct);
            const bool vacancy = ce.vacancies(ctype) > 0;
            const float nbw = (lw - 60.0f) * 0.5f;
            draw_btn(g, lx + 26, cy + 62, nbw, 28,
                vacancy ? L"NIEZALE\u017bNY (-5 PC)" : L"BRAK WAKATU",
                ACT_COURT_NOM_TYPE, ct, true, vacancy && pc_in_game >= 5.0f, false, 1);
            draw_btn(g, lx + 34 + nbw, cy + 62, nbw, 28,
                vacancy ? L"LOJALNY (-5 PC)" : L"KADENCJA TRWA",
                ACT_COURT_NOM_TYPE, ct, false, vacancy && pc_in_game >= 5.0f, false, 0);
            cy += 110.0f;
        }

        // Wybor aktywnej polityki do zaskarzenia do TK + Trybunal Stanu (czyste ulozenie bez kolizji)
        if (!parl.tracked.empty()) {
            const int n_pol = static_cast<int>(parl.tracked.size());
            const int pidx = ((court_policy_idx % n_pol) + n_pol) % n_pol;
            auto it = parl.tracked.begin();
            std::advance(it, pidx);
            draw_btn(g, lx + 16, by + 402, 26, 28, L"<", ACT_COURT_CYCLE_POL, 0, false, true, false, -1);
            draw_btn(g, lx + 46, by + 402, 26, 28, L">", ACT_COURT_CYCLE_POL, 0, false, true, false, +1);
            Gdiplus::StringFormat sf_cpol;
            sf_cpol.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_cpol.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(utf8_w(it->first).c_str(), -1, &f_small, Gdiplus::RectF(lx + 78, by + 408, lw - 282, 20.0f), &sf_cpol, &c_white);
            draw_btn(g, lx + lw - 196, by + 402, 180, 28, L"ZASKAR\u017b POLITYK\u0118 DO TK", ACT_COURT_CHALLENGE_POL, 0, false, true);
        }

        const bool reviewable_law = std::any_of(parl.history.begin(), parl.history.end(), [](const parl::DivisionResult& result) {
            return result.passed && !result.policy_id.empty() &&
                (result.type == parl::BillType::NEW_POLICY || result.type == parl::BillType::AMEND_POLICY || result.type == parl::BillType::REPEAL_POLICY);
        });
        draw_btn(g, lx + 16, by + bh - 46, lw - 32, 34,
            reviewable_law ? L"KONTROLA NAJNOWSZEJ USTAWY TK (-3 PC)" : L"BRAK USTAWY DO KONTROLI",
            ACT_COURT_SEND, 0, false, pc_in_game >= 3.0f && reviewable_law);

        g.DrawString(L"WOKANDA I WYROKI", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        const wchar_t* flt_labels[4] = {L"WSZYSTKIE", L"TK", L"SN", L"TS"};
        const float fw = (rw - 56.0f) / 4.0f;
        for (int fi = 0; fi < 4; ++fi) {
            draw_btn(g, rx + 16 + fi * (fw + 8.0f), by + 40, fw, 24, flt_labels[fi],
                     ACT_COURT_FILTER, fi, false, true, court_filter == fi);
        }
        std::vector<int> filtered_indices;
        for (int idx = static_cast<int>(ce.docket.size()) - 1; idx >= 0; --idx) {
            const auto& c = ce.docket[static_cast<size_t>(idx)];
            if (court_filter == 1 && c.court != d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL) continue;
            if (court_filter == 2 && c.court != d4gse::courts::CourtType::SUPREME_COURT) continue;
            if (court_filter == 3 && c.court != d4gse::courts::CourtType::STATE_TRIBUNAL) continue;
            filtered_indices.push_back(idx);
        }
        float dy = by + 70.0f;
        int shown = 0;
        for (int idx : filtered_indices) {
            if (shown >= 4) break;
            const auto& c = ce.docket[static_cast<size_t>(idx)];
            const bool is_sel = (shown == selected_court_case);
            fill_round_rect(g, Gdiplus::SolidBrush(is_sel ? Gdiplus::Color(255, 32, 52, 80) : Gdiplus::Color(255, 20, 30, 48)), rx + 16, dy, rw - 32, 36.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(is_sel ? Gdiplus::Color(255, 245, 184, 56) : Gdiplus::Color(255, 44, 64, 92), 1.0f), rx + 16, dy, rw - 32, 36.0f, 6.0f);
            add_hitbox(rx + 16, dy, rw - 32, 36.0f, ACT_COURT_SELECT_CASE, shown);
            g.DrawString(utf8_w((c.signature.empty() ? c.id : c.signature) + " | " + c.subject).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 26, dy + 3), &c_white);
            std::string line = std::string(d4gse::courts::CourtEngine::court_name(c.court)) +
                               " | " + d4gse::courts::CourtEngine::status_name(c.status) +
                               (c.deferred_turns > 0 ? (" | odrocz. " + std::to_string(c.deferred_turns) + "t") : "");
            g.DrawString(utf8_w(line).c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, dy + 19),
                         c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK ? &c_red : &c_muted);
            dy += 39.0f;
            ++shown;
        }
        if (shown == 0)
            g.DrawString(L"Brak spraw w wybranym filtrze.", -1, &f_small, Gdiplus::PointF(rx + 26, dy), &c_muted);
        if (!filtered_indices.empty()) {
            const int sel_pos = std::clamp(selected_court_case, 0, static_cast<int>(filtered_indices.size()) - 1);
            const int raw_idx = filtered_indices[static_cast<size_t>(sel_pos)];
            const auto& sc = ce.docket[static_cast<size_t>(raw_idx)];
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 25, 40)), rx + 16, by + 228, rw - 32, 76.0f, 7.0f);
            char det[256];
            std::snprintf(det, sizeof(det), "%s | Wnioskodawca: %s | Dowody: %.0f%% | Sklad: %d:%d",
                          sc.legal_basis.c_str(), sc.applicant.c_str(), sc.evidence, sc.bench_for, sc.bench_against);
            g.DrawString(utf8_w(det).c_str(), -1, &f_small, Gdiplus::PointF(rx + 24, by + 234), &c_gold);
            g.DrawString(utf8_w(sc.rationale.empty() ? "Sprawa w trakcie rozpoznania merytorycznego." : sc.rationale).c_str(),
                         -1, &f_small, Gdiplus::RectF(rx + 24, by + 254, rw - 48, 44.0f), nullptr, &c_white);
            g.DrawString(utf8_w("Skutek: " + d4gse::courts::CourtEngine::case_consequence_label(sc)).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 20, by + 310),
                         sc.status == d4gse::courts::CaseStatus::VERDICT_STRUCK ? &c_red : &c_green);
            const bool can_appeal = !sc.appealed &&
                (sc.status == d4gse::courts::CaseStatus::VERDICT_UPHELD || sc.status == d4gse::courts::CaseStatus::VERDICT_STRUCK);
            const bool is_open_c = (sc.status == d4gse::courts::CaseStatus::OPEN || sc.status == d4gse::courts::CaseStatus::IN_PROGRESS);
            draw_btn(g, rx + 16, by + 332, 210, 28,
                     sc.appealed ? L"APELACJA WYKORZYSTANA" : L"APELACJA OD WYROKU (1x)",
                     ACT_COURT_APPEAL, raw_idx, false, can_appeal);
            draw_btn(g, rx + 234, by + 332, 180, 28, L"DO\u0141\u00d3\u017b DOWODY (+15%)",
                     ACT_COURT_EVIDENCE, raw_idx, true, is_open_c);
            if (!sc.judge_votes_log.empty()) {
                std::string jlog = "Sklad: ";
                for (size_t ji = 0; ji < sc.judge_votes_log.size() && ji < 3; ++ji) {
                    if (ji > 0) jlog += ", ";
                    jlog += sc.judge_votes_log[ji];
                }
                g.DrawString(utf8_w(jlog).c_str(), -1, &f_small, Gdiplus::PointF(rx + 20, by + 362), &c_muted);
            }
        }

        float ty = by + 440.0f;
        int minist = 0;
        for (int i = 0; i < static_cast<int>(parl.cabinet.size()); ++i) {
            const auto& sl = parl.cabinet[static_cast<size_t>(i)];
            if (!sl.scandal_active) continue;
            const int cost = parl.mp_immunity == 1 ? 3 : 6;
            const std::string action = parl.mp_immunity == 1
                ? ("WNIOSEK DO SN O IMMUNITET: " + sl.title_pl + " (-3 PC)")
                : ("TRYBUNAL STANU: " + sl.title_pl + " (-6 PC)");
            const bool can_trial = parl.mp_immunity < 2 && parl.government_seats() * 2 > parl.total_seats && pc_in_game >= cost;
            draw_btn(g, lx + 16, ty, lw - 32, 30, utf8_w(action).c_str(),
                     ACT_COURT_TRIBUNAL, i, false, can_trial);
            ty += 32.0f;
            if (++minist >= 1) break;
        }
        if (minist == 0)
            g.DrawString(L"Trybuna\u0142 Stanu wszczyna sprawy tylko przy aktywnej aferze ministra.", -1, &f_small, Gdiplus::PointF(lx + 20, ty), &c_muted);

        const float cw3 = (rw - 48.0f) / 3.0f;
        draw_btn(g, rx + 16, by + bh - 84, cw3, 30, L"KONTROLA DEKRETOW (-2 PC)", ACT_COURT_REVIEW_DECREE, 0, false, pc_in_game >= 2.0f);
        draw_btn(g, rx + 24 + cw3, by + bh - 84, cw3, 30, L"PRZYSPIESZ WYROK (-2 PC)", ACT_COURT_RULE_NOW, 0, false, pc_in_game >= 2.0f);
        draw_btn(g, rx + 32 + 2.0f * cw3, by + bh - 84, cw3, 30, L"AUDYT PRAWORZ. (-3 PC)", ACT_COURT_AUDIT, 0, true, pc_in_game >= 3.0f && ce.avg_independence_all() >= 45.0f);

        bool struck = ce.has_unresolved_struck();
        draw_btn(g, rx + 16, by + bh - 46, rw - 32, 32,
                 struck ? L"ZIGNORUJ WYROK TK (-12 PC, -20 legitymizacji)" : L"BRAK WYROK\u00d3W DO ZIGNOROWANIA",
                 ACT_COURT_IGNORE, 0, false, struck && pc_in_game >= 12.0f);

        float hy = by + 382.0f;
        g.DrawString(L"OSTATNIE WYROKI (zapis przechowuje 10):", -1, &f_small, Gdiplus::PointF(rx + 16, hy), &c_gold);
        hy += 20.0f;
        int hn = 0;
        for (auto it = ce.verdict_history.rbegin(); it != ce.verdict_history.rend() && hn < 2; ++it, ++hn) {
            g.DrawString(utf8_w(*it).c_str(), -1, &f_small, Gdiplus::PointF(rx + 22, hy), &c_muted);
            hy += 18.0f;
        }
    }

    void render_tab_government(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                               float lx, float by, float lw, float bh, float rx, float rw,
                               const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                               const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                               const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                               const Gdiplus::SolidBrush& c_red) {
        const float sub_w = (lw - 52.0f) / 3.0f;
        draw_btn(g, lx + 16, by + 8, sub_w, 28, L"SKLAD GABINETU", ACT_GOV_SUBVIEW, 0, false, true, government_view == 0);
        draw_btn(g, lx + 24 + sub_w, by + 8, sub_w, 28, L"WOTUM I ODPOWIEDZIALNOSC", ACT_GOV_SUBVIEW, 1, false, true, government_view == 1);
        draw_btn(g, lx + 32 + 2.0f * sub_w, by + 8, sub_w, 28, L"PROGRAM RZADU", ACT_GOV_SUBVIEW, 2, false, true, government_view == 2);
        if (government_view == 2) {
            g.DrawString(L"PROGRAM LEGISLACYJNY RZ\u0104DU", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 44), &c_gold);
            float py = by + 76.0f;
            int shown = 0;
            for (const auto& b : parl.bills) {
                if (b.is_opposition_bill) continue;
                if (shown >= 6) break;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 20, 31, 48)), lx + 16, py, lw - 32, 50.0f, 7.0f);
                g.DrawString(utf8_w(b.title).c_str(), -1, &f_small, Gdiplus::PointF(lx + 26, py + 6), &c_white);
                char bline[192];
                std::snprintf(bline, sizeof(bline), "Resort: %s | Koszt: %d PC | Etap: %d | Tura zgloszenia: %d",
                              b.department.c_str(), b.pc_spent, static_cast<int>(b.stage), b.proposed_turn);
                g.DrawString(utf8_w(bline).c_str(), -1, &f_small, Gdiplus::PointF(lx + 26, py + 26), &c_muted);
                py += 56.0f;
                ++shown;
            }
            if (shown == 0)
                g.DrawString(L"Brak aktywnych projekt\u00f3w rz\u0105dowych w kolejce Sejmu.", -1, &f_small, Gdiplus::PointF(lx + 20, py), &c_muted);

            g.DrawString(L"KOALICJA / RZ\u0104D MNIEJSZO\u015aCIOWY", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            const int gseats = parl.government_seats();
            const int need = parl.total_seats / 2 + 1;
            char mline[192];
            std::snprintf(mline, sizeof(mline), "Mandaty rzadu: %d / %d (prog wiekszosci: %d, brak: %d)",
                          gseats, parl.total_seats, need, std::max(0, need - gseats));
            g.DrawString(utf8_w(mline).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 76), gseats >= need ? &c_green : &c_gold);
            if (parl.coalition_pact.active) {
                g.DrawString(utf8_w("Pakt koalicyjny: " + parl.coalition_pact.partner_name +
                    " | Satysfakcja: " + std::to_string(parl.coalition_pact.partner_satisfaction) + "%").c_str(),
                    -1, &f_small, Gdiplus::PointF(rx + 16, by + 104), &c_white);
                g.DrawString(utf8_w(parl.coalition_pact.last_kpi_note).c_str(),
                    -1, &f_small, Gdiplus::PointF(rx + 16, by + 126), &c_muted);
            } else {
                g.DrawString(gseats >= need ? L"Rzad samodzielnej wiekszosci parlamentarnej."
                                            : L"Rzad mniejszosciowy — ustawy wymagaja poparcia klubow lub koncesji.",
                             -1, &f_small, Gdiplus::PointF(rx + 16, by + 104), &c_muted);
            }
            draw_btn(g, rx + 16, by + 164, rw - 32, 36, L"PRIORYTET RZADOWY (-2 PC -> POD GLOSOWANIE)", ACT_GOV_FAST_PROGRAM, 0, true, pc_in_game >= 2.0f);
            return;
        }
        const auto gov_prof = parl.regime.active_profile(parl.president_selection);
        g.DrawString(utf8_w(gov_prof.gov_title_pl + " (" + gov_prof.display_name_pl + ")").c_str(),
                     -1, &f_h2, Gdiplus::PointF(lx + 16, by + 42), &c_gold);
        std::string sel_pname = "Brak";
        int sel_p = std::clamp(selected_party, 0, std::max(0, static_cast<int>(parl.parties.size()) - 1));
        auto is_gov_party = [&](int idx) {
            return idx >= 0 && idx < static_cast<int>(parl.parties.size()) &&
                (parl.parties[static_cast<size_t>(idx)].status == parl::PartyStatus::GOV_LEAD ||
                 parl.parties[static_cast<size_t>(idx)].status == parl::PartyStatus::COALITION);
        };
        if (!is_gov_party(sel_p)) {
            for (size_t i = 0; i < parl.parties.size(); ++i)
                if (parl.parties[i].status == parl::PartyStatus::GOV_LEAD) { sel_p = static_cast<int>(i); selected_party = sel_p; break; }
        }
        if (!parl.parties.empty()) sel_pname = parl.parties[static_cast<size_t>(sel_p)].name;
        g.DrawString(utf8_w("Wybierz miejsce przy stole; nominacje: " + sel_pname).c_str(),
                     -1, &f_small, Gdiplus::PointF(lx + 16, by + 66), &c_muted);

        const float table_x = lx + 152.0f, table_y = by + 191.0f, table_w = lw - 304.0f, table_h = 126.0f;
        Gdiplus::SolidBrush table_shadow(Gdiplus::Color(110, 0, 0, 0));
        g.FillEllipse(&table_shadow, table_x - 8, table_y + 76, table_w + 16, 54.0f);
        fill_grad_rect(g, Gdiplus::Color(255, 145, 94, 55), Gdiplus::Color(255, 82, 49, 37), table_x, table_y, table_w, table_h, 30.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 203, 151, 94), 2.0f), table_x, table_y, table_w, table_h, 30.0f);
        g.DrawString(utf8_w(gov_prof.gov_table_title_pl).c_str(), -1, &f_body, Gdiplus::PointF(table_x + 28, table_y + 35), &c_white);
        g.DrawString(utf8_w("Przewodniczy: " + parl.regime.prime_minister_name).c_str(), -1, &f_small,
                     Gdiplus::PointF(table_x + 28, table_y + 67), &c_gold);
        const size_t seat_count = std::min<size_t>(7, parl.cabinet.size());
        if (seat_count && selected_cabinet_slot >= static_cast<int>(seat_count)) selected_cabinet_slot = 0;
        for (size_t i = 0; i < seat_count; ++i) {
            const auto& sl = parl.cabinet[i];
            const bool top_row = i < 3;
            const size_t row_i = top_row ? i : i - 3;
            const float card_w = top_row ? (lw - 44.0f - 16.0f) / 3.0f : (lw - 32.0f - 18.0f) / 4.0f;
            const float card_h = 66.0f;
            const float x = top_row ? lx + 14.0f + row_i * (card_w + 8.0f) : lx + 16.0f + row_i * (card_w + 6.0f);
            const float y = top_row ? by + 91.0f : by + 340.0f;
            const bool chosen = selected_cabinet_slot == static_cast<int>(i);
            const bool vacant = sl.party_id == "WAKAT" || sl.minister_name.empty();
            fill_round_rect(g, Gdiplus::SolidBrush(chosen ? Gdiplus::Color(255, 34, 57, 84) : Gdiplus::Color(255, 20, 31, 48)), x, y, card_w, card_h, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(sl.scandal_active ? Gdiplus::Color(255, 239, 68, 68) :
                (chosen ? Gdiplus::Color(255, 245, 184, 56) : Gdiplus::Color(255, 54, 75, 101)), chosen ? 2.0f : 1.0f), x, y, card_w, card_h, 8.0f);
            const unsigned seed = static_cast<unsigned>(sl.mp_index >= 0 ? sl.mp_index + 1 : i + 17);
            draw_official_portrait(g, x + 7, y + 9, 48, seed);
            g.DrawString(utf8_w(sl.title_pl).c_str(), -1, &f_small, Gdiplus::PointF(x + 62, y + 7), &c_white);
            const std::string official = vacant ? "Wakat" : sl.minister_name;
            g.DrawString(utf8_w(official.substr(0, top_row ? 21 : 15)).c_str(), -1, &f_small, Gdiplus::PointF(x + 62, y + 27),
                         vacant ? &c_gold : (sl.scandal_active ? &c_red : &c_green));
            g.DrawString(utf8_w(vacant ? "wybierz nominata" : sl.party_name.substr(0, 22)).c_str(), -1, &f_small,
                         Gdiplus::PointF(x + 62, y + 45), &c_muted);
            add_hitbox(x, y, card_w, card_h, ACT_CABINET_SELECT, static_cast<int>(i));
        }

        // Quick party selector at bottom of left pane
        std::vector<int> government_parties;
        for (size_t pi = 0; pi < parl.parties.size(); ++pi)
            if (is_gov_party(static_cast<int>(pi)) && government_parties.size() < 4) government_parties.push_back(static_cast<int>(pi));
        float px = lx + 16.0f;
        const size_t gap_count = government_parties.empty() ? 0 : government_parties.size() - 1;
        float pw = (lw - 32.0f - 6.0f * gap_count) /
                   static_cast<float>(std::max<size_t>(1, government_parties.size()));
        for (size_t oi = 0; oi < government_parties.size(); ++oi) {
            const int pi = government_parties[oi];
            draw_btn(g, px + oi * (pw + 6.0f), by + bh - 40.0f, pw, 28.0f,
                     utf8_w(parl.parties[static_cast<size_t>(pi)].name.substr(0, 14)), ACT_SELECT_PARTY, pi, false, true, sel_p == pi);
        }

        // Prawa kolumna: sytuacja rzadu i jego przewodniczacy.
        g.DrawString(L"MINISTER I JEGO RESORT", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 42), &c_gold);
        const auto stability = parl.evaluate_stability();
        const int gov_seats = parl.government_seats();
        const bool majority = gov_seats * 2 > parl.total_seats;
        g.DrawString(utf8_w(std::string(majority ? "WIEKSZOSC" : "Mniejszosc") + " | " +
            std::to_string(gov_seats) + "/" + std::to_string(parl.total_seats) + " | Stabilnosc: " +
            std::to_string(stability.score) + "/100 (" + stability.label + ")").c_str(),
            -1, &f_small, Gdiplus::PointF(rx + 16, by + 70), majority ? &c_green : &c_gold);
        const size_t active_slot = parl.cabinet.empty() ? 0 : std::min<size_t>(static_cast<size_t>(selected_cabinet_slot), parl.cabinet.size() - 1);
        const parl::CabinetSlot* active_minister = parl.cabinet.empty() ? nullptr : &parl.cabinet[active_slot];
        if (active_minister) {
            draw_official_portrait(g, rx + 20, by + 91, 112,
                static_cast<unsigned>(active_minister->mp_index >= 0 ? active_minister->mp_index + 1 : active_slot + 19));
            Gdiplus::StringFormat sf_min;
            sf_min.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_min.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(utf8_w(active_minister->title_pl).c_str(), -1, &f_body, Gdiplus::RectF(rx + 148, by + 98, rw - 164, 22), &sf_min, &c_gold);
            const bool vacant = active_minister->party_id == "WAKAT" || active_minister->minister_name.empty();
            g.DrawString(utf8_w(vacant ? "Wakat" : active_minister->minister_name).c_str(), -1, &f_body,
                         Gdiplus::RectF(rx + 148, by + 124, rw - 164, 22), &sf_min, vacant ? &c_gold : &c_white);
            g.DrawString(utf8_w("Partia: " + active_minister->party_name).c_str(), -1, &f_small,
                         Gdiplus::PointF(rx + 148, by + 151), &c_muted);
            g.DrawString(utf8_w(vacant ? "Brak obsady resortu" : ("Kompetencja: " + std::to_string(active_minister->competence) + "%")).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 148, by + 171), active_minister->scandal_active ? &c_red : &c_green);
            if (active_minister->scandal_active)
                g.DrawString(L"AFERA: resort wymaga reakcji", -1, &f_small, Gdiplus::PointF(rx + 148, by + 190), &c_red);
            const bool vacant_slot = vacant;
            draw_btn(g, rx + 20, by + 222, (rw - 48.0f) * .5f, 36,
                vacant_slot ? L"NOMINUJ (-2 PC)" : L"ZMIEN (-2 PC)", ACT_ASSIGN_MINISTER,
                static_cast<int>(active_slot), true, is_gov_party(sel_p) && pc_in_game >= 2.0f, false, sel_p);
            draw_btn(g, rx + 28 + (rw - 48.0f) * .5f, by + 222, (rw - 48.0f) * .5f, 36,
                L"ODWOLAJ", ACT_CAB_REMOVE, static_cast<int>(active_slot), false, !vacant_slot);
            draw_btn(g, rx + 20, by + 266, rw - 40, 30, L"WNIOSKUJ O WOTUM DLA MINISTRA",
                ACT_MINISTER_NOCONF, static_cast<int>(active_slot), false, !vacant_slot);
        }
        g.DrawString(utf8_w("Premier: " + parl.regime.prime_minister_name + " | zaufanie " + std::to_string(parl.regime.pm_approval) + "%").c_str(),
                     -1, &f_small, Gdiplus::PointF(rx + 20, by + 312), &c_white);
        const bool pm_ready = parl.pm_appointment_cooldown_turns_left == 0;
        std::wstring pm_label = pm_ready ? L"POWOLAJ PREMIERA Z WYBRANEJ PARTII (-2 PC)" :
            (L"REKONSTRUKCJA ZA " + std::to_wstring(parl.pm_appointment_cooldown_turns_left) + L" TUR");
        draw_btn(g, rx + 20, by + 336, rw - 40, 32, pm_label, ACT_APPOINT_PM, sel_p, true,
                 pc_in_game >= 2.0f && is_gov_party(sel_p) && pm_ready);
        const float gbw = (rw - 48.0f) * 0.5f;
        draw_btn(g, rx + 20, by + 376, gbw, 32, L"NARADA GABINETU (-1 PC)", ACT_CAB_LOYALTY, 0, false, pc_in_game >= 1.0f);
        draw_btn(g, rx + 28 + gbw, by + 376, gbw, 32, L"ODPRAWA RESORTOWA (-2 PC)", ACT_GOV_BRIEFING, static_cast<int>(active_slot), true, pc_in_game >= 2.0f && active_minister && active_minister->party_id != "WAKAT");
        draw_btn(g, rx + 20, by + 414, gbw, 26, L"PAKT SPO\u0141ECZNY (-3 PC)", ACT_GOV_EXTRA, 0, false, pc_in_game >= 3.0f);
        draw_btn(g, rx + 28 + gbw, by + 414, gbw, 26, L"TARCZA KRYZYS. (-3PC,-2FX)", ACT_GOV_EXTRA, 1, false, pc_in_game >= 3.0f && parl.economy.fx_reserves_mld >= 2.0f);
        draw_btn(g, rx + 20, by + 444, gbw, 26, L"PRESJA GP: ZAWETUJ (-2)", ACT_GOV_PRESS_PRES, -1, false, pc_in_game >= 2.0f && !parl.bills.empty());
        draw_btn(g, rx + 28 + gbw, by + 444, gbw, 26, L"PRESJA GP: PODPISZ (-2)", ACT_GOV_PRESS_PRES, +1, false, pc_in_game >= 2.0f && !parl.bills.empty());
        if (parl.president_immunity_lifted) {
            draw_btn(g, rx + 20, by + 474, rw - 40, 26, L"SKIERUJ PREZYDENTA DO TRYB. STANU (-2 PC)", ACT_SEND_PRES_TS, 0, true, pc_in_game >= 2.0f);
        } else {
            draw_btn(g, rx + 20, by + 474, rw - 40, 26, L"IMPEACHMENT PREZYDENTA (4/5, -4 PC)", ACT_IMPEACH_PRES, 0, false, pc_in_game >= 4.0f);
        }

        g.DrawString(L"Portrety to ilustracje pos\u0142\u00f3w z symulacji.", -1, &f_small,
                     Gdiplus::PointF(rx + 20, by + 506), &c_muted);
    }

    void draw_senate_hemicycle(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                               float x, float y, float w, float h,
                               const Gdiplus::Font& f_small, const Gdiplus::SolidBrush& c_white) {
        fill_grad_rect(g, Gdiplus::Color(255, 30, 45, 72), Gdiplus::Color(255, 20, 31, 51), x, y, w, h, 8.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 51, 65, 85), 1.0f), x, y, w, h, 8.0f);
        if (parl.senate_parties.empty()) return;

        // Pasek proporcji Senatu na gorze areny
        float bar_y = y + 8.0f, cx_bar = x + 10.0f, bar_tot_w = w - 20.0f;
        int tot_sen = std::max(1, parl.senate_total_seats);
        for (const auto& sp : parl.senate_parties) {
            float seg = bar_tot_w * static_cast<float>(sp.seats) / static_cast<float>(tot_sen);
            if (seg > 0.5f) {
                Gdiplus::SolidBrush pb(Gdiplus::Color(255, sp.r, sp.g, sp.b));
                g.FillRectangle(&pb, cx_bar, bar_y, seg, 8.0f);
                cx_bar += seg;
            }
        }

        const float cx = x + w * 0.5f;
        const float baseline = y + h - 22.0f;
        const float r_max = std::min(w * 0.42f, (h - 46.0f) * 0.96f);
        const float r_min = r_max * 0.34f;
        const int rows = 5;
        const float dot_r = std::clamp(r_max * 0.036f, 4.0f, 6.2f);

        Gdiplus::Pen arc_pen(Gdiplus::Color(42, 86, 130, 186), 1.0f);
        for (int r = 0; r < rows; ++r) {
            float rad = r_min + (r_max - r_min) * (static_cast<float>(r) / std::max(1, rows - 1));
            g.DrawArc(&arc_pen, cx - rad, baseline - rad * 0.84f, rad * 2.0f, rad * 1.68f, 180.0f, 180.0f);
        }

        struct SSlot { float angle; float rad; };
        std::vector<SSlot> slots;
        const int row_cnts[5] = {12, 16, 20, 24, 28}; // suma = 100 senatorow
        for (int r = 0; r < rows; ++r) {
            float rad = r_min + (r_max - r_min) * (static_cast<float>(r) / std::max(1, rows - 1));
            for (int c = 0; c < row_cnts[r]; ++c) {
                float angle = 3.14159265f - ((c + 0.5f) / row_cnts[r]) * 3.14159265f;
                slots.push_back({angle, rad});
            }
        }
        std::sort(slots.begin(), slots.end(), [](const SSlot& a, const SSlot& b) {
            if (std::fabs(a.angle - b.angle) > 1e-4f) return a.angle > b.angle;
            return a.rad < b.rad;
        });

        std::vector<Gdiplus::Color> seat_cols;
        seat_cols.reserve(100);
        for (const auto& sp : parl.senate_parties) {
            int dots = std::max(0, static_cast<int>(std::lround(100.0f * static_cast<float>(sp.seats) / static_cast<float>(tot_sen))));
            for (int k = 0; k < dots && seat_cols.size() < 100; ++k)
                seat_cols.emplace_back(255, sp.r, sp.g, sp.b);
        }
        while (seat_cols.size() < 100) seat_cols.emplace_back(255, 100, 116, 139);

        for (int i = 0; i < 100 && i < static_cast<int>(slots.size()); ++i) {
            float px = cx + std::cos(slots[i].angle) * slots[i].rad;
            float py = baseline - std::sin(slots[i].angle) * slots[i].rad * 0.84f;
            Gdiplus::SolidBrush sb(seat_cols[static_cast<size_t>(i)]);
            g.FillEllipse(&sb, px - dot_r, py - dot_r, dot_r * 2.0f, dot_r * 2.0f);
        }
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        std::wstring slbl = std::to_wstring(tot_sen) + L" SENATOR\u00d3W";
        g.DrawString(slbl.c_str(), -1, &f_small, Gdiplus::RectF(cx - 80, baseline - 14, 160, 18), &sf, &c_white);
    }

    void render_tab_senate(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                           float lx, float by, float lw, float bh, float rx, float rw,
                           const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                           const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                           const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                           const Gdiplus::SolidBrush& c_red) {
        const bool royal = (parl.regime.upper_chamber_mode == 2);
        g.DrawString(royal ? L"RADA KORONNA" : L"SENAT \u2014 SALA PLENARNA",
                     -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        char shdr[192];
        std::snprintf(shdr, sizeof(shdr), "Wiekszosc rzadu: %d / %d | %s",
                      parl.senate_gov_seats(), parl.senate_total_seats, parl.senate_marshal_label().c_str());
        g.DrawString(utf8_w(shdr).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 36),
                     parl.senate_gov_seats() > (parl.senate_total_seats / 2) ? &c_green : &c_gold);

        draw_senate_hemicycle(g, parl, lx + 16, by + 58, lw - 32, 232.0f, f_small, c_white);

        float sy = by + 298.0f;
        float col_w = (lw - 40.0f) * 0.5f;
        Gdiplus::StringFormat sf_sen_p;
        sf_sen_p.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_sen_p.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        for (size_t i = 0; i < parl.senate_parties.size() && i < 8; ++i) {
            const auto& sp = parl.senate_parties[i];
            float cx = lx + 16 + (i % 2) * (col_w + 8.0f);
            float cy = sy + (i / 2) * 30.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), cx, cy, col_w, 26.0f, 5.0f);
            Gdiplus::SolidBrush pbr(Gdiplus::Color(255, sp.r, sp.g, sp.b));
            g.FillEllipse(&pbr, cx + 8, cy + 7, 11.0f, 11.0f);
            g.DrawString(utf8_w(sp.party_name + ": " + std::to_string(sp.seats)).c_str(),
                         -1, &f_small, Gdiplus::RectF(cx + 24, cy + 5, col_w - 30.0f, 18.0f), &sf_sen_p, &c_white);
        }
        auto reg_sen = parl.senate_region_gov_seats();
        char rbuf[192];
        std::snprintf(rbuf, sizeof(rbuf), "Regiony JOW (20/reg): C %d | N %d | S %d | E %d | W %d | Komisja: %s | Zauf. Marszalka: %d%%",
                      reg_sen[0], reg_sen[1], reg_sen[2], reg_sen[3], reg_sen[4],
                      parl.senate_committee_name(), parl.senate_marshal_confidence);
        g.DrawString(utf8_w(rbuf).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + bh - 64), &c_gold);
        const float sbw = (lw - 50.0f) / 4.0f;
        draw_btn(g, lx + 16, by + bh - 36, sbw, 26, L"INICJATYWA SENACKA", ACT_SENATE_INITIATIVE, 0, true, true);
        draw_btn(g, lx + 22 + sbw, by + bh - 36, sbw, 26, L"ZMIE\u0143 KOMISJ\u0118", ACT_SENATE_COMM_CYCLE, 0, false, true);
        draw_btn(g, lx + 28 + 2.0f * sbw, by + bh - 36, sbw, 26, L"WOTUM MARSZA\u0141KA", ACT_SENATE_MARSHAL_VOTE, 0, false, true, false, 0);
        draw_btn(g, lx + 34 + 3.0f * sbw, by + bh - 36, sbw, 26, L"KLUBY", ACT_SENATE_MARSHAL_VOTE, 0, false, true, false, 1);

        g.DrawString(L"USTAWY W SENACIE", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        float qy = by + 48.0f;
        int shown = 0;
        for (int idx = 0; idx < static_cast<int>(parl.bills.size()) && shown < 4; ++idx) {
            const auto& b = parl.bills[static_cast<size_t>(idx)];
            if (b.stage != parl::BillStage::UPPER_HOUSE) continue;
            const bool ready = true;
            auto [sfor, sagainst] = parl.senate_for_bill(b);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 20, 31, 48)), rx + 16, qy, rw - 32, 92.0f, 7.0f);
            Gdiplus::StringFormat sf_sbt;
            sf_sbt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_sbt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(utf8_w(b.title).c_str(), -1, &f_small, Gdiplus::RectF(rx + 26, qy + 6, rw - 52, 18.0f), &sf_sbt, &c_white);
            char fl[160];
            std::snprintf(fl, sizeof(fl), "Prognoza Senatu: %d ZA / %d PRZECIW | %s",
                          sfor, sagainst, ready ? "GOTOWE DO GLOSOWANIA" : "OCZEKUJE");
            g.DrawString(utf8_w(fl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, qy + 26), ready ? &c_green : &c_gold);
            const float bw4 = (rw - 76.0f) / 4.0f;
            draw_btn(g, rx + 26, qy + 52, bw4, 30, L"POPRAWKA", ACT_SENATE_AMEND, idx, false, pc_in_game >= 1.0f);
            draw_btn(g, rx + 34 + bw4, qy + 52, bw4, 30, L"G\u0141OSUJ", ACT_SENATE_VOTE, idx, true, ready, false, 0);
            draw_btn(g, rx + 42 + 2.0f * bw4, qy + 52, bw4, 30, L"ODRZU\u0106", ACT_SENATE_VOTE, idx, false, ready, false, 1);
            draw_btn(g, rx + 50 + 3.0f * bw4, qy + 52, bw4, 30, L"KOMISJA WSP.", ACT_SENATE_JOINT_COMM, idx, false, ready);
            qy += 100.0f;
            ++shown;
        }
        if (shown == 0)
            g.DrawString(L"Brak ustaw przekazanych przez Sejm do Senatu.", -1, &f_small, Gdiplus::PointF(rx + 20, qy), &c_muted);
    }
};

} // namespace d4gse::ui
