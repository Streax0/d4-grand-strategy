#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <gl/GL.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "d4gse_parliament.hpp"
#include "d4gse_regime_tree.hpp" // P2 DRZEWKO USTROJOW: dane JSON + render/hit-test
#include "d4gse_defence.hpp" // MIL-KON A1: gotowosc obronna (sekcja OBRONNOSC, GOSPOD.)
#include "d4gse_world.hpp" // W5 map + world regions
#include "d4gse_focus.hpp" // focus tree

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
    ACT_MAP_VIEW_MODE = 147,
    ACT_MAP_COLOR_MODE = 148,
    ACT_MAP_CANVAS_CLICK = 149,
    ACT_MAP_PROJECT = 150,
    ACT_MAP_AUTONOMY = 151,
    ACT_MAP_SELECT_LIST = 152,
    ACT_CONST_OPP_PACT = 153,
    ACT_CONST_PRES_COMP = 154,
    ACT_MAP_REGION_PAGE = 155,
    ACT_MAP_ZOOM = 156,
    ACT_DIPLOMACY_ACTION = 157,
    ACT_GOV_BILL_FILTER = 158,
    ACT_COUNTER_DEMAND = 159,
    ACT_MAP_SEARCH_FOCUS = 160,
    ACT_MAP_SEARCH_CLEAR = 161,
    ACT_CAB_RESHUFFLE = 162,
    ACT_PRES_VIEW = 163,
    ACT_PRES_AGENDA = 164,
    ACT_PRES_INFORMAL = 165,
    ACT_GOV_MINISTRY = 166,
    ACT_GOV_PLAN = 167,
    ACT_COURT_VIEW = 168,
    ACT_COURT_REFORM = 169,
    ACT_COURT_ENFORCE = 170,
    ACT_ECON_VIEW = 171,
    ACT_ECON_REVENUE = 172,
    ACT_ECON_POLICY = 173,
    ACT_GOV_SELECT = 174,
    ACT_SELECT_PLEDGE = 176,
    ACT_SELECT_DIPLO_COUNTRY = 178,
    ACT_DIPLO_VIEW = 179,
    ACT_DIPLO_TAB_ACTION = 180,
    ACT_DIPLO_PAGE = 181,
    ACT_SELECT_DIPLO_ORG = 182,
    // WYB-1/WYB-2/KOA-1 (sekcja 12 designu elections).
    ACT_ELECTION_NIGHT_CLOSE = 183,   // WYB-2: zamknij ekran nocy wyborczej
    ACT_ELECTION_NIGHT_NEGOTIATE = 184, // WYB-2: przejdz do negocjacji formacyjnych
    ACT_FORM_NEGOTIATE = 185,         // KOA-1: wejdz w rundy negocjacji z wybrana oferta
    ACT_FORM_TOGGLE_POINT = 186,      // KOA-1: przelacz punkt programowy w ofercie
    ACT_FORM_SEND_OFFER = 187,        // KOA-1: wyslij oferte rundy programowej
    ACT_FORM_COUNTER_ACCEPT = 188,    // KOA-1: przyjmij kontraoferte
    ACT_FORM_COUNTER_REJECT = 189,    // KOA-1: odrzuc kontraoferte
    ACT_FORM_SLOT = 190,              // KOA-1: przelacz slot gabinetu dla partnera
    ACT_FORM_CONFIRM_SLOTS = 191,     // KOA-1: zatwierdz obsadzenia
    ACT_FORM_OUTCOME_ABORT = 192,     // KOA-1: porzuc negocjacje (wroc do opcji)
    // GLOS-1/GLOS-2/GLOS-3 (sekcja 12 designu elections).
    ACT_FLOOR_AMEND = 193,            // GLOS-1: poprawka poselska na sali (1 PC, limit rund)
    ACT_LOBBY_ACCEPT = 194,           // GLOS-2: przyjmij lobbing
    ACT_LOBBY_DECLINE = 195,          // GLOS-2: odrzuc oferte lobbingu
    ACT_LOBBY_COUNTER = 196,          // GLOS-2: kontrlobbing
    // Fala 2 (WYB-3/WYB-4/KOA-2/KOA-3).
    ACT_DEBATE_OPEN = 197,            // WYB-4: otworz modal debaty wyborczej
    ACT_DEBATE_STRATEGY = 198,        // WYB-4: wybierz strategie (0..2)
    ACT_DEBATE_CONFIRM = 199,         // WYB-4: rozpocznij debate (-2 PC)
    ACT_DEBATE_CLOSE = 200,           // WYB-4: zamknij modal
    ACT_REALLOC_MINISTRY = 201,       // KOA-2: przekaz teke partnerowi (index = slot)
    ACT_REALLOC_SEL = 202,            // KOA-2: cykl slotu gabinetu (sub_index = +/-1)
    ACT_NEGOT_MODE = 206,             // KOA-0: tryb stolu negocjacji (0=FORMACJA, 1=RENEGOCJACJE)
    ACT_NEGOT_SEL = 207,              // KOA-0: wybor partii w pustym stanie stolu (rozwija akcje)
    ACT_PRES_CANDIDATE = 212,         // PREZ-1: modal WYZNACZ KANDYDATA (index=-1 zamknij, >=0 wybor wiersza, -2 otworz)
    ACT_PRES_CANDIDATE_CONFIRM = 213, // PREZ-1: potwierdz kandydata (index = mp.index)
    ACT_PRES_RALLY = 214,             // PREZ-1: wiec prezydencki (-2 PC, cooldown wspolny 2)
    ACT_PROG_PROPOSE = 215,           // PROG fala B2: zglos program narodowy (index = def_idx w programs.json)
    ACT_WAR_DECLARE = 230,            // WOJ-1 KON: ustawa wypowiadajaca wojne (sub_index = kraj z inspektora)
    ACT_WAR_PEACE = 231,              // WOJ-1 KON: oferta bialego pokoju (sub_index = kraj z inspektora)
    ACT_MAP_INSP_MODE = 203,          // MAP-DIP: tryb inspektora (0 RELACJE / 1 TRAKTATY / 2 ORGANIZACJE / 3 WPLYW)
    ACT_MAP_ORG_SELECT = 204,         // MAP-DIP: wybor organizacji w inspektorze mapy
    ACT_MAP_DIPLO_PIN = 205,          // MAP-DIP: pinezka diplo_log -> wybierz kraj + tryb RELACJE
    ACT_MAP_GS_LENS = 208,            // MAP-GS: 2. rzad soczewek (0 WPLYW; 1 KONTROLA TER. fala B; 2-3 disabled fali B/D)
    ACT_MAP_WAR_TOGGLE = 225,         // WOJ-1 KON UI: przelacznik warstwy frontow wojen (kappi 225-229)
    ACT_WAR_JUSTIFY_OPEN = 232,       // W1: modal UZASADNIJ CEL WOJNY (sub_index=map_country_idx; -1 zamyka)
    ACT_WAR_JUSTIFY_START = 233,      // W1: start justyfikacji w modalu (sub_index=map_country_idx)
    ACT_WAR_JUSTIFY_CANCEL = 234,     // W1: anuluj trwajaca justyfikacje
    ACT_WAR_DIARY_OPEN = 235,         // W1: dziennik wojny (index=-2 otwiera, -1 zamyka)
    ACT_GUARANTEE = 236,              // W1: gwarancja niepodleglosci (sub_index=map_country_idx)
    ACT_DIPLO_ACTIONS_TOGGLE = 237,   // W1: rozwijanie bloku AKCJE DYPLOMATYCZNE (inspektor RELACJE)
    // P2: Inicjatywy obywatelskie (vappi)
    ACT_CIVIC_INITIATIVES_OPEN = 238, // P2: otworz modal INICJATYWY OBYWATELSKIE
    ACT_CIVIC_INITIATIVES_CLOSE = 239, // P2: zamknij modal
    ACT_CIVIC_INITIATIVES_SUPPORT = 240, // P2: WESPRZYJ/ZWALCZ (index=inicjatywa, sub_index=0/1)
    // W3a (2026-12-07): mapa pelnoekranowa - kody 241-246
    ACT_MAP_FULLSCREEN = 241,         // W3a: wejscie/wyjscie z mapy pelnoekranowej
    ACT_MAP_FS_FILTER = 242,          // W3a: filtr listy krajow (0-3)
    ACT_MAP_FS_COUNTRY = 243,         // W3a: wybor kraju z listy (index = map_countries)
    ACT_MAP_FS_PAGE = 244,            // W3a: pager listy krajow (+/-1)
    ACT_MAP_FS_TOGGLE = 245,          // W3a: przelacznik panelu (0 lista, 1 inspektor)
    ACT_MAP_FS_REGION_LAYER = 246,    // W3a: warstwa granic regionow (LOD, zoom >= 2)
    ACT_FOCUS_SELECT = 209,           // FOCUS-KON: wybor wezla programu (index=-1 zamyka modal)
    ACT_FOCUS_START = 210,            // FOCUS-KON: rozpoczecie programu (koszt z danych)
    ACT_FOCUS_PAGE = 211,             // FOCUS-KON: pager poziomow drzewa (+/-1)
    // E3: partie 4+ - pager ofert koalicyjnych
    ACT_RESCUE_PAGE_PREV = 247,        // E3: poprzednia strona ofert koalicyjnych
    ACT_RESCUE_PAGE_NEXT = 248,        // E3: nastepna strona ofert koalicyjnych
    ACT_COALITION_PARTY_PAGE_PREV = 249, // E3: poprzednia strona listy partii KOALICJA
    ACT_COALITION_PARTY_PAGE_NEXT = 250, // E3: nastepna strona listy partii KOALICJA
    ACT_DISCIPLINE_PARTY_PAGE_PREV = 251, // E3: poprzednia strona listy partii DYSCYPLINA
    ACT_DISCIPLINE_PARTY_PAGE_NEXT = 252, // E3: nastepna strona listy partii DYSCYPLINA
    ACT_NEGOT_TABLE_PAGE_PREV = 253,    // E3: poprzednia strona listy negocjacji
    ACT_NEGOT_TABLE_PAGE_NEXT = 254,    // E3: nastepna strona listy negocjacji
    // SP-3: debata plenarna. Uwaga: tylko kod 255 jest wolny (int8, test <=255) —
    // podakcje w sub_index: 0=otworz, 1=wybierz strategie (index), 2=potwierdz, 3=zamknij.
    ACT_DEBATE_PLENARY = 255,
    ACT_REFERENDUM_START = 216,   // P5: start referendum dla wybranej ustawy
    ACT_REFERENDUM_BOOST = 217,   // P5: wspomoz kampanie referendum
};

struct UiCallbacks {
    std::function<void(int bill_idx)> on_vote_bill;
    std::function<void(int bill_idx, int kind)> on_amend_bill;
    std::function<void(int bill_idx, int kind)> on_floor_amend;   // GLOS-1
    std::function<void(int bill_idx)> on_lobby_accept;            // GLOS-2
    std::function<void(int bill_idx)> on_lobby_decline;           // GLOS-2
    std::function<void(int bill_idx)> on_lobby_counter;           // GLOS-2
    std::function<void(int strategy)> on_debate_run;              // WYB-4
    std::function<void(int slot_idx)> on_realloc_ministry;        // KOA-2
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
    std::function<void()> on_counter_demand;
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
    std::function<void(int node_idx)> on_focus_start;   // FOCUS-KON: rozpoczecie programu strategicznego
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
    std::function<void(int choice)> on_dismiss_event;
    std::function<void(int act_id)> on_president_action;
    std::function<void()> on_presidential_election;
    std::function<void(int slot_idx)> on_remove_minister;
    std::function<void(int slot_idx)> on_reshuffle_minister;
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
    std::function<void(const std::string& country_id, int action)> on_diplomacy_action;
    std::function<void()> on_fx_intervention;
    std::function<void(int proj_idx, int variant)> on_project_phase2;
    std::function<void(int bill_idx, int dir)> on_gov_press_pres;
    std::function<void(int kind)> on_gov_extra;
    std::function<void(int kind, int bill_idx)> on_pres_extra;
    std::function<void()> on_pres_rally;                       // PREZ-1: wiec prezydencki
    std::function<void(int def_idx)> on_prog_propose;          // PROG fala B2: zglos program narodowy
    std::function<void(int map_country_idx)> on_war_declare;   // WOJ-1 KON: ustawa wypowiedzenia wojny
    std::function<void(int map_country_idx)> on_war_peace;     // WOJ-1 KON: bialy pokoj
    std::function<void(int map_country_idx)> on_war_justify;        // W1 kappi: start justyfikacji
    std::function<void()> on_war_justify_cancel;                    // W1 kappi: anuluj justyfikacje
    std::function<void(int map_country_idx)> on_guarantee;          // W1 kappi: gwarancja niepodleglosci
    std::function<void(int mp_index)> on_pres_candidate_set;   // PREZ-1: wyznacz kandydata gracza
    std::function<void()> on_pres_night_close;                 // PREZ-1: zamknij noc wynikow prezydenckich
    std::function<void()> on_impeach_pres;
    std::function<void()> on_send_pres_ts;
    std::function<void()> on_impeach_pm;
    std::function<void(int mode)> on_resolve_protest;
    std::function<void(int party_idx)> on_satellite_party;
    std::function<void(int inst_idx, int op)> on_manage_inst;
    std::function<void(int reg_idx, int op)> on_manage_region;
    std::function<void()> on_stab_pact;
    std::function<void()> on_convene_rbn;
    std::function<void(int region_idx, int proj_type)> on_region_project;
    std::function<void(int region_idx, bool grant_autonomy)> on_region_autonomy;
    std::function<void()> on_const_opp_pact;
    std::function<void()> on_const_pres_comp;
    std::function<void()> on_head_pardon;
    std::function<void(int party_idx, int slot_idx)> on_swap_demand;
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
    std::function<void(int dir)> on_pres_agenda;
    std::function<void(int kind)> on_pres_informal;
    std::function<void(int slot, int kind)> on_gov_ministry;
    std::function<void(int kind)> on_gov_plan;
    std::function<void(int kind)> on_court_reform;
    std::function<void()> on_court_enforce;
    std::function<void(int idx, int dir)> on_econ_revenue;
    std::function<void(int kind)> on_econ_policy;
    // KOA-1: negocjacje formacyjne.
    std::function<void(int offer_idx)> on_form_negotiate;
    std::function<void(int point_idx)> on_form_toggle_point;
    std::function<void()> on_form_send_offer;
    std::function<void()> on_form_counter_accept;
    std::function<void()> on_form_counter_reject;
    std::function<void(int slot_idx)> on_form_slot;
    std::function<void()> on_form_confirm_slots;
    std::function<void()> on_form_abort;
    std::function<void(int initiative_idx)> on_civic_support;   // P2: WESPRZYJ (-4 PC)
    std::function<void(int initiative_idx)> on_civic_defeat;    // P2: ZWALCZ (-6 PC)
    std::function<void(int strategy)> on_debate_plenary_run;    // SP-3: uruchom strategie debaty plenarnej
    std::function<void()> on_debate_plenary_close;              // SP-3: zamknij modal debaty plenarnej
    std::function<void(int bill_idx)> on_referendum_start;      // P5: start referendum dla ustawy
    std::function<void(int bill_idx)> on_referendum_boost;      // P5: boost kampanii referendum
};

class NativeSejmUI {
public:
    static constexpr int PANEL_W = 1280;
    static constexpr int PANEL_H = 760;
    // UI-C1: obszar roboczy modali — pod paskiem KPI (124), nad lewa lista zakladek
    // (x < 164) i nad dolnymi rzedami (pasek protestu 682, pasek statusu 716).
    static constexpr float MODAL_X0 = 164.0f;
    static constexpr float MODAL_X1 = PANEL_W - 20.0f;
    static constexpr float MODAL_Y0 = 132.0f;
    static constexpr float MODAL_Y1 = 674.0f;

    // UI-C1: modale nie moga nachodzic na lewa liste zakladek ani na dolne rzedy.
    static_assert(MODAL_X0 >= 164.0f, "UI-C1: modal nachodzi na lewa liste zakladek");
    static_assert(MODAL_X1 <= PANEL_W - 20.0f, "UI-C1: modal wychodzi za prawa krawedz panelu");
    static_assert(MODAL_Y1 <= 682.0f, "UI-C1: modal nachodzi na pasek protestu/statusu");

    // UI-C1/1955-HIGH: obcina want_w/want_h do obszaru roboczego NA MIEJSCU —
    // wczesniej konstytucja 1140x556 wychodzila prawa krawedzia poza panel
    // (1304 > 1280), a 4 modale siegaly pasa dolnego (dol 688-702 > 682).
    static void modal_rect(float& w, float& h, float& mx, float& my) {
        w = std::min(w, MODAL_X1 - MODAL_X0);
        h = std::min(h, MODAL_Y1 - MODAL_Y0);
        mx = MODAL_X0 + (MODAL_X1 - MODAL_X0 - w) * 0.5f;
        my = MODAL_Y0 + (MODAL_Y1 - MODAL_Y0 - h) * 0.5f;
    }

    // UI-C1: przyciemnienie tla + blokada klikniec pod modalem (Z-order).
    void modal_scrim(Gdiplus::Graphics& g) {
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(170, 4, 8, 18)),
                        0.0f, 0.0f, static_cast<float>(PANEL_W), static_cast<float>(PANEL_H), 0.0f);
        add_hitbox(0.0f, 0.0f, static_cast<float>(PANEL_W), static_cast<float>(PANEL_H), ACT_NONE);
    }

    bool panel_open = false;
    bool ui_dirty = true;
    bool tile_dirty = true;
    int active_tab = 0; // 0:Ustawy, 1:Koalicja, 2:Dyscyplina, 3:Poslowie, 4:Wotum, 5:Historia
    int government_view = 0; // 0: cabinet, 1: confidence, 2: programme, 3: ministries, 4: plan
    int president_view = 0;  // 0: overview, 1: powers, 2: actions, 3: agenda and relations
    int court_view = 0;      // 0: dashboard, 1: reformy i egzekucja
    int economy_view = 0;    // 0: indicators, 1: budget, 2: policy, 3: projects
    int gov_ministry_sel = 0;
    int selected_cabinet_slot = 0;
    int selected_bill = 0;
    bool debate_modal_open = false;   // WYB-4
    int debate_selected_strategy = -1;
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
    // KOA-2: wybrany slot gabinetu w sekcji realokacji ministerstw.
    int realloc_slot_idx = 0;
    // Zakladki read-only S3: zaznaczenie wiersza (obietnica).
    int selected_pledge = 0;
    // DYPLOMACJA: zaznaczony kraj (indeks active_country_list) i widok wewnetrzny.
    int selected_diplo_country = 0;
    int selected_diplo_org = 0;
    int diplo_view = 0; // 0:RELACJE, 1:AKCJE, 2:ORGANIZACJE
    int diplo_page = 0; // stronicowanie listy krajow (9 wierszy na strone)
    int hovered_mp = -1;
    int concession_idx = 0;
    int mp_filter = 0; // 0:Wszyscy, 1:Buntownicy, 2:Ministrowie
    int mp_page = 0;
    int repeal_sel_idx = 0;
    int regime_cat = 0; // 0..5 kategorie reform, 6 = 7.PROGR. (FOCUS-KON)
    int regime_page = 0;
    bool regime_tree_view = true;
    int selected_tree_node = 0;
    int regime_graph_sel = -1; // DRZEWKO P2: indeks wezla w regime_transitions.json (-1 = brak)
    int focus_level = 0;          // FOCUS-KON: lewe okno poziomow drzewa (4 kolumny)
    int selected_focus_node = -1; // FOCUS-KON: indeks wezla w parl.focus.nodes
    bool focus_modal_open = false;
    bool civic_initiatives_modal_open = false; // P2: modal INICJATYWY OBYWATELSKIE
    int civic_initiatives_sel = -1; // P2: wybrana inicjatywa w modalu
    bool debate_plenary_modal_open = false; // SP-3: modal debaty plenarnej
    int debate_plenary_sel = -1;            // SP-3: wybrana strategia (0..2)
    int bill_page = 0;
    int econ_page = 0;
    int const_page = 0;
    int leg_chamber_view = 0; // 0=SEJM, 1=SENAT
    int selected_institution = 0;
    int selected_region = 0;
    int selected_map_region = 0;
    int map_region_page = 0;
    int selected_map_country = 0;
    bool map_world_mode = false;
    int map_color_mode = 0; // 0=Kontrola, 1=Produkcja, 2=Infra, 3=Niepokoje, 4=Lojalnosc, 5=Populacja
    std::string map_region_search;
    bool map_search_focused = false;
    std::array<bool, 256> map_search_key_was_down{};
    float map_zoom = 1.0f;
    float map_pan_x = 0.0f;
    float map_pan_y = 0.0f;
    float map_current_aspect = 2.0f;
    float cursor_panel_x = -1.0f;
    float cursor_panel_y = -1.0f;
    float map_drag_x = 0.0f;
    float map_drag_y = 0.0f;
    bool map_dragging = false;
    std::string map_inspect_country;
    // MAP-DIP: tryb inspektora panstwa (0 RELACJE, 1 TRAKTATY, 2 ORGANIZACJE,
    // 3 WPLYW — MAP-GS fala A) i wybrana organizacja w trybie ORGANIZACJE.
    int map_insp_mode = 0;
    int map_insp_org = 0;
    // MAP-GS fala A: aktywna soczewka 2. rzedu (-1 brak, 0 WPLYW; 1-3 fala B/D).
    int map_gs_lens = -1;
    // WOJ-1 KON UI: warstwa frontow wojen na mapie swiata (ACT 225).
    bool map_war_layer = true;
    // MAP-2 KON: pomiar kosztu petli poligonow (Gate M1 opti, budzet <0,1 ms).
    double map_render_us_last = 0.0;
    // W3a (2026-12-07): mapa pelnoekranowa - stan wylacznie prezentacyjny,
    // nie trafia do save'a (zero nowych linii zapisu).
    int map_fullscreen_active = 0;
    int map_fs_filter = 0;          // 0 WSZYSTKIE, 1 SOJUSZNICY, 2 WROGOWIE, 3 WPLYW
    int map_fs_page = 0;
    int map_fs_list_open = 1;
    int map_fs_inspector_open = 1;
    int map_fs_region_layer = 0;    // warstwa granic regionow (LOD) wl/wyl
    int map_fs_last_was_cached = 0; // 1 = klatka z bufora (diagnostyka opti)
    double map_fs_render_us_last = 0.0;
    // Bufor warstwy mapy fullscreen: przebudowa tylko przy zmianie kamery/trybu.
    std::unique_ptr<Gdiplus::Bitmap> map_fs_layer_cache;
    int map_fs_cache_dw = 0, map_fs_cache_dh = 0;
    float map_fs_cache_zoom = -1.0f, map_fs_cache_px = 0.0f, map_fs_cache_py = 0.0f;
    int map_fs_cache_mode = -1, map_fs_cache_color = -1, map_fs_cache_gs = -2;
    int map_fs_cache_war = -1, map_fs_cache_selc = -1, map_fs_cache_selr = -1;
    int map_fs_cache_regions = -1;
    int map_fs_cache_turn = -1;     // fix opti W3a: bufor invaliduje sie przy zmianie tury
    std::string map_fs_cache_country;
    std::vector<Gdiplus::PointF> map_fs_pts_scratch; // scratch LOD (bez alokacji w petli)
    float map_canvas_x = 180.0f;
    float map_canvas_y = 216.0f;
    float map_canvas_w = 540.0f;
    float map_canvas_h = 336.0f;
    struct MapViewRect {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };
    int court_filter = 0; // 0=Wszystkie, 1=TK, 2=SN, 3=TS
    int selected_court_case = 0;
    int court_policy_idx = 0;
    int pres_policy_idx = 0;
    int government_bill_filter = 0;
    uint32_t election_calc_mask = 1u;
    int rescue_offers_page = 0; // E3: strona ofert koalicyjnych (0=pierwsza)
    int coalition_party_page = 0; // E3: strona listy partii w KOALICJA (0=pierwsza)
    int discipline_party_page = 0; // E3: strona listy partii w DYSCYPLINA (0=pierwsza)
    int negotiation_table_page = 0; // E3: strona listy negocjacji (0=pierwsza)
    int ui_density = 1; // 0=Podsumowanie, 1=Decyzje, 2=Historia
    bool const_modal_open = false;
    bool constitution_show_paper = true;      // P3: papier konstytucji po prawej
    bool constitution_show_reactions = true;  // P3: panel reakcji zagranicznych
    bool regime_node_modal_open = false;
    bool negotiation_modal_open = false;
    // KOA-0: tryb stolu negocjacji (0=FORMACJA, 1=RENEGOCJACJE) + wybor partii w pustym stanie.
    int negotiation_mode = 0;
    int pres_cand_modal_open = 0; // PREZ-1: modal WYZNACZ KANDYDATA
    int pres_cand_sel = -1;       // PREZ-1: wybrany wiersz posla w modalu
    int war_justify_modal_open = 0;   // W1 kappi: modal UZASADNIJ CEL WOJNY
    int war_justify_target_idx = -1;  // W1 kappi: wybrany kraj (map_countries idx)
    int war_diary_modal_open = 0;     // W1 kappi: modal DZIENNIK WOJNY
    int diplo_actions_open = 0;       // W1 kappi: blok AKCJE DYPLOMATYCZNE rozwiniety
    int negoc_table_sel = -1;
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
        sf_right_.reset();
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
        sf_center_->SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_center_->SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        sf_right_ = std::make_unique<Gdiplus::StringFormat>();
        sf_right_->SetAlignment(Gdiplus::StringAlignmentFar);
        sf_right_->SetLineAlignment(Gdiplus::StringAlignmentCenter);
        sf_right_->SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_right_->SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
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

    // Uczciwy werdykt wyborczy moda, rysowany nad banerem gry na ekranie wynikow.
    void set_election_verdict(std::wstring text, int kind) {
        verdict_text_ = std::move(text);
        verdict_kind_ = kind;
        verdict_dirty_ = true;
    }
    void clear_election_verdict() {
        if (!verdict_text_.empty()) { verdict_text_.clear(); verdict_dirty_ = true; }
    }

    void draw_main_panel(parl::ParliamentEngine& parl, float pc_in_game, int vp_w, int vp_h) {
        if (!panel_open || !gdip_started_ || !wglGetCurrentContext()) return;
        poll_map_search_input();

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

    MapViewRect map_view_rect() const {
        const float canvas_aspect = map_canvas_w / std::max(1.0f, map_canvas_h);
        const float aspect = std::clamp(map_current_aspect, 0.1f, 10.0f);
        const float base_w = aspect < canvas_aspect ? map_canvas_h * aspect : map_canvas_w;
        const float base_h = base_w / aspect;
        const float view_w = base_w * map_zoom;
        const float view_h = base_h * map_zoom;
        const float center_x = map_canvas_x + map_canvas_w * 0.5f + map_pan_x;
        const float center_y = map_canvas_y + map_canvas_h * 0.5f + map_pan_y;
        return {center_x - view_w * 0.5f, center_y - view_h * 0.5f, view_w, view_h};
    }

    std::vector<int> filtered_map_region_indices(const d4gse::world::WorldEngine& world,
                                                 const std::string& country_id) const {
        auto indices = world.country_region_indices(country_id);
        if (map_region_search.empty()) return indices;
        auto lower_ascii = [](std::string value) {
            std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
                return static_cast<char>(std::tolower(ch));
            });
            return value;
        };
        const std::string query = lower_ascii(map_region_search);
        indices.erase(std::remove_if(indices.begin(), indices.end(), [&](int index) {
            if (index < 0 || index >= static_cast<int>(world.regions.size())) return true;
            const auto& region = world.regions[static_cast<size_t>(index)];
            return lower_ascii(region.name_pl).find(query) == std::string::npos &&
                   lower_ascii(region.id).find(query) == std::string::npos;
        }), indices.end());
        return indices;
    }

    void poll_map_search_input() {
        if (active_tab != 11 || map_world_mode) map_search_focused = false;
        if (!map_search_focused) {
            map_search_key_was_down.fill(false);
            return;
        }
        bool changed = false;
        for (int key = 'A'; key <= 'Z'; ++key) {
            const bool down = (GetAsyncKeyState(key) & 0x8000) != 0;
            if (down && !map_search_key_was_down[static_cast<size_t>(key)] &&
                map_region_search.size() < 32) {
                map_region_search.push_back(static_cast<char>(std::tolower(key)));
                changed = true;
            }
            map_search_key_was_down[static_cast<size_t>(key)] = down;
        }
        const bool backspace_down = (GetAsyncKeyState(VK_BACK) & 0x8000) != 0;
        if (backspace_down && !map_search_key_was_down[VK_BACK] && !map_region_search.empty()) {
            map_region_search.pop_back();
            changed = true;
        }
        map_search_key_was_down[VK_BACK] = backspace_down;
        const bool enter_down = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
        if (enter_down && !map_search_key_was_down[VK_RETURN]) map_search_focused = false;
        map_search_key_was_down[VK_RETURN] = enter_down;
        const bool escape_down = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
        if (escape_down && !map_search_key_was_down[VK_ESCAPE]) map_search_focused = false;
        map_search_key_was_down[VK_ESCAPE] = escape_down;
        if (changed) {
            map_region_page = 0;
            mark_dirty();
        }
    }

    void clamp_map_pan() {
        const auto view = map_view_rect();
        const float max_x = std::max(0.0f, (view.w - map_canvas_w) * 0.5f);
        const float max_y = std::max(0.0f, (view.h - map_canvas_h) * 0.5f);
        map_pan_x = std::clamp(map_pan_x, -max_x, max_x);
        map_pan_y = std::clamp(map_pan_y, -max_y, max_y);
        if (map_zoom <= 1.001f) map_pan_x = map_pan_y = 0.0f;
    }

    void zoom_map(float factor, float anchor_x, float anchor_y) {
        const auto old_view = map_view_rect();
        const float anchor_u = std::clamp((anchor_x - old_view.x) / std::max(1.0f, old_view.w), 0.0f, 1.0f);
        const float anchor_v = std::clamp((anchor_y - old_view.y) / std::max(1.0f, old_view.h), 0.0f, 1.0f);
        map_zoom = std::clamp(map_zoom * factor, 1.0f, 4.0f);
        const auto new_view = map_view_rect();
        map_pan_x = anchor_x - anchor_u * new_view.w - (map_canvas_x + (map_canvas_w - new_view.w) * 0.5f);
        map_pan_y = anchor_y - anchor_v * new_view.h - (map_canvas_y + (map_canvas_h - new_view.h) * 0.5f);
        clamp_map_pan();
        ui_dirty = true;
    }

    void reset_map_camera() {
        map_zoom = 1.0f;
        map_pan_x = 0.0f;
        map_pan_y = 0.0f;
        map_dragging = false;
        ui_dirty = true;
    }

    void center_map_on_region(const d4gse::world::WorldEngine& world, int region_index,
                              const std::string& country_id) {
        if (region_index < 0 || region_index >= static_cast<int>(world.regions.size())) return;
        const auto& region = world.regions[static_cast<size_t>(region_index)];
        if (region.poly.empty()) return;

        const auto country_it = std::find_if(world.countries.begin(), world.countries.end(),
            [&](const auto& country) {
                return country.id == d4gse::world::WorldEngine::canonical_country_id(country_id);
            });
        map_current_aspect = country_it == world.countries.end() ? 1.35f : country_it->local_aspect;
        map_zoom = std::max(map_zoom, 2.0f);
        const auto view = map_view_rect();

        float min_x = region.poly.front().first, max_x = min_x;
        float min_y = region.poly.front().second, max_y = min_y;
        for (const auto& point : region.poly) {
            min_x = std::min(min_x, point.first);
            max_x = std::max(max_x, point.first);
            min_y = std::min(min_y, point.second);
            max_y = std::max(max_y, point.second);
        }
        map_pan_x = (0.5f - (min_x + max_x) * 0.5f) * view.w;
        map_pan_y = (0.5f - (min_y + max_y) * 0.5f) * view.h;
        clamp_map_pan();
        ui_dirty = true;
    }

    void handle_mouse_release() {
        map_dragging = false;
    }

    void handle_mouse_move(int vx, int vy, bool left_button_down = false) {
        if (!panel_open) return;
        float lx = (vx - panel_vx) * (PANEL_W / std::max(1.0f, panel_vw));
        float ly = (vy - panel_vy) * (PANEL_H / std::max(1.0f, panel_vh));
        cursor_panel_x = lx;
        cursor_panel_y = ly;
        if (!left_button_down) {
            map_dragging = false;
        } else if (map_dragging) {
            map_pan_x += lx - map_drag_x;
            map_pan_y += ly - map_drag_y;
            map_drag_x = lx;
            map_drag_y = ly;
            clamp_map_pan();
            ui_dirty = true;
        }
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
        if (active_tab == 11 && cursor_panel_x >= map_canvas_x && cursor_panel_x <= map_canvas_x + map_canvas_w &&
            cursor_panel_y >= map_canvas_y && cursor_panel_y <= map_canvas_y + map_canvas_h) {
            if (delta != 0) {
                int steps = delta / 120;
                if (steps == 0) steps = delta > 0 ? 1 : -1;
                steps = std::clamp(steps, -3, 3);
                zoom_map(std::pow(1.2f, static_cast<float>(steps)), cursor_panel_x, cursor_panel_y);
            }
            return;
        }
        const int step = (delta < 0) ? 1 : -1;
        if (active_tab == 0) {
            const int old_bill_page = bill_page;
            bill_page = std::max(0, bill_page + step);
            if (bill_page != old_bill_page) {
                const int first_row = bill_page * 3;
                selected_bill = std::clamp(first_row, 0, std::max(0, static_cast<int>(bill_rows_.size()) - 1));
            }
        }
        else if (active_tab == 3) mp_page = std::max(0, mp_page + step);
        else if (active_tab == 6) regime_page = std::max(0, regime_page + step);
        else if (active_tab == 7) econ_page = std::max(0, econ_page + step);
        else if (active_tab == 9) selected_court_case = std::max(0, selected_court_case + step);
        else return;
        ui_dirty = true;
    }

    // BUG-4 (2026-12-06): Tryb Opozycji — gracz poza rzadem nie powinien miec
    // akcji wykonawczych/panstwowych (gabinet, weto, budzet, dekrety, sluzby,
    // sadownictwo, dyplomacja, pakty rzadowe). Dozwolone pozostaja narzedzia
    // parlamentarne: glosowanie, stanowiska, wotum nieufnosci, impeachment,
    // kampania, debata, lobbing. Zwraca true = klik zablokowany.
    static bool opposition_blocked_action(int action) {
        switch (action) {
            case ACT_TOGGLE_COALITION: case ACT_BLOCK_OPP_BILL: case ACT_REGIME_REFORM:
            case ACT_REGIME_DECREE: case ACT_RESOLVE_CRISIS: case ACT_BAN_PARTY:
            case ACT_RESOLVE_DEMAND: case ACT_DISSOLVE_PARL: case ACT_APPOINT_PM:
            case ACT_TOGGLE_EMERGENCY: case ACT_EXEC_VETO: case ACT_FAST_TRACK:
            case ACT_ASSIGN_MINISTER: case ACT_ELECTORAL_SYS: case ACT_CONST_MODAL:
            case ACT_CONST_EDIT: case ACT_CONST_SUBMIT: case ACT_CONST_REF:
            case ACT_BUDGET_STAGE: case ACT_PROJECT_STAGE: case ACT_SIGN_PACT:
            case ACT_URGENT_BILL: case ACT_BUDGET_CAT_ADJ: case ACT_PRESIDENT_ACT:
            case ACT_PRES_ELECTION: case ACT_CAB_REMOVE: case ACT_CAB_ADD:
            case ACT_CAB_LOYALTY: case ACT_COURT_SEND: case ACT_COURT_APPOINT:
            case ACT_COURT_TRIBUNAL: case ACT_COURT_IGNORE: case ACT_PRES_CAMPAIGN:
            case ACT_HEAD_INITIATIVE: case ACT_HEAD_PARDON: case ACT_SWAP_DEMAND:
            case ACT_GOV_BRIEFING: case ACT_GOV_FAST_PROGRAM: case ACT_COURT_REVIEW_DECREE:
            case ACT_COURT_RULE_NOW: case ACT_COURT_AUDIT: case ACT_CONST_SENATE:
            case ACT_CONST_SIGN: case ACT_REVOKE_PRES_VETO: case ACT_SENATE_VOTE:
            case ACT_SENATE_AMEND: case ACT_SENATE_INITIATIVE: case ACT_BREAK_FILIBUSTER:
            case ACT_ANSWER_INTERP: case ACT_ECON_TARIFF: case ACT_ECON_TRADE_DEAL:
            case ACT_ECON_EMBARGO: case ACT_MANAGE_INST: case ACT_MANAGE_REGION:
            case ACT_APPOINT_MARSHAL: case ACT_CONST_RESET: case ACT_COURT_APPEAL:
            case ACT_COURT_CHALLENGE_POL: case ACT_COURT_CYCLE_POL: case ACT_COURT_TS_TRIAL:
            case ACT_SENATE_JOINT_COMM: case ACT_SENATE_COMM_CYCLE: case ACT_SENATE_MARSHAL_VOTE:
            case ACT_MEDIA_ACTION: case ACT_COAL_COMMIT: case ACT_PRES_CYCLE_POL:
            case ACT_DIPLOMATIC_MISSION: case ACT_FX_INTERVENTION: case ACT_PROJECT_PHASE2:
            case ACT_GOV_PRESS_PRES: case ACT_GOV_EXTRA: case ACT_PRES_EXTRA:
            case ACT_RESOLVE_PROTEST: case ACT_SATELLITE_PARTY: case ACT_STAB_PACT:
            case ACT_CONVENE_RBN: case ACT_MAP_PROJECT: case ACT_MAP_AUTONOMY:
            case ACT_CONST_OPP_PACT: case ACT_CONST_PRES_COMP: case ACT_DIPLOMACY_ACTION:
            case ACT_COUNTER_DEMAND: case ACT_CAB_RESHUFFLE: case ACT_PRES_AGENDA:
            case ACT_PRES_INFORMAL: case ACT_GOV_MINISTRY: case ACT_GOV_PLAN:
            case ACT_COURT_REFORM: case ACT_COURT_ENFORCE: case ACT_ECON_REVENUE:
            case ACT_ECON_POLICY: case ACT_REALLOC_MINISTRY: case ACT_FOCUS_START:
            case ACT_PROG_PROPOSE: case ACT_PRES_CANDIDATE: case ACT_PRES_CANDIDATE_CONFIRM:
            case ACT_PRES_RALLY:
                return true;
            default:
                return false;
        }
    }

    bool handle_click(int vx, int vy, parl::ParliamentEngine& parl, UiCallbacks& cb) {
        if (!panel_open) return false;
        float lx = (vx - panel_vx) * (PANEL_W / std::max(1.0f, panel_vw));
        float ly = (vy - panel_vy) * (PANEL_H / std::max(1.0f, panel_vh));
        if (lx < 0 || ly < 0 || lx > PANEL_W || ly > PANEL_H) {
            // UI-C1: modal jest modalny — klik poza panelem nie zamyka okna pod nim.
            if (parl.rescue_state == parl::RescueState::NEGOTIATING || parl.regime.pending_crisis_modal ||
                parl.regime.pending_interinstitutional_crisis_modal || parl.pending_judicial_block.active ||
                parl.pending_exec_veto.active || parl.pending_event_modal.active || parl.presidential_night_active ||
                debate_modal_open || const_modal_open || regime_node_modal_open || negotiation_modal_open ||
                focus_modal_open || pres_cand_modal_open || war_justify_modal_open || war_diary_modal_open ||
                debate_plenary_modal_open)
                return true;
            panel_open = false;
            map_dragging = false;
            mark_dirty();
            return true;
        }
        for (int i = static_cast<int>(hitboxes_.size()) - 1; i >= 0; --i) {
            const auto& h = hitboxes_[i];
            if (!h.contains(lx, ly)) continue;
            if (parl.gov_status == parl::GovernmentStatus::OPPOSITION_MODE &&
                opposition_blocked_action(h.action)) {
                parl.status_banner = "Tryb Opozycji: ta akcja jest dostepna tylko dla rzadu.";
                mark_dirty();
                return true;
            }
            switch (h.action) {
                case ACT_CLOSE:
                    if (parl.rescue_state == parl::RescueState::NEGOTIATING) {
                        if (cb.on_rescue_surrender) cb.on_rescue_surrender();
                    } else if (!parl.regime.pending_crisis_modal &&
                               !parl.regime.pending_interinstitutional_crisis_modal) {
                        panel_open = false;
                        map_dragging = false;
                    }
                    break;
                case ACT_TAB:
                    active_tab = h.index;
                    hovered_hitbox = -1;
                    map_dragging = false;
                    break;
                case ACT_GOV_SUBVIEW:
                    government_view = std::clamp(h.index, 0, 4);
                    gov_ministry_sel = std::clamp(gov_ministry_sel, 0, 14);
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
                case ACT_SELECT_PLEDGE:
                    selected_pledge = h.index;
                    break;
                case ACT_SELECT_DIPLO_COUNTRY:
                    selected_diplo_country = h.index;
                    break;
                case ACT_SELECT_DIPLO_ORG:
                    selected_diplo_org = h.index;
                    break;
                case ACT_DIPLO_VIEW:
                    diplo_view = h.index;
                    break;
                case ACT_DIPLO_PAGE:
                    diplo_page = std::max(0, diplo_page + (h.index == 0 ? -1 : 1));
                    break;
                case ACT_DIPLO_TAB_ACTION:
                    // index = akcja silnika (0-5, 6/7 kontroferta, 8-10), sub_index = pozycja
                    // w active_country_list(). Przechodzi przez zywy callback do conduct_diplomacy.
                    if (cb.on_diplomacy_action && h.sub_index >= 0 &&
                        h.sub_index < static_cast<int>(parl.world.active_country_list().size()))
                        cb.on_diplomacy_action(
                            parl.world.active_country_list()[static_cast<size_t>(h.sub_index)].id, h.index);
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
                    break;
                case ACT_VOTE_CONF:
                    if (cb.on_vote_confidence) cb.on_vote_confidence(false);
                    color_by_votes = true;
                    break;
                case ACT_REFRESH:
                    if (cb.on_refresh) cb.on_refresh();
                    break;
                case ACT_AMEND_BILL:
                    if (cb.on_amend_bill) cb.on_amend_bill(bill_row_to_index(selected_bill), h.index);
                    break;
                case ACT_FLOOR_AMEND:
                    if (cb.on_floor_amend) cb.on_floor_amend(bill_row_to_index(selected_bill), h.index);
                    break;
                case ACT_LOBBY_ACCEPT:
                    if (cb.on_lobby_accept) cb.on_lobby_accept(bill_row_to_index(selected_bill));
                    break;
                case ACT_LOBBY_DECLINE:
                    if (cb.on_lobby_decline) cb.on_lobby_decline(bill_row_to_index(selected_bill));
                    break;
                case ACT_LOBBY_COUNTER:
                    if (cb.on_lobby_counter) cb.on_lobby_counter(bill_row_to_index(selected_bill));
                    break;
                case ACT_DEBATE_OPEN:
                    debate_modal_open = true;
                    break;
                case ACT_DEBATE_STRATEGY:
                    debate_selected_strategy = h.index;
                    break;
                case ACT_DEBATE_CONFIRM:
                    if (cb.on_debate_run && debate_selected_strategy >= 0)
                        cb.on_debate_run(debate_selected_strategy);
                    debate_modal_open = false;
                    break;
                case ACT_DEBATE_CLOSE:
                    debate_modal_open = false;
                    break;
                case ACT_REALLOC_MINISTRY:
                    if (cb.on_realloc_ministry) cb.on_realloc_ministry(h.index);
                    break;
                case ACT_REALLOC_SEL:
                    realloc_slot_idx = std::max(0, realloc_slot_idx + h.sub_index);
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
                case ACT_FORM_NEGOTIATE:
                    if (cb.on_form_negotiate) cb.on_form_negotiate(h.index);
                    break;
                case ACT_RESCUE_PAGE_PREV:
                    if (rescue_offers_page > 0) --rescue_offers_page;
                    break;
                case ACT_RESCUE_PAGE_NEXT:
                    ++rescue_offers_page;
                    break;
                case ACT_COALITION_PARTY_PAGE_PREV:
                    if (coalition_party_page > 0) --coalition_party_page;
                    break;
                case ACT_COALITION_PARTY_PAGE_NEXT:
                    ++coalition_party_page;
                    break;
                case ACT_DISCIPLINE_PARTY_PAGE_PREV:
                    if (discipline_party_page > 0) --discipline_party_page;
                    break;
                case ACT_DISCIPLINE_PARTY_PAGE_NEXT:
                    ++discipline_party_page;
                    break;
                case ACT_NEGOT_TABLE_PAGE_PREV:
                    if (negotiation_table_page > 0) --negotiation_table_page;
                    break;
                case ACT_NEGOT_TABLE_PAGE_NEXT:
                    ++negotiation_table_page;
                    break;
                case ACT_FORM_TOGGLE_POINT:
                    if (cb.on_form_toggle_point) cb.on_form_toggle_point(h.sub_index);
                    break;
                case ACT_FORM_SEND_OFFER:
                    if (cb.on_form_send_offer) cb.on_form_send_offer();
                    break;
                case ACT_FORM_COUNTER_ACCEPT:
                    if (cb.on_form_counter_accept) cb.on_form_counter_accept();
                    break;
                case ACT_FORM_COUNTER_REJECT:
                    if (cb.on_form_counter_reject) cb.on_form_counter_reject();
                    break;
                case ACT_FORM_SLOT:
                    if (cb.on_form_slot) cb.on_form_slot(h.index);
                    break;
                case ACT_FORM_CONFIRM_SLOTS:
                    if (cb.on_form_confirm_slots) cb.on_form_confirm_slots();
                    break;
                case ACT_FORM_OUTCOME_ABORT:
                    if (cb.on_form_abort) cb.on_form_abort();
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
                    economy_view = economy_view == 1 ? 0 : 1;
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
                    regime_cat = std::clamp(h.index, 0, 6);
                    regime_page = 0;
                    regime_tree_view = (h.index == 6); // 7.PROGR.: domyślnie drzewo
                    focus_modal_open = false;
                    selected_focus_node = -1;
                    break;
                case ACT_REGIME_PAGE:
                    regime_page = std::max(0, regime_page + h.index);
                    break;
                case ACT_REGIME_TREE_TOGGLE:
                    regime_tree_view = !regime_tree_view;
                    break;
                case ACT_REGIME_TREE_NODE:
                    // DRZEWKO P2: wybor wezla (0..14) — szczegoly w dolnym boxie
                    // karty USTROJ; modal SCIEZKA USTROJU zostaje na ACT_REGIME_PATH.
                    regime_graph_sel = std::clamp(h.index, 0, 63);
                    break;
                case ACT_REGIME_NODE_CLOSE:
                    regime_node_modal_open = false;
                    break;
                case ACT_FOCUS_SELECT:
                    if (h.index < 0) {
                        focus_modal_open = false;
                        selected_focus_node = -1;
                    } else {
                        selected_focus_node = h.index;
                        focus_modal_open = true;
                    }
                    break;
                case ACT_FOCUS_START: {
                    const int focus_start_idx = selected_focus_node;
                    focus_modal_open = false;
                    selected_focus_node = -1;
                    if (focus_start_idx >= 0 && cb.on_focus_start) cb.on_focus_start(focus_start_idx);
                    break;
                }
                case ACT_FOCUS_PAGE:
                    focus_level = std::max(0, focus_level + h.index);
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
                    if (cb.on_dismiss_event) cb.on_dismiss_event(h.index);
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
                case ACT_CAB_RESHUFFLE:
                    if (cb.on_reshuffle_minister) cb.on_reshuffle_minister(h.index);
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
                case ACT_PRES_RALLY:
                    if (cb.on_pres_rally) cb.on_pres_rally();
                    break;
                case ACT_PROG_PROPOSE:
                    if (cb.on_prog_propose) cb.on_prog_propose(h.index);
                    break;
                case ACT_WAR_DECLARE:
                    if (cb.on_war_declare) cb.on_war_declare(h.sub_index);
                    break;
                case ACT_WAR_PEACE:
                    if (cb.on_war_peace) cb.on_war_peace(h.sub_index);
                    break;
                // W1 kappi: akcje dyplomatyczne (justyfikacja / gwarancja / dziennik).
                case ACT_WAR_JUSTIFY_OPEN:
                    if (h.sub_index >= 0) {
                        war_justify_modal_open = 1;
                        war_justify_target_idx = h.sub_index;
                    } else {
                        war_justify_modal_open = 0;
                        war_justify_target_idx = -1;
                    }
                    break;
                case ACT_WAR_JUSTIFY_START:
                    if (cb.on_war_justify) cb.on_war_justify(h.sub_index);
                    break;
                case ACT_WAR_JUSTIFY_CANCEL:
                    if (cb.on_war_justify_cancel) cb.on_war_justify_cancel();
                    break;
                case ACT_WAR_DIARY_OPEN:
                    war_diary_modal_open = h.index >= 0 ? 1 : 0;
                    break;
                case ACT_GUARANTEE:
                    if (cb.on_guarantee) cb.on_guarantee(h.sub_index);
                    break;
                case ACT_DIPLO_ACTIONS_TOGGLE:
                    diplo_actions_open = diplo_actions_open ? 0 : 1;
                    break;
                case ACT_CIVIC_INITIATIVES_OPEN:
                    civic_initiatives_modal_open = true;
                    civic_initiatives_sel = -1;
                    break;
                case ACT_CIVIC_INITIATIVES_CLOSE:
                    civic_initiatives_modal_open = false;
                    civic_initiatives_sel = -1;
                    break;
                case ACT_CIVIC_INITIATIVES_SUPPORT:
                    if (h.sub_index == 0) {
                        if (cb.on_civic_support) cb.on_civic_support(h.index);
                    } else {
                        if (cb.on_civic_defeat) cb.on_civic_defeat(h.index);
                    }
                    break;
                case ACT_DEBATE_PLENARY:
                    switch (h.sub_index) {
                        case 0: // otworz modal
                            debate_plenary_modal_open = true;
                            debate_plenary_sel = -1;
                            break;
                        case 1: // wybor strategii (index = strategia)
                            debate_plenary_sel = h.index;
                            break;
                        case 2: // potwierdz i uruchom
                            if (cb.on_debate_plenary_run && debate_plenary_sel >= 0)
                                cb.on_debate_plenary_run(debate_plenary_sel);
                            debate_plenary_modal_open = false;
                            debate_plenary_sel = -1;
                            break;
                        case 3: // zamknij
                            debate_plenary_modal_open = false;
                            debate_plenary_sel = -1;
                            if (cb.on_debate_plenary_close) cb.on_debate_plenary_close();
                            break;
                    }
                    break;
                case ACT_REFERENDUM_START:
                    if (cb.on_referendum_start) cb.on_referendum_start(bill_row_to_index(selected_bill));
                    break;
                case ACT_REFERENDUM_BOOST:
                    if (cb.on_referendum_boost) cb.on_referendum_boost(bill_row_to_index(selected_bill));
                    break;
                case ACT_PRES_CANDIDATE:
                    if (h.index == -2) { pres_cand_modal_open = 1; pres_cand_sel = -1; }
                    else if (h.index < 0) { pres_cand_modal_open = 0; pres_cand_sel = -1; }
                    else pres_cand_sel = h.index;
                    break;
                case ACT_PRES_CANDIDATE_CONFIRM:
                    if (cb.on_pres_candidate_set) cb.on_pres_candidate_set(h.index);
                    pres_cand_modal_open = 0;
                    pres_cand_sel = -1;
                    break;
                case ACT_ELECTION_NIGHT_CLOSE:
                    if (cb.on_pres_night_close) cb.on_pres_night_close();
                    break;
                case ACT_ELECTION_NIGHT_NEGOTIATE:
                    // WYB-2 -> KOA-0: po nocy wyborczej otworz stol negocjacji
                    // w trybie FORMACJA (przy braku aktywnej formacji stol
                    // startuje z pustego stanu — wzor KOA-0).
                    negotiation_mode = 0;
                    negotiation_modal_open = true;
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
                case ACT_PRES_VIEW:
                    president_view = std::clamp(h.index, 0, 3);
                    break;
                case ACT_PRES_AGENDA:
                    if (cb.on_pres_agenda) cb.on_pres_agenda(h.index);
                    break;
                case ACT_PRES_INFORMAL:
                    if (cb.on_pres_informal) cb.on_pres_informal(h.index);
                    break;
                case ACT_GOV_SELECT:
                    if (h.index >= 0 && h.index < 15) gov_ministry_sel = h.index;
                    break;
                case ACT_GOV_MINISTRY:
                    if (h.index >= 0 && h.index < 15) gov_ministry_sel = h.index;
                    if (cb.on_gov_ministry) cb.on_gov_ministry(gov_ministry_sel, h.sub_index);
                    break;
                case ACT_GOV_PLAN:
                    if (cb.on_gov_plan) cb.on_gov_plan(h.index);
                    break;
                case ACT_COURT_VIEW:
                    court_view = h.index;
                    break;
                case ACT_COURT_REFORM:
                    if (cb.on_court_reform) cb.on_court_reform(h.index);
                    break;
                case ACT_COURT_ENFORCE:
                    if (cb.on_court_enforce) cb.on_court_enforce();
                    break;
                case ACT_ECON_VIEW:
                    economy_view = std::clamp(h.index, 0, 3);
                    break;
                case ACT_ECON_REVENUE:
                    if (cb.on_econ_revenue) cb.on_econ_revenue(h.index, h.sub_index);
                    break;
                case ACT_ECON_POLICY:
                    if (cb.on_econ_policy) cb.on_econ_policy(h.index);
                    break;
                case ACT_HEAD_PARDON:
                    if (cb.on_head_pardon) cb.on_head_pardon();
                    break;
                case ACT_SWAP_DEMAND:
                    if (cb.on_swap_demand) cb.on_swap_demand(h.sub_index, h.index);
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
                case ACT_GOV_BILL_FILTER:
                    government_bill_filter = std::clamp(h.index, 0, 4);
                    break;
                case ACT_COUNTER_DEMAND:
                    if (cb.on_counter_demand) cb.on_counter_demand();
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
                case ACT_BILL_PAGE: {
                    bill_page = std::max(0, bill_page + h.index);
                    // selected_bill jest globalnym wierszem bill_rows_: po przelozeniu
                    // strony zaznacz pierwszy wiersz nowej strony, nie wiersz 0.
                    const int first_row = bill_page * 3;
                    selected_bill = std::clamp(first_row, 0, std::max(0, static_cast<int>(bill_rows_.size()) - 1));
                    break;
                }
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
                    if (h.index == 5) constitution_show_paper = !constitution_show_paper;
                    else if (h.index == 6) constitution_show_reactions = !constitution_show_reactions;
                    else const_page = std::clamp(h.index, 0, 4);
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
                case ACT_COURT_NOM_TYPE:
                    if (cb.on_court_appoint_typed) cb.on_court_appoint_typed(h.index, h.sub_index != 0);
                    break;
                case ACT_REGIME_PATH: {
                    static const char* kPathRegimes[5] = {
                        "PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY",
                        "CONSTITUTIONAL_MONARCHY", "AUTHORITARIAN_REPUBLIC", "ONE_PARTY_STATE"
                    };
                    static const int kTreeNodeMap[5] = {0, 2, 1, 3, 4};
                    const int pidx = std::clamp(h.index, 0, 4);
                    selected_tree_node = kTreeNodeMap[pidx];
                    std::string miss;
                    bool ok = parl.regime.is_constitution_path_unlocked(
                        kPathRegimes[pidx], parl.collect_active_policy_ids(), miss);
                    parl.status_banner = ok
                        ? (std::string("Sciezka ustroju ") + kPathRegimes[pidx] + " ODBLOKOWANA — otworz Konstytucje i wprowadz zmiane!")
                        : (std::string("Sciezka ustroju ") + kPathRegimes[pidx] + " wymaga: " + miss);
                    if (ok) {
                        parl.regime.const_draft.target_regime_id = kPathRegimes[pidx];
                        const_modal_open = true;
                    }
                    else regime_node_modal_open = true;
                    break;
                }
                case ACT_COURT_EVIDENCE:
                    parl.submit_court_evidence_ui(h.index);
                    break;
                case ACT_COAL_COMMIT:
                    parl.stage_coalition_commitment_bill(h.sub_index);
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
                case ACT_NEGOT_MODE:
                    negotiation_mode = std::clamp(h.index, 0, 1);
                    break;
                case ACT_NEGOT_SEL:
                    negoc_table_sel = (negoc_table_sel == h.index) ? -1 : h.index;
                    break;
                case ACT_STAB_PACT:
                    if (cb.on_stab_pact) cb.on_stab_pact();
                    break;
                case ACT_CONVENE_RBN:
                    if (cb.on_convene_rbn) cb.on_convene_rbn();
                    break;
                case ACT_MAP_VIEW_MODE:
                    if (map_world_mode != (h.index != 0) || h.index == 2) reset_map_camera();
                    map_world_mode = (h.index != 0);
                    map_search_focused = false;
                    map_region_search.clear();
                    if (h.index == 2 && h.sub_index >= 0 && h.sub_index < static_cast<int>(parl.world.map_countries.size())) {
                        const auto& country = parl.world.map_countries[static_cast<size_t>(h.sub_index)];
                        if (!country.campaign_available) break;
                        map_inspect_country = country.id;
                        map_world_mode = false;
                        map_region_page = 0;
                        auto region_indices = parl.world.country_region_indices(country.id);
                        selected_map_region = region_indices.empty() ? 0 : region_indices.front();
                    } else if (h.index == 0) {
                        map_inspect_country.clear();
                        map_region_page = 0;
                        auto region_indices = parl.world.country_region_indices(parl.country);
                        selected_map_region = region_indices.empty() ? 0 : region_indices.front();
                    } else if (h.index == 1) {
                        map_inspect_country.clear();
                        const std::string own_id = d4gse::world::WorldEngine::canonical_country_id(parl.country);
                        for (int ci = 0; ci < static_cast<int>(parl.world.map_countries.size()); ++ci) {
                            if (parl.world.map_countries[static_cast<size_t>(ci)].id == own_id) {
                                selected_map_country = ci;
                                break;
                            }
                        }
                    }
                    break;
                case ACT_MAP_COLOR_MODE:
                    // MAP-DIP: soczewki 0-8 (6 RELACJE, 7 TRAKTATY, 8 ORGANIZACJE)
                    map_color_mode = std::clamp(h.index, 0, 8);
                    map_gs_lens = -1; // wybor soczewki 1. rzedu wylacza warstwe MAP-GS
                    break;
                case ACT_MAP_GS_LENS:
                    // MAP-GS fala A: 2. rzad — WPLYW (0). Fala B: KONTROLA
                    // TER. (1) jako drugi przelacznik (widok REGIONY).
                    if (h.index == 0) map_gs_lens = (map_gs_lens == 0 ? -1 : 0);
                    else if (h.index == 1) map_gs_lens = (map_gs_lens == 1 ? -1 : 1);
                    break;
                case ACT_MAP_WAR_TOGGLE:
                    // WOJ-1 KON UI: fronty wojen na mapie swiata on/off.
                    map_war_layer = !map_war_layer;
                    break;
                case ACT_MAP_INSP_MODE:
                    map_insp_mode = std::clamp(h.index, 0, 3);
                    break;
                case ACT_MAP_ORG_SELECT:
                    map_insp_org = h.index;
                    break;
                case ACT_MAP_DIPLO_PIN:
                    // Pinezka diplo_log: wybierz kraj na mapie swiata i przelacz
                    // inspektor na tryb RELACJE (design 6.4).
                    if (h.index >= 0 && h.index < static_cast<int>(parl.world.map_countries.size())) {
                        selected_map_country = h.index;
                        map_insp_mode = 0;
                    }
                    break;
                case ACT_MAP_SEARCH_FOCUS:
                    map_search_focused = true;
                    break;
                case ACT_MAP_SEARCH_CLEAR:
                    map_region_search.clear();
                    map_search_focused = false;
                    break;
                case ACT_MAP_ZOOM:
                    if (h.index == 0) reset_map_camera();
                    else zoom_map(h.index > 0 ? 1.25f : (1.0f / 1.25f),
                                  map_canvas_x + map_canvas_w * 0.5f,
                                  map_canvas_y + map_canvas_h * 0.5f);
                    break;
                // W3a (2026-12-07): mapa pelnoekranowa - wejscie/wyjscie i panele.
                case ACT_MAP_FULLSCREEN:
                    map_fullscreen_active = map_fullscreen_active ? 0 : 1;
                    reset_map_camera();
                    map_region_search.clear();
                    map_search_focused = false;
                    break;
                case ACT_MAP_FS_FILTER:
                    map_fs_filter = std::clamp(h.index, 0, 3);
                    map_fs_page = 0;
                    break;
                case ACT_MAP_FS_COUNTRY:
                    if (h.index >= 0 && h.index < static_cast<int>(parl.world.map_countries.size())) {
                        selected_map_country = h.index;
                        map_world_mode = true;
                        map_inspect_country.clear();
                    }
                    break;
                case ACT_MAP_FS_PAGE:
                    map_fs_page = std::max(0, map_fs_page + h.index);
                    break;
                case ACT_MAP_FS_TOGGLE:
                    if (h.index == 0) map_fs_list_open = map_fs_list_open ? 0 : 1;
                    else map_fs_inspector_open = map_fs_inspector_open ? 0 : 1;
                    break;
                case ACT_MAP_FS_REGION_LAYER:
                    map_fs_region_layer = map_fs_region_layer ? 0 : 1;
                    break;
                case ACT_DIPLOMACY_ACTION:
                    if (cb.on_diplomacy_action && h.sub_index >= 0 &&
                        h.sub_index < static_cast<int>(parl.world.map_countries.size()))
                        cb.on_diplomacy_action(parl.world.map_countries[static_cast<size_t>(h.sub_index)].id, h.index);
                    break;
                case ACT_MAP_SELECT_LIST:
                    if (map_world_mode) {
                        if (h.index >= 0 && h.index < static_cast<int>(parl.world.map_countries.size()))
                            selected_map_country = h.index;
                    }
                    else {
                        const std::string& map_country = map_inspect_country.empty() ? parl.country : map_inspect_country;
                        const auto region_indices = filtered_map_region_indices(parl.world, map_country);
                        const auto selected_it = std::find(region_indices.begin(), region_indices.end(), h.index);
                        if (selected_it != region_indices.end()) {
                            selected_map_region = h.index;
                            map_region_page = static_cast<int>(selected_it - region_indices.begin()) / 5;
                            center_map_on_region(parl.world, selected_map_region, map_country);
                        }
                    }
                    break;
                case ACT_MAP_REGION_PAGE: {
                    const std::string& map_country = map_inspect_country.empty() ? parl.country : map_inspect_country;
                    const auto region_indices = filtered_map_region_indices(parl.world, map_country);
                    const int page_count = std::max(1, (static_cast<int>(region_indices.size()) + 4) / 5);
                    map_region_page = std::clamp(map_region_page + h.index, 0, page_count - 1);
                    if (!region_indices.empty()) {
                        const int first = map_region_page * 5;
                        selected_map_region = region_indices[static_cast<size_t>(first)];
                        center_map_on_region(parl.world, selected_map_region, map_country);
                    }
                    break;
                }
                case ACT_MAP_CANVAS_CLICK: {
                    map_dragging = true;
                    map_drag_x = lx;
                    map_drag_y = ly;
                    if (map_world_mode) {
                        const auto view = map_view_rect();
                        const float nx = (lx - view.x) / std::max(1.0f, view.w);
                        const float ny = (ly - view.y) / std::max(1.0f, view.h);
                        for (int ci = 0; ci < static_cast<int>(parl.world.map_countries.size()); ++ci) {
                            const auto& country = parl.world.map_countries[static_cast<size_t>(ci)];
                            bool hit = false;
                            for (const auto& polygon : country.world_poly_parts) {
                                if (d4gse::world::WorldEngine::point_in_poly(nx, ny, polygon)) {
                                    hit = true;
                                    break;
                                }
                            }
                            if (hit) {
                                selected_map_country = ci;
                                break;
                            }
                        }
                    } else {
                        const std::string& view_c = map_inspect_country.empty() ? parl.country : map_inspect_country;
                        auto reg_idxs = filtered_map_region_indices(parl.world, view_c);
                        const auto country_it = std::find_if(parl.world.countries.begin(), parl.world.countries.end(),
                            [&](const auto& country) { return country.id == d4gse::world::WorldEngine::canonical_country_id(view_c); });
                        const float aspect = country_it == parl.world.countries.end() ? 1.35f : country_it->local_aspect;
                        map_current_aspect = aspect;
                        const auto view = map_view_rect();
                        const float nx = (lx - view.x) / std::max(1.0f, view.w);
                        const float ny = (ly - view.y) / std::max(1.0f, view.h);
                        for (int ridx : reg_idxs) {
                            const auto& region = parl.world.regions[static_cast<size_t>(ridx)];
                            bool hit = false;
                            for (const auto& polygon : region.poly_parts) {
                                if (d4gse::world::WorldEngine::point_in_poly(nx, ny, polygon)) {
                                    hit = true;
                                    break;
                                }
                            }
                            if (hit) {
                                selected_map_region = ridx;
                                const auto region_it = std::find(reg_idxs.begin(), reg_idxs.end(), ridx);
                                if (region_it != reg_idxs.end()) map_region_page = static_cast<int>(region_it - reg_idxs.begin()) / 5;
                                break;
                            }
                        }
                    }
                    break;
                }
                case ACT_MAP_PROJECT:
                    if (cb.on_region_project) cb.on_region_project(h.index, h.sub_index);
                    break;
                case ACT_MAP_AUTONOMY:
                    if (cb.on_region_autonomy) cb.on_region_autonomy(h.index, h.sub_index != 0);
                    break;
                case ACT_CONST_OPP_PACT:
                    if (cb.on_const_opp_pact) cb.on_const_opp_pact();
                    break;
                case ACT_CONST_PRES_COMP:
                    if (cb.on_const_pres_comp) cb.on_const_pres_comp();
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
    DIBSurface tile_surf_, panel_surf_, verdict_surf_;
    std::unique_ptr<Gdiplus::FontFamily> ff_segoe_;
    std::unique_ptr<Gdiplus::Font> f_btn_, f_h1_, f_h2_, f_body_, f_small_, f_badge_, f_tag_;
    std::unique_ptr<Gdiplus::StringFormat> sf_center_, sf_right_;
    std::vector<Hitbox> hitboxes_;
    int last_tile_pend_ = -1, last_tile_gov_ = -1, last_tile_tot_ = -1;
    bool last_tile_hover_ = false, last_tile_open_ = false;
    std::wstring verdict_text_;
    int verdict_kind_ = 0; // 0=wygrana, 1=koalicja, 2=porazka/mniejszosciowy
    bool verdict_dirty_ = false;

    void render_verdict_bitmap(int w, int h) {
        Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(verdict_surf_.bits()));
        Gdiplus::Graphics g(&bmp);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.SetTextContrast(0);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        Gdiplus::Color bg = verdict_kind_ == 2 ? Gdiplus::Color(235, 74, 26, 34)
            : (verdict_kind_ == 1 ? Gdiplus::Color(235, 30, 48, 84) : Gdiplus::Color(235, 12, 56, 38));
        Gdiplus::Color brd = verdict_kind_ == 2 ? Gdiplus::Color(255, 244, 96, 86)
            : (verdict_kind_ == 1 ? Gdiplus::Color(255, 96, 165, 250) : Gdiplus::Color(255, 74, 222, 128));
        fill_round_rect(g, Gdiplus::SolidBrush(bg), 1.0f, 1.0f, static_cast<float>(w - 2), static_cast<float>(h - 2), 8.0f);
        draw_round_rect(g, Gdiplus::Pen(brd, 1.6f), 1.0f, 1.0f, static_cast<float>(w - 2), static_cast<float>(h - 2), 8.0f);
        ensure_ui_fonts();
        const Gdiplus::FontFamily& ff = *ff_segoe_;
        float sz = std::clamp(h * 0.34f, 13.0f, 22.0f);
        Gdiplus::Font f(&ff, sz, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush txt(Gdiplus::Color(255, 240, 246, 255));
        Gdiplus::StringFormat sf_c;
        sf_c.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf_c.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(verdict_text_.c_str(), -1, &f,
                     Gdiplus::RectF(4.0f, 0.0f, static_cast<float>(w - 8), static_cast<float>(h)), &sf_c, &txt);
    }

public:
    void draw_election_verdict(float vp_w, float vp_h) {
        if (verdict_text_.empty() || !gdip_started_ || !wglGetCurrentContext()) return;
        const float x0 = vp_w * 0.24f, x1 = vp_w * 0.76f;
        const float y0 = vp_h * 0.235f, y1 = vp_h * 0.335f;
        const int w = static_cast<int>(x1 - x0), h = static_cast<int>(y1 - y0);
        if (w <= 16 || h <= 10) return;
        if (verdict_dirty_ || verdict_surf_.width() != w || verdict_surf_.height() != h) {
            if (verdict_surf_.resize(w, h)) {
                render_verdict_bitmap(w, h);
                GlGuard guard;
                verdict_surf_.upload_texture();
                verdict_dirty_ = false;
            }
        }
        if (!verdict_surf_.texture()) return;
        draw_textured_rect(x0, y0, x1, y1, verdict_surf_.texture(), static_cast<int>(vp_w), static_cast<int>(vp_h));
    }

private:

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

    static void draw_kpi_meter(Gdiplus::Graphics& g, float x, float y, float w, float h,
                               float value, Gdiplus::Color color) {
        Gdiplus::SolidBrush track(Gdiplus::Color(255, 24, 35, 54));
        fill_round_rect(g, track, x, y, w, h, h * 0.5f);
        const float fill_w = w * std::clamp(value / 100.0f, 0.0f, 1.0f);
        if (fill_w <= 0.0f) return;
        Gdiplus::SolidBrush fill(color);
        fill_round_rect(g, fill, x, y, fill_w, h, h * 0.5f);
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

    // KOA-0: jeden wzor kosztu paktu przy stole (wczesniej clamp powtarzany w 3 miejscach).
    static int coalition_pact_cost(int seats) {
        return std::clamp(8 + seats / 12, 10, 22);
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

    static const wchar_t* bill_stage_name_pl(parl::BillStage stage) {
        switch (stage) {
            case parl::BillStage::DRAFT: return L"SZKIC";
            case parl::BillStage::NEGOTIATION: return L"NEGOCJACJE";
            case parl::BillStage::SCHEDULED: return L"ZAPLANOWANA";
            case parl::BillStage::VOTING: return L"G\u0141OSOWANIE";
            case parl::BillStage::COMMITTEE: return L"KOMISJA";
            case parl::BillStage::READING2: return L"II CZYTANIE";
            case parl::BillStage::UPPER_HOUSE: return L"SENAT";
            case parl::BillStage::REFERENDUM: return L"REFERENDUM";
        }
        return L"NIEZNANY ETAP";
    }

    static const wchar_t* bill_type_name_pl(parl::BillType type) {
        switch (type) {
            case parl::BillType::NEW_POLICY: return L"Nowa polityka";
            case parl::BillType::AMEND_POLICY: return L"Zmiana polityki";
            case parl::BillType::REPEAL_POLICY: return L"Uchylenie polityki";
            case parl::BillType::CONFIDENCE: return L"Wotum zaufania";
            case parl::BillType::NO_CONFIDENCE: return L"Wotum nieufno\u015bci";
            case parl::BillType::CONSTITUTIONAL_REFORM: return L"Reforma ustrojowa";
            case parl::BillType::NEW_CONSTITUTION: return L"Nowa konstytucja";
            case parl::BillType::BUDGET_BILL: return L"Bud\u017cet";
            case parl::BillType::STRATEGIC_PROJECT: return L"Projekt strategiczny";
            case parl::BillType::NATIONAL_PROGRAM: return L"Program narodowy";
            case parl::BillType::WAR_DECLARATION: return L"Wypowiedzenie wojny";
            case parl::BillType::SNAP_ELECTION: return L"Wybory przedterminowe";
            case parl::BillType::MINISTER_NO_CONFIDENCE: return L"Wotum dla ministra";
            case parl::BillType::CONSTRUCTIVE_NO_CONFIDENCE: return L"Konstruktywne wotum";
            case parl::BillType::IMPEACH_PRESIDENT: return L"Impeachment prezydenta";
            case parl::BillType::IMPEACH_PM: return L"Impeachment premiera";
        }
        return L"Inny projekt";
    }

    void render_panel_bitmap(parl::ParliamentEngine& parl, float pc_in_game, int rw_px, int rh_px) {
        ensure_ui_fonts();
        // Re-validate the hover slot against the freshly rebuilt hitbox list: it may
        // still index the previous frame's layout when the mouse has not moved since
        // the layout changed (pagination, tab switch, list shrink).
        Hitbox prev_hover{};
        bool had_hover = false;
        if (hovered_hitbox >= 0 && hovered_hitbox < static_cast<int>(hitboxes_.size())) {
            prev_hover = hitboxes_[static_cast<size_t>(hovered_hitbox)];
            had_hover = true;
        }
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

        // W3a: mapa pelnoekranowa zastepuje cala tresc panelu (jeden render na
        // klatke - karta MAPA nie jest rysowana pod spodem, budzet opti).
        if (map_fullscreen_active) {
            render_map_fullscreen(g, parl, pc_in_game, f_h2, f_body, f_small,
                                  c_white, c_gold, c_muted, c_green, c_red);
            // W3a-R2: modale (dziennik wojny, justyfikacja, wyrok TK, eventy)
            // renderuja sie NAD mapa fullscreen - ich flagi ustawiane sa
            // z inspektora mapy, wiec blok modali musi byc dostepny takze tu.
            render_modals(g, parl, pc_in_game, f_h2, f_body, f_small,
                          c_white, c_gold, c_muted, c_green, c_red);
            if (had_hover) hovered_hitbox = -1;
            return;
        }

        Gdiplus::StringFormat sf_c;
        sf_c.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf_c.SetLineAlignment(Gdiplus::StringAlignmentCenter);

        fill_grad_rect(g, Gdiplus::Color(255, 245, 158, 11), Gdiplus::Color(255, 217, 119, 6), 18.0f, 18.0f, 118.0f, 24.0f, 5.0f);
        g.DrawString(L"D4GSE v5.0", -1, &f_badge, Gdiplus::RectF(18.0f, 18.0f, 118.0f, 24.0f), &sf_c, &Gdiplus::SolidBrush(Gdiplus::Color(255, 10, 15, 28)));

        std::wstring title = L"IZBA PARLAMENTARNA  \u2022  " + utf8_w(parl.country);
        draw_clipped(g, title, f_h1, c_white, 148.0f, 18.0f, 340.0f, 26.0f);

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
        const int tab_count = 15;
        const wchar_t* tabs[15] = { L"USTAWY", L"KOALICJA", L"DYSCYPLINA", L"POS\u0141OWIE",
                                    L"RZ\u0104D", L"HISTORIA", L"USTR\u00d3J", L"GOSPOD.",
                                    head_tab, L"S\u0104DY I TK",
                                    parl.regime.upper_chamber_mode == 2 ? L"RADA KOR." : L"SENAT",
                                    L"MAPA",
                                    L"OBIETNICE", L"STATYSTYKI",
                                    L"DYPLOMACJA" };
        int sen_pend = 0;
        for (const auto& b : parl.bills) if (b.stage == parl::BillStage::UPPER_HOUSE) ++sen_pend;
        // Pionowy pasek nawigacji od gory na dol (15 zakladek w 5 grupach tematycznych).
        // Zageszczone 33 px, zeby zmiescic analityke i DYPLOMACJE.
        const float nav_x = 18.0f, nav_w = 136.0f;
        const float nav_y0 = 126.0f, nav_step = 33.0f, nav_h = 31.0f;
        Gdiplus::Pen sep_pen(Gdiplus::Color(110, 148, 163, 184), 1.0f);
        float extra_gap = 0.0f;
        for (int t = 0; t < tab_count; ++t) {
            if (t == 1 || t == 5 || t == 8 || t == 12) {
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
        if (!parl.protest_active) {
            const wchar_t* density_labels[3] = {L"SKR\u00d3T", L"DECYZJE", L"HISTORIA"};
            draw_btn(g, nav_x, 716.0f, nav_w, 26.0f,
                     std::wstring(L"WIDOK: ") + density_labels[ui_density],
                     ACT_DENSITY_MODE, (ui_density + 1) % 3, false, true);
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

        // UI-C1: dolne rzedy (protest + pasek statusu) rysowane PRZED modalem, zeby
        // scrim modala je przyciemnial, a modal nie nachodzil na zaden pasek.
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
        draw_clipped(g, sb, f_small, parl.status_banner.empty() ? c_muted : c_gold, 30.0f, 721.0f, PANEL_W - 60.0f, 16.0f);

        // W3a-R2: modulowe okna wyrenderowane w render_modals() (wspoldzielone
        // z trybem mapy fullscreen). Gdy jakis modal jest aktywny, karty nie
        // renderuja sie pod spodem - zachowanie identyczne jak wczesniej.
        const bool modal_rendered = render_modals(g, parl, pc_in_game, f_h2, f_body, f_small,
                                                  c_white, c_gold, c_muted, c_green, c_red);
        if (modal_rendered) {
            // modal nad trescia - koniec klatki (hitboxy modali juz dodane)
        } else if (active_tab == 0) render_tab_legislation(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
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
        else if (active_tab == 11) render_tab_map(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 12) render_tab_pledges(g, parl, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 13) render_tab_stats(g, parl, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else if (active_tab == 14) render_tab_diplomacy(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        else render_tab_government(g, parl, pc_in_game, left_x, body_y, left_w, body_h, right_x, right_w, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);

        if (had_hover) {
            bool same = hovered_hitbox >= 0 && hovered_hitbox < static_cast<int>(hitboxes_.size());
            if (same) {
                const Hitbox& hb = hitboxes_[static_cast<size_t>(hovered_hitbox)];
                same = hb.action == prev_hover.action && hb.index == prev_hover.index &&
                       hb.sub_index == prev_hover.sub_index &&
                       std::fabs(hb.x0 - prev_hover.x0) < 0.5f && std::fabs(hb.y0 - prev_hover.y0) < 0.5f &&
                       std::fabs(hb.x1 - prev_hover.x1) < 0.5f && std::fabs(hb.y1 - prev_hover.y1) < 0.5f;
            }
            if (!same) hovered_hitbox = -1; // layout changed under a stationary cursor
        }
    }

    // W3a-R2: wszystkie okna modalne w jednej funkcji — wolana zarowno z
    // render_panel_bitmap (karty), jak i z trybu mapy fullscreen, gdzie modale
    // musza renderowac sie NAD mapa (flagi np. ACT_WAR_DIARY_OPEN ustawiane
    // sa z inspektora mapy). Zwraca true, gdy jakis modal zostal narysowany.
    bool render_modals(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                       const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                       const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                       const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                       const Gdiplus::SolidBrush& c_red) {
        if (parl.rescue_state == parl::RescueState::NEGOTIATING && !debate_modal_open) {
            // E3: reset pager when modal opens
            if (rescue_offers_page < 0) rescue_offers_page = 0;
            render_rescue_coalition_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (debate_modal_open) {
            render_debate_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (parl.pending_judicial_block.active) {
            float mw = PANEL_W - 320.0f, mh = 340.0f;
            float mx = 0.0f, my = 0.0f;
            modal_rect(mw, mh, mx, my);
            modal_scrim(g);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 22, 36)), mx, my, mw, mh, 12.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 244, 86, 86), 2.2f), mx, my, mw, mh, 12.0f);
            g.DrawString(L"WYROK TRYBUNA\u0141U KONSTYTUCYJNEGO", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 24), &c_red);
            g.DrawString(utf8_w("Ustawa: " + parl.pending_judicial_block.bill_title).c_str(), -1, &f_body, Gdiplus::PointF(mx + 26, my + 62), &c_white);
            g.DrawString(utf8_w(parl.pending_judicial_block.reason).c_str(), -1, &f_small, Gdiplus::PointF(mx + 26, my + 98), &c_gold);
            draw_btn(g, mx + 26, my + 240, 420, 48, L"USZANUJ WYROK TK (+4 Legitymizacji, zwrot 50% PC)", ACT_JUDICIAL_DECISION, 0, true, true);
            draw_btn(g, mx + 466, my + 240, 460, 48, L"ZIGNORUJ WYROK (-12 PC, -20 Legitymizacji!)", ACT_JUDICIAL_DECISION, 1, false, pc_in_game >= 12.0f);
            return true;
        }
        if (parl.pending_exec_veto.active) {
            float mw = PANEL_W - 320.0f, mh = 340.0f;
            float mx = 0.0f, my = 0.0f;
            modal_rect(mw, mh, mx, my);
            modal_scrim(g);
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
            return true;
        }
        if (const_modal_open) {
            render_constitution_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (regime_node_modal_open) {
            render_regime_node_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (focus_modal_open && selected_focus_node >= 0 &&
            selected_focus_node < static_cast<int>(parl.focus.nodes.size())) {
            render_focus_node_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (negotiation_modal_open) {
            render_negotiation_table_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (pres_cand_modal_open) {
            render_pres_candidate_modal(g, parl, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (war_justify_modal_open) {
            render_war_justify_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (war_diary_modal_open) {
            render_war_diary_modal(g, parl, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (civic_initiatives_modal_open) {
            render_civic_initiatives_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (debate_plenary_modal_open) {
            render_debate_plenary_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (parl.presidential_night_active) {
            // PREZ-1: noc wynikow prezydenckich — ten sam modal WYB-2, wariant naglowka.
            render_rescue_coalition_modal(g, parl, pc_in_game, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (parl.regime.pending_interinstitutional_crisis_modal) {
            render_interinstitutional_crisis_modal(g, parl, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_red);
            return true;
        }
        if (parl.regime.pending_crisis_modal) {
            render_regime_crisis_modal(g, parl, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return true;
        }
        if (parl.pending_event_modal.active) {
            const bool has_event_choices = !parl.pending_event_modal.choice_a_label.empty() &&
                !parl.pending_event_modal.choice_b_label.empty();
            float mw = PANEL_W - 360.0f, mh = has_event_choices ? 330.0f : 310.0f;
            float mx = 0.0f, my = 0.0f;
            modal_rect(mw, mh, mx, my);
            modal_scrim(g);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 28, 46)), mx, my, mw, mh, 12.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.2f), mx, my, mw, mh, 12.0f);
            g.DrawString((L"WYDARZENIE POLITYCZNE (TURA " + std::to_wstring(parl.pending_event_modal.turn) + L")").c_str(),
                         -1, &f_h2, Gdiplus::PointF(mx + 26, my + 24), &c_gold);
            g.DrawString(utf8_w(parl.pending_event_modal.title_pl).c_str(),
                         -1, &f_h2, Gdiplus::PointF(mx + 26, my + 62), &c_white);
            g.DrawString(utf8_w("Warunek: " + parl.pending_event_modal.trigger_expr).c_str(),
                         -1, &f_small, Gdiplus::PointF(mx + 26, my + 100), &c_muted);
            if (has_event_choices) {
                g.DrawString(utf8_w("Skutki wspolne: " + parl.pending_event_modal.effects_summary).c_str(),
                             -1, &f_small, Gdiplus::RectF(mx + 26, my + 128, mw - 52, 34.0f), nullptr, &c_muted);
                const float option_w = (mw - 62.0f) * 0.5f;
                g.DrawString(utf8_w(parl.pending_event_modal.choice_a_summary).c_str(), -1, &f_small,
                             Gdiplus::RectF(mx + 26, my + 168, option_w, 52.0f), nullptr, &c_green);
                g.DrawString(utf8_w(parl.pending_event_modal.choice_b_summary).c_str(), -1, &f_small,
                             Gdiplus::RectF(mx + 36 + option_w, my + 168, option_w, 52.0f), nullptr, &c_red);
                draw_btn(g, mx + 26, my + 232, option_w, 48,
                         utf8_w(parl.pending_event_modal.choice_a_label), ACT_DISMISS_EVENT, 0, true, true);
                draw_btn(g, mx + 36 + option_w, my + 232, option_w, 48,
                         utf8_w(parl.pending_event_modal.choice_b_label), ACT_DISMISS_EVENT, 1, false, true);
            } else {
                g.DrawString(utf8_w("Skutki: " + parl.pending_event_modal.effects_summary).c_str(),
                             -1, &f_body, Gdiplus::RectF(mx + 26, my + 132, mw - 52, 70.0f), nullptr, &c_green);
                draw_btn(g, mx + 26, my + 230, mw - 52, 46,
                         L"PRZYJMUJ\u0118 DO WIADOMO\u015aCI (ZAMKNIJ)", ACT_DISMISS_EVENT, -1, true, true);
            }
            return true;
        }
        return false;
    }

    // KOA-1: panel negocjacji formacyjnych (runda programowa + obsadzenia).
    void render_formation_panel(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                float mx, float my, float mw, float mh,
                                const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                const Gdiplus::SolidBrush& c_red) {
        char head[160];
        std::snprintf(head, sizeof(head), "NEGOCJACJE FORMACYJNE — RUNDA %d/4", std::max(1, parl.formation_round));
        g.DrawString(utf8_w(head).c_str(), -1, &f_h2, Gdiplus::PointF(mx + 24.0f, my), &c_gold);

        int partner_idx = -1;
        if (parl.formation_offer_idx >= 0 && parl.formation_offer_idx < static_cast<int>(parl.rescue_offers.size()) &&
            !parl.rescue_offers[static_cast<size_t>(parl.formation_offer_idx)].partner_indices.empty())
            partner_idx = parl.rescue_offers[static_cast<size_t>(parl.formation_offer_idx)].partner_indices[0];
        if (partner_idx >= 0 && partner_idx < static_cast<int>(parl.parties.size())) {
            std::string pname = "Partner: " + parl.parties[static_cast<size_t>(partner_idx)].name;
            g.DrawString(utf8_w(pname).c_str(), -1, &f_body, Gdiplus::PointF(mx + 300.0f, my + 2.0f), &c_white);
        }
        // Satysfakcja partnera jako kotwica wizualna (progi jak stabilnosc koalicji).
        draw_kpi_meter(g, mx + mw - 240.0f, my + 4.0f, 180.0f, 6.0f,
                       static_cast<float>(parl.formation_sat),
                       parl.formation_sat < 45 ? Gdiplus::Color(255, 239, 68, 68)
                           : (parl.formation_sat < 70 ? Gdiplus::Color(255, 245, 158, 11)
                                                      : Gdiplus::Color(255, 16, 185, 129)));
        char sat_lbl[48];
        std::snprintf(sat_lbl, sizeof(sat_lbl), "Satysfakcja partnera: %d", parl.formation_sat);
        g.DrawString(utf8_w(sat_lbl).c_str(), -1, &f_small, Gdiplus::PointF(mx + mw - 240.0f, my + 14.0f), &c_muted);

        float cy = my + 30.0f;
        if (parl.formation_phase == parl::FormationPhase::PROGRAM) {
            g.DrawString(L"RUNDA PROGRAMOWA — wybierz maks. 3 punkty oferty:", -1, &f_body,
                         Gdiplus::PointF(mx + 24.0f, cy), &c_white);
            cy += 22.0f;
            int shown = 0;
            for (size_t i = 0; i < parl.formation_points.size() && shown < 8; ++i, ++shown) {
                const auto& pt = parl.formation_points[i];
                const bool sel = std::find(parl.formation_selected.begin(), parl.formation_selected.end(),
                                           static_cast<int>(i)) != parl.formation_selected.end();
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)),
                                mx + 24.0f, cy, mw - 48.0f, 24.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(sel ? Gdiplus::Color(255, 64, 178, 255) : Gdiplus::Color(255, 42, 62, 92),
                                                sel ? 1.2f : 1.0f),
                                mx + 24.0f, cy, mw - 48.0f, 24.0f, 6.0f);
                g.FillRectangle(&Gdiplus::SolidBrush(sel ? Gdiplus::Color(255, 16, 185, 129) : Gdiplus::Color(255, 60, 70, 90)),
                                mx + 32.0f, cy + 7.0f, 10.0f, 10.0f);
                char row[192];
                std::snprintf(row, sizeof(row), "%s  [koszt %d PC | sat +%d]", pt.description.c_str(), pt.pc_cost, pt.sat_gain);
                g.DrawString(utf8_w(row).c_str(), -1, &f_small,
                             Gdiplus::PointF(mx + 50.0f, cy + 4.0f), pt.partner_counter ? &c_gold : &c_white);
                if (parl.formation_reply_kind == 0)
                    add_hitbox(mx + 24.0f, cy, mw - 48.0f, 24.0f, ACT_FORM_TOGGLE_POINT, 0, static_cast<int>(i));
                cy += 26.0f;
            }
            // Odpowiedz partnera / pas oczekiwania.
            if (parl.formation_reply_kind != 0) {
                const Gdiplus::SolidBrush* rb = (parl.formation_reply_kind == 1) ? &c_green
                    : (parl.formation_reply_kind == 2 ? &c_gold : &c_red);
                g.DrawString(utf8_w(parl.formation_reply).c_str(), -1, &f_body, Gdiplus::PointF(mx + 24.0f, cy + 4.0f), rb);
                if (parl.formation_reply_kind == 2) {
                    draw_btn(g, mx + mw - 470.0f, cy + 26.0f, 210.0f, 30.0f, L"PRZYJMIJ KONTRAOFERT\u0118",
                             ACT_FORM_COUNTER_ACCEPT, 0, true, pc_in_game >= 4.0f);
                    draw_btn(g, mx + mw - 250.0f, cy + 26.0f, 150.0f, 30.0f, L"ODRZU\u0106",
                             ACT_FORM_COUNTER_REJECT, 0, false, true);
                }
            } else {
                g.DrawString(L"OCZEKIWANIE NA TWOJ\u0104 OFERT\u0118...", -1, &f_body, Gdiplus::PointF(mx + 24.0f, cy + 4.0f), &c_gold);
            }
            // Przyciski rundy programowej.
            const float mult = parl.regime.effective_coalition_cost_mult();
            const int cost = parl.formation_offer_cost(mult);
            char send_lbl[64];
            std::snprintf(send_lbl, sizeof(send_lbl), "WY\u015aLIJ OFERT\u0118 (-%d PC)", cost);
            bool can_send = parl.formation_reply_kind == 0 && !parl.formation_selected.empty() &&
                            pc_in_game >= static_cast<float>(cost);
            draw_btn(g, mx + mw - 560.0f, my + mh - 44.0f, 250.0f, 36.0f, utf8_w(send_lbl),
                     ACT_FORM_SEND_OFFER, 0, true, can_send);
            draw_btn(g, mx + mw - 300.0f, my + mh - 44.0f, 170.0f, 36.0f, L"PORZU\u0106 NEGOCJACJE",
                     ACT_FORM_OUTCOME_ABORT, 0, false, true);
        } else if (parl.formation_phase == parl::FormationPhase::POSITION) {
            g.DrawString(L"RUNDA OBSADZE\u0143 — przydziel teki gabinetu:", -1, &f_body,
                         Gdiplus::PointF(mx + 24.0f, cy), &c_white);
            cy += 22.0f;
            int shown = 0;
            for (size_t i = 0; i < parl.cabinet.size() && shown < 9; ++i, ++shown) {
                const auto& sl = parl.cabinet[i];
                const bool for_partner = std::find(parl.formation_slots_partner.begin(),
                                                   parl.formation_slots_partner.end(), static_cast<int>(i)) !=
                                         parl.formation_slots_partner.end();
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)),
                                mx + 24.0f, cy, mw - 48.0f, 24.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(for_partner ? Gdiplus::Color(255, 64, 178, 255) : Gdiplus::Color(255, 42, 62, 92),
                                                            for_partner ? 1.2f : 1.0f),
                                mx + 24.0f, cy, mw - 48.0f, 24.0f, 6.0f);
                std::string holder = sl.party_name.empty() ? std::string("(wolny)") : sl.party_name;
                char row[192];
                std::snprintf(row, sizeof(row), "%s — obecnie: %s", sl.title_pl.c_str(), holder.c_str());
                g.DrawString(utf8_w(row).c_str(), -1, &f_small, Gdiplus::PointF(mx + 34.0f, cy + 4.0f), &c_white);
                draw_btn(g, mx + mw - 280.0f, cy + 1.0f, 110.0f, 22.0f, L"ZOSTAW",
                         ACT_FORM_SLOT, static_cast<int>(i), false, true, !for_partner);
                draw_btn(g, mx + mw - 164.0f, cy + 1.0f, 140.0f, 22.0f, L"DLA PARTNERA",
                         ACT_FORM_SLOT, static_cast<int>(i), false, true, for_partner);
                cy += 26.0f;
            }
            // Realne delty satysfakcji liczone przez silnik (bez placeholderow).
            char pos_buf[160];
            std::snprintf(pos_buf, sizeof(pos_buf),
                "Oddane teki: %d  |  Satysfakcja partnera po zatwierdzeniu: %d",
                static_cast<int>(parl.formation_slots_partner.size()),
                std::clamp(parl.formation_sat + 4 * static_cast<int>(parl.formation_slots_partner.size()), 0, 100));
            g.DrawString(utf8_w(pos_buf).c_str(), -1, &f_small, Gdiplus::PointF(mx + 24.0f, cy + 2.0f), &c_muted);
            const float mult = parl.regime.effective_coalition_cost_mult();
            const int cost = std::max(6, static_cast<int>(std::lround(6.0f * mult)));
            char conf_lbl[64];
            std::snprintf(conf_lbl, sizeof(conf_lbl), "ZATWIERD\u0179 OBSADZENIA (-%d PC)", cost);
            draw_btn(g, mx + mw - 560.0f, my + mh - 44.0f, 250.0f, 36.0f, utf8_w(conf_lbl),
                     ACT_FORM_CONFIRM_SLOTS, 0, true, pc_in_game >= static_cast<float>(cost));
            draw_btn(g, mx + mw - 300.0f, my + mh - 44.0f, 170.0f, 36.0f, L"PORZU\u0106 NEGOCJACJE",
                     ACT_FORM_OUTCOME_ABORT, 0, false, true);
        }
    }

    // WYB-4: wielka debata wyborcza - modal wyboru strategii (3 karty).
    void render_debate_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                             const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                             const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                             const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                             const Gdiplus::SolidBrush& c_red) {
        if (!debate_modal_open) return;
        float mw = PANEL_W - 380.0f, mh = 460.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_grad_rect(g, Gdiplus::Color(255, 12, 19, 34), Gdiplus::Color(255, 8, 14, 26), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.0f), mx, my, mw, mh, 12.0f);
        g.DrawString(L"WIELKA DEBATA WYBORCZA", -1, &f_h2, Gdiplus::PointF(mx + 24, my + 16), &c_gold);
        g.DrawString(L"Ostatnia debata przed wyborami. Wybierz strategie — efekt w momencie wyborow.",
                     -1, &f_body, Gdiplus::PointF(mx + 24, my + 52), &c_white);
        const int mom_pct = static_cast<int>(parl.election_campaign_momentum * 100.0f);
        g.DrawString(utf8_w("Momentum kampanii: " + std::string(mom_pct >= 0 ? "+" : "") +
                             std::to_string(mom_pct) + "%").c_str(), -1, &f_body, Gdiplus::PointF(mx + 24, my + 80), &c_muted);
        struct Strat { const wchar_t* name; const wchar_t* l1; const wchar_t* l2; Gdiplus::Color hdr; };
        const Strat strats[3] = {
            {L"AGRESYWNA",   L"Momentum +5-6%", L"Ryzyko wpadki (skandal!)", Gdiplus::Color(255, 248, 113, 113)},
            {L"PROGRAMOWA",  L"Momentum +4% przy programie", L"Slabsza bez programu", Gdiplus::Color(255, 245, 158, 11)},
            {L"SPOKOJNA",    L"Momentum +2-3%", L"Bez ryzyka", Gdiplus::Color(255, 62, 214, 132)},
        };
        const float cw = (mw - 48.0f - 24.0f) / 3.0f;
        for (int s = 0; s < 3; ++s) {
            const float cx = mx + 24.0f + s * (cw + 12.0f);
            const bool sel = (s == debate_selected_strategy);
            fill_grad_rect(g, sel ? Gdiplus::Color(255, 30, 52, 84) : Gdiplus::Color(255, 20, 30, 48),
                           Gdiplus::Color(255, 16, 24, 40), cx, my + 116, cw, 200.0f, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(sel ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 44, 64, 92), sel ? 2.0f : 1.0f),
                            cx, my + 116, cw, 200.0f, 8.0f);
            add_hitbox(cx, my + 116, cw, 200.0f, ACT_DEBATE_STRATEGY, s);
            Gdiplus::SolidBrush hdr_br(strats[s].hdr);
            g.DrawString(strats[s].name, -1, &f_h2, Gdiplus::PointF(cx + 14, my + 132), &hdr_br);
            g.DrawString(strats[s].l1, -1, &f_body, Gdiplus::PointF(cx + 14, my + 176), &c_green);
            g.DrawString(strats[s].l2, -1, &f_small, Gdiplus::PointF(cx + 14, my + 210), &c_red);
        }
        const bool can_run = (debate_selected_strategy >= 0 && pc_in_game >= 2.0f && !parl.debate_used &&
                              parl.debate_worthy_turns_left() <= 3);
        draw_btn(g, mx + 24, my + mh - 56, 320, 44,
                 parl.debate_used ? L"DEBATA (WYKONANA)" : L"ROZPOCZNIJ DEBATE (-2 PC)",
                 ACT_DEBATE_CONFIRM, 0, true, can_run);
        draw_btn(g, mx + mw - 140, my + 14, 116, 28, L"ZAMKNIJ", ACT_DEBATE_CLOSE, 0, false, true);
    }

    // P2: Modal Inicjatywy Obywatelskie
    void render_civic_initiatives_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                       const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                       const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                       const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                       const Gdiplus::SolidBrush& c_red) {
        if (!civic_initiatives_modal_open) return;
        float mw = 1040.0f, mh = 520.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 26, 42)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 58, 189, 248), 2.2f), mx, my, mw, mh, 12.0f);
        g.DrawString(L"INICJATYWY OBYWATELSKIE", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 24), &c_gold);
        g.DrawString(L"Aktywne inicjatywy zebrane przez obywateli. Zebierz wystarczajaco podpisow, zeby przeniesc je do Sejmu.",
                     -1, &f_small, Gdiplus::RectF(mx + 26, my + 52, mw - 52, 36), nullptr, &c_muted);

        if (parl.active_civic_initiatives.empty()) {
            g.DrawString(L"Brak aktywnych inicjatyw obywatelskich.", -1, &f_body,
                         Gdiplus::PointF(mx + 26, my + 100), &c_muted);
            draw_btn(g, mx + mw - 140, my + 14, 116, 28, L"ZAMKNIJ", ACT_CIVIC_INITIATIVES_CLOSE, 0, false, true);
            return;
        }

        const float card_h = 96.0f;
        const float card_w = mw - 52.0f;
        float cy = my + 100.0f;
        const int support_cost = parl.civic_support_cost_pc_;
        const int defeat_cost = parl.civic_defeat_cost_pc_;

        for (size_t i = 0; i < parl.active_civic_initiatives.size(); ++i) {
            const auto& ci = parl.active_civic_initiatives[i];
            const bool selected = (civic_initiatives_sel == static_cast<int>(i));
            
            // Tlo karty
            fill_round_rect(g, Gdiplus::SolidBrush(selected ? Gdiplus::Color(255, 26, 44, 72) : Gdiplus::Color(255, 17, 26, 42)),
                            mx + 26, cy, card_w, card_h, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(selected ? Gdiplus::Color(255, 64, 178, 255) : Gdiplus::Color(255, 42, 62, 92), 1.2f),
                            mx + 26, cy, card_w, card_h, 6.0f);

            // Naglowek i opis
            g.DrawString(utf8_w(ci.id).c_str(), -1, &f_body, Gdiplus::PointF(mx + 36, cy + 8), &c_white);
            
            // Chip stanu
            float chip_x = mx + 26 + card_w - 110.0f;
            const wchar_t* status_label;
            const Gdiplus::Color status_col = ci.deadline_turns <= 0 ? Gdiplus::Color(255, 190, 40, 40) :
                (ci.is_stalled || ci.forced_stall_left > 0 ? Gdiplus::Color(255, 245, 184, 56) : Gdiplus::Color(255, 64, 178, 255));
            if (ci.deadline_turns <= 0) status_label = L"ODRZUCONA";
            else if (ci.is_stalled || ci.forced_stall_left > 0) status_label = L"STOI";
            else status_label = L"ZBIERA PODPISY";
            fill_round_rect(g, Gdiplus::SolidBrush(status_col), chip_x, cy + 8, 100.0f, 20.0f, 4.0f);
            g.DrawString(status_label, -1, f_tag_.get(), Gdiplus::RectF(chip_x, cy + 8, 100.0f, 20.0f), sf_center_.get(), &c_white);

            // Pasek podpisow
            float sig_x = mx + 36.0f;
            float sig_w = card_w - 12.0f;
            float sig_y = cy + 34.0f;
            const long long threshold = 100000LL; // proste uproszczenie dla UI
            float sig_pct = static_cast<float>(ci.signatures) / threshold;
            sig_pct = std::clamp(sig_pct, 0.0f, 1.0f);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)), sig_x, sig_y, sig_w, 14.0f, 4.0f);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 64, 178, 255)), sig_x, sig_y, sig_w * sig_pct, 14.0f, 4.0f);
            char sig_buf[64];
            std::snprintf(sig_buf, sizeof(sig_buf), "%lld / 100 000", ci.signatures);
            const Gdiplus::Brush* sig_brush = (ci.is_stalled || ci.forced_stall_left > 0) ? &c_muted : &c_white;
            g.DrawString(utf8_w(sig_buf).c_str(), -1, &f_small,
                         Gdiplus::RectF(sig_x, sig_y, sig_w, 14.0f), nullptr, sig_brush);

            // Pasek deadline
            float dl_y = cy + 52.0f;
            float dl_pct = static_cast<float>(ci.deadline_turns) / 16.0f; // max_deadline_turns=16 z civic_initiatives.json
            dl_pct = std::clamp(dl_pct, 0.0f, 1.0f);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)), sig_x, dl_y, sig_w, 8.0f, 4.0f);
            fill_round_rect(g, Gdiplus::SolidBrush(dl_pct < 0.33f ? Gdiplus::Color(255, 239, 68, 68) :
                                                             (dl_pct < 0.66f ? Gdiplus::Color(255, 245, 184, 56) : Gdiplus::Color(255, 245, 158, 11))),
                            sig_x, dl_y, sig_w * dl_pct, 8.0f, 4.0f);
            const Gdiplus::Brush* dl_brush = ci.deadline_turns <= 2 ? &c_red : &c_white;
            g.DrawString((L"Deadline: " + std::to_wstring(ci.deadline_turns) + L" tury").c_str(), -1, &f_small,
                         Gdiplus::RectF(sig_x, dl_y, sig_w, 10.0f), nullptr, dl_brush);

            // Akcje WESPRZYJ/ZWALCZ
            const bool can_support = (ci.support_used == 0) && (pc_in_game >= static_cast<float>(support_cost));
            const bool can_defeat = (ci.defeat_used == 0) && (pc_in_game >= static_cast<float>(defeat_cost));
            const std::wstring sup_label = L"WESPRZYJ (-" + std::to_wstring(support_cost) + L" PC)";
            const std::wstring def_label = L"ZWALCZ (-" + std::to_wstring(defeat_cost) + L" PC)";
            float btn_w = (card_w - 20.0f) / 2.0f - 4.0f;
            draw_btn(g, mx + 36, cy + 68, btn_w, 22, sup_label, ACT_CIVIC_INITIATIVES_SUPPORT, static_cast<int>(i), true, can_support, !can_support, 0);
            draw_btn(g, mx + 36 + btn_w + 8.0f, cy + 68, btn_w, 22, def_label, ACT_CIVIC_INITIATIVES_SUPPORT, static_cast<int>(i), false, can_defeat, !can_defeat, 1);

            cy += card_h + 8.0f;
        }

        draw_btn(g, mx + mw - 140, my + 14, 116, 28, L"ZAMKNIJ", ACT_CIVIC_INITIATIVES_CLOSE, 0, false, true);
    }

    // SP-3: Modal debaty plenarnej (strategie z debate_strategies.json przez silnik).
    void render_debate_plenary_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                     const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                     const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                     const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                     const Gdiplus::SolidBrush& c_red) {
        if (!debate_plenary_modal_open) return;
        float mw = 1040.0f, mh = 520.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 24, 40)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.2f), mx, my, mw, mh, 12.0f);
        g.DrawString(L"DEBATA PLENARNA", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 22), &c_gold);
        g.DrawString(L"Strategia modyfikuje wynik najblizszego glosowania (bunt klubu, przeloty, marza, poprawek).",
                     -1, &f_body, Gdiplus::PointF(mx + 26, my + 56), &c_white);

        // Badge aktywnej strategii (stan z silnika: debate_plenary_active / turns_left).
        if (parl.debate_plenary_active >= 0 &&
            parl.debate_plenary_active < static_cast<int>(parl.debate_plenary_strategies.size())) {
            const auto& act = parl.debate_plenary_strategies[static_cast<size_t>(parl.debate_plenary_active)];
            std::string badge = "AKTYWNA: " + act.name_pl + " — wplyw na glosowanie: " +
                                std::to_string(parl.debate_plenary_turns_left) + " t.";
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(232, 30, 64, 100)), mx + 26, my + 82, mw - 52, 22.0f, 6.0f);
            g.DrawString(utf8_w(badge).c_str(), -1, &f_small, Gdiplus::RectF(mx + 34, my + 85, mw - 68, 16.0f), nullptr, &c_gold);
        }

        const size_t n_strats = parl.debate_plenary_strategies.size();
        if (n_strats == 0) {
            g.DrawString(L"Brak danych strategii (debate_strategies.json).", -1, &f_body,
                         Gdiplus::PointF(mx + 26, my + 130), &c_red);
        } else {
            const float cw = (mw - 48.0f - 2.0f * 12.0f) / static_cast<float>(n_strats);
            const float card_y = my + 118.0f;
            const float card_h = mh - 118.0f - 84.0f;
            auto pp_str = [](float v) -> std::wstring {
                const int p = static_cast<int>(std::lround(v * 100.0f));
                return std::wstring(p > 0 ? L"+" : L"") + std::to_wstring(p) + L" p.p.";
            };
            for (size_t s = 0; s < n_strats; ++s) {
                const auto& st = parl.debate_plenary_strategies[s];
                const float cx = mx + 24.0f + static_cast<float>(s) * (cw + 12.0f);
                const bool sel = (debate_plenary_sel == static_cast<int>(s));
                fill_grad_rect(g, sel ? Gdiplus::Color(255, 30, 52, 84) : Gdiplus::Color(255, 20, 30, 48),
                               Gdiplus::Color(255, 16, 24, 40), cx, card_y, cw, card_h, 8.0f);
                draw_round_rect(g, Gdiplus::Pen(sel ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 44, 64, 92),
                                               sel ? 2.0f : 1.0f), cx, card_y, cw, card_h, 8.0f);
                add_hitbox(cx, card_y, cw, card_h, ACT_DEBATE_PLENARY, static_cast<int>(s), 1);

                float ty = card_y + 12.0f;
                g.DrawString(utf8_w(st.name_pl).c_str(), -1, &f_h2,
                             Gdiplus::RectF(cx + 14, ty, cw - 28, 24.0f), nullptr, &c_gold);
                ty += 26.0f;
                g.DrawString(utf8_w(st.desc_pl).c_str(), -1, &f_small,
                             Gdiplus::RectF(cx + 14, ty, cw - 28, 52.0f), nullptr, &c_white);
                ty += 56.0f;

                // Koszt PC
                const std::wstring cost_line = L"Koszt: -" + std::to_wstring(st.pc_cost) + L" PC";
                g.DrawString(cost_line.c_str(), -1, &f_body, Gdiplus::PointF(cx + 14, ty), &c_green);
                ty += 20.0f;

                // Modyfikatory (punkty procentowe do bazowych szans silnika)
                g.DrawString(L"Modyfikatory do glosowania:", -1, &f_small, Gdiplus::PointF(cx + 14, ty), &c_muted);
                ty += 16.0f;
                struct Mod { const wchar_t* label; float val; };
                const Mod mods[5] = {
                    {L"Bunt wlasnego klubu", st.gov_rebel_chance},
                    {L"Przeloty z opozycji", st.opp_defection_chance},
                    {L"Korekta absencji",     st.absent_chance},
                    {L"Marza przeglosowania", st.pass_margin_bonus},
                    {L"Poprawki bez glos.",   st.amendment_accept_bonus},
                };
                for (const auto& m : mods) {
                    if (std::fabs(m.val) < 1e-6f) continue;
                    const std::wstring line = std::wstring(m.label) + L": " + pp_str(m.val);
                    const bool neg = m.val < 0.0f;
                    g.DrawString(line.c_str(), -1, &f_small, Gdiplus::PointF(cx + 18, ty),
                                 neg ? &c_red : &c_green);
                    ty += 15.0f;
                }
                ty += 4.0f;

                // Ryzyko
                if (st.scandal_chance > 0.0f || st.relation_hit != 0) {
                    char risk_buf[96];
                    std::snprintf(risk_buf, sizeof(risk_buf), "Ryzyko: skandal %.0f%% | relacje -%d",
                                  static_cast<double>(st.scandal_chance * 100.0), st.relation_hit);
                    g.DrawString(utf8_w(risk_buf).c_str(), -1, &f_small,
                                 Gdiplus::PointF(cx + 14, ty), &c_red);
                } else {
                    g.DrawString(L"Ryzyko: brak", -1, &f_small, Gdiplus::PointF(cx + 14, ty), &c_muted);
                }
            }
        }

        // Stopka: status uzycia + przyciski.
        const bool used = parl.debate_plenary_used;
        const bool has_active = parl.debate_plenary_active >= 0;
        int sel_cost = 0;
        if (debate_plenary_sel >= 0 &&
            debate_plenary_sel < static_cast<int>(parl.debate_plenary_strategies.size()))
            sel_cost = parl.debate_plenary_strategies[static_cast<size_t>(debate_plenary_sel)].pc_cost;
        const bool can_run = (!used && !has_active && debate_plenary_sel >= 0 &&
                              pc_in_game >= static_cast<float>(sel_cost));
        std::wstring confirm_lbl = used ? L"DEBATA (WYKONANA)"
                              : has_active ? L"DEBATA (AKTYWNA)"
                              : (L"PROWADZ DEBATĘ (-" + std::to_wstring(sel_cost) + L" PC)");
        draw_btn(g, mx + 24, my + mh - 56, 340, 44, confirm_lbl, ACT_DEBATE_PLENARY, 0, true, can_run, false, 2);
        draw_btn(g, mx + mw - 140, my + 14, 116, 28, L"ZAMKNIJ", ACT_DEBATE_PLENARY, 0, false, true, false, 3);
    }

    void render_rescue_coalition_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                       const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                       const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                       const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                       const Gdiplus::SolidBrush& c_red) {
        float mw = PANEL_W - 180.0f, mh = 560.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 21, 36)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 2.0f), mx, my, mw, mh, 12.0f);

        // PREZ-1: noc wynikow prezydenckich — wspoldzielony ekran WYB-2, bez drugiego ekranu wynikow.
        if (parl.presidential_night_active) {
            g.DrawString(L"WYBORY PREZYDENCKIE \u2014 WYNIKI", -1, &f_h2, Gdiplus::PointF(mx + 24.0f, my + 16.0f), &c_gold);
            draw_btn(g, mx + mw - 140, my + 14, 116, 28, L"ZAMKNIJ", ACT_ELECTION_NIGHT_CLOSE, 0, false, true);
            if (parl.presidential_night_runoff)
                // 1955/MID-5: chip z f_small zamiast f_h2 — naglowek f_h2 nachodzil na ZAMKNIJ.
                draw_clipped(g, L"TURA 2/2 \u2014 DOGRYWKA", f_small, c_gold,
                             mx + mw - 340.0f, my + 16.0f, 180.0f, 18.0f);
            char pn_buf[256];
            std::snprintf(pn_buf, sizeof(pn_buf),
                "Frekwencja: %.0f%%  |  Tryb: %s  |  PC: %.0f",
                parl.presidential_night_turnout,
                parl.presidential_head_selection == 0 ? "wybor bezposredni" :
                (parl.presidential_head_selection == 1 ? "glos parlamentu" : "nominacja mieszana"),
                pc_in_game);
            g.DrawString(utf8_w(pn_buf).c_str(), -1, &f_body, Gdiplus::PointF(mx + 24.0f, my + 52.0f), &c_white);
            // Pasek sondaży kandydatow w kolorach partii (jak podzial mandatow WYB-2).
            float bx = mx + 24.0f;
            const float bar_w = mw - 48.0f;
            float poll_sum = 0.0f;
            for (const auto& c : parl.presidential_night_results) poll_sum += std::max(0.5f, c.poll_pct);
            if (poll_sum > 0.0f) {
                for (const auto& c : parl.presidential_night_results) {
                    const parl::Party* cp = nullptr;
                    for (const auto& p : parl.parties) if (p.id == c.party_id) { cp = &p; break; }
                    const int col = cp ? cp->r : 120, cg = cp ? cp->g : 120, cb2 = cp ? cp->b : 120;
                    const float seg = bar_w * std::max(0.5f, c.poll_pct) / poll_sum;
                    g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, col, cg, cb2)), bx, my + 84.0f, seg, 14.0f);
                    bx += seg;
                }
            }
            float ry = my + 110.0f;
            int shown_n = 0;
            for (const auto& c : parl.presidential_night_results) {
                if (shown_n >= 6) break;
                const parl::Party* cp = nullptr;
                for (const auto& p : parl.parties) if (p.id == c.party_id) { cp = &p; break; }
                const bool won = (c.name == parl.presidential_night_winner_name &&
                                  c.party_name == parl.presidential_night_winner_party);
                fill_round_rect(g, Gdiplus::SolidBrush(won ? Gdiplus::Color(255, 24, 46, 34) : Gdiplus::Color(255, 22, 33, 52)),
                                mx + 24, ry, mw - 48, 40.0f, 6.0f);
                if (cp) {
                    Gdiplus::SolidBrush dot_br(Gdiplus::Color(255, cp->r, cp->g, cp->b));
                    g.FillEllipse(&dot_br, mx + 36, ry + 12, 14.0f, 14.0f);
                }
                g.DrawString(utf8_w(c.name + " (" + c.party_name + ")").c_str(), -1, &f_body,
                             Gdiplus::PointF(mx + 58, ry + 8), won ? &c_green : &c_white);
                wchar_t pline[96];
                std::swprintf(pline, 96, L"%d%%%s%s", static_cast<int>(c.poll_pct),
                              c.is_incumbent ? L"  [URZEDUJACY]" : L"",
                              (c.campaign_boost > 0.1f ? L"  bonus kampanii" : L""));
                g.DrawString(pline, -1, &f_body, Gdiplus::PointF(mx + mw - 260, ry + 8),
                             won ? &c_green : &c_muted);
                if (won) {
                    g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 34, 197, 94)),
                                    mx + mw - 120, ry + 10.0f, 96.0f, 18.0f);
                    g.DrawString(L"WYGRANA", -1, &f_small, Gdiplus::PointF(mx + mw - 112, ry + 12), &c_white);
                }
                ry += 44.0f;
                ++shown_n;
            }
            if (parl.presidential_night_results.empty() && !parl.presidential_night_winner_name.empty()) {
                g.DrawString(utf8_w("Nowa glow\u0105 panstwa: " + parl.presidential_night_winner_name +
                                    " (" + parl.presidential_night_winner_party + ")").c_str(),
                             -1, &f_body, Gdiplus::PointF(mx + 24, ry), &c_gold);
            }
            return;
        }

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
        const size_t n_calc = std::min<size_t>(8, parl.parties.size());
        const float cw_calc = (mw - 48.0f - 200.0f) / 4.0f;
        for (size_t pi = 0; pi < n_calc; ++pi) {
            const bool sel_c = (election_calc_mask & (1u << static_cast<unsigned>(pi))) != 0;
            if (sel_c) calc_seats += parl.parties[pi].seats;
            std::string clbl = parl.parties[pi].name.substr(0, 10) + ": " + std::to_string(parl.parties[pi].seats);
            const size_t row = pi / 4;
            const size_t col = pi % 4;
            draw_btn(g, mx + 24.0f + static_cast<float>(col) * (cw_calc + 4.0f), my + 64.0f + row * 26.0f, cw_calc, 20.0f,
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
        // --- WYB-2: oficjalny podzial mandatow + frekwencja + ordynacja ---
        if (!parl.election_results_history.empty()) {
            const auto& er = parl.election_results_history.back();
            // Pasek mandatow w kolorach partii.
            {
                float bx = mx + 24.0f;
                const float bar_w = mw - 48.0f;
                int seats_total = 0;
                for (const auto& s : er.seats) seats_total += s.second;
                if (seats_total > 0) {
                    std::map<std::string, int> seat_map;
                    for (const auto& s : er.seats) seat_map[s.first] = s.second;
                    for (const auto& p : parl.parties) {
                        auto it = seat_map.find(p.id);
                        if (it == seat_map.end() || it->second <= 0) continue;
                        const float seg = bar_w * static_cast<float>(it->second) / static_cast<float>(seats_total);
                        g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, p.r, p.g, p.b)), bx, cy, seg, 14.0f);
                        bx += seg;
                    }
                }
                // Obrys wiekszosci (polowa panelu).
                g.DrawLine(&Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 1.2f),
                           mx + 24.0f + bar_w * 0.5f, cy - 2.0f, mx + 24.0f + bar_w * 0.5f, cy + 16.0f);
            }
            cy += 18.0f;
            char res_buf[256];
            int seats_total = 0;
            for (const auto& s : er.seats) seats_total += s.second;
            const wchar_t* ord = (er.system_used == 0) ? L"D'HONDT" : (er.system_used == 1 ? L"SAINTE-LAGUË" : L"JOW");
            std::snprintf(res_buf, sizeof(res_buf),
                "OFICJALNY PODZIAL MANDATOW: %d  |  FREKWENCJA: %.0f%%  |  ORDYNACJA: ", seats_total, er.turnout_pct);
            g.DrawString(utf8_w(res_buf).c_str(), -1, &f_small, Gdiplus::PointF(mx + 24.0f, cy), &c_white);
            Gdiplus::RectF ord_bounds;
            g.MeasureString(utf8_w(res_buf).c_str(), -1, &f_small, Gdiplus::PointF(0.0f, 0.0f), &ord_bounds);
            g.DrawString(ord, -1, &f_small,
                         Gdiplus::PointF(mx + 24.0f + ord_bounds.Width, cy), &c_muted);
            if (er.was_override) {
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 245, 184, 56)),
                                mx + mw - 250.0f, cy - 2.0f, 226.0f, 16.0f);
                g.DrawString(L"WYNIK ZMODYFIKOWANY (NEGOCJACJE)", -1, &f_small,
                             Gdiplus::PointF(mx + mw - 246.0f, cy), &c_gold);
            }
            cy += 20.0f;
        } else {
            cy += 4.0f;
        }

        if (parl.formation_phase != parl::FormationPhase::NONE &&
            parl.formation_phase != parl::FormationPhase::COMPLETE) {
            render_formation_panel(g, parl, pc_in_game, mx, cy, mw, my + mh - 60.0f - cy,
                                   f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        } else {
            if (parl.forming_has_majority) {
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 46, 36)), mx + 24.0f, cy, mw - 48.0f, 54.0f, 8.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 34, 197, 94), 1.4f), mx + 24.0f, cy, mw - 48.0f, 54.0f, 8.0f);
                g.DrawString(L"Samodzielna wi\u0119kszo\u015b\u0107 parlamentarna — mo\u017cesz od razu obj\u0105\u0107 rz\u0105dy.", -1, &f_body,
                             Gdiplus::PointF(mx + 38.0f, cy + 16.0f), &c_green);
                draw_btn(g, mx + mw - 260.0f, cy + 9.0f, 220.0f, 36.0f, L"UTW\u00d3RZ RZ\u0104D WI\u0118KSZO\u015aCIOWY",
                         ACT_FORM_MAJORITY, 0, true, true);
                cy += 64.0f;
            }

            // E3: pager for coalition offers - 2 columns x 3 rows = 6 offers per page
            const int offers_per_page = 6;
            const int total_pages = (static_cast<int>(parl.rescue_offers.size()) + offers_per_page - 1) / offers_per_page;
            const int start_idx = rescue_offers_page * offers_per_page;
            const int end_idx = std::min(start_idx + offers_per_page, static_cast<int>(parl.rescue_offers.size()));
            
            // Draw pager info
            if (total_pages > 1) {
                wchar_t page_info[64];
                std::swprintf(page_info, 64, L"Oferty %d-%d z %d", 
                    start_idx + 1, end_idx, static_cast<int>(parl.rescue_offers.size()));
                g.DrawString(page_info, -1, &f_small, Gdiplus::PointF(mx + 24.0f, cy - 24.0f), &c_muted);
            }
            
            int shown = 0;
            for (int i = start_idx; i < end_idx; ++i, ++shown) {
                const auto& off = parl.rescue_offers[i];
                const int col = shown % 2;
                const int row = shown / 2;
                const float card_w = (mw - 48.0f - 16.0f) / 2.0f;
                const float card_x = mx + 24.0f + col * (card_w + 8.0f);
                const float card_y = cy + row * 68.0f;
                
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 23, 33, 54)), card_x, card_y, card_w, 60.0f, 8.0f);
                draw_round_rect(g, Gdiplus::Pen(off.failed ? Gdiplus::Color(255, 185, 28, 28) : Gdiplus::Color(255, 51, 70, 102), 1.1f),
                                card_x, card_y, card_w, 60.0f, 8.0f);

                g.DrawString(utf8_w(off.label).c_str(), -1, &f_body, Gdiplus::PointF(card_x + 14.0f, card_y + 8.0f), &c_white);
                char det[192];
                std::snprintf(det, sizeof(det),
                    "%d/%d mand. | %d PC | %d%% | -%d stab.",
                    off.combined_seats, parl.total_seats, off.pc_cost, off.success_pct, off.start_stability_penalty);
                g.DrawString(utf8_w(det).c_str(), -1, &f_small, Gdiplus::PointF(card_x + 14.0f, card_y + 34.0f),
                             off.failed ? &c_red : &c_green);

                bool can_try = !off.attempted && !off.failed && parl.rescue_attempts_left > 0 && pc_in_game >= 4.0f;
                draw_btn(g, card_x + card_w - 190.0f, card_y + 12.0f, 170.0f, 36.0f,
                         off.failed ? L"ODRZUCILI" : L"NEGOCJUJ",
                         ACT_FORM_NEGOTIATE, i, true, can_try);
            }
            cy += ((end_idx - start_idx + 1) / 2) * 68.0f;
            
            // Draw pager buttons
            if (total_pages > 1) {
                const float pager_y = cy + 4.0f;
                if (rescue_offers_page > 0) {
                    draw_btn(g, mx + 24.0f, pager_y, 80.0f, 30.0f, L"< POPRZEDNIA", ACT_RESCUE_PAGE_PREV, 0, true, true);
                }
                if (rescue_offers_page < total_pages - 1) {
                    draw_btn(g, mx + mw - 104.0f, pager_y, 80.0f, 30.0f, L"NAST\u0118PNA >", ACT_RESCUE_PAGE_NEXT, 0, true, true);
                }
                cy += 38.0f;
            }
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
        while (assigned > total) {
            bool moved = false;
            for (int r = 0; r < rows && assigned > total; ++r) {
                if (row_counts[r] > 1) { row_counts[r]--; assigned--; moved = true; }
            }
            if (!moved) break; // every row already at 1 seat: nothing left to trim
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
        Gdiplus::StringFormat sf_leg;
        sf_leg.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_leg.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        float ly = y + h - 76.0f;
        if (show_votes) {
            std::wstring leg = L"G\u0141OSY:  ZA " + std::to_wstring(za_c) +
                               L"   |   PRZECIW " + std::to_wstring(ag_c) +
                               L"   |   WSTRZ. " + std::to_wstring(ab_c) +
                               L"   |   Bia\u0142a obw\u00f3dka: Bunt   |   Z\u0142ota: Minister";
            draw_clipped(g, leg, f_small, c_white, x + 4, ly + 2.0f, w - 8.0f, 15.0f);
        } else {
            float lx = x;
            for (const auto& p : parl.parties) {
                if (p.seats <= 0) continue;
                if (ly > y + h - 61.0f) break;
                Gdiplus::SolidBrush pb(Gdiplus::Color(255, p.r, p.g, p.b));
                g.FillRectangle(&pb, lx, ly + 4.0f, 10.0f, 10.0f);
                std::wstring lbl = utf8_w(p.name.substr(0, 14) + " (" + std::to_string(p.seats) + ")");
                g.DrawString(lbl.c_str(), -1, &f_small, Gdiplus::RectF(lx + 13.0f, ly + 1.0f, 133.0f, 15.0f), &sf_leg, &c_muted);
                lx += 148.0f;
                if (lx > x + w - 120.0f) { lx = x; ly += 16.0f; }
            }
            if (parl.vacant_seats > 0 && ly <= y + h - 61.0f) {
                Gdiplus::Pen vp(Gdiplus::Color(255, 100, 116, 139), 1.4f);
                g.DrawEllipse(&vp, lx, ly + 4.0f, 10.0f, 10.0f);
                std::wstring vlbl = L"WAKATY (" + std::to_wstring(parl.vacant_seats) + L")";
                g.DrawString(vlbl.c_str(), -1, &f_small, Gdiplus::RectF(lx + 13.0f, ly + 1.0f, 133.0f, 15.0f), &sf_leg, &c_muted);
            }
        }

        // MP inspector strip along bottom of Hemicycle pane
        int show_idx = (hovered_mp >= 0 && hovered_mp < active_total) ? hovered_mp : ((selected_mp >= 0 && selected_mp < active_total) ? selected_mp : -1);
        if (show_idx >= 0) {
            const auto& mp = parl.mps[show_idx];
            float iy = y + h - 44.0f;
            fill_grad_rect(g, Gdiplus::Color(255, 24, 38, 62), Gdiplus::Color(255, 17, 26, 44), x, iy, w, 42.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 52, 82, 122), 1.0f), x, iy, w, 42.0f, 6.0f);
            std::string pname = mp.party_id;
            auto pit = pmap.find(mp.party_id);
            if (pit != pmap.end()) pname = pit->second->name;
            std::wstring info = utf8_w(mp.name + "  [" + pname + " \u2022 " + mp.constituency + "]  Lojalno\u015b\u0107: " +
                                       std::to_string(static_cast<int>(mp.loyalty * 100.0f)) + "%");
            if (mp.is_minister) info += L"  |  " + utf8_w(mp.portfolio);
            g.DrawString(info.c_str(), -1, &f_small, Gdiplus::RectF(x + 10, iy + 4, w - 20.0f, 16.0f), &sf_leg, &c_gold);
            std::wstring sub = parl.last_result.valid
                ? utf8_w(mp.faction + "  \u2022  " + mp.last_reason)
                : utf8_w(mp.faction + "  \u2022  Kliknij kropke posla, aby zobaczyc szczegoly.");
            g.DrawString(sub.c_str(), -1, &f_small, Gdiplus::RectF(x + 10, iy + 22, w - 20.0f, 16.0f), &sf_leg, &c_muted);
        }
    }

    void render_tab_legislation(Gdiplus::Graphics& g, parl::ParliamentEngine& parl, float pc_in_game,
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
            render_tab_senate(g, parl, pc_in_game, lx, by, lw, bh - 40.0f, rx, rw, f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return;
        }
        g.DrawString(L"SALA SEJMOWA (HEMICYKL)", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        draw_btn(g, lx + lw - 202, by + 8, 186, 28,
            color_by_votes ? L"Widok: WYNIK G\u0141OSOWANIA" : L"Widok: PARTIE", ACT_HEMICYCLE_MODE);
        // Wyraźne powiadomienie: ustawa przeszla Sejm i czeka na glosowanie
        // w Senacie. Nie przelaczamy widoku automatycznie. Liczone PRZED
        // rysowaniem hemicyklu, bo baner rezerwuje 26 px nad arena.
        int senate_waiting = 0;
        for (const auto& b : parl.bills)
            if (b.stage == parl::BillStage::UPPER_HOUSE) ++senate_waiting;
        const float hem_y = by + 42.0f + (senate_waiting > 0 ? 26.0f : 0.0f);
        const float hem_h = bh - 116.0f - (senate_waiting > 0 ? 26.0f : 0.0f);
        draw_hemicycle(g, parl, lx + 16, hem_y, lw - 32, hem_h, f_small, c_white, c_muted, c_gold);
        if (senate_waiting > 0) {
            const float nby = by + 42.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(232, 76, 29, 29)),
                            lx + 16.0f, nby, lw - 32.0f, 24.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 250, 204, 21), 1.4f),
                            lx + 16.0f, nby, lw - 32.0f, 24.0f, 6.0f);
            std::wstring notice = L"\u26a0 " + std::to_wstring(senate_waiting) +
                L" USTAW CZEKA W SENACIE \u2014 KLIKNIJ \"SENAT\", ABY GLOSOWAC";
            g.DrawString(notice.c_str(), -1, &f_small,
                         Gdiplus::RectF(lx + 22.0f, nby + 3.0f, lw - 44.0f, 18.0f), sf_center_.get(), &c_gold);
            add_hitbox(lx + 16.0f, nby, lw - 32.0f, 24.0f, ACT_LEG_CHAMBER, 1);
        }
        // GLOS-4: pas statusu sesji sejmu z porzadkiem dziennym (read-only).
        {
            const auto& sb = parl.session_bill_ids;
            if (parl.session_current_idx >= 0 && parl.session_current_idx < static_cast<int>(sb.size())) {
                std::string cur_title = sb[static_cast<size_t>(parl.session_current_idx)];
                for (const auto& b : parl.bills)
                    if (b.bill_id == cur_title) { cur_title = b.title; break; }
                char sess_buf[256];
                std::snprintf(sess_buf, sizeof(sess_buf), "SESJA: debata nad %s (poz. %d/%d) | KWORUM: %d/%d%s",
                    shortened_utf8(cur_title, 42).c_str(), parl.session_current_idx + 1,
                    static_cast<int>(sb.size()), parl.session_quorum_present, parl.total_seats,
                    parl.session_filibuster ? " | FILIBUSTER: +1 tura" : "");
                g.DrawString(utf8_w(sess_buf).c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + 16, by + bh - 70), parl.session_filibuster ? &c_red : &c_gold);
            } else {
                const std::wstring sess_idle = L"SESJA SEJMU: brak aktywnej sesji (kolejna za " +
                    std::to_wstring(std::max(0, parl.session_next_turn - parl.turn)) + L" t.).";
                g.DrawString(sess_idle.c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + 16, by + bh - 70), &c_muted);
            }
        }
        draw_clipped(g, utf8_w(parl.leader_of_opposition_label() + "  |  " + parl.sejm_marshal_label()),
                     f_small, c_gold, lx + 16, by + bh - 46, lw - 32, 16.0f);
        if (!parl.pending_interpellations.empty()) {
            draw_clipped(g, utf8_w(parl.pending_interpellations[0]), f_small, c_white, lx + 16, by + bh - 23, lw - 180, 16.0f);
            draw_btn(g, lx + lw - 166, by + bh - 26, 74, 22, L"ODPOW.", ACT_ANSWER_INTERP, 0, true, true, false, 1);
            draw_btn(g, lx + lw - 86, by + bh - 26, 74, 22, L"ODRZU\u0106", ACT_ANSWER_INTERP, 0, false, true, false, 0);
        } else {
            draw_clipped(g, utf8_w(parl.opposition_stance_summary()), f_small, c_muted, lx + 16, by + bh - 23, lw - 32, 16.0f);
        }

        g.DrawString(L"PROJEKTY USTAW W SEJMIE", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        // P2: Inicjatywy obywatelskie - przycisk z licznikiem aktywnych inicjatyw
        const int active_ci_count = static_cast<int>(parl.active_civic_initiatives.size());
        draw_btn(g, rx + rw - 268.0f, by + 8, 140.0f, 28.0f,
                 (L"INICJATYWY (" + std::to_wstring(active_ci_count) + L")"),
                 ACT_CIVIC_INITIATIVES_OPEN, 0, false, true);
        // SP-3: debata plenarna - otwiera modal strategii (stan aktywny tez widoczny w modalu)
        draw_btn(g, rx + rw - 420.0f, by + 8, 140.0f, 28.0f,
                 parl.debate_plenary_active >= 0 ? L"DEBATA (AKTYWNA)" : L"DEBATA PLENARNA",
                 ACT_DEBATE_PLENARY, 0, false, true, false, 0);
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
            Gdiplus::StringFormat sf_bt;
            sf_bt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_bt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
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
                    : (bill.type == parl::BillType::NATIONAL_PROGRAM ? L"PROGRAM"
                    : (bill.type == parl::BillType::WAR_DECLARATION ? L"WOJNA"
                    : (bill.type == parl::BillType::CONSTITUTIONAL_REFORM ? L"USTR\u00d3J"
                    : (bill.type == parl::BillType::AMEND_POLICY ? L"ZMIANA" : L"NOWA"))))))));
                Gdiplus::Color tag_col = (bill.type == parl::BillType::REPEAL_POLICY ||
                                          bill.type == parl::BillType::IMPEACH_PRESIDENT ||
                                          bill.type == parl::BillType::IMPEACH_PM) ? Gdiplus::Color(255, 210, 62, 62)
                    : (bill.type == parl::BillType::NEW_CONSTITUTION || bill.type == parl::BillType::CONSTITUTIONAL_REFORM ? Gdiplus::Color(255, 168, 85, 247)
                    : (bill.type == parl::BillType::NATIONAL_PROGRAM ? Gdiplus::Color(255, 42, 180, 196)
                    : (bill.type == parl::BillType::WAR_DECLARATION ? Gdiplus::Color(255, 190, 40, 40)
                    : (bill.type == parl::BillType::AMEND_POLICY ? Gdiplus::Color(255, 36, 136, 206) : Gdiplus::Color(255, 34, 174, 106)))));
                fill_round_rect(g, Gdiplus::SolidBrush(tag_col), rx + 20, ry + 4, 62.0f, 16.0f, 4.0f);
                g.DrawString(btag, -1, f_tag_.get(), Gdiplus::RectF(rx + 20, ry + 4, 62.0f, 16.0f), sf_center_.get(), &c_white);

                std::wstring stg_badge;
                if (bill.staged_draft || bill.stage == parl::BillStage::DRAFT) {
                    stg_badge = L"PROJEKT / TURA " + std::to_wstring(bill.proposed_turn);
                } else if (bill.stage == parl::BillStage::VOTING) {
                    stg_badge = L"DO GŁOSOWANIA";
                } else if (bill.stage == parl::BillStage::COMMITTEE) {
                    stg_badge = L"W KOMISJI: " + utf8_w(parl.committee_display_name(bill.committee_id)) +
                        (bill.committee_turns_remaining > 0
                             ? L" (" + std::to_wstring(bill.committee_turns_remaining) + L"t)"
                             : L"");
                } else if (bill.stage == parl::BillStage::REFERENDUM) {
                    stg_badge = L"REFERENDUM: " + std::to_wstring(bill.referendum_turns_left) + L"t kampanii";
                } else {
                    stg_badge = (bill.stage == parl::BillStage::SCHEDULED) ? L"ZAPLANOWANE" : L"OBRADY";
                }

                std::wstring bt = utf8_w(bill.title);
                g.DrawString(bt.c_str(), -1, &f_body, Gdiplus::RectF(rx + 88, ry + 3, rw - 112.0f, 17.0f), &sf_bt, &c_white);
                std::string bsub_s = "Cel: " + std::to_string(static_cast<int>(std::lround(bill.target_slider * 100.0f))) +
                                     "% | " + std::to_string(bill.original_impl_turns) + "t | " +
                                     std::to_string(bill.pc_spent) + " PC";
                if (bill.type == parl::BillType::NEW_POLICY || bill.type == parl::BillType::AMEND_POLICY ||
                    bill.type == parl::BillType::REPEAL_POLICY) {
                    float cost_delta = 0.0f, income_delta = 0.0f;
                    if (parl.estimate_policy_finances(bill.policy_id, bill.current_slider, bill.target_slider,
                                                      cost_delta, income_delta)) {
                        auto signed_amount = [](float amount) {
                            const long rounded = std::lround(amount);
                            return std::string(rounded > 0 ? "+" : "") + std::to_string(rounded);
                        };
                        bsub_s += " | finanse szac.: koszt " + signed_amount(cost_delta) +
                                  " / dochod " + signed_amount(income_delta);
                    }
                }
                if (!bill.amendment_note.empty())
                    bsub_s += " | " + bill.amendment_note;
                std::wstring bsub_w = stg_badge + L"  \u2022  " + utf8_w(bsub_s);
                Gdiplus::StringFormat sf_bill_sub;
                sf_bill_sub.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
                sf_bill_sub.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
                g.DrawString(bsub_w.c_str(), -1, &f_small,
                             Gdiplus::RectF(rx + 22, ry + 21, rw - 42, 16), &sf_bill_sub, &c_gold);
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
            draw_clipped(g, utf8_w(pg_line), f_small, c_muted, rx + 16, amy - 17.0f, rw - 32.0f, 15.0f);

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
                std::wstring am_hdr = L"POPRAWKI (-2 PC, " + std::to_wstring(sel_b.amendments_applied) + L"/3)  |  POSLELSKIE (-1 PC, runda " +
                    std::to_wstring(sel_b.is_opposition_bill ? sel_b.opp_floor_amend_used : sel_b.floor_rounds_used) +
                    L"/" + std::to_wstring(sel_b.is_opposition_bill ? 1 : 2) + L")  |  Prognoza -10%: " +
                    (diff_m10 >= 0 ? L"+" : L"") + std::to_wstring(diff_m10) + L" ZA, +10%: " +
                    (diff_p10 >= 0 ? L"+" : L"") + std::to_wstring(diff_p10) + L" ZA";
                draw_clipped(g, am_hdr, f_small, c_gold, rx + 16, amy, rw - 32.0f, 14.0f);
                float aw = (rw - 32.0f - 25.0f) / 6.0f;
                bool can_am = (sel_b.amendments_applied < 3);
                draw_btn(g, rx + 16, amy + 16, aw, 22, L"-10%", ACT_AMEND_BILL, 0, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5), amy + 16, aw, 22, L"-5%", ACT_AMEND_BILL, 1, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 2, amy + 16, aw, 22, L"Komp.", ACT_AMEND_BILL, 2, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 3, amy + 16, aw, 22, L"+5%", ACT_AMEND_BILL, 3, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 4, amy + 16, aw, 22, L"+10%", ACT_AMEND_BILL, 4, false, can_am);
                draw_btn(g, rx + 16 + (aw + 5) * 5, amy + 16, aw, 22, sel_b.fast_track ? L"PILNA[OK]" : L"PILNA(-3)", ACT_FAST_TRACK, 0, true, !sel_b.fast_track);
            }

            // GLOS-1: poprawki poselskie na sali (1 PC, limit 2 rund / 1 dla projektow opozycji)
            {
                const int fr_cap = sel_b.is_opposition_bill ? 1 : 2;
                const int fr_used = sel_b.is_opposition_bill ? sel_b.opp_floor_amend_used : sel_b.floor_rounds_used;
                float fw = (rw - 32.0f - 25.0f) / 5.0f;
                const bool can_fl = (fr_used < fr_cap);
                const wchar_t* fl_labels[5] = {L"-10%", L"-5%", L"Komp.", L"+5%", L"+10%"};
                for (int fk = 0; fk < 5; ++fk)
                    draw_btn(g, rx + 16 + (fw + 5) * fk, amy + 42, fw, 20, fl_labels[fk], ACT_FLOOR_AMEND, fk, false, can_fl);
            }

            // GLOS-2: lobbing per-ustawa (deterministyczna oferta grupy nacisku)
            float lobby_bottom = amy + 66.0f;
            {
                auto& lob = parl.get_bill_lobbying(sel_b);
                const auto lob_pgs = parl.compute_pressure_groups(sel_b);
                float lby = amy + 66.0f;
                if (lob.offer_group_idx >= 0 && lob.offer_group_idx < static_cast<int>(lob_pgs.size()) &&
                    lob.applied_for_pct == 0 && !lob.offer_declined) {
                    const auto& lpg = lob_pgs[lob.offer_group_idx];
                    std::string lob_line = "LOBBING: " + lpg.name + " ("
                        + std::string(lpg.stance > 0 ? "za" : "przeciw") + ") oferuje +"
                        + std::to_string(lob.offer_pct) + "% ZA za " + std::to_string(lob.offer_cost_pc)
                        + " PC, ryzyko skandalu " + std::to_string(lob.scandal_risk) + "%";
                    draw_clipped(g, utf8_w(lob_line), f_small, c_gold, rx + 16, lby, rw - 32.0f, 14.0f);
                    float lw2 = (rw - 32.0f - 12.0f) / 3.0f;
                    draw_btn(g, rx + 16, lby + 16, lw2, 20, L"PRZYJMIJ", ACT_LOBBY_ACCEPT, 0, true,
                             pc_in_game >= static_cast<float>(lob.offer_cost_pc));
                    draw_btn(g, rx + 16 + (lw2 + 6), lby + 16, lw2, 20, L"ODRZUC", ACT_LOBBY_DECLINE, 0, false, true);
                    draw_btn(g, rx + 16 + (lw2 + 6) * 2, lby + 16, lw2, 20, L"KONTRLOBBING (-3 PC)", ACT_LOBBY_COUNTER,
                             0, false, pc_in_game >= 3.0f && !lob.counter_used);
                    lobby_bottom = lby + 40.0f;
                } else if (lob.applied_for_pct > 0 || lob.applied_against_soft > 0 || lob.offer_declined) {
                    std::wstring lob_state = L"LOBBING: ";
                    if (lob.applied_for_pct > 0)
                        lob_state += L"przyjety (+" + std::to_wstring(lob.applied_for_pct) + L"% ZA)  ";
                    if (lob.applied_against_soft > 0)
                        lob_state += L"kontrlobbing (-" + std::to_wstring(lob.applied_against_soft) + L"% PRZEC.)  ";
                    if (lob.offer_declined) lob_state += L"oferta odrzucona";
                    draw_clipped(g, lob_state, f_small, c_muted, rx + 16, lby + 4, rw - 32.0f, 15.0f);
                    lobby_bottom = lby + 22.0f;
                }
            }

            // P5: panel REFERENDUM dla wybranej ustawy (kampania / odslona stanu).
            {
                const auto& rr = parl.referendum_rules;
                const bool in_ref = (sel_b.stage == parl::BillStage::REFERENDUM);
                const bool can_start_ref =
                    !sel_b.requires_referendum && !sel_b.is_opposition_bill &&
                    (sel_b.stage == parl::BillStage::NEGOTIATION || sel_b.stage == parl::BillStage::DRAFT) &&
                    (sel_b.type == parl::BillType::NEW_POLICY || sel_b.type == parl::BillType::AMEND_POLICY ||
                     sel_b.type == parl::BillType::REPEAL_POLICY) &&
                    (!sel_b.proposer_party_id.empty() && sel_b.proposer_party_id == parl.player_party_id);
                if (in_ref || can_start_ref) {
                    float rby = lobby_bottom + 6.0f;
                    const float bar_w = rw - 32.0f - 90.0f;
                    const float sup_pct = std::clamp(sel_b.referendum_support, 0.0f, 100.0f) / 100.0f;
                    const float out_pct = std::clamp(sel_b.referendum_turnout, 0.0f, 100.0f) / 100.0f;
                    auto draw_pct_bar = [&](float byy, const wchar_t* lbl, float pct, const wchar_t* val) {
                        g.DrawString(lbl, -1, &f_small, Gdiplus::PointF(rx + 16, byy + 1), &c_muted);
                        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)),
                                        rx + 150, byy, bar_w, 9.0f, 4.0f);
                        const bool ok = pct * 100.0f >= static_cast<float>(rr.success_threshold_pct);
                        fill_round_rect(g, Gdiplus::SolidBrush(ok ? Gdiplus::Color(255, 42, 174, 106)
                                                                : Gdiplus::Color(255, 239, 68, 68)),
                                        rx + 150, byy, std::max(4.0f, bar_w * pct), 9.0f, 4.0f);
                        g.DrawString(val, -1, &f_small, Gdiplus::PointF(rx + 150 + bar_w + 8, byy + 1),
                                     ok ? &c_green : &c_red);
                    };
                    wchar_t sup_val[48], out_val[48];
                    std::swprintf(sup_val, 48, L"%.0f%%", sel_b.referendum_support);
                    std::swprintf(out_val, 48, L"%.0f%%", sel_b.referendum_turnout);
                    if (in_ref) {
                        draw_pct_bar(rby, L"Poparcie:", sup_pct, sup_val);
                        draw_pct_bar(rby + 14, L"Frekwencja:", out_pct, out_val);
                        std::wstring prog = L"Kampania: " + std::to_wstring(sel_b.referendum_turns_left) +
                            L" / " + std::to_wstring(rr.campaign_turns) + L" tur do glosowania";
                        g.DrawString(prog.c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, rby + 30), &c_gold);
                        float bw2 = (rw - 32.0f - 12.0f) / 2.0f;
                        draw_btn(g, rx + 16, rby + 46, bw2, 22,
                                 (L"WESPRZYJ (+" + std::to_wstring(rr.boost_support) + L", -" +
                                  std::to_wstring(rr.boost_pc) + L" PC)"),
                                 ACT_REFERENDUM_BOOST, 0, false,
                                 !sel_b.referendum_boost_used && pc_in_game >= static_cast<float>(rr.boost_pc));
                        g.DrawString(sel_b.referendum_boost_used ? L"(boost wykorzystany)" : L"",
                                     -1, &f_small, Gdiplus::PointF(rx + 16 + bw2 + 12, rby + 50), &c_muted);
                        rby += 74.0f;
                    } else {
                        g.DrawString(utf8_w("Referendum: prog " + std::to_string(rr.success_threshold_pct) +
                                             "% poparcia, koszt " + std::to_string(rr.pc_cost) + " PC").c_str(),
                                     -1, &f_small, Gdiplus::PointF(rx + 16, rby + 2), &c_muted);
                        draw_btn(g, rx + 16, rby + 20, 220, 24,
                                 (L"START REFERENDUM (-" + std::to_wstring(rr.pc_cost) + L" PC)"),
                                 ACT_REFERENDUM_START, 0, true,
                                 pc_in_game >= static_cast<float>(rr.pc_cost));
                        rby += 52.0f;
                    }
                    lobby_bottom = rby;
                }
            }

            // Inline Negotiations inside Tab 0 (USTAWY) OR Block Card.
            // Karta blokady przypieta do dolu panelu (min), zeby przy niskim
            // oknie nie znikala cicho - tylko schodzi w gore, z 28 px zapasu
            // przed karta prognozy weta (pby). UX-F0: ngy kotwiczone od dołu
            // bloku lobbingu, nie od stalego amy+104.
            float ngy = std::max(amy + 104.0f, lobby_bottom + 8.0f);
            const float pby = by + bh - 208.0f;
            ngy = std::min(ngy, pby - 68.0f);
            if (ngy + (has_block_card ? 40.0f : 38.0f) <= pby - 28.0f) {
            if (has_block_card) {
                fill_grad_rect(g, Gdiplus::Color(255, 76, 26, 22), Gdiplus::Color(255, 58, 28, 16), rx + 14, ngy, rw - 28, 40.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 1.6f), rx + 14, ngy, rw - 28, 40.0f, 6.0f);
                std::wstring blk_w = utf8_w(prev.block_reason);
                draw_clipped(g, blk_w, f_small, c_gold, rx + 22, ngy + 4, rw - 44, 32.0f);
            } else {
                auto deals = parl.suggest_deals_for_bill(sel_b);
                draw_clipped(g, std::wstring(L"NEGOCJACJE (UST\u0118PSTWA DLA WYBRANEJ USTAWY):"), f_small, c_muted, rx + 16, ngy, rw - 32.0f, 14.0f);
                if (deals.empty()) {
                    g.DrawString(L"Brak pilnych ofert dla tej ustawy (wi\u0119cej opcji w zak\u0142adce DYSCYPLINA).", -1, &f_small, Gdiplus::PointF(rx + 16, ngy + 16), &c_muted);
                } else {
                    float dw = (rw - 36.0f) * 0.5f;
                    for (int di = 0; di < std::min(2, static_cast<int>(deals.size())); ++di) {
                        const auto& d = deals[di];
                        draw_btn(g, rx + 16 + di * (dw + 6.0f), ngy + 16.0f, dw, 24.0f, utf8_w(d.label), ACT_APPLY_AI_DEAL,
                                 d.party_idx, false, pc_in_game >= static_cast<float>(d.cost_pc), false, static_cast<int>(d.type));
                    }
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
            auto vrisk = parl.estimate_veto_risk(sel_b);
            if (vrisk.prob_pct > 0) {
                std::wstring vwarn = L"WETO GP (" + std::to_wstring(vrisk.prob_pct) + L"%): " + utf8_w(vrisk.reason);
                draw_clipped(g, vwarn, f_small, vrisk.prob_pct >= 50 ? c_red : c_gold,
                             rx + 16, pby - 18.0f, rw - 32.0f, 16.0f);
            }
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
            // Silnik liczy progi kwalifikowane od glos ZA+PRZECIW (wstrzymania nie
            // licza sie do dzielnika), a zwykla wiekszosc to ZA > PRZECIW.
            const int cast_for_against = std::max(1, prev.for_votes + prev.against_votes);
            int need_votes = static_cast<int>(std::ceil(static_cast<float>(cast_for_against) * need_frac));
            if (!pres_office && eff_rule == parl::MajorityRule::ABS_MAJORITY)
                need_votes = (prev.total_seats / 2) + 1;
            else if (!pres_office && eff_rule == parl::MajorityRule::SIMPLE)
                need_votes = prev.against_votes + 1;
            const float thr_frac = std::clamp(static_cast<float>(need_votes) / totf, 0.0f, 1.0f);
            float mx = bar_x + bar_w * thr_frac;
            Gdiplus::Pen tpen(Gdiplus::Color(255, 255, 255, 255), 2.2f);
            g.DrawLine(&tpen, mx, gy - 3.0f, mx, gy + 23.0f);
            g.DrawString((std::wstring(L"Pr\u00f3g wg Konstytucji: ") + rtxt).c_str(), -1, &f_small, Gdiplus::RectF(bar_x + 4.0f, pby + 45.0f, rw - 36.0f, 16.0f), &sf_pt, &c_white);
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
        bool is_referendum = (has_sel_bill && parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::REFERENDUM); // P5
        bool is_scheduled = (has_sel_bill && (parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::SCHEDULED ||
            parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::COMMITTEE ||
            parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::READING2 ||
            parl.bills[bill_rows_[selected_bill]].stage == parl::BillStage::UPPER_HOUSE));
        std::wstring vote_lbl = is_committeed
            ? L"KOMISJA (N+1)"
            : is_referendum ? L"REFERENDUM W TOKU"
            : L"PRZEG\u0141OSUJ W SEJMIE";
        if (has_sel_bill) {
            const auto& sb_ref = parl.bills[bill_rows_[selected_bill]];
            draw_clipped(g, utf8_w(parl::ParliamentEngine::committee_name(sb_ref.committee_id)),
                         f_small, c_muted, rx + 18, by + bh - 137.0f, rw - 200.0f, 15.0f);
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
                 ACT_VOTE_BILL, 0, !is_committeed && !is_referendum,
                 has_sel_bill && !is_committeed && !is_referendum);
    }

    void render_tab_coalition(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                              float lx, float by, float lw, float bh, float rx, float rw,
                              const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                              const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                              const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                              const Gdiplus::SolidBrush& c_red) {
        draw_clipped(g, L"PARTIE POLITYCZNE W SEJMIE", f_h2, c_gold, lx + 16, by + 12, lw - 452, 22.0f);
        draw_btn(g, lx + lw - 436, by + 8, 200, 30, L"ROZWI\u0104\u017b SEJM (WYBORY)", ACT_DISSOLVE_PARL, 0, false, true);
        draw_btn(g, lx + lw - 226, by + 8, 210, 30, L"LOSUJ MANDATY SEJMU (-8 PC, 1x/kad.)", ACT_REROLL_SEATS);
        float ow = (lw - 44.0f) / 3.0f;
        draw_btn(g, lx + 14, by + bh - 34, ow, 26, L"D'HONDT (5%)", ACT_ELECTORAL_SYS, 0, parl.electoral_system == parl::ElectoralSystem::DHONDT, true);
        draw_btn(g, lx + 22 + ow, by + bh - 34, ow, 26, L"SAINTE-LAGU\u00cb (5%)", ACT_ELECTORAL_SYS, 1, parl.electoral_system == parl::ElectoralSystem::SAINTE_LAGUE, true);
        draw_btn(g, lx + 30 + 2 * ow, by + bh - 34, ow, 26, L"JOW (FPTP)", ACT_ELECTORAL_SYS, 2, parl.electoral_system == parl::ElectoralSystem::FPTP, true);
        {
            // Wiersz 1: akcje kampanii (WYB-3: + MOBILIZACJA).
            const float cw6 = (lw - 60.0f) / 6.0f;
            draw_btn(g, lx + 14, by + bh - 64, cw6, 24,
                     utf8_w("DEBATA (-2, +" + std::to_string(static_cast<int>(parl.election_campaign_momentum * 100.0f)) + "%)"),
                     ACT_CAMPAIGN_RALLY, 0, false, pc_in_game >= 2.0f);
            draw_btn(g, lx + 20 + cw6, by + bh - 64, cw6, 24,
                     L"WIEC (-2 PC)", ACT_CAMPAIGN_RALLY, 1, true, pc_in_game >= 2.0f);
            draw_btn(g, lx + 26 + 2.0f * cw6, by + bh - 64, cw6, 24,
                     L"PROPAGANDA (-4 PC)", ACT_CAMPAIGN_RALLY, 2, false, pc_in_game >= 4.0f);
            draw_btn(g, lx + 32 + 3.0f * cw6, by + bh - 64, cw6, 24,
                     L"TRIKI (-5 PC)", ACT_CAMPAIGN_RALLY, 3, false, pc_in_game >= 5.0f && parl.economy.fx_reserves_mld >= 3.0f);
            draw_btn(g, lx + 38 + 4.0f * cw6, by + bh - 64, cw6, 24,
                     L"SONDAZ (-2 PC)", ACT_CAMPAIGN_RALLY, 4, true, pc_in_game >= 2.0f);
            draw_btn(g, lx + 44 + 5.0f * cw6, by + bh - 64, cw6, 24,
                     utf8_w("MOBILIZ. (+" + std::to_string(static_cast<int>((parl.turnout_multiplier - 1.0f) * 100.0f + 0.5f)) + "%)"),
                     ACT_CAMPAIGN_RALLY, 5, true, pc_in_game >= 2.0f);
            // Wiersz 2: WYB-4 wielka debata wyborcza (<=3 tury przed wyborami, 1x/cykl).
            // Chowany, gdy aktywne ultimatum zajmuje ten pas dolny (K3).
            if (!parl.active_demand.active) {
                const bool debate_window = parl.debate_worthy_turns_left() <= 3;
                draw_btn(g, lx + 14, by + bh - 94, 210, 24,
                         parl.debate_used ? L"DEBATA WYBORCZA (WYKONANA)"
                                          : L"WIELKA DEBATA (-2 PC)",
                         ACT_DEBATE_OPEN, 0, true, debate_window && !parl.debate_used && pc_in_game >= 2.0f);
                g.DrawString(utf8_w("Frekwencja: " + std::to_string(static_cast<int>(parl.compute_turnout() + 0.5f)) + "% (nast. wybory)").c_str(),
                             -1, f_tag_.get(), Gdiplus::PointF(lx + 234, by + bh - 90), &c_muted);
            }
        }

        // E3+UX-F0: pager for party list - 44px row height for >5 parties, 56px otherwise.
        // Cap stron od bh: lista + pager musza zmiescic sie nad strefa bottom
        // (sondaz/ultimatum/debata), rezerwa ~140 px na dole kolumny.
        const float row_h_pre = (parl.parties.size() > 5) ? 44.0f : 56.0f;
        const int max_party_rows = std::max(1, static_cast<int>((bh - 198.0f) / row_h_pre));
        const int parties_per_page = std::min(8, max_party_rows);
        const int total_party_pages = (static_cast<int>(parl.parties.size()) + parties_per_page - 1) / parties_per_page;
        const int party_start_idx = coalition_party_page * parties_per_page;
        const int party_end_idx = std::min(party_start_idx + parties_per_page, static_cast<int>(parl.parties.size()));
        const float row_h = (parl.parties.size() > 5) ? 44.0f : 56.0f;
        
        // Pager info
        if (total_party_pages > 1) {
            wchar_t page_info[64];
            std::swprintf(page_info, 64, L"Partie %d-%d z %d", 
                party_start_idx + 1, party_end_idx, static_cast<int>(parl.parties.size()));
            g.DrawString(page_info, -1, &f_small, Gdiplus::PointF(lx + 16, by + 32), &c_muted);
        }
        
        float py = by + 48.0f;
        for (int i = party_start_idx; i < party_end_idx; ++i) {
            const auto& p = parl.parties[i];
            bool sel = (i == selected_party);
            fill_grad_rect(g, sel ? Gdiplus::Color(255, 36, 58, 92) : Gdiplus::Color(255, 22, 33, 52),
                           sel ? Gdiplus::Color(255, 26, 44, 72) : Gdiplus::Color(255, 17, 26, 42),
                           lx + 14, py, lw - 28, row_h, 7.0f);
            Gdiplus::Pen rp(sel ? Gdiplus::Color(255, 64, 178, 255) : Gdiplus::Color(255, 44, 64, 92), 1.2f);
            draw_round_rect(g, rp, lx + 14, py, lw - 28, row_h, 7.0f);
            add_hitbox(lx + 14, py, lw - 28, row_h, ACT_SELECT_PARTY, i);

            Gdiplus::SolidBrush cbr(Gdiplus::Color(255, p.r, p.g, p.b));
            g.FillEllipse(&cbr, lx + 24, py + (row_h - 14.0f) * 0.5f, 14.0f, 14.0f);
            g.DrawEllipse(&Gdiplus::Pen(Gdiplus::Color(180, 255, 255, 255), 1.0f), lx + 24, py + (row_h - 14.0f) * 0.5f, 14.0f, 14.0f);
            std::wstring pn = utf8_w(p.name + "  \u2022  " + std::to_string(p.seats) + " mandat\u00f3w");
            std::wstring ps = p.status == parl::PartyStatus::GOV_LEAD ? L"RZ\u0104DZ\u0104CA"
                : (p.status == parl::PartyStatus::COALITION ? L"KOALICJANT"
                : (p.status == parl::PartyStatus::BANNED ? L"ZDELEGALIZOWANA" : L"OPOZYCJA"));
            ps += L"  |  " + utf8_w(p.ideology_label);
            const float text_y1 = py + (row_h > 44.0f ? 6.0f : 4.0f);
            const float text_y2 = py + (row_h > 44.0f ? 26.0f : 22.0f);
            draw_clipped(g, pn, f_body, c_white, lx + 46, text_y1, lw - 62, 17.0f);
            draw_clipped(g, ps, f_small,
                         p.status == parl::PartyStatus::BANNED ? c_red
                         : (p.status == parl::PartyStatus::OPPOSITION ? c_muted : c_green),
                         lx + 46, text_y2, lw - 62, 15.0f);
            py += row_h;
        }
        
        // Pager buttons
        if (total_party_pages > 1) {
            const float pager_y = std::min(py + 4.0f, by + bh - 152.0f);
            if (coalition_party_page > 0) {
                draw_btn(g, lx + 16, pager_y, 80.0f, 30.0f, L"< POPRZEDNIA", ACT_COALITION_PARTY_PAGE_PREV, 0, true, true);
            }
            if (coalition_party_page < total_party_pages - 1) {
                draw_btn(g, lx + lw - 96, pager_y, 80.0f, 30.0f, L"NAST\u0118PNA >", ACT_COALITION_PARTY_PAGE_NEXT, 0, true, true);
            }
        }

        if (!parl.campaign_poll_history.empty() && !parl.active_demand.active) {
            const auto& poll = parl.campaign_poll_history.back();
            char regional_poll[192], demographic_poll[160];
            std::snprintf(regional_poll, sizeof(regional_poll),
                "SONDAZ T%d | KRAJ %d%% | C %d N %d S %d W %d Z %d",
                poll.turn, poll.national_support, poll.regional_support[0], poll.regional_support[1],
                poll.regional_support[2], poll.regional_support[3], poll.regional_support[4]);
            std::snprintf(demographic_poll, sizeof(demographic_poll),
                "GRUPY (szacunek): PRACA %d | RODZINY %d | MIASTA %d | WIES %d",
                poll.demographic_support[0], poll.demographic_support[1],
                poll.demographic_support[2], poll.demographic_support[3]);
            draw_clipped(g, utf8_w(regional_poll), *f_tag_, c_gold, lx + 14, by + bh - 132, lw - 28, 12.0f);
            draw_clipped(g, utf8_w(demographic_poll), *f_tag_, c_muted, lx + 14, by + bh - 118, lw - 28, 12.0f);
        } else if (!parl.active_demand.active) {
            draw_clipped(g, L"SONDAZ: brak danych — uruchom akcje SONDAZ.", *f_tag_, c_muted, lx + 14, by + bh - 118, lw - 28, 12.0f);
        }

        if (parl.active_demand.active) {
            // Ultimatum w wlasnym pasie dolnym: przy aktywne żądaniu wiersz
            // debaty i linie sondažu sa chowane, a blok jest podniesiony, zeby
            // nie przykrywal rzedu kampanii i systemu wyborczego (K3).
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 48, 30, 16)), lx + 14, by + bh - 136, lw - 28, 58.0f, 7.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 184, 56), 1.4f), lx + 14, by + bh - 136, lw - 28, 58.0f, 7.0f);
            std::wstring dtxt = utf8_w("ULTIMATUM (" + parl.active_demand.party_name + ", " +
                std::to_string(parl.active_demand.turns_remaining) + " t.): " + parl.active_demand.policy_title_pl);
            draw_clipped(g, dtxt, f_small, c_gold, lx + 24, by + bh - 128, lw - 48, 16.0f);
            const float demand_gap = 6.0f;
            const float demand_btn_w = (lw - 44.0f - demand_gap * 2.0f) / 3.0f;
            draw_btn(g, lx + 16, by + bh - 108, demand_btn_w, 26, L"SPE\u0141NIJ",
                     ACT_RESOLVE_DEMAND, 1, true, true);
            draw_btn(g, lx + 22 + demand_btn_w, by + bh - 108, demand_btn_w, 26,
                     parl.active_demand.countered ? L"KONTROFERTA ZU\u017bYTA" : L"KONTROFERTA (-3 PC)",
                     ACT_COUNTER_DEMAND, 0, false, !parl.active_demand.countered && pc_in_game >= 3.0f);
            draw_btn(g, lx + 28 + demand_btn_w * 2.0f, by + bh - 108, demand_btn_w, 26, L"ODRZU\u0106",
                     ACT_RESOLVE_DEMAND, 0, false, true);
        }

        if (parl.coalition_pact.active) {
            // UX-F0: kartę paktu ścinamy od dołu, żeby zrobić miejsce na
            // blok REALOKACJA (kotwiczony do by+bh-196) i strefę detali partii.
            const float realloc_top = by + bh - 188.0f;
            const float pact_card_bottom = realloc_top - 8.0f;
            const float pact_card_h = std::clamp(pact_card_bottom - (by + 264.0f), 40.0f, 164.0f);
            const auto pact_fits = [&](float y, float h) { return y + h <= pact_card_bottom - 2.0f; };
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 34, 52)), rx + 18, by + 264, rw - 36, pact_card_h, 7.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 58, 132, 198), 1.1f), rx + 18, by + 264, rw - 36, pact_card_h, 7.0f);
            int partner_relationship = 50;
            for (const auto& party : parl.parties)
                if (party.id == parl.coalition_pact.partner_party_id) { partner_relationship = party.relationship; break; }
            const bool fragile_pact = partner_relationship < 42 || parl.coalition_friction > 45 ||
                                      parl.coalition_pact.partner_satisfaction < 45;
            char kpi_hdr[256];
            std::snprintf(kpi_hdr, sizeof(kpi_hdr),
                "STOL KOALICYJNY (%s%s) | Satysfakcja: %d%% | Koniec za %dt | Przeglad za %dt",
                parl.coalition_pact.partner_name.c_str(),
                parl.partner_pacts.empty() ? "" : (std::string(" +") + std::to_string(parl.partner_pacts.size()) + " innych").c_str(),
                parl.coalition_pact.partner_satisfaction,
                parl.coalition_pact.turns_remaining,
                parl.coalition_pact.review_countdown);
            if (pact_fits(by + 270, 15.0f))
                draw_clipped(g, utf8_w(kpi_hdr), f_small, c_gold, rx + 28, by + 270, rw - 210, 15.0f);
            if (pact_fits(by + 286, 22.0f)) {
                if (pact_fits(by + 290, 15.0f))
                    draw_clipped(g, utf8_w("TWARDE: " + parl.coalition_pact.hard_demand),
                                 f_small, c_white, rx + 28, by + 290, rw - 210, 15.0f);
            }
            int primary_partner_idx = -1;
            for (size_t pi2 = 0; pi2 < parl.parties.size(); ++pi2)
                if (parl.parties[pi2].id == parl.coalition_pact.partner_party_id) { primary_partner_idx = static_cast<int>(pi2); break; }
            if (pact_fits(by + 286, 22.0f))
                draw_btn(g, rx + rw - 174, by + 286, 148, 22, L"SPE\u0141NIJ / PROJEKT", ACT_COAL_COMMIT, 0, true, true, false, primary_partner_idx);
            for (int si = 0; si < 2; ++si) {
                const float sy = by + 310.0f + si * 28.0f;
                if (!pact_fits(sy + 24.0f, 4.0f)) break;
                draw_clipped(g, utf8_w("Wymienne #" + std::to_string(si + 1) + ": " + parl.coalition_pact.swappable_demands[si]),
                             f_small, c_muted, rx + 28, sy + 4, rw - 168, 15.0f);
                draw_btn(g, rx + rw - 134, sy, 108, 24, L"ZAMIEN (-1 PC)", ACT_SWAP_DEMAND, si, false, pc_in_game >= 1.0f, false, primary_partner_idx);
            }
            const std::string votes_kpi = parl.coalition_pact.joint_votes_total > 0
                ? (std::to_string(parl.coalition_pact.joint_votes_ok * 100 /
                                  parl.coalition_pact.joint_votes_total) + "% wspolnych glosowan (" +
                   std::to_string(parl.coalition_pact.joint_votes_ok) + "/" +
                   std::to_string(parl.coalition_pact.joint_votes_total) + ")")
                : "Wspolne glosowania: brak danych";
            const std::string pact_health = std::string(fragile_pact ? "UWAGA — ryzyko rozpadu" : "Wspolpraca stabilna") +
                " | relacje partnera: " + std::to_string(partner_relationship) + "% | obietnice: " +
                std::to_string(parl.coalition_pact.fulfilled_promises) + " | " + votes_kpi;
            Gdiplus::StringFormat sf_kpi;
            sf_kpi.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_kpi.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            if (pact_fits(by + 364, 14.0f))
                g.DrawString(utf8_w(pact_health).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(rx + 28, by + 364, rw - 56, 14.0f), &sf_kpi,
                             fragile_pact ? &c_red : &c_green);
            const Gdiplus::Color satisfaction_color = parl.coalition_pact.partner_satisfaction < 45
                ? Gdiplus::Color(255, 248, 113, 113)
                : (parl.coalition_pact.partner_satisfaction < 60
                    ? Gdiplus::Color(255, 245, 158, 11) : Gdiplus::Color(255, 44, 196, 128));
            if (pact_fits(by + 380, 5.0f))
                draw_kpi_meter(g, rx + 28, by + 380, rw - 56, 5.0f,
                               static_cast<float>(parl.coalition_pact.partner_satisfaction), satisfaction_color);
            const size_t history_count = ui_density == 0 ? 0 :
                std::min<size_t>(2, parl.coalition_activity_log.size());
            const size_t pact_log_total = parl.coalition_activity_log.size();
            if (pact_fits(by + 388, 12.0f)) {
                std::wstring log_hdr = ui_density == 2 ? L"DZIENNIK KOALICJI" : L"OSTATNIE ZDARZENIA";
                if (pact_log_total > history_count)
                    log_hdr += L" (ostatnie " + std::to_wstring(history_count) + L" z " +
                               std::to_wstring(pact_log_total) + L")";
                g.DrawString(log_hdr.c_str(), -1, f_tag_.get(),
                             Gdiplus::PointF(rx + 28, by + 388), &c_gold);
            }
            if (ui_density != 0 && history_count == 0 && pact_fits(by + 400, 12.0f)) {
                g.DrawString(utf8_w(parl.coalition_pact.last_kpi_note).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(rx + 28, by + 400, rw - 56, 12.0f), &sf_kpi, &c_muted);
            }
            for (size_t i = 0; i < history_count; ++i) {
                const float ly = by + 400 + static_cast<float>(i) * 12.0f;
                if (!pact_fits(ly, 12.0f)) break;
                const auto& entry = parl.coalition_activity_log[parl.coalition_activity_log.size() - history_count + i];
                g.DrawString(utf8_w(entry).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(rx + 28, ly, rw - 56, 12.0f), &sf_kpi, &c_muted);
            }
            // KOA-2: realokacja ministerstw w ramach paktu (2 PC).
            if (!parl.cabinet.empty()) {
                if (realloc_slot_idx >= static_cast<int>(parl.cabinet.size()) || realloc_slot_idx < 0) realloc_slot_idx = 0;
                const auto& rsl = parl.cabinet[static_cast<size_t>(realloc_slot_idx)];
                const bool rsl_partner = (rsl.party_id == parl.coalition_pact.partner_party_id);
                g.DrawString(L"REALOKACJA MINISTERSTW", -1, f_tag_.get(), Gdiplus::PointF(rx + 28, realloc_top), &c_gold);
                draw_btn(g, rx + 18, realloc_top + 16, 24, 24, L"<", ACT_REALLOC_SEL, 0, false,
                         realloc_slot_idx > 0, false, -1);
                draw_btn(g, rx + 46, realloc_top + 16, 24, 24, L">", ACT_REALLOC_SEL, 0, false,
                         realloc_slot_idx + 1 < static_cast<int>(parl.cabinet.size()), false, 1);
                const std::string rsl_label = std::to_string(realloc_slot_idx + 1) + ". " + rsl.title_pl +
                    " - " + (rsl.minister_name.empty() ? std::string("(wakat)") : rsl.minister_name) +
                    " (" + rsl.party_name + ")";
                g.DrawString(utf8_w(rsl_label).c_str(), -1, &f_small, Gdiplus::PointF(rx + 78, realloc_top + 22), &c_white);
                draw_btn(g, rx + rw - 174, realloc_top + 16, 148, 24,
                         rsl_partner ? L"ODZYSKAJ (-2 PC)" : L"PRZEKA\u017b (-2 PC)",
                         ACT_REALLOC_MINISTRY, realloc_slot_idx, false, pc_in_game >= 2.0f);
                g.DrawString(rsl_partner ? L"Partner traci teke (-6 sat.)"
                                         : L"Odsuni\u0119ty minister: ryzyko buntu w klubie",
                             -1, f_tag_.get(), Gdiplus::PointF(rx + 78, realloc_top + 44),
                             rsl_partner ? &c_muted : &c_red);
            }
        } else {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 28, 44)), rx + 18, by + 264, rw - 36, 118.0f, 7.0f);
            g.DrawString(L"ST\u00d3\u0141 KOALICYJNY: brak aktywnego paktu.",
                         -1, &f_small, Gdiplus::PointF(rx + 28, by + 274), &c_muted);
            g.DrawString(L"Ostatnie zdarzenia:", -1, f_tag_.get(), Gdiplus::PointF(rx + 28, by + 294), &c_gold);
            Gdiplus::StringFormat sf_history;
            sf_history.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_history.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            const size_t history_count = ui_density == 0 ? 0 :
                std::min<size_t>(2, parl.coalition_activity_log.size());
            for (size_t i = 0; i < history_count; ++i) {
                const auto& entry = parl.coalition_activity_log[parl.coalition_activity_log.size() - history_count + i];
                g.DrawString(utf8_w(entry).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(rx + 28, by + 310 + static_cast<float>(i) * 14.0f, rw - 56, 12.0f),
                             &sf_history, &c_muted);
            }
        }

        if (selected_party >= 0 && selected_party < static_cast<int>(parl.parties.size())) {
            const auto& p = parl.parties[selected_party];
            g.DrawString(utf8_w(p.name).c_str(), -1, &f_h2, Gdiplus::PointF(rx + 18, by + 16), &c_white);
            g.DrawString(utf8_w(p.ideology_label).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 44), &c_gold);
            const int coalition_seats = parl.government_seats();
            const int majority_threshold = parl.total_seats / 2 + 1;
            const float support_pct = parl.total_seats > 0
                ? std::clamp(static_cast<float>(coalition_seats) / parl.total_seats, 0.0f, 1.0f) : 0.0f;
            draw_clipped(g, utf8_w("POPARCIE RZ\u0104DU: " + std::to_string(coalition_seats) + "/" +
                         std::to_string(parl.total_seats) + " | wi\u0119kszo\u015b\u0107 od " +
                         std::to_string(majority_threshold)),
                         *f_tag_, coalition_seats >= majority_threshold ? c_green : c_gold,
                         rx + 18, by + 61, rw - 36, 13.0f);
            draw_kpi_meter(g, rx + 18, by + 78, rw - 36, 5.0f, support_pct * 100.0f,
                coalition_seats >= majority_threshold ? Gdiplus::Color(255, 44, 196, 128)
                                                      : Gdiplus::Color(255, 245, 158, 11));
            const wchar_t* axes[6] = { L"Socjalizm", L"Liberalizm", L"Ekologia", L"Narodowo\u015b\u0107", L"Konserwatyzm fisk.", L"Prawo i porz\u0105dek" };
            for (int k = 0; k < 6; ++k) {
                float ay = by + 84.0f + k * 30.0f;
                float val = p.ideology[k];
                g.DrawString(axes[k], -1, &f_small, Gdiplus::PointF(rx + 18, ay), &c_muted);
                float bx = rx + 18, bw = rw - 92;
                Gdiplus::SolidBrush track(Gdiplus::Color(255, 28, 40, 62));
                g.FillRectangle(&track, bx, ay + 16, bw, 8.0f);
                float mid = bx + bw * 0.5f;
                float end = mid + val * (bw * 0.5f);
                Gdiplus::SolidBrush bar(val >= 0 ? Gdiplus::Color(255, 44, 196, 128) : Gdiplus::Color(255, 232, 82, 74));
                g.FillRectangle(&bar, std::min(mid, end), ay + 16, std::max(3.0f, std::fabs(end - mid)), 8.0f);
                wchar_t vbuf[16];
                swprintf_s(vbuf, L"%+.2f", val);
                g.DrawString(vbuf, -1, &f_small, Gdiplus::PointF(bx + bw + 8, ay + 12), &c_white);
            }

            int cost = coalition_pact_cost(p.seats);
            bool can_join = p.status == parl::PartyStatus::OPPOSITION && pc_in_game >= cost;
            bool is_coal = p.status == parl::PartyStatus::COALITION;
            bool is_banned = p.status == parl::PartyStatus::BANNED;
            if (p.status == parl::PartyStatus::GOV_LEAD) {
                g.DrawString(L"Twoja w\u0142asna partia przewodzi rz\u0105dowi.", -1, &f_body, Gdiplus::PointF(rx + 18, by + bh - 92), &c_green);
            } else {
                std::wstring info = is_banned
                    ? L"Partia zdelegalizowana \u2014 nie bierze udzia\u0142u w wyborach ani Sejmie."
                    : (is_coal ? L"Partia nale\u017cy do koalicji rz\u0105dowej (aktywny pakt)."
                    : (L"Relacje: " + std::to_wstring(p.relationship) + L"%  |  Koszt paktu przy stole: " + std::to_wstring(cost) + L" PC"));
                g.DrawString(info.c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + bh - 114), is_banned ? &c_red : (can_join || is_coal ? &c_white : &c_red));
                float hw = (rw - 46) * 0.5f;
                if (is_coal) {
                    draw_btn(g, rx + 18, by + bh - 58, hw, 42, L"ZERWIJ KOALICJ\u0118",
                             ACT_TOGGLE_COALITION, selected_party, false, !is_banned);
                } else {
                    // KOA-0: jedno wejscie do negocjacji (byly dwa przyciski).
                    draw_btn(g, rx + 18, by + bh - 58, hw, 42, L"ST\u00d3\u0141 NEGOCJACJI",
                             ACT_NEGOT_MODAL_TOGGLE, 1, true, !is_banned);
                }
                const bool show_sat = (!p.is_satellite && !is_banned);
                const float bw_top = (rw - 42.0f) * 0.5f;
                draw_btn(g, rx + 18, by + bh - 92, bw_top, 26,
                         parl.stabilization_pact_turns > 0 ? (L"PAKT (" + std::to_wstring(parl.stabilization_pact_turns) + L"t)") : L"PAKT STAB. (-4)",
                         ACT_STAB_PACT, 0, false, parl.stabilization_pact_turns == 0 && pc_in_game >= 4.0f);
                if (show_sat) {
                    const int sat_cost = (selected_party >= 0 && selected_party < static_cast<int>(parl.parties.size()))
                        ? 12 + parl.parties[static_cast<size_t>(selected_party)].seats / 6 : 12;
                    draw_btn(g, rx + 24 + bw_top, by + bh - 92, bw_top, 26,
                             (L"SATELITA (-" + std::to_wstring(sat_cost) + L" PC)").c_str(),
                             ACT_SATELLITE_PARTY, selected_party, false,
                             pc_in_game >= static_cast<float>(sat_cost));
                }
                bool can_ban = is_banned || ((parl.regime.current_def().allows_party_ban || parl.constitution.int_value_of("party_ban_allowed", 0) == 1) && pc_in_game >= 14.0f);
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
        // E3+UX-F0: pager for party list - 44px row height for >5 parties.
        // Cap od bh: dolna sekcja (pakt/gabinet) zaczyna sie ~by+bh-174,
        // pager (30 px) musi byc nad nia -> rezerwa ~256 px.
        const float disc_row_h_pre = (parl.parties.size() > 5) ? 44.0f : 56.0f;
        const int disc_max_rows = std::max(1, static_cast<int>((bh - 256.0f) / disc_row_h_pre));
        const int disc_parties_per_page = std::min(8, disc_max_rows);
        const int disc_total_party_pages = (static_cast<int>(parl.parties.size()) + disc_parties_per_page - 1) / disc_parties_per_page;
        const int disc_party_start_idx = discipline_party_page * disc_parties_per_page;
        const int disc_party_end_idx = std::min(disc_party_start_idx + disc_parties_per_page, static_cast<int>(parl.parties.size()));
        const float disc_row_h = (parl.parties.size() > 5) ? 44.0f : 56.0f;
        
        // Pager info
        if (disc_total_party_pages > 1) {
            wchar_t page_info[64];
            std::swprintf(page_info, 64, L"Partie %d-%d z %d", 
                disc_party_start_idx + 1, disc_party_end_idx, static_cast<int>(parl.parties.size()));
            g.DrawString(page_info, -1, &f_small, Gdiplus::PointF(lx + 16, by + 32), &c_muted);
        }
        
        float py = by + 48.0f;
        for (int i = disc_party_start_idx; i < disc_party_end_idx; ++i) {
            const auto& p = parl.parties[i];
            bool sel = (i == selected_party);
            Gdiplus::SolidBrush rb(sel ? Gdiplus::Color(255, 34, 54, 84) : Gdiplus::Color(255, 22, 33, 52));
            fill_round_rect(g, rb, lx + 14, py, lw - 28, disc_row_h, 6.0f);
            add_hitbox(lx + 14, py, lw - 28, disc_row_h, ACT_SELECT_PARTY, i);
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
            const float text_y1 = py + (disc_row_h > 44.0f ? 5.0f : 3.0f);
            const float text_y2 = py + (disc_row_h > 44.0f ? 25.0f : 21.0f);
            g.DrawString(utf8_w(p.name).c_str(), -1, &f_body, Gdiplus::PointF(lx + 26, text_y1), &c_white);
            g.DrawString(fline.c_str(), -1, &f_small, Gdiplus::PointF(lx + 26, text_y2), &c_gold);
            py += disc_row_h;
        }
        
        // Pager buttons
        if (disc_total_party_pages > 1) {
            const float pager_y = std::min(py + 4.0f, by + bh - 204.0f);
            if (discipline_party_page > 0) {
                draw_btn(g, lx + 16, pager_y, 80.0f, 30.0f, L"< POPRZEDNIA", ACT_DISCIPLINE_PARTY_PAGE_PREV, 0, true, true);
            }
            if (discipline_party_page < disc_total_party_pages - 1) {
                draw_btn(g, lx + lw - 96, pager_y, 80.0f, 30.0f, L"NAST\u0118PNA >", ACT_DISCIPLINE_PARTY_PAGE_NEXT, 0, true, true);
            }
        }

        // Dolna sekcja lewego panelu: 6 Ministerstw (obsada / wotum / komisja) + Pakt Koalicyjny
        if (!parl.cabinet.empty()) {
            float cy = by + bh - 156.0f;
            {
                const int extra_cnt = static_cast<int>(parl.partner_pacts.size());
                std::wstring pact_info = parl.coalition_pact.active
                    ? utf8_w("PAKT KOALICYJNY: " + parl.coalition_pact.partner_name + " (" + std::to_string(parl.coalition_pact.turns_remaining) + " t.)" +
                             (extra_cnt > 0 ? " +" + std::to_string(extra_cnt) + " innych partnerow" : ""))
                    : L"PAKT KOALICYJNY: Brak aktywnego paktu";
                draw_clipped(g, pact_info, f_small,
                             (parl.coalition_pact.active || extra_cnt > 0) ? c_gold : c_muted,
                             lx + 16, cy - 18.0f, lw - 222, 15.0f);
            }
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
            int rebels_in_party = 0;
            int reward_candidates = 0;
            for (const auto& mp : parl.mps) {
                if (mp.party_id != p.id) continue;
                if (mp.last_rebel) ++rebels_in_party;
                else if (!mp.is_minister && mp.loyalty < 0.95f) ++reward_candidates;
            }
            g.DrawString(utf8_w(p.name).c_str(), -1, &f_h2, Gdiplus::PointF(rx + 18, by + 16), &c_white);
            float half_w = (rw - 44.0f) * 0.5f;
            draw_btn(g, rx + 18, by + 48, half_w, 32, L"ZMIE\u0143 WHIP", ACT_CYCLE_WHIP, selected_party, false, is_gov);
            draw_btn(g, rx + 26 + half_w, by + 48, half_w, 32, L"SANKCJE (-6 PC)", ACT_SANCTION_REBELS, selected_party, false, is_gov && pc_in_game >= 6.0f);
            draw_btn(g, rx + 18, by + 84, half_w, 28, L"PAKT KOALICYJNY (-3 PC)", ACT_SIGN_PACT, selected_party, false, p.status == parl::PartyStatus::COALITION && pc_in_game >= 3.0f);
            draw_btn(g, rx + 26 + half_w, by + 84, half_w, 28, L"PAKT Z FRAKCJ\u0104 (-2 PC)", ACT_FACTION_PACT, selected_party, false, pc_in_game >= 2.0f);
            draw_btn(g, rx + 18, by + 116, half_w, 28,
                     L"ZAWIE\u015a BUNT. (" + std::to_wstring(rebels_in_party) + L")",
                     ACT_MP_DISCIPLINE, selected_party, false, is_gov && rebels_in_party > 0, false, 0);
            draw_btn(g, rx + 26 + half_w, by + 116, half_w, 28,
                     L"NAGROD\u0179 POS\u0141A",
                     ACT_MP_DISCIPLINE, selected_party, true, is_gov && reward_candidates > 0, false, 1);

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
                draw_btn(g, rx + rw - 118, fy, 100, 22, L"UST\u0118PSTWO", ACT_FACTION_CONCEDE, selected_party, false, is_gov, false, static_cast<int>(fi));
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

    void render_government_subnav(Gdiplus::Graphics& g, float lx, float by, float lw) {
        static const wchar_t* labels[5] = {
            L"GABINET", L"WOTUM", L"PROGRAM", L"RESORTY", L"PLAN/KRYZ."
        };
        const float gap = 4.0f;
        const float sub_w = (lw - 32.0f - gap * 4.0f) / 5.0f;
        for (int i = 0; i < 5; ++i) {
            draw_btn(g, lx + 16.0f + i * (sub_w + gap), by + 8.0f, sub_w, 28.0f,
                     labels[i], ACT_GOV_SUBVIEW, i, false, true, government_view == i);
        }
    }

    void render_tab_noconf(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                           float lx, float by, float lw, float bh, float rx, float rw,
                           const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                           const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                           const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                           const Gdiplus::SolidBrush& c_red) {
        render_government_subnav(g, lx, by, lw);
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
                draw_clipped(g, utf8_w("Tura " + std::to_string(h.turn) + "  \u2022  " + h.title), f_body, c_white, lx + 28, ry + 5, lw - 56, 17.0f);
                draw_clipped(g, utf8_w(h.summary), f_small, h.passed ? c_green : c_red, lx + 28, ry + 26, lw - 56, 15.0f);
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
        // --- WYB-1: SONDAŻE WYBORCZE (read-only, wszystkie partie) ---
        g.DrawString(L"SONDA\u017bE WYBORCZE", -1, &f_h2, Gdiplus::PointF(rx + 18, py), &c_gold);
        py += 26.0f;
        if (parl.campaign_poll_history_all.empty()) {
            g.DrawString(L"Brak sonda\u017cy — u\u017cyj akcji SONDA\u017b w zak\u0142adce KOALICJA.", -1,
                         &f_small, Gdiplus::PointF(rx + 18, py), &c_muted);
            py += 20.0f;
        } else {
            const auto& latest = parl.campaign_poll_history_all.back();
            // Pasek stosowy poparcia w kolorach partii.
            std::map<std::string, int> sup_map;
            for (const auto& ps : latest.party_support) sup_map[ps.first] = ps.second;
            {
                float bx = rx + 18.0f;
                const float bar_w = rw - 36.0f;
                for (const auto& p : parl.parties) {
                    auto it = sup_map.find(p.id);
                    if (it == sup_map.end() || it->second <= 0) continue;
                    const float seg = bar_w * static_cast<float>(it->second) / 100.0f;
                    g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, p.r, p.g, p.b)), bx, py, seg, 14.0f);
                    if (seg > 34.0f) {
                        char lbl[16];
                        std::snprintf(lbl, sizeof(lbl), "%d%%", it->second);
                        g.DrawString(utf8_w(lbl).c_str(), -1, &f_small, Gdiplus::PointF(bx + 3.0f, py + 1.0f),
                                     &c_white);
                    }
                    bx += seg;
                }
            }
            py += 18.0f;
            // Delty vs poprzedni sondaż.
            if (parl.campaign_poll_history_all.size() >= 2) {
                const auto& prev = parl.campaign_poll_history_all[parl.campaign_poll_history_all.size() - 2];
                std::string delta_line;
                for (const auto& p : parl.parties) {
                    int cur = 0, old = 0;
                    for (const auto& ps : latest.party_support) if (ps.first == p.id) cur = ps.second;
                    for (const auto& ps : prev.party_support) if (ps.first == p.id) old = ps.second;
                    const int d = cur - old;
                    if (d == 0) continue;
                    if (!delta_line.empty()) delta_line += "  ";
                    delta_line += p.name.substr(0, 10) + (d > 0 ? " +" : " ") + std::to_string(d) + " pp";
                }
                if (!delta_line.empty()) {
                    g.DrawString(utf8_w("Zmiana vs poprz. sondaż: " + delta_line).c_str(), -1,
                                 &f_small, Gdiplus::PointF(rx + 18, py), &c_muted);
                    py += 18.0f;
                }
            }
            // Historia do 5 wierszy.
            int hist_shown = 0;
            for (auto it = parl.campaign_poll_history_all.rbegin();
                 it != parl.campaign_poll_history_all.rend() && hist_shown < 5; ++it, ++hist_shown) {
                std::map<std::string, int> hm;
                for (const auto& ps : it->party_support) hm[ps.first] = ps.second;
                std::string line = "T" + std::to_string(it->turn) + "  ";
                for (const auto& p : parl.parties) {
                    auto hit = hm.find(p.id);
                    if (hit == hm.end()) continue;
                    line += p.name.substr(0, 10) + " " + std::to_string(hit->second) + "%  ";
                }
                g.DrawString(utf8_w(shortened_utf8(line, 88)).c_str(), -1,
                             &f_small, Gdiplus::PointF(rx + 18, py), &c_white);
                py += 16.0f;
            }
            char cap_buf[64];
            std::snprintf(cap_buf, sizeof(cap_buf), "Historia: %d/10 zapisów (cap 10)",
                          static_cast<int>(parl.campaign_poll_history_all.size()));
            g.DrawString(utf8_w(cap_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, py), &c_muted);
            py += 20.0f;
        }
        // UX-F0: naglowek i lista eventow tylko gdy mieszcza sie nad blokiem
        // mediów (py rośnie bez limitu przez tallye/sondaże).
        const float media_reserve = parl.media_outlets.empty() ? 46.0f : 185.0f;
        const float events_limit = by + bh - media_reserve - 34.0f;
        if (py < events_limit) {
            g.DrawString(L"HISTORIA WYDARZE\u0143 (EVENTS)", -1, &f_h2, Gdiplus::PointF(rx + 18, py), &c_gold);
            py += 28.0f;
        }
        if (parl.event_history.empty() || py >= events_limit) {
            if (parl.event_history.empty() && py < events_limit)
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

    // ===== Zakladki analityczne S3-S4 (read-only: tylko zaznaczanie wierszy) =====

    // Skrot utf-8 do maks. max_bytes bajtow, bez rozcinania znakow wielobajtowych.
    static std::string shortened_utf8(const std::string& s, unsigned int max_bytes) {
        if (s.size() <= max_bytes) return s;
        size_t cut = (max_bytes >= 3) ? static_cast<size_t>(max_bytes - 3) : static_cast<size_t>(max_bytes);
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
        if (cut > s.size()) cut = s.size();
        std::string out(s, 0, cut);
        out += "...";
        return out;
    }

    // Systemic: tekst rysowany do JAWNEGO prostokatu z obcinaniem wielokropkiem -
    // dlugie nazwy (partii, ministrów, ustaw) nie nachodza na sasiadow.
    void draw_clipped(Gdiplus::Graphics& g, const std::wstring& text,
                      const Gdiplus::Font& font, const Gdiplus::SolidBrush& brush,
                      float x, float y, float w, float h) {
        Gdiplus::StringFormat sf;
        sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        sf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        g.DrawString(text.c_str(), -1, &font, Gdiplus::RectF(x, y, std::max(1.0f, w), std::max(1.0f, h)), &sf, &brush);
    }

    // Karta metryki (S4): tlo + obrys, etykieta f_small, wartosc f_h2 w kolorze akcentu.
    void draw_metric_card(Gdiplus::Graphics& g, float x, float y, float w, float h,
                          const std::wstring& label, const std::wstring& value,
                          const Gdiplus::Font& f_small, const Gdiplus::Font& f_h2,
                          const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_white,
                          const Gdiplus::SolidBrush* accent = nullptr) {
        Gdiplus::SolidBrush bg(Gdiplus::Color(255, 23, 31, 48));
        fill_round_rect(g, bg, x, y, w, h, 7.5f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 42, 62, 92), 1.0f), x, y, w, h, 7.5f);
        g.DrawString(label.c_str(), -1, &f_small, Gdiplus::PointF(x + 12.0f, y + 7.5f), &c_muted);
        g.DrawString(value.c_str(), -1, &f_h2, Gdiplus::PointF(x + 12.0f, y + 24.0f),
                     accent ? accent : &c_white);
    }

    void render_tab_pledges(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                            float lx, float by, float lw, float bh, float rx, float rw,
                            const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                            const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                            const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                            const Gdiplus::SolidBrush& c_red) {
        g.DrawString(L"OBIETNICE WYBORCZE", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        const auto& pledges = parl.pledges;
        if (pledges.empty()) {
            g.DrawString(L"Brak zarejestrowanych obietnic.", -1, &f_body, Gdiplus::PointF(lx + 18, by + 64), &c_muted);
        } else {
            // UX-F0: liczba widocznych wierszy obietnic z bh - sekcja UMOWA
            // KOALICYJNA potrzebuje ~140 px na dole listy.
            const int pledge_total = static_cast<int>(pledges.size());
            const int pledge_rows_fit = std::max(1, static_cast<int>((bh - 202.0f) / 56.0f));
            const int count = std::min({pledge_total, 9, pledge_rows_fit});
            selected_pledge = std::clamp(selected_pledge, 0, count - 1);
            if (pledge_total > count) {
                g.DrawString(utf8_w("Obietnice: pokazano " + std::to_string(count) + " z " +
                                    std::to_string(pledge_total)).c_str(),
                             -1, &f_small, Gdiplus::PointF(lx + lw - 190.0f, by + 20), &c_muted);
            }
            for (int i = 0; i < count; ++i) {
                const auto& pl = pledges[static_cast<size_t>(i)];
                const float ry = by + 46.0f + i * 56.0f;
                const bool sel = i == selected_pledge;
                fill_grad_rect(g, Gdiplus::Color(255, sel ? 41 : 22, sel ? 61 : 33, sel ? 87 : 52),
                               Gdiplus::Color(255, 17, 25, 40), lx + 14, ry, lw - 28, 50.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(sel ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 42, 60, 88), sel ? 1.8f : 1.0f),
                                lx + 14, ry, lw - 28, 50.0f, 6.0f);
                Gdiplus::SolidBrush st_br(pl.fulfilled ? Gdiplus::Color(255, 62, 214, 132)
                    : (pl.voter_impact < -0.001f ? Gdiplus::Color(255, 244, 86, 86) : Gdiplus::Color(255, 153, 179, 207)));
                g.FillRectangle(&st_br, lx + 22, ry + 9, 10.0f, 10.0f);
                g.DrawString(utf8_w(shortened_utf8(pl.title_pl, 48)).c_str(), -1, &f_small, Gdiplus::PointF(lx + 40, ry + 5), &c_white);
                std::wstring sub = pl.fulfilled ? L"SPE\u0141NIONA" :
                    (pl.voter_impact < -0.001f ? L"Z\u0141AMANA" : L"OCZEKUJE");
                sub += L"  \u2022  T+" + std::to_wstring(pl.turn_created);
                g.DrawString(sub.c_str(), -1, &f_small, Gdiplus::PointF(lx + 40, ry + 27),
                             pl.fulfilled ? &c_green : (pl.voter_impact < -0.001f ? &c_red : &c_muted));
                add_hitbox(lx + 14, ry, lw - 28, 50.0f, ACT_SELECT_PLEDGE, i);
            }
        }

        // KOA-3: umowa koalicyjna - sekcja read-only pod lista obietnic.
        {
            const int shown_pledges = pledges.empty() ? 0
                : std::min({static_cast<int>(pledges.size()), 9,
                            std::max(1, static_cast<int>((bh - 202.0f) / 56.0f))});
            float uy = pledges.empty() ? by + 96.0f
                : by + 46.0f + static_cast<float>(shown_pledges) * 56.0f + 10.0f;
            const bool pact_active = parl.coalition_pact.active;
            g.DrawString(L"UMOWA KOALICYJNA", -1, &f_h2, Gdiplus::PointF(lx + 16, uy), &c_gold);
            if (!pact_active) {
                g.DrawString(L"Brak umowy koalicyjnej.", -1, &f_small, Gdiplus::PointF(lx + 18, uy + 30.0f), &c_muted);
            } else {
                const auto& aps = parl.coalition_agreement_points;
                bool any_broken = false;
                for (const auto& ap : aps) if (ap.status == 2) { any_broken = true; break; }
                std::wstring bonus_txt = L"Bonus lojalno\u015bci: +" +
                    std::to_wstring(parl.coalition_pact.bonus_loyalty) + L"%";
                g.DrawString(bonus_txt.c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + lw - 150.0f, uy + 6.0f), &c_green);
                if (any_broken)
                    g.DrawString(L"Tarcia koalicyjne rosn\u0105", -1, &f_small,
                                 Gdiplus::PointF(lx + lw - 150.0f, uy + 24.0f), &c_red);
                float ry = uy + 30.0f;
                for (const auto& ap : aps) {
                    if (ry + 44.0f > by + bh) break;
                    const bool broken = ap.status == 2;
                    fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)),
                                    lx + 14, ry, lw - 28, 44.0f, 6.0f);
                    draw_round_rect(g, Gdiplus::Pen(broken ? Gdiplus::Color(255, 244, 86, 86)
                                                           : Gdiplus::Color(255, 42, 60, 88),
                                                           broken ? 1.4f : 1.0f),
                                    lx + 14, ry, lw - 28, 44.0f, 6.0f);
                    Gdiplus::SolidBrush sq_br(ap.status == 1 ? Gdiplus::Color(255, 62, 214, 132)
                        : (broken ? Gdiplus::Color(255, 244, 86, 86) : Gdiplus::Color(255, 153, 179, 207)));
                    g.FillRectangle(&sq_br, lx + 22, ry + 9, 10.0f, 10.0f);
                    g.DrawString(utf8_w(shortened_utf8(ap.description, 46)).c_str(), -1, &f_small,
                                 Gdiplus::PointF(lx + 40, ry + 5), &c_white);
                    std::wstring sub = ap.status == 1 ? L"wype\u0142niony T+" :
                        (broken ? L"z\u0142amany T+" : L"T+");
                    sub += std::to_wstring(ap.status == 0 ? ap.created_turn : ap.resolved_turn);
                    g.DrawString(sub.c_str(), -1, &f_small, Gdiplus::PointF(lx + 40, ry + 25), &c_muted);
                    ry += 44.0f;
                }
            }
        }

        g.DrawString(L"SZCZEG\u00d3\u0141Y OBIETNICY", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 12), &c_gold);
        if (pledges.empty()) return;
        const auto& pl = pledges[static_cast<size_t>(std::clamp(selected_pledge, 0, static_cast<int>(pledges.size()) - 1))];
        g.DrawString(utf8_w(pl.title_pl).c_str(), -1, &f_h2,
                     Gdiplus::RectF(rx + 18, by + 46, rw - 36, 56.0f), nullptr, &c_white);
        g.DrawString(utf8_w("Polityka: " + pl.policy_id).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 108), &c_white);
        const wchar_t* status_word = pl.fulfilled ? L"SPE\u0141NIONA" : (pl.voter_impact < -0.001f ? L"Z\u0141AMANA" : L"OCZEKUJE");
        g.DrawString((std::wstring(L"Status: ") + status_word).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 136),
                     pl.fulfilled ? &c_green : (pl.voter_impact < -0.001f ? &c_red : &c_muted));
        g.DrawString(utf8_w("Utworzona w turze " + std::to_string(pl.turn_created)).c_str(), -1, &f_small,
                     Gdiplus::PointF(rx + 18, by + 164), &c_muted);
        if (pl.turn_fulfilled > 0)
            g.DrawString(utf8_w("Spe\u0142niona w turze " + std::to_string(pl.turn_fulfilled)).c_str(), -1, &f_small,
                         Gdiplus::PointF(rx + 18, by + 184), &c_muted);
        g.DrawString(L"WP\u0141YW NA WYBORC\u00d3W", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 216), &c_gold);
        char impact_buf[48];
        std::snprintf(impact_buf, sizeof(impact_buf), "%+.2f", pl.voter_impact);
        g.DrawString(L"PartyLoyalty", -1, &f_small, Gdiplus::PointF(rx + 20, by + 250), &c_white);
        g.DrawString(utf8_w(impact_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18 + 204, by + 250),
                     pl.voter_impact >= 0.0f ? &c_green : &c_red);
        g.DrawString(L"Limit na tur\u0119 +/-0,04.", -1, &f_small, Gdiplus::PointF(rx + 18, by + 274), &c_muted);
        g.DrawString(L"SYNC Z GR\u0104", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 312), &c_gold);
        g.DrawString(utf8_w("Manifest: " + (pl.game_pledge_name.empty() ? std::string("(brak synchronizacji)") : pl.game_pledge_name)).c_str(),
                     -1, &f_small, Gdiplus::PointF(rx + 18, by + 346), &c_white);
        if (pl.game_fulfilled < 0) {
            g.DrawString(L"Flaga w grze: brak danych.", -1, &f_small, Gdiplus::PointF(rx + 18, by + 368), &c_muted);
            g.DrawString(L"BRAK SYNC", -1, &f_small, Gdiplus::PointF(rx + 18, by + 394), &c_muted);
        } else {
            char flag_buf[16];
            std::snprintf(flag_buf, sizeof(flag_buf), "Flaga w grze: %d", pl.game_fulfilled);
            g.DrawString(utf8_w(flag_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 368),
                         pl.game_fulfilled != 0 ? &c_green : &c_white);
            const bool synced = ((pl.game_fulfilled != 0) == pl.fulfilled);
            g.DrawString(synced ? L"ZSYNCOWANO" : L"ROZJAZD", -1, &f_small, Gdiplus::PointF(rx + 18, by + 394),
                         synced ? &c_green : &c_red);
        }
    }

    void render_tab_stats(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                          float lx, float by, float lw, float bh, float rx, float rw,
                          const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                          const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                          const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                          const Gdiplus::SolidBrush& c_red) {
        (void)bh;
        g.DrawString(L"TRENDY WYBORC\u00d3W", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        const auto& hist = parl.stat_history;
        if (hist.empty()) {
            g.DrawString(L"Statystyki zbieraj\u0105 si\u0119 z up\u0142ywem tur.", -1, &f_body,
                         Gdiplus::PointF(lx + 18, by + 64), &c_muted);
        } else {
            // Trzy wykresy liniowe po 86 px: zadowolenie, lojalnosc, poparcie.
            const float chart_h = 86.0f;
            const char* labels[3] = {"Zadowolenie", "Lojalnosc", "Poparcie"};
            const Gdiplus::Color series_colors[3] = {
                Gdiplus::Color(255, 56, 189, 248),   // cyan
                Gdiplus::Color(255, 245, 158, 11),   // amber
                Gdiplus::Color(255, 62, 214, 132),   // green
            };
            for (int s = 0; s < 3; ++s) {
                const float cy = by + 42.0f + s * (chart_h + 10.0f);
                const float cx = lx + 16, cw = lw - 32;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 19, 26, 41)), cx, cy, cw, chart_h, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 133, 153, 181), 1.0f), cx, cy, cw, chart_h, 6.0f);
                float current = 0.0f;
                if (!hist.empty()) {
                    current = s == 0 ? hist.back().happiness : (s == 1 ? hist.back().loyalty : hist.back().approval);
                }
                char lbl_buf[64], val_buf[24];
                std::snprintf(lbl_buf, sizeof(lbl_buf), "%s", labels[s]);
                std::snprintf(val_buf, sizeof(val_buf), "%.0f%%", current * 100.0f);
                g.DrawString(utf8_w(lbl_buf).c_str(), -1, &f_small, Gdiplus::PointF(cx + 10, cy + 5), &c_muted);
                g.DrawString(utf8_w(val_buf).c_str(), -1, &f_small, Gdiplus::PointF(cx + cw - 56, cy + 5), &c_white);
                g.DrawLine(&Gdiplus::Pen(Gdiplus::Color(255, 133, 153, 181), 1.0f),
                           cx + 10, cy + chart_h - 12, cx + cw - 10, cy + chart_h - 12);
                if (hist.size() >= 2) {
                    const size_t max_points = 40;
                    const size_t start = hist.size() > max_points ? hist.size() - max_points : 0;
                    std::vector<Gdiplus::PointF> pts;
                    pts.reserve(hist.size() - start);
                    for (size_t i = start; i < hist.size(); ++i) {
                        const float v = std::clamp(s == 0 ? hist[i].happiness : (s == 1 ? hist[i].loyalty : hist[i].approval), 0.0f, 1.0f);
                        const float px = cx + 10 + (cw - 20) * (static_cast<float>(i - start) /
                            static_cast<float>(std::max<size_t>(1, hist.size() - start - 1)));
                        const float py = cy + chart_h - 12 - (chart_h - 28) * v;
                        pts.push_back(Gdiplus::PointF(px, py));
                    }
                    Gdiplus::Pen series_pen(series_colors[s], 2.0f);
                    g.DrawLines(&series_pen, pts.data(), static_cast<int>(pts.size()));
                    g.FillEllipse(&Gdiplus::SolidBrush(series_colors[s]), pts.back().X - 3.0f, pts.back().Y - 3.0f, 6.0f, 6.0f);
                }
            }
        }
        // UX-F0: sekcja delt kotwiczona pod wykresami (koniec ~by+320) LUB od
        // dołu panelu - co nizej; wiersze capowane do by+bh-16.
        const float deltas_hdr_y = std::max(by + bh - 268.0f, by + 330.0f);
        const float deltas_rows_y = deltas_hdr_y + 28.0f;
        const int max_delta_rows = std::max(0, static_cast<int>((by + bh - 16.0f - deltas_rows_y) / 22.0f));
        g.DrawString(L"HISTORIA DELT NEURON\u00d3W", -1, &f_h2, Gdiplus::PointF(lx + 16, deltas_hdr_y), &c_gold);
        {
            const auto& deltas = d4gse::engine::recent_neuron_deltas();
            const int delta_rows = std::min<int>(static_cast<int>(deltas.size()), max_delta_rows);
            float py = deltas_rows_y;
            if (deltas.empty()) {
                g.DrawString(L"Brak zastosowanych delt w tej sesji.", -1, &f_small, Gdiplus::PointF(lx + 18, py), &c_muted);
            } else {
                for (int di = 0; di < delta_rows; ++di) {
                    const auto& d = deltas[static_cast<size_t>(di)];
                    const bool positive = d.find(" -") == std::string::npos;
                    g.DrawString(utf8_w(d).c_str(), -1, &f_small, Gdiplus::PointF(lx + 18, py),
                                 positive ? &c_green : &c_red);
                    py += 22.0f;
                }
                if (static_cast<int>(deltas.size()) > delta_rows && py + 16.0f <= by + bh - 4.0f) {
                    g.DrawString(utf8_w("... i " + std::to_string(static_cast<int>(deltas.size()) - delta_rows) +
                                        " starszych delt").c_str(),
                                 -1, &f_small, Gdiplus::PointF(lx + 18, py), &c_muted);
                }
            }
        }

        g.DrawString(L"STATYSTYKI MODU\u0141U", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 12), &c_gold);
        const float card_w = (rw - 40.0f) / 2.0f, card_h = 74.0f;
        char buf[64];
        const auto& ts = parl.current_term_stats;
        int fulfilled_cnt = 0, broken_cnt = 0;
        for (const auto& pl : parl.pledges) {
            if (pl.fulfilled) ++fulfilled_cnt;
            else if (pl.voter_impact < -0.001f) ++broken_cnt;
        }
        std::snprintf(buf, sizeof(buf), "%d", ts.bills_passed);
        draw_metric_card(g, rx + 18, by + 46, card_w, card_h, L"USTAWY PRZYJ\u0118TE", utf8_w(buf), f_small, f_h2, c_muted, c_white, &c_green);
        std::snprintf(buf, sizeof(buf), "%d", ts.bills_rejected);
        draw_metric_card(g, rx + 22 + card_w, by + 46, card_w, card_h, L"ODRZUCONE", utf8_w(buf), f_small, f_h2, c_muted, c_white, &c_red);
        std::snprintf(buf, sizeof(buf), "%.0f%%", parl.last_player_vote_pct * 100.0f);
        draw_metric_card(g, rx + 18, by + 128, card_w, card_h, L"CELNO\u015a\u0106 G\u0142OSU", utf8_w(buf), f_small, f_h2, c_muted, c_white);
        std::snprintf(buf, sizeof(buf), "%d / %d", fulfilled_cnt, static_cast<int>(parl.pledges.size()));
        draw_metric_card(g, rx + 22 + card_w, by + 128, card_w, card_h, L"OBIETNICE SPE\u0141NIONE", utf8_w(buf), f_small, f_h2, c_muted, c_white);
        float py = by + 220.0f;
        std::snprintf(buf, sizeof(buf), "Zlamane obietnice: %d", broken_cnt);
        g.DrawString(utf8_w(buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 20, py), &c_white); py += 22.0f;

        g.DrawString(L"WYDAJNO\u015a\u0106", -1, &f_h2, Gdiplus::PointF(rx + 18, py + 12), &c_gold);
        py += 44.0f;
        std::snprintf(buf, sizeof(buf), "Tura symulacji: %d", parl.turn);
        g.DrawString(utf8_w(buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 20, py), &c_muted); py += 22.0f;
        std::snprintf(buf, sizeof(buf), "Probki trendow: %d", static_cast<int>(parl.stat_history.size()));
        g.DrawString(utf8_w(buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 20, py), &c_muted); py += 22.0f;
        std::snprintf(buf, sizeof(buf), "Delty neuronow w logu: %d", static_cast<int>(d4gse::engine::recent_neuron_deltas().size()));
        g.DrawString(utf8_w(buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 20, py), &c_muted);
    }

    // MAP-GS A4: skala koloru warstwy WPLYW 0-100 (czerwien -> zloty -> zielen).
    static Gdiplus::Color influence_band_color(int score) {
        score = std::clamp(score, 0, 100);
        auto lerp = [](int a, int b, float t) {
            return static_cast<BYTE>(a + static_cast<float>(b - a) * t);
        };
        if (score <= 50) {
            const float t = score / 50.0f;
            return Gdiplus::Color(230, lerp(239, 245, t), lerp(68, 158, t), lerp(68, 11, t));
        }
        const float t = (score - 50) / 50.0f;
        return Gdiplus::Color(230, lerp(245, 52, t), lerp(158, 211, t), lerp(11, 153, t));
    }

    // DYPLOMACJA (tab 16): trzy widoki wewnetrzne - RELACJE (lista panst + detal),
    // AKCJE (log + trend + siatka dzialan), ORGANIZACJE (stub do fali 6.3).
    // Wybor widoku/kraju/strony to czysty stan UI; akcje silnika ida przez
    // ACT_DIPLO_TAB_ACTION -> cb.on_diplomacy_action -> conduct_diplomacy.
    static Gdiplus::Color diplo_band_color(int relations) {
        if (relations < -50) return Gdiplus::Color(255, 240, 77, 110);
        if (relations < -20) return Gdiplus::Color(255, 245, 158, 11);
        if (relations <= 20) return Gdiplus::Color(255, 153, 179, 207);
        if (relations <= 60) return Gdiplus::Color(255, 56, 189, 248);
        return Gdiplus::Color(255, 62, 214, 132);
    }

    void draw_treaty_badge(Gdiplus::Graphics& g, float x, float y, const wchar_t* letter,
                           const Gdiplus::Color& col) {
        g.FillRectangle(&Gdiplus::SolidBrush(col), x, y, 12.0f, 12.0f);
        g.DrawString(letter, -1, f_tag_.get(), Gdiplus::RectF(x - 1.5f, y - 1.0f, 15.0f, 14.0f),
                     sf_center_.get(), &Gdiplus::SolidBrush(Gdiplus::Color(255, 10, 15, 28)));
    }

    void render_tab_diplomacy(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                              float lx, float by, float lw, float bh, float rx, float rw,
                              const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                              const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                              const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                              const Gdiplus::SolidBrush& c_red) {
        (void)bh;
        const auto& countries = parl.world.active_country_list();
        const int ccount = static_cast<int>(countries.size());

        // Przelacznik widokow (czysty stan UI, bez komend).
        g.DrawString(L"DYPLOMACJA", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        const float seg_w = (lw - 44.0f) / 3.0f;
        const wchar_t* seg_labels[3] = {L"RELACJE", L"AKCJE", L"ORGANIZACJE"};
        for (int v = 0; v < 3; ++v)
            draw_btn(g, lx + 16.0f + v * (seg_w + 6.0f), by + 46.0f, seg_w, 30.0f, seg_labels[v],
                     ACT_DIPLO_VIEW, v, v == 0, true, diplo_view == v);

        // ===== WIDOK 0: RELACJE =====
        if (diplo_view == 0) {
            g.DrawString(L"PAN\u017aSTWA I RELACJE", -1, &f_small, Gdiplus::PointF(lx + 16, by + 86), &c_muted);
            if (ccount == 0) {
                g.DrawString(L"Relacje dyplomatyczne nie s\u0105 jeszcze zasiane.", -1, &f_body,
                             Gdiplus::PointF(lx + 18, by + 116), &c_muted);
            } else {
                // UX-F0: per_page od bh - 9 wierszy x 50 px wchodzi tylko przy bh>=576.
                const int rel_per_page = std::clamp(static_cast<int>((bh - 160.0f) / 50.0f), 1, 9);
                const int max_page = std::max(0, (ccount - 1) / rel_per_page);
                diplo_page = std::clamp(diplo_page, 0, max_page);
                const int first = diplo_page * rel_per_page;
                const int rows = std::min(rel_per_page, ccount - first);
                selected_diplo_country = std::clamp(selected_diplo_country, 0, ccount - 1);
                for (int i = 0; i < rows; ++i) {
                    const int gi = first + i;
                    const auto& wc = countries[static_cast<size_t>(gi)];
                    const float ry = by + 108.0f + i * 50.0f;
                    const bool sel = gi == selected_diplo_country;
                    fill_grad_rect(g, Gdiplus::Color(255, sel ? 41 : 22, sel ? 61 : 33, sel ? 87 : 52),
                                   Gdiplus::Color(255, 17, 25, 40), lx + 14, ry, lw - 28, 44.0f, 6.0f);
                    draw_round_rect(g, Gdiplus::Pen(sel ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 42, 60, 88), sel ? 1.8f : 1.0f),
                                    lx + 14, ry, lw - 28, 44.0f, 6.0f);
                    const Gdiplus::Color band = diplo_band_color(wc.relations_with_player);
                    g.FillRectangle(&Gdiplus::SolidBrush(band), lx + 22, ry + 8, 10.0f, 10.0f);
                    char rel_buf[16];
                    std::snprintf(rel_buf, sizeof(rel_buf), "%+d", wc.relations_with_player);
                    g.DrawString(utf8_w(shortened_utf8(wc.name_pl, 34)).c_str(), -1, &f_small,
                                 Gdiplus::PointF(lx + 40, ry + 4), &c_white);
                    g.DrawString(utf8_w(rel_buf).c_str(), -1, &f_small,
                                 Gdiplus::RectF(lx + lw - 84.0f, ry + 4, 64.0f, 16.0f),
                                 sf_right_.get(), &Gdiplus::SolidBrush(band));
                    std::wstring sub = utf8_w(d4gse::world::WorldEngine::diplomacy_ai_stance(wc));
                    float bx = lx + 40.0f;
                    g.DrawString(sub.c_str(), -1, &f_small, Gdiplus::PointF(bx, ry + 24), &c_muted);
                    bx += 84.0f;
                    if (wc.trade_agreement) { draw_treaty_badge(g, bx, ry + 26, L"H", Gdiplus::Color(255, 56, 189, 248)); bx += 18.0f; }
                    if (wc.non_aggression_pact) { draw_treaty_badge(g, bx, ry + 26, L"N", Gdiplus::Color(255, 148, 163, 184)); bx += 18.0f; }
                    if (wc.alliance) { draw_treaty_badge(g, bx, ry + 26, L"S", Gdiplus::Color(255, 62, 214, 132)); bx += 18.0f; }
                    if (wc.defensive_pact) { draw_treaty_badge(g, bx, ry + 26, L"O", Gdiplus::Color(255, 250, 204, 21)); bx += 18.0f; }
                    if (wc.sanctioned_by_player) draw_treaty_badge(g, bx, ry + 26, L"K", Gdiplus::Color(255, 240, 77, 110));
                    char inf_buf[24];
                    std::snprintf(inf_buf, sizeof(inf_buf), "INF %d", wc.influence_with_player);
                    g.DrawString(utf8_w(inf_buf).c_str(), -1, &f_small,
                                 Gdiplus::RectF(lx + lw - 84.0f, ry + 24, 64.0f, 16.0f), sf_right_.get(), &c_muted);
                    add_hitbox(lx + 14, ry, lw - 28, 44.0f, ACT_SELECT_DIPLO_COUNTRY, gi);
                }
                // UX-F0: licznik "x-z z N" przy pagerze.
                if (ccount > rel_per_page) {
                    std::wstring pg_lbl = L"Strona " + std::to_wstring(diplo_page + 1) + L"/" +
                        std::to_wstring(max_page + 1) + L"  (" + std::to_wstring(first + 1) + L"-" +
                        std::to_wstring(first + rows) + L" z " + std::to_wstring(ccount) + L")";
                    g.DrawString(pg_lbl.c_str(), -1, &f_small,
                                 Gdiplus::PointF(lx + lw / 2.0f - 60.0f, by + bh - 40.0f), &c_muted);
                }
                if (ccount > rel_per_page) {
                    const float pb_w = (lw - 36.0f) / 2.0f, pb_y = by + bh - 44.0f;
                    draw_btn(g, lx + 16.0f, pb_y, pb_w, 28.0f, L"STRONA -", ACT_DIPLO_PAGE, 0, false, diplo_page > 0);
                    draw_btn(g, lx + 24.0f + pb_w, pb_y, pb_w, 28.0f, L"STRONA +", ACT_DIPLO_PAGE, 1, false, diplo_page < max_page);
                }
            }

            // Prawy panel: detal wybranego kraju.
            {
                std::wstring prof_hdr = L"PROFIL KRAJU";
                if (ccount > 0) {
                    const int idx = std::clamp(selected_diplo_country, 0, ccount - 1);
                    prof_hdr += L" \u00b7 " + utf8_w(std::string(
                        d4gse::world::WorldEngine::personality_pl(
                            countries[static_cast<size_t>(idx)].personality)));
                }
                g.DrawString(prof_hdr.c_str(), -1, &f_h2, Gdiplus::PointF(rx + 18, by + 12), &c_gold);
            }
            if (ccount == 0) return;
            const int sel_c = std::clamp(selected_diplo_country, 0, ccount - 1);
            const auto& wc = countries[static_cast<size_t>(sel_c)];
            const bool is_own = d4gse::world::WorldEngine::canonical_country_id(wc.id) ==
                d4gse::world::WorldEngine::canonical_country_id(parl.world.active_country_id);
            g.DrawString(utf8_w(wc.name_pl + "  [" + wc.iso3 + "]").c_str(), -1, &f_h2,
                         Gdiplus::PointF(rx + 18, by + 44), &c_white);
            char meta_buf[128];
            std::snprintf(meta_buf, sizeof(meta_buf), "%s | POP %.0fM | GDP $%.0fB | %s",
                          wc.continent.c_str(), wc.base_pop_m, wc.base_gdp_b, wc.base_regime.c_str());
            g.DrawString(utf8_w(meta_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 76), &c_muted);

            // Pasek relacji dwukierunkowy (-100..+100) w kolorze pasma.
            char rel_buf[32];
            std::snprintf(rel_buf, sizeof(rel_buf), "RELACJE %+d", wc.relations_with_player);
            g.DrawString(utf8_w(rel_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 104), &c_white);
            const float bar_x = rx + 18.0f, bar_w = rw - 36.0f, bar_cx = bar_x + bar_w * 0.5f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 19, 26, 41)), bar_x, by + 124, bar_w, 8.0f, 4.0f);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 133, 153, 181)), bar_cx - 1.0f, by + 122, 2.0f, 12.0f);
            const Gdiplus::Color band = diplo_band_color(wc.relations_with_player);
            const float rel_fill = (rw - 36.0f) * 0.5f * (std::clamp(wc.relations_with_player, -100, 100) / 100.0f);
            g.FillRectangle(&Gdiplus::SolidBrush(band),
                            rel_fill >= 0.0f ? bar_cx : bar_cx + rel_fill, by + 125, std::max(2.0f, std::abs(rel_fill)), 6.0f);

            char inf_buf[32];
            std::snprintf(inf_buf, sizeof(inf_buf), "WP\u0141YWY %d / 100", wc.influence_with_player);
            g.DrawString(utf8_w(inf_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 142), &c_white);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 19, 26, 41)), bar_x, by + 162, bar_w, 8.0f, 4.0f);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 56, 189, 248)), bar_x, by + 163,
                            std::max(2.0f, bar_w * std::clamp(wc.influence_with_player, 0, 100) / 100.0f), 6.0f);

            // Aktywne pakty z terminami (<=2 tury na amber = wygasajacy).
            g.DrawString(L"AKTYWNE PAKTY", -1, &f_small, Gdiplus::PointF(rx + 18, by + 184), &c_gold);
            float ty = by + 206.0f;
            bool any_treaty = false;
            auto treaty_row = [&](const wchar_t* letter, const Gdiplus::Color& col, const std::wstring& label,
                                  bool active, int turns, const Gdiplus::SolidBrush* extra_br) {
                if (!active) return;
                any_treaty = true;
                draw_treaty_badge(g, rx + 18, ty + 1, letter, col);
                std::wstring line = label + L" \u2014 " + std::to_wstring(turns) + L" tur";
                g.DrawString(line.c_str(), -1, &f_small, Gdiplus::PointF(rx + 38, ty),
                             turns <= 2 ? &c_red : (extra_br ? extra_br : &c_white));
                ty += 20.0f;
            };
            treaty_row(L"H", Gdiplus::Color(255, 56, 189, 248), L"Umowa handlowa", wc.trade_agreement, wc.trade_turns_remaining, nullptr);
            treaty_row(L"N", Gdiplus::Color(255, 148, 163, 184), L"Pakt o nieagresji", wc.non_aggression_pact, wc.non_aggression_turns_remaining, nullptr);
            treaty_row(L"S", Gdiplus::Color(255, 62, 214, 132), L"Sojusz", wc.alliance, wc.alliance_turns_remaining, nullptr);
            treaty_row(L"O", Gdiplus::Color(255, 250, 204, 21), L"Pakt obronny", wc.defensive_pact, wc.defensive_pact_turns_remaining, nullptr);
            treaty_row(L"K", Gdiplus::Color(255, 240, 77, 110), L"Sankcje gracza", wc.sanctioned_by_player, wc.sanctions_turns_remaining, &c_red);
            if (!any_treaty)
                g.DrawString(L"Brak aktywnych pakt\u00f3w z tym krajem.", -1, &f_small, Gdiplus::PointF(rx + 18, ty), &c_muted);
            ty += 10.0f;

            if (is_own) {
                g.DrawString(L"To w\u0142asne pa\u0144stwo gracza \u2014 wybierz inny kraj.", -1, &f_small,
                             Gdiplus::PointF(rx + 18, ty + 6), &c_muted);
                return;
            }

            // Blok kontroferty (stage==1) albo propozycji rokowan (stage==0).
            if (wc.negotiation_stage == 1) {
                const float box_h = 96.0f;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 46, 36, 16)), rx + 14, ty + 6, rw - 28, box_h, 8.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 1.4f), rx + 14, ty + 6, rw - 28, box_h, 8.0f);
                g.DrawString(L"KONTROFERENTA OCZEKUJE", -1, &f_small, Gdiplus::PointF(rx + 26, ty + 16), &c_gold);
                const wchar_t* tr_name = wc.negotiation_treaty == 1 ? L"Umowa handlowa" :
                    (wc.negotiation_treaty == 2 ? L"Pakt o nieagresji" :
                    (wc.negotiation_treaty == 4 ? L"Pakt obronny" : L"Sojusz"));
                std::wstring neg_line = std::wstring(tr_name) + L" | Czas: " +
                    std::to_wstring(wc.negotiation_duration) + L" tur | Koszt: " +
                    std::to_wstring(std::clamp(wc.negotiation_aid_cost, 2, 8)) + L" PC";
                g.DrawString(neg_line.c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, ty + 36), &c_white);
                const float half_w = (rw - 60.0f) * 0.5f;
                draw_btn(g, rx + 26, ty + 58, half_w, 32.0f, L"PRZYJMIJ", ACT_DIPLO_TAB_ACTION, 6, true,
                         pc_in_game >= static_cast<float>(std::clamp(wc.negotiation_aid_cost, 2, 8)), false, sel_c);
                draw_btn(g, rx + 34 + half_w, ty + 58, half_w, 32.0f, L"ODRZU\u0106", ACT_DIPLO_TAB_ACTION, 7, false, true, false, sel_c);
            } else if (wc.negotiation_stage == 2) {
                const float box_h = 82.0f;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 34, 46)), rx + 14, ty + 6, rw - 28, box_h, 8.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 1.4f), rx + 14, ty + 6, rw - 28, box_h, 8.0f);
                g.DrawString(L"OFERTA W OCENIE AI", -1, &f_small, Gdiplus::PointF(rx + 26, ty + 16), &c_gold);
                const wchar_t* tr_name = wc.negotiation_treaty == 1 ? L"Umowa handlowa" :
                    (wc.negotiation_treaty == 2 ? L"Pakt o nieagresji" :
                    (wc.negotiation_treaty == 4 ? L"Pakt obronny" : L"Sojusz"));
                std::wstring wait_line = std::wstring(tr_name) + L" | Czas: " +
                    std::to_wstring(wc.negotiation_duration) + L" tur | odpowied\u017a w nast\u0119pnej turze";
                g.DrawString(wait_line.c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, ty + 38), &c_white);
                g.DrawString(L"Ocena AI: relacje, wp\u0142ywy, si\u0142a, sojusze i profil pa\u0144stwa.", -1,
                             &f_small, Gdiplus::PointF(rx + 26, ty + 58), &c_muted);
            } else {
                g.DrawString(L"ROKOWANIA", -1, &f_small, Gdiplus::PointF(rx + 18, ty + 6), &c_gold);
                draw_btn(g, rx + 18, ty + 28, rw - 36, 34.0f, L"ROZPOCZNIJ ROKOWANIA  (-2 PC)",
                         ACT_DIPLO_TAB_ACTION, 5, true, pc_in_game >= 2.0f, false, sel_c);
                g.DrawString(L"Oferty traktat\u00f3w: odpowied\u017a AI w nast\u0119pnej turze.", -1, &f_small,
                             Gdiplus::PointF(rx + 18, ty + 70), &c_muted);
            }
            return;
        }

        // ===== WIDOK 1: AKCJE =====
        if (diplo_view == 1) {
            g.DrawString(L"OSTATNIE DZIA\u0141ANIA", -1, &f_small, Gdiplus::PointF(lx + 16, by + 86), &c_muted);
            const auto& log = parl.world.diplo_log;
            if (log.empty()) {
                g.DrawString(L"Brak dzia\u0142a\u0144 dyplomatycznych.", -1, &f_body, Gdiplus::PointF(lx + 18, by + 112), &c_muted);
            } else {
                // UX-F0: log capowany do strefy nad wykresem trendu
                // (trend naglowek by+bh-168, wiersz 48 px od by+108).
                const int max_log_rows = std::clamp(
                    static_cast<int>((bh - 168.0f - 116.0f) / 48.0f), 1, 7);
                const int rows = std::min<int>(static_cast<int>(log.size()), max_log_rows);
                for (int i = 0; i < rows; ++i) {
                    const auto& e = log[static_cast<size_t>(i)];
                    const float ry = by + 108.0f + i * 48.0f;
                    char turn_buf[24];
                    std::snprintf(turn_buf, sizeof(turn_buf), "TURA %d", e.turn);
                    g.DrawString(utf8_w(e.action_pl + " -> " + e.country_pl).c_str(), -1, &f_small,
                                 Gdiplus::PointF(lx + 18, ry), &c_white);
                    g.DrawString(utf8_w(turn_buf).c_str(), -1, &f_small, Gdiplus::PointF(lx + 18, ry + 20), &c_muted);
                    char d_buf[16];
                    std::snprintf(d_buf, sizeof(d_buf), "%+d", e.relation_delta);
                    g.DrawString(utf8_w(d_buf).c_str(), -1, &f_small,
                                 Gdiplus::RectF(lx + lw - 84.0f, ry + 2, 64.0f, 16.0f), sf_right_.get(),
                                 e.relation_delta >= 0 ? &c_green : &c_red);
                }
                if (static_cast<int>(log.size()) > rows) {
                    g.DrawString(utf8_w("... i " + std::to_string(static_cast<int>(log.size()) - rows) +
                                        " starszych wpisow").c_str(),
                                 -1, &f_small, Gdiplus::PointF(lx + 18, by + 108.0f + rows * 48.0f), &c_muted);
                }
            }

            // Trend sredniej relacji (probki silnika, ostatnie 40 tur).
            g.DrawString(L"TREND RELACJI (\u015aREDNIA)", -1, &f_small, Gdiplus::PointF(lx + 16, by + bh - 168.0f), &c_gold);
            {
                const float cx = lx + 16, cy = by + bh - 146.0f, cw = lw - 32, ch = 110.0f;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 19, 26, 41)), cx, cy, cw, ch, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 133, 153, 181), 1.0f), cx, cy, cw, ch, 6.0f);
                const float mid_y = cy + ch * 0.5f;
                g.DrawLine(&Gdiplus::Pen(Gdiplus::Color(255, 133, 153, 181), 1.0f), cx + 8, mid_y, cx + cw - 8, mid_y);
                const auto& trend = parl.world.relations_trend;
                if (trend.size() >= 2) {
                    const size_t max_points = 40;
                    const size_t start = trend.size() > max_points ? trend.size() - max_points : 0;
                    std::vector<Gdiplus::PointF> pts;
                    for (size_t i = start; i < trend.size(); ++i) {
                        const float px = cx + 8 + (cw - 16) * (static_cast<float>(i - start) /
                            static_cast<float>(std::max<size_t>(1, trend.size() - start - 1)));
                        const float py = mid_y - (ch * 0.5f - 8.0f) * (std::clamp(trend[i], -100, 100) / 100.0f);
                        pts.push_back(Gdiplus::PointF(px, py));
                    }
                    Gdiplus::Pen series_pen(Gdiplus::Color(255, 56, 189, 248), 2.0f);
                    g.DrawLines(&series_pen, pts.data(), static_cast<int>(pts.size()));
                    g.FillEllipse(&Gdiplus::SolidBrush(Gdiplus::Color(255, 56, 189, 248)),
                                  pts.back().X - 3.0f, pts.back().Y - 3.0f, 6.0f, 6.0f);
                } else {
                    g.DrawString(L"Pr\u00f3bki zbieraj\u0105 si\u0119 z up\u0142ywem tur.", -1, &f_small,
                                 Gdiplus::PointF(cx + 12, cy + 8), &c_muted);
                }
            }

            // Prawy panel: siatka dzialan na wybranym kraju (11 akcji silnika).
            g.DrawString(L"DZIA\u0141ANIA DYPLOMATYCZNE", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 12), &c_gold);
            if (ccount == 0) {
                g.DrawString(L"Brak panstw do dzialan.", -1, &f_body, Gdiplus::PointF(rx + 18, by + 48), &c_muted);
                return;
            }
            const int sel_c = std::clamp(selected_diplo_country, 0, ccount - 1);
            const auto& wc = countries[static_cast<size_t>(sel_c)];
            const bool is_own = d4gse::world::WorldEngine::canonical_country_id(wc.id) ==
                d4gse::world::WorldEngine::canonical_country_id(parl.world.active_country_id);
            char tgt_buf[96];
            std::snprintf(tgt_buf, sizeof(tgt_buf), "CEL: %s (REL %+d)", wc.name_pl.c_str(), wc.relations_with_player);
            g.DrawString(utf8_w(tgt_buf).c_str(), -1, &f_body, Gdiplus::PointF(rx + 18, by + 44), &c_white);

            struct DiploAction { int id; const wchar_t* label; bool needs_country; };
            const DiploAction acts[12] = {
                {0, L"RELACJE (-2 PC)", true}, {1, L"HANDEL (-4 PC)", true}, {2, L"NIEAGRESJA (-5 PC)", true},
                {3, L"SOJUSZ (-8 PC)", true}, {4, L"SANKCJE (-35 PC)", true}, {5, L"ROKOWANIA (-2 PC)", true},
                {6, L"PRZYJMIJ KONTROF.", true}, {7, L"ODRZU\u0106 KONTROF.", true},
                {8, L"POMOC (-2 PC)", true}, {9, L"POT\u0118PIENIE (-1 PC)", true}, {10, L"POCHWA\u0141A (-1 PC)", true},
                {11, L"PAKT OBRONNY (-4 PC)", true},
            };
            const float cell_w = (rw - 44.0f) / 3.0f, cell_h = 34.0f;
            for (int a = 0; a < 12; ++a) {
                const int col = a % 3, row = a / 3;
                const float bx = rx + 18.0f + col * (cell_w + 8.0f);
                const float byy = by + 76.0f + row * (cell_h + 8.0f);
                const int id = acts[a].id;
                const bool rule_ok = !is_own &&
                    d4gse::world::WorldEngine::can_perform_action(wc, id);
                int pc_cost = 0;
                switch (id) {
                    case 0: pc_cost = 2; break;
                    case 1: pc_cost = 4; break;
                    case 2: pc_cost = 5; break;
                    case 3: pc_cost = 8; break;
                    case 4: pc_cost = 35; break;
                    case 5: pc_cost = 2; break;
                    case 6: pc_cost = std::clamp(wc.negotiation_aid_cost, 2, 8); break;
                    case 7: pc_cost = 0; break;
                    case 8: pc_cost = 2; break;
                    case 9: case 10: pc_cost = 1; break;
                    case 11: pc_cost = 4; break;
                }
                const bool enabled = rule_ok && pc_in_game >= static_cast<float>(pc_cost);
                draw_btn(g, bx, byy, cell_w, cell_h, acts[a].label, ACT_DIPLO_TAB_ACTION, id,
                         id == 0, enabled, false, sel_c);
            }

            // Estymaty skutkow z silnika (Wave 6.4: realne dane zamiast hardcoded).
            g.DrawString(L"SZACUNEK SKUTK\u00d3W (SILNIK)", -1, &f_small, Gdiplus::PointF(rx + 18, by + 276.0f), &c_gold);
            std::wstring effects_line1 = L"Relacje +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(0).relation_delta) +
                L"/wp\u0142ywy +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(0).influence_delta) +
                L" \u2022 handel +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(1).relation_delta) +
                L"/+" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(1).influence_delta) +
                L" \u2022 pakt +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(2).relation_delta) +
                L"/+" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(2).influence_delta) +
                L" \u2022 sojusz +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(3).relation_delta) +
                L"/+" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(3).influence_delta);
            std::wstring effects_line2 = L"Sankcje " + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(4).relation_delta) +
                L"/" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(4).influence_delta) +
                L" i " + (d4gse::world::WorldEngine::get_diplomatic_action_effect(4).breaks_trade ? L"zerwana umowa handlowa" : L"") +
                L" \u2022 pomoc +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(8).relation_delta) +
                L"/+" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(8).influence_delta);
            std::wstring effects_line3 = L"Pot\u0119pienie " + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(9).relation_delta) +
                L" \u2022 pochwa\u0142a +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(10).relation_delta) +
                L" \u2022 pakt obronny +" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(11).relation_delta) +
                L"/+" + std::to_wstring(d4gse::world::WorldEngine::get_diplomatic_action_effect(11).influence_delta) +
                L" \u2022 kontroferta: 2\u20138 PC";
            g.DrawString(effects_line1.c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 298.0f), &c_white);
            g.DrawString(effects_line2.c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 318.0f), &c_white);
            g.DrawString(effects_line3.c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 338.0f), &c_white);
            g.DrawString(utf8_w("Progi: handel rel +25; pakt handel i rel +45; sojusz rel +70 i wp\u0142ywy 40; sankcje wp\u0142ywy 35. "
                                 "Nieaktywne przyciski = warunek niespe\u0142niony lub brak PC.").c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 18, by + 362.0f, rw - 36, 40.0f), nullptr, &c_muted);
            if (!wc.decision_history.empty()) {
                const auto& last_dec = wc.decision_history.front();
                std::wstring last_line = L"OSTATNIA DECYZJA AI: " + utf8_w(last_dec.action) +
                    L" \u2192 " + utf8_w(last_dec.target_id) + L" (" +
                    std::to_wstring(last_dec.score) + L"/100)";
                g.DrawString(last_line.c_str(), -1, &f_small,
                             Gdiplus::PointF(rx + 18, by + 408.0f), &c_gold);
            }
            return;
        }

        // ===== WIDOK 2: ORGANIZACJE (dane z OrgEngine, tylko do odczytu) =====
        g.DrawString(L"ORGANIZACJE MI\u0118DZYNARODOWE", -1, &f_small, Gdiplus::PointF(lx + 16, by + 86), &c_muted);
        {
            const auto& org_list = parl.orgs.organizations;
            const int ocount = static_cast<int>(org_list.size());
            if (ocount == 0) {
                g.DrawString(L"Organizacje nie s\u0105 jeszcze zasiane \u2014 pojawi\u0105 si\u0119 po pierwszej turze.", -1,
                             &f_body, Gdiplus::PointF(lx + 18, by + 116), &c_muted);
            } else {
                selected_diplo_org = std::clamp(selected_diplo_org, 0, ocount - 1);
                // UX-F0: lista organizacji cap od bh (wiersz 50 px od by+108,
                // stopka "tylko do odczytu" jest w prawym panelu - lewa kolumna
                // moze uzyc calej wysokosci).
                const int org_max_rows = std::max(1, static_cast<int>((bh - 122.0f) / 50.0f));
                const int org_rows = std::min(ocount, org_max_rows);
                for (int i = 0; i < org_rows; ++i) {
                    const auto& org = org_list[static_cast<size_t>(i)];
                    const float ry = by + 108.0f + i * 50.0f;
                    const bool sel = i == selected_diplo_org;
                    fill_grad_rect(g, Gdiplus::Color(255, sel ? 41 : 22, sel ? 61 : 33, sel ? 87 : 52),
                                   Gdiplus::Color(255, 17, 25, 40), lx + 14, ry, lw - 28, 44.0f, 6.0f);
                    draw_round_rect(g, Gdiplus::Pen(sel ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 42, 60, 88), sel ? 1.8f : 1.0f),
                                    lx + 14, ry, lw - 28, 44.0f, 6.0f);
                    const Gdiplus::Color status_col = !org.player_member ? Gdiplus::Color(255, 240, 77, 110) :
                        (org.player_suspended ? Gdiplus::Color(255, 245, 158, 11) : Gdiplus::Color(255, 62, 214, 132));
                    g.FillRectangle(&Gdiplus::SolidBrush(status_col), lx + 22, ry + 8, 10.0f, 10.0f);
                    g.DrawString(utf8_w(org.abbreviation + "  " + shortened_utf8(org.name_pl, 30)).c_str(), -1, &f_small,
                                 Gdiplus::PointF(lx + 40, ry + 4), &c_white);
                    char meta_buf[96];
                    std::snprintf(meta_buf, sizeof(meta_buf), "%s | %d czl. | prestiz %d",
                                  d4gse::orgs::membership_status_pl(org), org.member_count(), org.prestige);
                    g.DrawString(utf8_w(meta_buf).c_str(), -1, &f_small, Gdiplus::PointF(lx + 40, ry + 24),
                                 sel ? &c_white : &c_muted);
                    add_hitbox(lx + 14, ry, lw - 28, 44.0f, ACT_SELECT_DIPLO_ORG, i);
                }
                if (ocount > org_rows) {
                    g.DrawString(utf8_w("Organizacje: " + std::to_string(org_rows) + " z " +
                                        std::to_string(ocount)).c_str(),
                                 -1, &f_small, Gdiplus::PointF(lx + 18, by + 108.0f + org_rows * 50.0f), &c_muted);
                }
            }

            // Prawy panel: szczegoly wybranej organizacji.
            g.DrawString(L"ORGANIZACJA", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 12), &c_gold);
            if (ocount == 0) {
                g.DrawString(L"Dane organizacji pojawi\u0105 si\u0119 po zasianiu \u015bwiata.", -1, &f_small,
                             Gdiplus::PointF(rx + 18, by + 48), &c_muted);
                return;
            }
            const auto& org = org_list[static_cast<size_t>(std::clamp(selected_diplo_org, 0, ocount - 1))];
            g.DrawString(utf8_w(org.name_pl).c_str(), -1, &f_h2, Gdiplus::PointF(rx + 18, by + 44), &c_white);
            char abbr_buf[128];
            std::snprintf(abbr_buf, sizeof(abbr_buf), "%s | %s | %s",
                          org.abbreviation.c_str(), d4gse::orgs::org_type_pl(org.type),
                          d4gse::orgs::voting_rule_pl(org.voting));
            g.DrawString(utf8_w(abbr_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 74), &c_muted);

            const Gdiplus::SolidBrush* status_br = !org.player_member ? &c_red :
                (org.player_suspended ? &c_gold : &c_green);
            g.DrawString(utf8_w("STATUS GRACZA: " + std::string(d4gse::orgs::membership_status_pl(org))).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 18, by + 100), status_br);

            char info_buf[160];
            std::snprintf(info_buf, sizeof(info_buf), "Siedziba: %s | %d czlonkow | %d obserwatorow",
                          org.headquarters_pl.c_str(), org.member_count(), static_cast<int>(org.observers.size()));
            g.DrawString(utf8_w(info_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 122), &c_white);
            std::snprintf(info_buf, sizeof(info_buf), "Skladka: %.2f%% PKB/tura | zaleglosci: %d",
                          org.annual_contribution_pct, org.player_arrears);
            g.DrawString(utf8_w(info_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 144), &c_white);
            g.DrawString(utf8_w(org.mandate_pl).c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 18, by + 166, rw - 36, 34.0f), nullptr, &c_muted);

            // Aktywna rezolucja / oczekiwane glosowanie.
            const float box_y = by + 206.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 19, 26, 41)), rx + 14, box_y, rw - 28, 122.0f, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 42, 60, 88), 1.0f), rx + 14, box_y, rw - 28, 122.0f, 8.0f);
            const auto& res = org.active_resolution;
            if (!res.id.empty()) {
                g.DrawString(L"AKTYWNA REZOLUCJA", -1, &f_small, Gdiplus::PointF(rx + 26, box_y + 10), &c_gold);
                g.DrawString(utf8_w(shortened_utf8(res.title_pl, 46)).c_str(), -1, &f_body,
                             Gdiplus::PointF(rx + 26, box_y + 30), &c_white);
                g.DrawString(utf8_w(res.proposer).c_str(), -1, &f_small,
                             Gdiplus::PointF(rx + 26, box_y + 52), &c_muted);
                if (res.resolved) {
                    char vote_buf[96];
                    std::snprintf(vote_buf, sizeof(vote_buf), "GLOSY: %d za / %d przeciw / %d wstrzym. \u2014 %s",
                                  res.support_count, res.oppose_count, res.abstain_count,
                                  res.passed ? "PRZYJETA" : "ODRZUCONA");
                    g.DrawString(utf8_w(vote_buf).c_str(), -1, &f_small,
                                 Gdiplus::PointF(rx + 26, box_y + 72), res.passed ? &c_green : &c_red);
                } else {
                    g.DrawString(L"GLOSOWANIE W TOKU \u2014 wynik przy od\u015bwie\u017ceniu tury.", -1, &f_small,
                                 Gdiplus::PointF(rx + 26, box_y + 72), &c_gold);
                }
                g.DrawString(utf8_w(res.summary_pl).c_str(), -1, &f_small,
                             Gdiplus::RectF(rx + 26, box_y + 92, rw - 52, 26.0f), nullptr, &c_muted);
            } else {
                g.DrawString(L"BRAK AKTYWNEJ REZOLUCJI", -1, &f_small, Gdiplus::PointF(rx + 26, box_y + 10), &c_gold);
                g.DrawString(L"Nastepny wniosek pojawi si\u0119 w kolejnych turach.", -1, &f_small,
                             Gdiplus::PointF(rx + 26, box_y + 34), &c_muted);
                g.DrawString(utf8_w("Ostatni wynik: " + (org.last_outcome_pl.empty() ?
                                 std::string("brak") : org.last_outcome_pl)).c_str(), -1, &f_small,
                             Gdiplus::RectF(rx + 26, box_y + 58, rw - 52, 40.0f), nullptr, &c_white);
            }

            // Ostatnie rezolucje (cap 3).
            g.DrawString(L"OSTATNIE REZOLUCJE", -1, &f_small, Gdiplus::PointF(rx + 18, by + 348), &c_gold);
            if (org.recent_resolutions.empty()) {
                g.DrawString(L"Brak rozstrzygni\u0119tych rezolucji.", -1, &f_small,
                             Gdiplus::PointF(rx + 18, by + 370), &c_muted);
            } else {
                // UX-F0: wiersze rezolucji cap do stopki "tylko do odczytu"
                // (by+bh-34), wiersz 18 px od by+370.
                const int res_max_rows = std::max(0, static_cast<int>((by + bh - 52.0f - (by + 370.0f)) / 18.0f));
                const int res_rows = std::min<int>(static_cast<int>(org.recent_resolutions.size()), res_max_rows);
                float ry = by + 370.0f;
                for (int ri = 0; ri < res_rows; ++ri) {
                    const auto& rr = org.recent_resolutions[static_cast<size_t>(ri)];
                    char line_buf[160];
                    std::snprintf(line_buf, sizeof(line_buf), "T%d %s %s", rr.turn_resolved,
                                  rr.passed ? "[+]" : "[-]", shortened_utf8(rr.title_pl, 34).c_str());
                    g.DrawString(utf8_w(line_buf).c_str(), -1, &f_small,
                                 Gdiplus::PointF(rx + 18, ry), rr.passed ? &c_green : &c_red);
                    ry += 18.0f;
                }
                if (static_cast<int>(org.recent_resolutions.size()) > res_rows &&
                    ry + 14.0f <= by + bh - 36.0f) {
                    g.DrawString(utf8_w("... i " + std::to_string(static_cast<int>(org.recent_resolutions.size()) - res_rows) +
                                        " starszych").c_str(),
                                 -1, &f_small, Gdiplus::PointF(rx + 18, ry), &c_muted);
                }
            }
            g.DrawString(L"Widok tylko do odczytu \u2014 cz\u0142onkostwo i g\u0142osowania prowadzi silnik.", -1,
                         &f_small, Gdiplus::RectF(rx + 18, by + bh - 34.0f, rw - 36, 26.0f), nullptr, &c_muted);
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
        draw_clipped(g, hdr, f_body, c_white, lx + 16, by + 36, lw - 32, 17.0f);

        std::wstring pm_line = utf8_w("Szef Rz\u0105du: " + reg.prime_minister_name +
            "  |  Zaufanie: " + std::to_string(reg.pm_approval) + "%  |  Weto: " +
            (reg.executive_veto_active ? "TAK" : "NIE"));
        draw_clipped(g, pm_line, f_small, c_gold, lx + 16, by + 58, lw - 32, 15.0f);

        char stats[192];
        std::snprintf(stats, sizeof(stats),
            "Legit: %d | Stab: %d | Zamach: %d%% | Rew: %d%% | Opor: %d%% | Sankcje: %d%%",
            reg.regime_legitimacy, reg.regime_stability, reg.coup_risk, reg.revolution_risk,
            reg.institutional_resistance, reg.international_sanctions);
        g.DrawString(utf8_w(stats).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 76),
                     (reg.coup_risk >= 70 || reg.revolution_risk >= 70 || reg.international_sanctions >= 60) ? &c_red : &c_green);

        // Pasek Relacji Wladz (Glowa Panstwa <-> Premier <-> Sejm) + 2 Kierunki Doktrynalne
        const int peak_exec_conflict = std::max({
            reg.exec_conflict.head_vs_pm, reg.exec_conflict.head_vs_sejm, reg.exec_conflict.pm_vs_sejm
        });
        const char* conflict_label = peak_exec_conflict >= 70 ? "KRYZYS INSTYTUCJONALNY"
            : (peak_exec_conflict >= 55 ? "OSTRY SPOR" : "WSPOLPRACA");
        char rel_buf[256];
        std::snprintf(rel_buf, sizeof(rel_buf),
            "Relacje Wladz: GP-PM %d%% | GP-Sejm %d%% | PM-Sejm %d%% %s | %s",
            100 - reg.exec_conflict.head_vs_pm, 100 - reg.exec_conflict.head_vs_sejm, 100 - reg.exec_conflict.pm_vs_sejm,
            reg.exec_conflict.cohabitation_active ? "[KOHABITACJA]" : "", conflict_label);
        g.DrawString(utf8_w(rel_buf).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 94),
                     peak_exec_conflict >= 70 || reg.exec_conflict.cohabitation_active ? &c_red :
                     (peak_exec_conflict >= 55 ? &c_gold : &c_muted));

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
        const float rgw = (lw - 48.0f) / 5.0f;
        for (int r = 0; r < 5; ++r) {
            std::wstring rl = std::wstring(rcodes[r]) + L": " + std::to_wstring(reg.region_loyalty[r]) + L"%";
            draw_btn(g, lx + 16 + r * (rgw + 4.0f), iy + 28.0f, rgw, 22.0f, rl, ACT_SELECT_REGION, r, false, true, r == selected_region);
        }
        draw_btn(g, lx + 16, iy + 54.0f, ibw, 22.0f, L"DOTACJA (-1 PC)", ACT_MANAGE_REGION, selected_region, true, pc_in_game >= 1.0f, false, 0);
        draw_btn(g, lx + 24 + ibw, iy + 54.0f, ibw, 22.0f, L"AUTONOMIA (-1 PC)", ACT_MANAGE_REGION, selected_region, false, pc_in_game >= 1.0f, false, 1);
        draw_btn(g, lx + 32 + 2.0f * ibw, iy + 54.0f, ibw, 22.0f, L"STAN WYJ. (-1 PC)", ACT_MANAGE_REGION, selected_region, false, pc_in_game >= 1.0f, false, 2);

        std::string info_line = !reg.active_resistance_event.empty()
            ? ("OPOR: " + reg.active_resistance_event)
            : reg.transformation_summary();
        Gdiplus::StringFormat sf_info;
        sf_info.SetTrimming(Gdiplus::StringTrimmingEllipsisWord);
        const float info_h = std::max(14.0f, (by + bh - 38.0f) - (iy + 80.0f));
        g.DrawString(utf8_w(info_line).c_str(), -1, &f_small,
                     Gdiplus::RectF(lx + 16.0f, iy + 80.0f, lw - 32.0f, info_h), &sf_info,
                     !reg.active_resistance_event.empty() ? &c_red : &c_gold);

        // Panel sciezek: kazdy docelowy ustroj z pelna lista brakujacych wymagan
        static const char* kPathIds[5] = {"PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY", "CONSTITUTIONAL_MONARCHY", "AUTHORITARIAN_REPUBLIC", "ONE_PARTY_STATE"};
        static const wchar_t* kPathShort[5] = {L"PARL.", L"PREZ.", L"MON.", L"AUT.", L"1-PART."};
        static const char* kPathNames[5] = {"Dem. Parlamentarna", "Dem. Prezydencka", "Monarchia Konst.", "Rep. Autorytarna", "Panstwo Jednopartyjne"};
        const auto active_policies = parl.collect_active_policy_ids();
        bool path_ok[5] = {};
        std::string path_miss[5];
        for (int pi = 0; pi < 5; ++pi) {
            path_ok[pi] = (reg.current_regime_id == kPathIds[pi]) ||
                          reg.is_constitution_path_unlocked(kPathIds[pi], active_policies, path_miss[pi]);
        }
        const float paths_y0 = iy + 112.0f;
        const float paths_room = (by + bh - 44.0f) - paths_y0;
        const float row_h = 17.0f;
        int path_rows = static_cast<int>(paths_room / row_h);
        path_rows = std::clamp(path_rows, 0, 5);
        for (int pi = 0; pi < path_rows; ++pi) {
            char prow[256];
            if (reg.current_regime_id == kPathIds[pi])
                std::snprintf(prow, sizeof(prow), "%s: ustroj obowiazujacy", kPathNames[pi]);
            else if (path_ok[pi])
                std::snprintf(prow, sizeof(prow), "%s: OTWARTA (reforma w Sejmie lub dekret)", kPathNames[pi]);
            else
                std::snprintf(prow, sizeof(prow), "%s: brak \xe2\x80\x94 %s", kPathNames[pi], path_miss[pi].c_str());
            g.DrawString(utf8_w(prow).c_str(), -1, f_tag_.get(),
                         Gdiplus::PointF(lx + 16.0f, paths_y0 + pi * row_h),
                         reg.current_regime_id == kPathIds[pi] ? &c_gold : (path_ok[pi] ? &c_green : &c_red));
        }

        const float pbw = (lw - 64.0f) / 5.0f;
        for (int pi = 0; pi < 5; ++pi) {
            std::wstring plbl = std::wstring(kPathShort[pi]) + (path_ok[pi] ? L" [OK]" : L" [X]");
            draw_btn(g, lx + 16 + pi * (pbw + 6.0f), by + bh - 34.0f, pbw, 24.0f, plbl, ACT_REGIME_PATH, pi, path_ok[pi], true,
                     reg.const_draft.target_regime_id == kPathIds[pi]);
        }

        // Right pane: Constitutional Reforms & Decrees (6 categories + pagination) + hover requirement box
        // FOCUS-KON: chip 7.PROGR. renderuje drzewo programow strategicznych
        // (dane: data\d4gse\focus_tree.json) — degradacja: widok sciezek / pusty stan.
        // Modal wezla rysuje globalny lancuch modalow (focus_modal_open).
        if (regime_cat == 6) {
            // FOCUS-KON: wiersz kategorii nie jest rysowany w tej galezi — bez
            // przycisku powrotu gracz utyka w widoku PROGRAMY (bug 1c z 2026-12-06).
            draw_btn(g, rx + 14.0f, by + 34.0f, 110.0f, 22.0f, L"\u2190 REFORMY", ACT_REGIME_CAT, 0, false, true);
            render_focus_panel(g, parl, pc_in_game, rx, by, rw, bh,
                               f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
            return;
        }

        g.DrawString(L"REFORMY, USTAWY PA\u0143STWOWE I DEKRETY", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 10), &c_gold);
        const wchar_t* cat_names[7] = { L"1.USTR\u00d3J", L"2.INSTYT.", L"3.OPOZ.", L"4.GOSP.", L"5.PA\u0143ST.", L"6.IDEOL.", L"7.PROGR." };
        float cw = (rw - 58.0f) / 7.0f;
        for (int c = 0; c < 7; ++c) {
            draw_btn(g, rx + 14.0f + c * (cw + 6.0f), by + 62.0f, cw, 25.0f,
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

        // Przelacznik widoku Graf / Lista + Paginacja — wiersz ponizej tytulu,
        // aby nie nachodzil na naglowek panelu.
        draw_btn(g, rx + rw - 224.0f, by + 34.0f, 76.0f, 22.0f,
                 regime_tree_view ? L"GRAF [ON]" : L"GRAF", ACT_REGIME_TREE_TOGGLE, 0, regime_tree_view, true);
        draw_btn(g, rx + rw - 142.0f, by + 34.0f, 28.0f, 22.0f, L"<", ACT_REGIME_PAGE, -1, false, !regime_tree_view && cur_page > 0);
        if (!regime_tree_view) {
            std::wstring pg_lbl = std::to_wstring(cur_page + 1) + L"/" + std::to_wstring(total_pages);
            g.DrawString(pg_lbl.c_str(), -1, &f_small, Gdiplus::PointF(rx + rw - 108.0f, by + 37.0f), &c_white);
        }
        draw_btn(g, rx + rw - 52.0f, by + 34.0f, 28.0f, 22.0f, L">", ACT_REGIME_PAGE, +1, false, !regime_tree_view && cur_page + 1 < total_pages);

        if (regime_tree_view) {
            // DRZEWKO USTROJOW (P2): dane z data\d4gse\regime_transitions.json,
            // render w d4gse_regime_tree.hpp; silnik = zrodlo prawdy (stany liczone
            // z is_constitution_path_unlocked). Brak danych = widok listy ponizej.
            static d4gse::regimetree::RegimeTreeData rtree;
            static bool rtree_tried = false;
            if (!rtree.loaded && !rtree_tried) {
                rtree_tried = true;
                const auto rpaths = parl.read_paths_ini();
                const std::string rsub = "\\data\\d4gse\\regime_transitions.json";
                if (!rtree.load_json(rpaths.second + rsub))
                    rtree.load_json(rpaths.first + rsub);
            }
            if (rtree.loaded && !rtree.nodes.empty()) {
                const auto active_pols = parl.collect_active_policy_ids();
                const auto avail = [&](const std::string& target, std::string& miss) {
                    // Suma dwoch warstw wymogow: (1) sciezka konstytucyjna
                    // (is_path_unlocked), (2) prerekwizyty ustrojowe
                    // (check_regime_prerequisites — polityki/instytucje).
                    if (!reg.is_constitution_path_unlocked(target, active_pols, miss))
                        return false;
                    std::string layer2;
                    if (!reg.check_regime_prerequisites(target, active_pols, layer2)) {
                        miss = layer2;
                        return false;
                    }
                    return true;
                };
                const float gx = rx + 14.0f, gy = by + 96.0f, gw = rw - 28.0f, gh = bh - 186.0f;
                const auto tree_view = d4gse::regimetree::evaluate(
                    rtree, reg.current_regime_id, avail,
                    d4gse::regimetree::kCanvasW, d4gse::regimetree::kCanvasH);
                Gdiplus::Pen frame_pen(Gdiplus::Color(255, 44, 64, 92), 1.0f);
                Gdiplus::Pen edge_pen(Gdiplus::Color(255, 58, 72, 96), 1.2f);
                static const Gdiplus::SolidBrush panel_brush(Gdiplus::Color(255, 14, 21, 34));
                d4gse::regimetree::TreeStyle tst;
                tst.f_h2 = &f_h2; tst.f_body = &f_body; tst.f_small = &f_small;
                tst.c_white = &c_white; tst.c_muted = &c_muted; tst.c_gold = &c_gold;
                tst.c_green = &c_green; tst.c_red = &c_red; tst.c_panel = &panel_brush;
                tst.p_frame = &frame_pen; tst.p_edge = &edge_pen;
                d4gse::regimetree::render_regime_tree(g, rtree, tree_view, gx, gy, gw, gh, tst,
                                                      def.name_pl, reg.regime_legitimacy,
                                                      regime_graph_sel);
                // Hitboxy wezlow — te same przeliczenia skali co w render_regime_tree.
                const float tscale = (std::min)(gw / d4gse::regimetree::kCanvasW,
                                                (gh - 60.0f) / d4gse::regimetree::kCanvasH);
                const float tox = gx + (gw - d4gse::regimetree::kCanvasW * tscale) * 0.5f;
                const float toy = gy + 26.0f;
                for (int ni = 0; ni < static_cast<int>(tree_view.nodes.size()); ++ni) {
                    const auto& tnv = tree_view.nodes[static_cast<size_t>(ni)];
                    if (!tnv.def) continue;
                    add_hitbox(tox + tnv.x * tscale, toy + tnv.y * tscale,
                               d4gse::regimetree::kNodeW * tscale, d4gse::regimetree::kNodeH * tscale,
                               ACT_REGIME_TREE_NODE, ni);
                }

            // Dolny box wybranego wezla drzewka + akcja bezposrednia
            const int sn = regime_graph_sel;
            if (sn >= 0 && sn < static_cast<int>(tree_view.nodes.size()) && tree_view.nodes[static_cast<size_t>(sn)].def) {
                const auto& tnv = tree_view.nodes[static_cast<size_t>(sn)];
                const std::string& target_id = tnv.def->id;
                using d4gse::regimetree::NodeState;
                const float bx_y = by + bh - 80.0f;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 24, 38)), rx + 14.0f, bx_y, rw - 28.0f, 72.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(tnv.state != NodeState::BLOCKED ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 244, 86, 86), 1.2f),
                                rx + 14.0f, bx_y, rw - 28.0f, 72.0f, 6.0f);
                g.DrawString(utf8_w(tnv.def->name_pl).c_str(), -1, &f_body, Gdiplus::PointF(rx + 24.0f, bx_y + 6.0f), &c_gold);
                std::string req_str = tnv.state == NodeState::ACTIVE ? "Obecnie obowiazujacy ustroj panstwa."
                    : (tnv.state == NodeState::AVAILABLE ? "Wszystkie warunki spelnione \xe2\x80\x94 mozesz zmienic ustroj!"
                        : (tnv.missing_pl.find("wymaga") == std::string::npos ? ("Brak: " + tnv.missing_pl) : tnv.missing_pl));
                Gdiplus::StringFormat sf_req;
                sf_req.SetTrimming(Gdiplus::StringTrimmingEllipsisWord);
                sf_req.SetFormatFlags(Gdiplus::StringFormatFlagsLineLimit);
                g.DrawString(utf8_w(req_str).c_str(), -1, &f_small, Gdiplus::RectF(rx + 24.0f, bx_y + 28.0f, rw - 48.0f, 40.0f), &sf_req,
                             tnv.state != NodeState::BLOCKED ? &c_green : &c_red);

                int match_act = -1;
                for (size_t ai = 0; ai < reg.available_actions.size(); ++ai) {
                    if (reg.available_actions[ai].target_regime_id == target_id) { match_act = static_cast<int>(ai); break; }
                }
                if (match_act >= 0 && tnv.state != NodeState::ACTIVE) {
                    const auto& mact = reg.available_actions[static_cast<size_t>(match_act)];
                    int mcost = std::max(4, static_cast<int>(std::lround(mact.pc_cost * def.pc_cost_mult)));
                    draw_btn(g, rx + rw - 134.0f, bx_y + 6.0f, 108.0f, 22.0f,
                             L"REFORMA (" + std::to_wstring(mcost) + L")",
                             ACT_REGIME_REFORM, match_act, true,
                             tnv.state == NodeState::AVAILABLE && pc_in_game >= static_cast<float>(mcost));
                }
            }
            return;
            } // rtree.loaded
        }

        float ay = by + 96.0f;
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
            draw_clipped(g, utf8_w(title_str), f_body, is_active_pol ? c_green : c_white,
                         rx + 24, ay + 3, rw - 248, 17.0f);
            draw_clipped(g, utf8_w(act.desc_pl), f_small, c_muted, rx + 24, ay + 23, rw - 248, 14.0f);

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
            bool prereq_ok = reg.is_constitution_path_unlocked(
                dact.target_regime_id, parl.collect_active_policy_ids(), prereq_err);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 24, 38)), rx + 14, list_bottom + 4.0f, rw - 28, 70.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(prereq_ok ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 244, 86, 86), 1.2f),
                            rx + 14, list_bottom + 4.0f, rw - 28, 70.0f, 6.0f);
            draw_clipped(g, utf8_w("WYMAGANIA: " + dact.title_pl), f_body, c_gold,
                         rx + 24, list_bottom + 10.0f, rw - 48, 17.0f);
            std::string req_msg = prereq_ok ? ("[SPELNIONE] " + dact.req_desc_pl) : ("[BRAK] " + prereq_err);
            draw_clipped(g, utf8_w(req_msg), f_small, prereq_ok ? c_green : c_red,
                         rx + 24, list_bottom + 36.0f, rw - 48, 14.0f);
        }
    }

    // --- FOCUS-KON (design 2026-12-06-1245, sekcja 2) -------------------------

    // Kontrakt designu pkt 0.2/4: czas formatuje JEDNA funkcja
    // format_turns_quarters (definicja przy MAP-GS, koniec pliku).

    // Wspolny komponent karty wezla FOCUS/PROG (design pkt 0.3): 116x58, chipy
    // statusow; akcent: gold = FOCUS (decyzja), cyan = PROG (fala B).
    void draw_focus_node_card(Gdiplus::Graphics& g, float x, float y, float w, float h,
                              const std::wstring& name, const std::wstring& tag1, const std::wstring& tag2,
                              const std::wstring& chip, d4gse::focus::NodeStatus st, bool selected,
                              const Gdiplus::Font& f_name, const Gdiplus::Font& f_tag,
                              const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_muted) {
        Gdiplus::Color bg = (st == d4gse::focus::NodeStatus::COMPLETED) ? Gdiplus::Color(255, 22, 60, 88)
            : (st == d4gse::focus::NodeStatus::IN_PROGRESS) ? Gdiplus::Color(255, 30, 44, 46)
            : Gdiplus::Color(255, 26, 34, 52);
        Gdiplus::Color brd = (st == d4gse::focus::NodeStatus::COMPLETED) ? Gdiplus::Color(255, 62, 214, 132)
            : (st == d4gse::focus::NodeStatus::IN_PROGRESS) ? Gdiplus::Color(255, 245, 158, 11)
            : (st == d4gse::focus::NodeStatus::AVAILABLE) ? Gdiplus::Color(255, 234, 179, 8)
            : (st == d4gse::focus::NodeStatus::EXCLUDED) ? Gdiplus::Color(255, 220, 60, 60)
            : Gdiplus::Color(255, 51, 65, 85);
        fill_round_rect(g, Gdiplus::SolidBrush(bg), x, y, w, h, 6.0f);
        Gdiplus::Pen pen(brd, selected ? 2.2f : 1.2f);
        if (st == d4gse::focus::NodeStatus::EXCLUDED) pen.SetDashStyle(Gdiplus::DashStyleDash);
        draw_round_rect(g, pen, x, y, w, h, 6.0f);
        g.DrawString(name.c_str(), -1, &f_name,
                     Gdiplus::RectF(x + 6.0f, y + 4.0f, w - 12.0f, 30.0f), nullptr, &c_white);
        static const Gdiplus::SolidBrush gold_tag(Gdiplus::Color(255, 245, 158, 11));
        g.DrawString(tag1.c_str(), -1, &f_tag, Gdiplus::PointF(x + 6.0f, y + h - 17.0f), &gold_tag);
        if (!tag2.empty()) {
            const float tw = tag2.size() * 5.2f + 4.0f;
            g.DrawString(tag2.c_str(), -1, &f_tag, Gdiplus::PointF(x + w - tw - 4.0f, y + h - 17.0f), &c_muted);
        }
        if (!chip.empty()) {
            const float chw = chip.size() * 5.4f + 10.0f;
            const float chx = x + w - chw - 4.0f;
            Gdiplus::Color chip_bg = (st == d4gse::focus::NodeStatus::COMPLETED) ? Gdiplus::Color(255, 16, 74, 46)
                : (st == d4gse::focus::NodeStatus::IN_PROGRESS) ? Gdiplus::Color(255, 88, 62, 8)
                : (st == d4gse::focus::NodeStatus::EXCLUDED) ? Gdiplus::Color(255, 88, 20, 20)
                : Gdiplus::Color(255, 44, 54, 72);
            fill_round_rect(g, Gdiplus::SolidBrush(chip_bg), chx, y + 3.0f, chw, 13.0f, 3.0f);
            g.DrawString(chip.c_str(), -1, &f_tag, Gdiplus::RectF(chx, y + 3.0f, chw, 13.0f), sf_center_.get(), &c_white);
        }
    }

    static Gdiplus::Color focus_edge_color(d4gse::focus::NodeStatus child_st) {
        switch (child_st) {
            case d4gse::focus::NodeStatus::COMPLETED: return Gdiplus::Color(255, 62, 214, 132);
            case d4gse::focus::NodeStatus::IN_PROGRESS:
            case d4gse::focus::NodeStatus::AVAILABLE: return Gdiplus::Color(255, 245, 158, 11);
            default: return Gdiplus::Color(255, 51, 65, 85);
        }
    }

    void render_focus_panel(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                            float rx, float by, float rw, float bh,
                            const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                            const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                            const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                            const Gdiplus::SolidBrush& c_red) {
        using d4gse::focus::NodeStatus;
        g.DrawString(regime_tree_view ? L"PROGRAMY STRATEGICZNE — DRZEWO" : L"PROGRAMY STRATEGICZNE — ŚCIEŻKI",
                     -1, &f_h2, Gdiplus::PointF(rx + 16, by + 10), &c_gold);

        // GRAF (drzewo/sciezki) + pager poziomow — ten sam wiersz co widok reform.
        draw_btn(g, rx + rw - 224.0f, by + 34.0f, 76.0f, 22.0f,
                 regime_tree_view ? L"DRZEWO [ON]" : L"DRZEWO", ACT_REGIME_TREE_TOGGLE, 0, regime_tree_view, true);
        const int max_lvl = static_cast<int>(parl.focus.max_level());
        const int wl = std::clamp(focus_level, 0, std::max(0, max_lvl - 3));
        if (regime_tree_view) {
            draw_btn(g, rx + rw - 142.0f, by + 34.0f, 28.0f, 22.0f, L"<", ACT_FOCUS_PAGE, -1, false, wl > 0);
            const int hi = std::min(max_lvl + 1, wl + 4);
            std::wstring pg = L"POZIOM " + std::to_wstring(wl + 1) + L"-" + std::to_wstring(hi) +
                              L"/" + std::to_wstring(max_lvl + 1);
            g.DrawString(pg.c_str(), -1, &f_small, Gdiplus::PointF(rx + rw - 108.0f, by + 37.0f), &c_white);
            draw_btn(g, rx + rw - 52.0f, by + 34.0f, 28.0f, 22.0f, L">", ACT_FOCUS_PAGE, +1, false, wl + 4 <= max_lvl);
        }

        const float gx = rx + 14.0f, gy = by + 64.0f, gw = rw - 28.0f, gh = bh - 84.0f;
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 21, 34)), gx, gy, gw, gh, 8.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 44, 64, 92), 1.0f), gx, gy, gw, gh, 8.0f);

        if (!parl.focus.data_ok()) {
            g.DrawString(L"Brak danych programów strategicznych (data\\d4gse\\focus_tree.json nie wczytany).",
                         -1, &f_small, Gdiplus::RectF(gx + 12.0f, gy + 12.0f, gw - 24.0f, 40.0f), nullptr, &c_muted);
            return;
        }

        // FOCUS-AMB: relacje z gracza do krajow (wymogi 'relations' w wezlach dyplomatycznych).
        std::map<std::string, int> focus_rel_map;
        for (const auto& c : parl.world.countries) focus_rel_map[c.id] = c.relations_with_player;
        const d4gse::focus::FocusContext ctx{parl.regime.regime_legitimacy, parl.regime.regime_stability, parl.turn,
                                             &focus_rel_map};
        std::vector<NodeStatus> st(parl.focus.nodes.size());
        std::vector<std::string> rs(parl.focus.nodes.size());
        for (size_t i = 0; i < parl.focus.nodes.size(); ++i)
            st[i] = parl.focus.status_of(parl.focus.nodes[i], ctx, rs[i]);

        const float ncw = 116.0f, nch = 58.0f, gapx = 5.0f, gapy = 22.0f;

        if (!regime_tree_view) {
            // Widok sciezek (A3 / fallback): karty sciezek z paskiem kamieni milowych.
            float cy = gy + 10.0f;
            for (const auto& path : parl.focus.paths) {
                std::vector<int> idxs;
                for (size_t i = 0; i < parl.focus.nodes.size(); ++i)
                    if (parl.focus.nodes[i].path_id == path.id) idxs.push_back(static_cast<int>(i));
                if (idxs.empty()) continue;
                int done_ct = 0;
                int first_open = -1;
                std::string open_reason;
                for (int idx : idxs) {
                    if (st[idx] == NodeStatus::COMPLETED) ++done_ct;
                    else if (first_open < 0) { first_open = idx; open_reason = rs[idx]; }
                }
                const bool path_active = std::any_of(parl.focus.active.begin(), parl.focus.active.end(),
                                                     [&](const d4gse::focus::FocusEngine::Run& r) {
                                                         const int i = parl.focus.index_of(r.node_id);
                                                         return i >= 0 && parl.focus.nodes[i].path_id == path.id;
                                                     });
                const float card_w = std::min(512.0f, gw - 20.0f);
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), gx + 10.0f, cy, card_w, 110.0f, 8.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 44, 64, 92), 1.0f), gx + 10.0f, cy, card_w, 110.0f, 8.0f);
                if (first_open >= 0) add_hitbox(gx + 10.0f, cy, card_w, 110.0f, ACT_FOCUS_SELECT, first_open);
                g.DrawString(utf8_w(path.name_pl).c_str(), -1, &f_h2, Gdiplus::PointF(gx + 24.0f, cy + 10.0f), &c_white);
                g.DrawString(utf8_w(path.desc_pl).c_str(), -1, &f_small, Gdiplus::PointF(gx + 24.0f, cy + 34.0f), &c_muted);
                // pasek kamieni milowych (segmenty = wezly sciezki)
                float seg_x = gx + 24.0f;
                for (size_t si = 0; si < idxs.size(); ++si) {
                    Gdiplus::Color seg = st[idxs[si]] == NodeStatus::COMPLETED ? Gdiplus::Color(255, 62, 214, 132)
                        : (st[idxs[si]] == NodeStatus::IN_PROGRESS ? Gdiplus::Color(255, 245, 158, 11)
                                                                    : Gdiplus::Color(255, 44, 64, 92));
                    fill_round_rect(g, Gdiplus::SolidBrush(seg), seg_x, cy + 56.0f, 8.0f, 6.0f, 2.0f);
                    seg_x += 12.0f;
                }
                std::wstring ml = L"Kamień " + std::to_wstring(done_ct) + L"/" + std::to_wstring(idxs.size());
                g.DrawString(ml.c_str(), -1, &f_small, Gdiplus::PointF(seg_x + 6.0f, cy + 51.0f), &c_muted);
                // chip stanu sciezki + powod blokady
                const bool path_available = first_open >= 0 && st[first_open] == NodeStatus::AVAILABLE;
                const wchar_t* chip_txt = path_active ? L"AKTYWNA" : (path_available ? L"DOSTĘPNA" : L"ZABLOKOWANA");
                const Gdiplus::SolidBrush* chip_brush = path_active ? &c_gold : (path_available ? &c_green : &c_red);
                g.DrawString(chip_txt, -1, &f_small,
                             path_active ? Gdiplus::PointF(gx + card_w - 100.0f, cy + 12.0f)
                                         : Gdiplus::PointF(gx + card_w - 124.0f, cy + 12.0f),
                             chip_brush);
                if (first_open >= 0 && !open_reason.empty() && st[first_open] == NodeStatus::LOCKED)
                    g.DrawString(utf8_w(open_reason).c_str(), -1, &f_small,
                                 Gdiplus::PointF(gx + 24.0f, cy + 84.0f), &c_red);
                if (first_open >= 0 && st[first_open] == NodeStatus::AVAILABLE) {
                    const auto& fn = parl.focus.nodes[first_open];
                    draw_btn(g, gx + card_w - 214.0f, cy + 66.0f, 190.0f, 32.0f,
                             (L"ROZPOCZNIJ (" + std::to_wstring(fn.cost_pc) + L" PC)").c_str(),
                             ACT_FOCUS_SELECT, first_open, true, pc_in_game >= static_cast<float>(fn.cost_pc));
                }
                cy += 122.0f;
                if (cy > gy + gh - 40.0f) break;
            }
            return;
        }

        // Widok drzewa: 4 kolumny (poziomy) x 2 wiersze, pager poziomow.
        const float grid_w = 4.0f * ncw + 3.0f * gapx;
        const float ox = gx + std::max(6.0f, (gw - grid_w) * 0.5f);
        auto cell_x = [&](int level) { return ox + static_cast<float>(level - wl) * (ncw + gapx); };
        auto cell_y = [&](int row) { return gy + 10.0f + static_cast<float>(row) * (nch + gapy); };
        auto visible = [&](int level) { return level >= wl && level <= wl + 3; };

        // linie parent -> child (wymog kind="node")
        for (size_t i = 0; i < parl.focus.nodes.size(); ++i) {
            const auto& n = parl.focus.nodes[i];
            if (!visible(n.level)) continue;
            for (const auto& req : n.requires) {
                if (req.kind != "node") continue;
                const int pi = parl.focus.index_of(req.param);
                if (pi < 0 || !visible(parl.focus.nodes[pi].level)) continue;
                const auto& pn = parl.focus.nodes[pi];
                const float x1 = cell_x(pn.level) + ncw, y1 = cell_y(pn.row) + nch * 0.5f;
                const float x2 = cell_x(n.level), y2 = cell_y(n.row) + nch * 0.5f;
                Gdiplus::Pen epen(focus_edge_color(st[i]), st[i] == NodeStatus::COMPLETED ? 2.0f : 1.5f);
                g.DrawLine(&epen, x1, y1, x2, y2);
            }
        }
        // linie wzajemnego wylaczania (czerwone, przerywane)
        for (size_t i = 0; i < parl.focus.nodes.size(); ++i) {
            const auto& n = parl.focus.nodes[i];
            if (!visible(n.level)) continue;
            for (const auto& ex : n.excludes) {
                const int xi = parl.focus.index_of(ex);
                if (xi < 0 || static_cast<size_t>(xi) <= i || !visible(parl.focus.nodes[xi].level)) continue;
                const auto& xn = parl.focus.nodes[xi];
                Gdiplus::Pen xpen(Gdiplus::Color(255, 220, 60, 60), 1.2f);
                xpen.SetDashStyle(Gdiplus::DashStyleDash);
                g.DrawLine(&xpen, cell_x(n.level) + ncw * 0.5f, cell_y(n.row) + nch * 0.5f,
                           cell_x(xn.level) + ncw * 0.5f, cell_y(xn.row) + nch * 0.5f);
            }
        }
        // karty wezlow
        for (size_t i = 0; i < parl.focus.nodes.size(); ++i) {
            const auto& n = parl.focus.nodes[i];
            if (!visible(n.level)) continue;
            const float x0 = cell_x(n.level), y0 = cell_y(n.row);
            std::wstring chip;
            switch (st[i]) {
                case NodeStatus::COMPLETED: chip = L"DONE"; break;
                case NodeStatus::IN_PROGRESS: chip = L"W TOKU"; break;
                case NodeStatus::LOCKED: chip = L"BLOKADA"; break;
                case NodeStatus::EXCLUDED: chip = L"WYŁĄCZONY"; break;
                default: break;
            }
            std::wstring tag2;
            if (st[i] == NodeStatus::IN_PROGRESS) {
                for (const auto& r : parl.focus.active)
                    if (r.node_id == n.id) tag2 = L"pozost. " + std::to_wstring(r.turns_left) + L" t.";
            } else {
                tag2 = std::to_wstring(n.duration_turns) + L" t.";
            }
            const bool sel = (selected_focus_node == static_cast<int>(i));
            add_hitbox(x0, y0, ncw, nch, ACT_FOCUS_SELECT, static_cast<int>(i));
            draw_focus_node_card(g, x0, y0, ncw, nch, utf8_w(n.name_pl),
                                 std::to_wstring(n.cost_pc) + L" PC", tag2, chip, st[i], sel,
                                 f_small, *f_tag_, c_white, c_muted);
            if ((st[i] == NodeStatus::LOCKED || st[i] == NodeStatus::EXCLUDED) && !rs[i].empty()) {
                std::wstring why = utf8_w(rs[i]);
                if (why.size() > 26) why = why.substr(0, 25) + L"\u2026";
                g.DrawString(why.c_str(), -1, &f_small, Gdiplus::PointF(x0, y0 + nch + 3.0f), &c_red);
            }
        }
        g.DrawString(L"Klik węzła = szczegóły i start • czerwona linia = węzły wzajemnie wyklęte",
                     -1, &f_small, Gdiplus::PointF(gx + 12.0f, gy + gh - 22.0f), &c_muted);
    }

    void render_focus_node_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                 const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                 const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                 const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                 const Gdiplus::SolidBrush& c_red) {
        using d4gse::focus::NodeStatus;
        if (selected_focus_node < 0 || selected_focus_node >= static_cast<int>(parl.focus.nodes.size())) return;
        const auto& node = parl.focus.nodes[selected_focus_node];
        std::map<std::string, int> focus_rel_map; // FOCUS-AMB: wymogi relations w modalu
        for (const auto& c : parl.world.countries) focus_rel_map[c.id] = c.relations_with_player;
        const d4gse::focus::FocusContext ctx{parl.regime.regime_legitimacy, parl.regime.regime_stability, parl.turn,
                                             &focus_rel_map};
        std::string reason;
        const NodeStatus st = parl.focus.status_of(node, ctx, reason);

        float mw = 900.0f, mh = 500.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 22, 38)), mx, my, mw, mh, 14.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.2f), mx, my, mw, mh, 14.0f);
        g.DrawString(utf8_w(node.name_pl).c_str(), -1, &f_h2,
                     Gdiplus::RectF(mx + 26.0f, my + 16.0f, mw - 180.0f, 52.0f), nullptr, &c_gold);
        draw_btn(g, mx + mw - 130.0f, my + 14.0f, 104.0f, 28.0f, L"ZAMKNIJ", ACT_FOCUS_SELECT, -1, false, true);
        g.DrawString(utf8_w(node.desc_pl).c_str(), -1, &f_body,
                     Gdiplus::RectF(mx + 26.0f, my + 72.0f, mw - 52.0f, 40.0f), nullptr, &c_white);

        // WYMAGANIA — kazdy wiersz z kwadratem OK/brak (design 2.4)
        float ry = my + 122.0f;
        g.DrawString(L"WYMAGANIA", -1, &f_small, Gdiplus::PointF(mx + 26.0f, ry), &c_gold);
        ry += 22.0f;
        auto req_row = [&](bool met, const std::wstring& txt) {
            g.FillRectangle(&Gdiplus::SolidBrush(met ? Gdiplus::Color(255, 62, 214, 132) : Gdiplus::Color(255, 90, 100, 120)),
                            mx + 28.0f, ry + 4.0f, 10.0f, 10.0f);
            g.DrawString(txt.c_str(), -1, &f_small, Gdiplus::PointF(mx + 46.0f, ry), met ? &c_white : &c_red);
            ry += 22.0f;
        };
        if (node.requires.empty()) req_row(true, L"Brak wymogów — dostępny od razu.");
        for (const auto& req : node.requires) {
            if (req.kind == "legitimacy")
                req_row(parl.regime.regime_legitimacy >= req.value,
                        L"Legitymizacja >= " + std::to_wstring(req.value) +
                        L" (jest " + std::to_wstring(parl.regime.regime_legitimacy) + L")");
            else if (req.kind == "stability")
                req_row(parl.regime.regime_stability >= req.value,
                        L"Stabilność >= " + std::to_wstring(req.value) +
                        L" (jest " + std::to_wstring(parl.regime.regime_stability) + L")");
            else if (req.kind == "turn")
                req_row(parl.turn >= req.value, L"Dostępne od tury " + std::to_wstring(req.value));
            else if (req.kind == "node") {
                const auto* prev = parl.focus.find(req.param);
                if (prev) {
                    const bool done = parl.focus.completed.count(prev->id) > 0;
                    std::wstring extra = done ? L" (ukończony)" : L" (brak)";
                    for (const auto& r : parl.focus.active)
                        if (r.node_id == prev->id) extra = L" (W TOKU: " + std::to_wstring(r.turns_left) + L" tur)";
                    req_row(done, utf8_w("Poprzedni węzeł: " + prev->name_pl) + extra);
                }
            } else if (req.kind == "relations") {
                // FOCUS-AMB: wiersz relacji z krajem (design 2.4 — powod, nie sama BLOKADA).
                int rel = -101;
                for (const auto& c : parl.world.countries)
                    if (c.id == req.param) { rel = c.relations_with_player; break; }
                if (rel == -101) req_row(false, utf8_w("Brak danych o kraju: " + req.param));
                else req_row(rel >= req.value, (L"Relacje z " + utf8_w(req.param) + L" >= " +
                        std::to_wstring(req.value) + L" (jest " + std::to_wstring(rel) + L")"));
            }
        }

        // EFEKTY / ODBLOKOWANIA
        g.DrawString(L"EFEKTY / ODBLOKOWANIA", -1, &f_small, Gdiplus::PointF(mx + 26.0f, ry + 6.0f), &c_gold);
        ry += 28.0f;
        for (const auto& u : node.unlocks_pl) {
            g.DrawString((L"• " + utf8_w(u)).c_str(), -1, &f_small,
                         Gdiplus::PointF(mx + 46.0f, ry), &c_green);
            ry += 20.0f;
        }
        // exclusive warning
        if (!node.excludes.empty()) {
            std::wstring ex_line = L"Wyklucza się z: ";
            for (size_t i = 0; i < node.excludes.size(); ++i) {
                const auto* ex = parl.focus.find(node.excludes[i]);
                if (i) ex_line += L", ";
                ex_line += utf8_w(ex ? ex->name_pl : node.excludes[i]);
            }
            g.DrawString(ex_line.c_str(), -1, &f_small, Gdiplus::PointF(mx + 46.0f, ry), &c_red);
            ry += 20.0f;
        }

        // KOSZT / CZAS + status
        const float fy = my + mh - 78.0f;
        std::wstring cost_line = L"KOSZT: " + std::to_wstring(node.cost_pc) + L" PC (obecnie " +
                                 std::to_wstring(static_cast<int>(pc_in_game)) + L" PC) • CZAS: " +
                                 format_turns_quarters(node.duration_turns);
        g.DrawString(cost_line.c_str(), -1, &f_body, Gdiplus::PointF(mx + 26.0f, fy), &c_white);
        if (st == NodeStatus::IN_PROGRESS) {
            int left = node.duration_turns;
            for (const auto& r : parl.focus.active)
                if (r.node_id == node.id) left = r.turns_left;
            g.DrawString((L"PROGRAM ROZPOCZĘTY — pozostaje " + std::to_wstring(left) + L" tur").c_str(),
                         -1, &f_body, Gdiplus::PointF(mx + 26.0f, fy + 26.0f), &c_green);
        } else if (st == NodeStatus::COMPLETED) {
            g.DrawString(L"UKOŃCZONY", -1, &f_body, Gdiplus::PointF(mx + 26.0f, fy + 26.0f), &c_green);
        } else {
            const bool can_start = st == NodeStatus::AVAILABLE && pc_in_game >= static_cast<float>(node.cost_pc);
            draw_btn(g, mx + 26.0f, fy + 22.0f, 300.0f, 40.0f,
                     (L"ROZPOCZNIJ PROGRAM (" + std::to_wstring(node.cost_pc) + L" PC)").c_str(),
                     ACT_FOCUS_START, 0, true, can_start);
            if (!can_start) {
                std::wstring why = (st != NodeStatus::AVAILABLE && !reason.empty())
                    ? utf8_w(reason)
                    : (L"Brakuje " + std::to_wstring(node.cost_pc - static_cast<int>(pc_in_game)) + L" PC");
                g.DrawString(why.c_str(), -1, &f_small, Gdiplus::PointF(mx + 340.0f, fy + 34.0f), &c_red);
            }
        }
    }

    // W1 kappi: modal UZASADNIJ CEL WOJNY (wzor KOA-0). Koszt = baza x pasmo
    // Democracy (chipy z integration.ini [m_in1]), pasek timera, cooldown per cel
    // i waznosc casusu widoczne PRZED wydaniem PC; casus jako chip z terminem.
    void render_war_justify_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                  float pc_in_game, const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body,
                                  const Gdiplus::Font& f_small, const Gdiplus::SolidBrush& c_white,
                                  const Gdiplus::SolidBrush& c_gold, const Gdiplus::SolidBrush& c_muted,
                                  const Gdiplus::SolidBrush& c_green, const Gdiplus::SolidBrush& c_red) {
        float mw = 900.0f, mh = 540.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 22, 38)), mx, my, mw, mh, 14.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 239, 68, 68), 2.2f), mx, my, mw, mh, 14.0f);
        g.DrawString(L"UZASADNIJ CEL WOJNY", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 18), &c_gold);
        // UI-C1/BUG: ZAMKNIJ musi przekazac cel w sub_index (-1), bo handler czyta
        // h.sub_index; wczesniej -1 szlo w index i modal otwieral sie ponownie na celu 0.
        draw_btn(g, mx + mw - 130, my + 14, 104, 28, L"ZAMKNIJ", ACT_WAR_JUSTIFY_OPEN, 0, false, true, false, -1);
        const auto& war_e = parl.wars;
        const int turn = parl.turn;
        const int t_idx = war_justify_target_idx;
        if (t_idx < 0 || t_idx >= static_cast<int>(parl.world.map_countries.size())) {
            g.DrawString(L"Brak wybranego celu (zamknij i wybierz kraj na mapie).", -1, &f_small,
                         Gdiplus::PointF(mx + 26, my + 60), &c_muted);
            return;
        }
        const std::string target = parl.world.map_countries[static_cast<size_t>(t_idx)].id;
        std::string tname = target;
        for (const auto& c : parl.world.countries)
            if (parl.world.canonical_country_id(c.id) == parl.world.canonical_country_id(target)) {
                tname = c.name_pl;
                break;
            }
        const int readiness = d4gse::defence::DefenceEngine::instance().readiness_int();
        // Pasmo Democracy (M-IN1): stala + mnoznik z danych, biezace pasmo podswietlone.
        const float dem = war_e.last_democracy;
        const float mult = parl.bridges.in1_mult(dem);
        const int cost = std::max(1, static_cast<int>(std::lround(
            static_cast<float>(war_e.justify_pc_cost) * mult)));
        const int timer = std::max(1, static_cast<int>(std::lround(
            static_cast<float>(war_e.justify_turns) * mult)));
        const bool dem_band = dem >= parl.bridges.in1_high;
        const bool auto_band = dem <= parl.bridges.in1_low;
        int band_x = static_cast<int>(mx + 26);
        auto chip = [&](const std::wstring& label, bool active) {
            Gdiplus::SolidBrush br(active ? Gdiplus::Color(255, 245, 158, 11)
                                          : Gdiplus::Color(255, 36, 50, 74));
            fill_round_rect(g, br, static_cast<float>(band_x), my + 56, 272, 26, 6.0f);
            g.DrawString(label.c_str(), -1, &f_small,
                         Gdiplus::PointF(static_cast<float>(band_x) + 10, my + 61),
                         active ? &c_white : &c_muted);
            band_x += 288;
        };
        chip(L"PASMO: DEMOKRACJA x" + utf8_w(fmt_mult(parl.bridges.in1_high_mult)) +
             L" (Democracy >= " + utf8_w(fmt_mult(parl.bridges.in1_high)) + L")", dem_band);
        chip(L"PASMO: MIESZANE x1,0", !dem_band && !auto_band);
        chip(L"PASMO: AUTOKRACJA x" + utf8_w(fmt_mult(parl.bridges.in1_low_mult)) +
             L" (Democracy <= " + utf8_w(fmt_mult(parl.bridges.in1_low)) + L")", auto_band);
        char head[192];
        std::snprintf(head, sizeof(head), "Cel: %s  |  Koszt: %d PC (baza %d x mnoznik pasma)  |  Timer: %d tur (baza %d)",
                      tname.c_str(), cost, war_e.justify_pc_cost,
                      timer, war_e.justify_turns);
        g.DrawString(utf8_w(head).c_str(), -1, &f_body, Gdiplus::PointF(mx + 26, my + 96), &c_white);
        // Casus (kryzysowy) jako chip z terminem waznosci — widoczny PRZED wydaniem PC.
        {
            std::string cregion;
            const std::string ccas = war_e.casus_belli_check(target, parl.world, cregion);
            const int cv = war_e.casus_valid_left(target, turn);
            float cx = mx + 26;
            if (cv > 0) {
                Gdiplus::SolidBrush gold(Gdiplus::Color(255, 202, 138, 4));
                fill_round_rect(g, gold, cx, my + 128, 420, 26, 6.0f);
                g.DrawString((L"CASUS: justified (wazny jeszcze " + format_turns_quarters(cv) + L")").c_str(),
                             -1, &f_small, Gdiplus::PointF(cx + 10, my + 133), &c_white);
                cx += 436;
            } else if (!ccas.empty()) {
                Gdiplus::SolidBrush gold(Gdiplus::Color(255, 202, 138, 4));
                fill_round_rect(g, gold, cx, my + 128, 420, 26, 6.0f);
                g.DrawString((L"CASUS: " + utf8_w(ccas) + L" (kryzys, region " + utf8_w(cregion) + L")").c_str(),
                             -1, &f_small, Gdiplus::PointF(cx + 10, my + 133), &c_white);
                cx += 436;
            }
            if (war_e.has_pending_justify()) {
                g.DrawString((L"UZASADNIENIE W TOKU (cel: " + utf8_w(war_e.justify_state().target) +
                              L") — casus za " + format_turns_quarters(std::max(0, war_e.justify_state().end_turn - turn))).c_str(),
                             -1, &f_small, Gdiplus::PointF(cx, my + 133), &c_gold);
            }
        }
        // Pasek timera trwajacej justyfikacji.
        if (war_e.has_pending_justify()) {
            const auto& js = war_e.justify_state();
            const float span = static_cast<float>(std::max(1, js.end_turn - js.start_turn));
            const float done = std::clamp(static_cast<float>(turn - js.start_turn) / span, 0.0f, 1.0f);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 36, 50, 74)),
                            mx + 26, my + 162, mw - 52, 12, 6.0f);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 239, 68, 68)),
                            mx + 26, my + 162, (mw - 52) * done, 12, 6.0f);
        }
        // Checklist bramek (powody blokady — wzorzec hotfixu FOCUS).
        {
            float ry = my + 190;
            const int cd = war_e.justify_cooldown_left(target, turn);
            auto row = [&](bool ok, const std::wstring& txt) {
                g.DrawString(((ok ? L"[OK] " : L"[ ] ") + txt).c_str(), -1, &f_small,
                             Gdiplus::PointF(mx + 26, ry), ok ? &c_green : &c_red);
                ry += 22.0f;
            };
            row(pc_in_game >= static_cast<float>(cost),
                L"Punkty polityczne >= " + std::to_wstring(cost) + L" (jest " +
                std::to_wstring(static_cast<int>(pc_in_game)) + L")");
            row(readiness >= war_e.player_declare_readiness_req,
                L"Gotowosc obronna >= " + std::to_wstring(war_e.player_declare_readiness_req) +
                L" (jest " + std::to_wstring(readiness) + L")");
            row(!war_e.has_pending_justify(), L"Brak innej justyfikacji w toku");
            row(cd <= 0, L"Cooldown na ten cel: " +
                (cd > 0 ? L"jeszcze " + format_turns_quarters(cd) : std::wstring(L"brak")));
            row(!war_e.any_war_involving(target), L"Cel nie jest w stanie wojny");
            // Ryzyko moralne M8 — tekst z danych (war_rules.json).
            if (!war_e.justify_moral_text.empty())
                g.DrawString(utf8_w(war_e.justify_moral_text).c_str(), -1, &f_small,
                             Gdiplus::RectF(mx + 26, ry + 4, mw - 52, 60), nullptr, &c_gold);
            // Footer: START / ANULUJ + powod blokady pod przyciskiem.
            const float fy = my + mh - 78.0f;
            if (war_e.has_pending_justify()) {
                draw_btn(g, mx + 26, fy, 300, 40, L"ANULUJ UZASADNIENIE",
                         ACT_WAR_JUSTIFY_CANCEL, 0, false, true);
                g.DrawString(L"Anulowanie nie odpala delty M8, ale cooldown dalej biegnie.",
                             -1, &f_small, Gdiplus::PointF(mx + 344, fy + 12), &c_muted);
            } else {
                std::string reason;
                bool ok = true;
                if (pc_in_game < static_cast<float>(cost)) { ok = false; reason = "Za malo PC."; }
                else if (readiness < war_e.player_declare_readiness_req) { ok = false; reason = "Gotowosc za niska."; }
                else if (cd > 0) { ok = false; reason = "Cooldown na ten cel."; }
                else if (war_e.any_war_involving(target)) { ok = false; reason = "Cel w stanie wojny."; }
                draw_btn(g, mx + 26, fy, 300, 40,
                         (L"ROZPOCZNIJ UZASADNIENIE (" + std::to_wstring(cost) + L" PC)").c_str(),
                         ACT_WAR_JUSTIFY_START, t_idx, true, ok);
                if (!ok) g.DrawString(utf8_w(reason).c_str(), -1, &f_small,
                                      Gdiplus::PointF(mx + 344, fy + 12), &c_red);
            }
        }
    }

    // W1 kappi: dziennik wojny (modal z wiersza WOJNA). Cap wpisow z danych
    // (diary_cap, najnowsze u gory); pasek przewagi dwustronnej wg zdobyczy.
    void render_war_diary_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body,
                                const Gdiplus::Font& f_small, const Gdiplus::SolidBrush& c_white,
                                const Gdiplus::SolidBrush& c_gold, const Gdiplus::SolidBrush& c_muted,
                                const Gdiplus::SolidBrush& c_green, const Gdiplus::SolidBrush& c_red) {
        float mw = 980.0f, mh = 560.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 22, 38)), mx, my, mw, mh, 14.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 239, 68, 68), 2.2f), mx, my, mw, mh, 14.0f);
        g.DrawString(L"DZIENNIK WOJNY", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 18), &c_gold);
        draw_btn(g, mx + mw - 130, my + 14, 104, 28, L"ZAMKNIJ", ACT_WAR_DIARY_OPEN, -1, false, true);
        auto name_of = [&](const std::string& cid) -> std::wstring {
            const std::string can = parl.world.canonical_country_id(cid);
            for (const auto& c : parl.world.countries)
                if (parl.world.canonical_country_id(c.id) == can) return utf8_w(c.name_pl);
            return utf8_w(cid);
        };
        // Aktywne wojny: pasek przewagi dwustronnej (zdobycze terytorialne jako
        // proxy war score; W2 dolaczy formalny score z peace_conference.json).
        float wy = my + 56;
        for (const auto& w : parl.wars.wars) {
            const int total = w.transfers_a + w.transfers_b;
            const float frac = total > 0 ? static_cast<float>(w.transfers_a) / static_cast<float>(total) : 0.5f;
            g.DrawString((name_of(w.a) + L"  vs  " + name_of(w.b) + L"  (tura " +
                          std::to_wstring(parl.turn - w.start_turn) + L")").c_str(),
                         -1, &f_small, Gdiplus::PointF(mx + 26, wy), &c_white);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 220, 38, 38)),
                            mx + 26, wy + 18, (mw - 52) * frac, 10, 4.0f);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 6, 182, 212)),
                            mx + 26 + (mw - 52) * frac, wy + 18, (mw - 52) * (1.0f - frac), 10, 4.0f);
            wy += 40.0f;
        }
        if (parl.wars.wars.empty()) {
            g.DrawString(L"Brak aktywnych wojen — wpisy historyczne ponizej.", -1, &f_small,
                         Gdiplus::PointF(mx + 26, wy), &c_muted);
            wy += 22.0f;
        }
        g.DrawString(L"WPISY (najnowsze u gory)", -1, &f_small, Gdiplus::PointF(mx + 26, wy + 4), &c_gold);
        wy += 26.0f;
        int shown = 0;
        for (const auto& d : parl.wars.diary()) {
            if (wy > my + mh - 40.0f || shown >= parl.wars.diary_cap) break;
            std::wstring line = L"T+" + std::to_wstring(d.turn) + L"  " + utf8_w(d.text);
            draw_clipped(g, line, f_small, c_white, mx + 26, wy, mw - 52.0f, 18.0f);
            if (!d.delta.empty())
                draw_clipped(g, utf8_w("(" + d.delta + ")"), f_small, c_gold, mx + mw - 254, wy, 230.0f, 18.0f);
            wy += 20.0f;
            ++shown;
        }
        if (shown == 0)
            g.DrawString(L"Brak wpisow — dziennik zapisuje deklaracje, fronty, kapitulacje, pokoj i gwarancje.",
                         -1, &f_small, Gdiplus::PointF(mx + 26, wy), &c_muted);
    }

    static std::string fmt_mult(float v) {
        char b[32];
        std::snprintf(b, sizeof(b), "%.2f", static_cast<double>(v));
        std::string s(b);
        // przecinek dziesietny (PL)
        for (auto& ch : s) if (ch == '.') ch = ',';
        return s;
    }

    // PREZ-1: modal wyboru kandydata prezydenckiego z poslow partii gracza (design §3.2).
    void render_pres_candidate_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                     const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body,
                                     const Gdiplus::Font& f_small, const Gdiplus::SolidBrush& c_white,
                                     const Gdiplus::SolidBrush& c_gold, const Gdiplus::SolidBrush& c_muted,
                                     const Gdiplus::SolidBrush& c_green, const Gdiplus::SolidBrush& c_red) {
        float mw = 900.0f, mh = 460.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 22, 38)), mx, my, mw, mh, 14.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.2f), mx, my, mw, mh, 14.0f);
        g.DrawString(L"WYZNACZ KANDYDATA PREZYDENCKIEGO", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 18), &c_gold);
        draw_btn(g, mx + mw - 130, my + 14, 104, 28, L"ZAMKNIJ", ACT_PRES_CANDIDATE, -1, false, true);
        g.DrawString(L"Wybrany pose\u0142 dostaje bonus kampanii. Bez wyboru kampania dzia\u0142a na kandydata partii (bonus +4,5).",
                     -1, &f_small, Gdiplus::PointF(mx + 26, my + 52), &c_muted);
        // Poslowie partii gracza (auto-derived z parliament; naprawa fallbacku na obcego kandydata).
        int row = 0;
        int player_mp_count = 0;
        int sel_mp_index = -1;
        for (const auto& mp : parl.mps) {
            if (mp.party_id != parl.player_party_id) continue;
            if (row >= 8) break;
            const float ry = my + 78.0f + row * 40.0f;
            const bool sel = (pres_cand_sel == row);
            fill_round_rect(g, Gdiplus::SolidBrush(sel ? Gdiplus::Color(255, 30, 52, 84) : Gdiplus::Color(255, 22, 33, 52)),
                            mx + 26, ry, mw - 52, 36.0f, 6.0f);
            draw_round_rect(g, Gdiplus::Pen(sel ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 44, 64, 92), sel ? 1.6f : 1.0f),
                            mx + 26, ry, mw - 52, 36.0f, 6.0f);
            add_hitbox(mx + 26, ry, mw - 52, 36.0f, ACT_PRES_CANDIDATE, row);
            const parl::Party* pp = nullptr;
            for (const auto& p : parl.parties) if (p.id == mp.party_id) { pp = &p; break; }
            if (pp) {
                Gdiplus::SolidBrush dot_br(Gdiplus::Color(255, pp->r, pp->g, pp->b));
                g.FillEllipse(&dot_br, mx + 36, ry + 11, 14.0f, 14.0f);
            }
            g.DrawString(utf8_w(shortened_utf8(mp.name, 30)).c_str(), -1, &f_body, Gdiplus::PointF(mx + 58, ry + 8), &c_white);
            g.DrawString(utf8_w(pp ? shortened_utf8(pp->name, 16) : mp.party_id).c_str(), -1, &f_small,
                         Gdiplus::PointF(mx + 330, ry + 10), &c_muted);
            wchar_t cell[64];
            const int loy = static_cast<int>(std::lround(mp.loyalty * 100.0f));
            std::swprintf(cell, 64, L"lojalno\u015b\u0107 %d%%", loy);
            g.DrawString(cell, -1, &f_small, Gdiplus::PointF(mx + 520, ry + 10),
                         loy < 45 ? &c_red : (loy < 70 ? &c_gold : &c_green));
            // Kompetencja: deterministyczna z nazwy (brak pola w MP) — do kolorowania i sortowania wizualnego.
            uint32_t hsh = 2166136261u;
            for (unsigned char ch : mp.name) { hsh ^= ch; hsh *= 16777619u; }
            const int comp = static_cast<int>(hsh % 55u) + 40;
            std::swprintf(cell, 64, L"kompetencja %d%%", comp);
            g.DrawString(cell, -1, &f_small, Gdiplus::PointF(mx + 680, ry + 10),
                         comp < 45 ? &c_red : (comp < 70 ? &c_gold : &c_green));
            if (mp.index == parl.player_candidate_mp_index) {
                g.DrawString(L"(obecny)", -1, &f_small, Gdiplus::PointF(mx + mw - 110, ry + 10), &c_green);
            }
            if (sel) sel_mp_index = mp.index;
            ++row;
            ++player_mp_count;
        }
        if (player_mp_count == 0)
            g.DrawString(L"Twoja partia nie ma pos\u0142\u00f3w \u2014 kampania dzia\u0142a na kandydata partii.",
                         -1, &f_body, Gdiplus::PointF(mx + 26, my + 96), &c_red);
        draw_btn(g, mx + 26, my + mh - 64, 280, 40, L"WYZNACZ KANDYDATA",
                 ACT_PRES_CANDIDATE_CONFIRM, 0, true, sel_mp_index >= 0, false, sel_mp_index);
        g.DrawString(L"Naprawia fallback: kampania nigdy nie trafi w obcego kandydata.", -1, &f_small,
                     Gdiplus::PointF(mx + 320, my + mh - 52), &c_muted);
    }

    void render_negotiation_table_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                        const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                        const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                        const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                        const Gdiplus::SolidBrush& c_red) {
        float mw = PANEL_W - 220.0f, mh = 570.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 14, 22, 38)), mx, my, mw, mh, 14.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.2f), mx, my, mw, mh, 14.0f);

        // KOA-0: stol faz negocjacji — FORMACJA hostuje istniejacy panel formacji,
        // RENEGOCJACJE hostuje ultimatum/obieg warunkow paktu, stan pusty listuje
        // "z kim i za ile" (koszt z coalition_pact_cost).
        g.DrawString(L"ST\u00d3\u0141 NEGOCJACJI", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 18), &c_gold);
        draw_btn(g, mx + mw - 130, my + 14, 104, 28, L"ZAMKNIJ", ACT_NEGOT_MODAL_TOGGLE, 0, false, true);

        const bool formation_active = parl.formation_phase != parl::FormationPhase::NONE &&
                                      parl.formation_phase != parl::FormationPhase::COMPLETE;
        const bool pact_active = parl.coalition_pact.active;
        if (negotiation_mode == 0 && !formation_active) negotiation_mode = -1;
        if (negotiation_mode == 1 && !pact_active) negotiation_mode = -1;

        draw_btn(g, mx + 26, my + 54, 150, 26, L"FORMACJA", ACT_NEGOT_MODE, 0,
                 negotiation_mode == 0, formation_active);
        draw_btn(g, mx + 186, my + 54, 180, 26, L"RENEGOCJACJE", ACT_NEGOT_MODE, 1,
                 negotiation_mode == 1, pact_active);
        if (!formation_active)
            g.DrawString(L"Brak fazy formacji (aktywuje po wyborach bez wi\u0119kszo\u015bci)", -1, &f_small,
                         Gdiplus::PointF(mx + 186, my + 86), &c_muted);
        if (!pact_active && formation_active)
            g.DrawString(L"Renegocjacje wymagaj\u0105 aktywnego paktu", -1, &f_small,
                         Gdiplus::PointF(mx + 376, my + 86), &c_muted);

        int primary_partner_idx = -1;
        for (size_t pi3 = 0; pi3 < parl.parties.size(); ++pi3)
            if (parl.parties[pi3].id == parl.coalition_pact.partner_party_id) { primary_partner_idx = static_cast<int>(pi3); break; }
        const parl::Party* gov_p = parl.parties.empty() ? nullptr : &parl.parties[0];
        for (const auto& pp : parl.parties) if (pp.status == parl::PartyStatus::GOV_LEAD) { gov_p = &pp; break; }

        if (negotiation_mode == 0) {
            // FORMACJA: istniejacy panel formacji w ciele modala (zero przepisywania).
            render_formation_panel(g, parl, pc_in_game, mx + 16.0f, my + 96.0f, mw - 32.0f, my + mh - 112.0f,
                                   f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
        } else if (negotiation_mode == 1) {
            // RENEGOCJACJE: ultimatum (odrebna akcja KONTR -3 PC) + wymiana warunkow paktu (-1 PC).
            float ry = my + 100.0f;
            if (parl.active_demand.active) {
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 48, 30, 16)), mx + 26, ry, mw - 52, 108.0f, 8.0f);
                draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 184, 56), 1.4f), mx + 26, ry, mw - 52, 108.0f, 8.0f);
                g.DrawString(L"AKTYWNE \u017b\u0104DANIE PARTNERA", -1, &f_body, Gdiplus::PointF(mx + 40, ry + 10), &c_gold);
                g.DrawString(utf8_w(parl.active_demand.party_name + " (do konca: " +
                                    std::to_string(parl.active_demand.turns_remaining) + " t.): " +
                                    parl.active_demand.policy_title_pl).c_str(), -1, &f_small,
                             Gdiplus::RectF(mx + 40, ry + 32, mw - 200, 32.0f), nullptr, &c_white);
                if (parl.coalition_friction > 45)
                    g.DrawString(utf8_w("Tarcia koalicyjne rosn\u0105 (" + std::to_string(parl.coalition_friction) + "%) \xe2\x80\x94 ryzyko buntu").c_str(),
                                 -1, &f_small, Gdiplus::PointF(mx + 40, ry + 66), &c_red);
                draw_btn(g, mx + mw - 150, ry + 12, 116, 26, L"SPE\u0141NIJ", ACT_RESOLVE_DEMAND, 1, true, true);
                draw_btn(g, mx + mw - 150, ry + 44, 116, 26,
                         parl.active_demand.countered ? L"KONTR ZU\u017bYTA" : L"KONTR (-3 PC)",
                         ACT_COUNTER_DEMAND, 0, false, !parl.active_demand.countered && pc_in_game >= 3.0f);
                ry += 118.0f;
            }
            if (pact_active) {
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), mx + 26, ry, mw - 52, 150.0f, 8.0f);
                g.DrawString(utf8_w("Twarde zobowiazanie: " + parl.coalition_pact.hard_demand).c_str(), -1, &f_body,
                             Gdiplus::PointF(mx + 40, ry + 12), &c_white);
                draw_btn(g, mx + mw - 230, ry + 8, 186, 30, L"ZG\u0141O\u015a PROJEKT Z PAKTU", ACT_COAL_COMMIT, 0, true, true, false, primary_partner_idx);
                for (int si = 0; si < 2; ++si) {
                    const float sy = ry + 46.0f + si * 48.0f;
                    g.DrawString(utf8_w("Karta #" + std::to_string(si + 1) + ": " + parl.coalition_pact.swappable_demands[si]).c_str(),
                                 -1, &f_small, Gdiplus::PointF(mx + 40, sy + 8), &c_muted);
                    draw_btn(g, mx + mw - 230, sy, 186, 32, L"WYMIEN WARUNEK (-1 PC)",
                             ACT_SWAP_DEMAND, si, false, pc_in_game >= 1.0f, false, primary_partner_idx);
                }
                ry += 160.0f;
            }
            g.DrawString(L"HISTORIA NEGOCJACJI:", -1, &f_small, Gdiplus::PointF(mx + 40, ry), &c_gold);
            for (size_t i = 0; i < parl.coalition_activity_log.size() && i < 3; ++i) {
                const auto& entry = parl.coalition_activity_log[parl.coalition_activity_log.size() - 1 - i];
                draw_clipped(g, utf8_w(entry), f_small, c_muted, mx + 40, ry + 18.0f + static_cast<float>(i) * 15.0f, mw - 80, 14.0f);
            }
        } else {
            // Stan pusty: "z kim i za ile" — jedna lista, klik rozwija pare akcji.
            g.DrawString(L"Z KIM MO\u017bNA NEGOCJOWA\u0106", -1, &f_h2, Gdiplus::PointF(mx + 26, my + 100), &c_gold);
            
            // E3: count eligible parties for pager
            int eligible_parties = 0;
            for (size_t i = 0; i < parl.parties.size(); ++i) {
                const auto& p = parl.parties[i];
                if (p.status != parl::PartyStatus::GOV_LEAD && p.status != parl::PartyStatus::BANNED) ++eligible_parties;
            }
            const int negoc_per_page = 5;
            const int negoc_total_pages = (eligible_parties + negoc_per_page - 1) / negoc_per_page;
            
            // Pager info
            if (negoc_total_pages > 1) {
                int first_eligible = 0;
                for (int i = 0, count = 0; i < static_cast<int>(parl.parties.size()) && count < negotiation_table_page * negoc_per_page; ++i) {
                    const auto& p = parl.parties[i];
                    if (p.status != parl::PartyStatus::GOV_LEAD && p.status != parl::PartyStatus::BANNED) ++count;
                    first_eligible = i + 1;
                }
                int last_eligible = first_eligible;
                for (int i = first_eligible, count = negotiation_table_page * negoc_per_page; 
                     i < static_cast<int>(parl.parties.size()) && count < (negotiation_table_page + 1) * negoc_per_page; 
                     ++i) {
                    const auto& p = parl.parties[i];
                    if (p.status != parl::PartyStatus::GOV_LEAD && p.status != parl::PartyStatus::BANNED) {++count; last_eligible = i + 1;}
                }
                wchar_t page_info[64];
                std::swprintf(page_info, 64, L"Partie %d-%d z %d", 
                    first_eligible + 1, last_eligible, eligible_parties);
                g.DrawString(page_info, -1, &f_small, Gdiplus::PointF(mx + 26, my + 118), &c_muted);
            }
            
            float ry = my + 134.0f;
            int listed = 0;
            int shown_on_page = 0;
            for (size_t i = 0; i < parl.parties.size() && shown_on_page < negoc_per_page; ++i) {
                const auto& p = parl.parties[i];
                if (p.status == parl::PartyStatus::GOV_LEAD || p.status == parl::PartyStatus::BANNED) continue;
                
                // Only show parties for current page
                int party_page = listed / negoc_per_page;
                if (party_page < negotiation_table_page) {++listed; continue;}
                if (party_page > negotiation_table_page) break;
                
                const int cost = coalition_pact_cost(p.seats);
                const bool expanded = (negoc_table_sel == static_cast<int>(i));
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)),
                                mx + 26, ry, mw - 52, expanded ? 84.0f : 40.0f, 6.0f);
                add_hitbox(mx + 26, ry, mw - 52, 40.0f, ACT_NEGOT_SEL, static_cast<int>(i));
                Gdiplus::SolidBrush cbr(Gdiplus::Color(255, p.r, p.g, p.b));
                g.FillEllipse(&cbr, mx + 36, ry + 13, 14.0f, 14.0f);
                g.DrawString(utf8_w(shortened_utf8(p.name, 26)).c_str(), -1, &f_body, Gdiplus::PointF(mx + 58, ry + 9), &c_white);
                const int compat_pct = gov_p ? std::clamp(static_cast<int>(std::lround(
                    (parl::ParliamentEngine::dot_align(gov_p->ideology, p.ideology) + 1.0f) * 50.0f)), 0, 100) : 50;
                wchar_t cols[128];
                swprintf_s(cols, L"%d mand.  |  rel %d%%", p.seats, p.relationship);
                g.DrawString(cols, -1, &f_small, Gdiplus::PointF(mx + 340, ry + 12),
                             p.relationship < 35 ? &c_red : (p.relationship < 55 ? &c_gold : &c_green));
                swprintf_s(cols, L"zgodno\u015b\u0107 %d%%", compat_pct);
                g.DrawString(cols, -1, &f_small, Gdiplus::PointF(mx + 500, ry + 12),
                             compat_pct < 35 ? &c_red : (compat_pct < 55 ? &c_gold : &c_green));
                swprintf_s(cols, L"koszt paktu: %d PC", cost);
                g.DrawString(cols, -1, &f_body, Gdiplus::RectF(mx + mw - 190, ry + 10, 170, 20.0f), sf_center_.get(), &c_white);
                if (expanded) {
                    draw_btn(g, mx + 40, ry + 42, 320, 34,
                             (L"ZAWI\u0104\u017b PAKT (-" + std::to_wstring(cost) + L" PC)").c_str(),
                             ACT_TOGGLE_COALITION, static_cast<int>(i), true, pc_in_game >= static_cast<float>(cost));
                    draw_btn(g, mx + 376, ry + 42, 260, 34, L"PRZEKSZTA\u0141\u0106 W SATELIT\u0118 (-5 PC)",
                             ACT_SATELLITE_PARTY, static_cast<int>(i), false, !p.is_satellite && pc_in_game >= 5.0f);
                }
                ry += expanded ? 92.0f : 44.0f;
                ++listed;
                ++shown_on_page;
                if (ry > my + mh - 60.0f) break;
            }
            if (listed == 0)
                g.DrawString(L"Brak partii opozycyjnych do negocjacji.", -1, &f_body,
                             Gdiplus::PointF(mx + 26, ry), &c_muted);
            
            // Pager buttons
            if (negoc_total_pages > 1) {
                const float pager_y = ry + 4.0f;
                if (negotiation_table_page > 0) {
                    draw_btn(g, mx + 26, pager_y, 80.0f, 30.0f, L"< POPRZEDNIA", ACT_NEGOT_TABLE_PAGE_PREV, 0, true, true);
                }
                if (negotiation_table_page < negoc_total_pages - 1) {
                    draw_btn(g, mx + mw - 106, pager_y, 80.0f, 30.0f, L"NAST\u0118PNA >", ACT_NEGOT_TABLE_PAGE_NEXT, 0, true, true);
                }
            }
            
            g.DrawString(L"Koszt paktu przy stole wg mandatu \u2022 twardy warunek paktu: 4 tury.", -1, &f_body,
                         Gdiplus::PointF(mx + 26, my + mh - 44), &c_muted);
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
        const bool unlocked = is_cur ||
            reg.is_constitution_path_unlocked(target_id, active_pols, prereq_err);

        float mw = PANEL_W - 320.0f, mh = 540.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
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

    void render_interinstitutional_crisis_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                                const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body,
                                                const Gdiplus::Font& f_small, const Gdiplus::SolidBrush& c_white,
                                                const Gdiplus::SolidBrush& c_gold, const Gdiplus::SolidBrush& c_muted,
                                                const Gdiplus::SolidBrush& c_red) {
        const auto& reg = parl.regime;
        float mw = PANEL_W - 240.0f, mh = 340.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 18, 22, 36)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 2.2f), mx, my, mw, mh, 12.0f);
        g.DrawString(L"KRYZYS MI\u0118DZYINSTYTUCJONALNY", -1, &f_h2,
                     Gdiplus::PointF(mx + 26, my + 22), &c_gold);

        char detail[192];
        std::snprintf(detail, sizeof(detail),
            "GP-PM: %d%% | GP-Sejm: %d%% | PM-Sejm: %d%% | Legitymizacja: %d/100",
            reg.exec_conflict.head_vs_pm, reg.exec_conflict.head_vs_sejm,
            reg.exec_conflict.pm_vs_sejm, reg.regime_legitimacy);
        g.DrawString(utf8_w(detail).c_str(), -1, &f_body, Gdiplus::PointF(mx + 26, my + 62), &c_white);
        g.DrawString(utf8_w(reg.exec_conflict.last_conflict_note).c_str(), -1, &f_small,
                     Gdiplus::RectF(mx + 26, my + 92, mw - 52, 48.0f), nullptr, &c_muted);
        g.DrawString(L"Wybierz sposob wyj\u015bcia z impasu:", -1, &f_small,
                     Gdiplus::PointF(mx + 26, my + 146), &c_muted);
        draw_btn(g, mx + 26, my + 180, mw - 52, 54,
                 L"1. RADA GABINETOWA I KOMPROMIS (+6 legitymizacji, mniej tar\u0107 i oporu)",
                 ACT_RESOLVE_CRISIS, 0, true, true);
        draw_btn(g, mx + 26, my + 248, mw - 52, 54,
                 L"2. TWARDE ROZSTRZYGNI\u0118CIE (mniejsze ust\u0119pstwa, -8 legitymizacji, wi\u0119kszy op\u00f3r)",
                 ACT_RESOLVE_CRISIS, 1, false, true);
    }

    void render_regime_crisis_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                    const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                    const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                    const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                    const Gdiplus::SolidBrush& c_red) {
        const auto& reg = parl.regime;
        float mw = PANEL_W - 240.0f, mh = 490.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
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

    // P3: papier konstytucji (prawa kolumna modala) — 10 artykulow strony,
    // teksty z parl.get_article_text (kappi, parliament.hpp).
    void draw_constitution_paper(Gdiplus::Graphics& g, float x, float y, float w, float h,
                                 const parl::ParliamentEngine& parl, int page,
                                 const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                 const char* stage_lbl) {
        Gdiplus::SolidBrush paper(Gdiplus::Color(255, 232, 226, 208));
        Gdiplus::SolidBrush ink(Gdiplus::Color(255, 43, 43, 43));
        Gdiplus::SolidBrush dim(Gdiplus::Color(255, 110, 104, 90));
        Gdiplus::SolidBrush gold(Gdiplus::Color(255, 160, 120, 20));
        fill_round_rect(g, paper, x, y, w, h, 6.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 43, 43, 43), 1.2f), x, y, w, h, 6.0f);
        draw_btn(g, x + w - 92, y + 4, 80, 20,
                 constitution_show_paper ? L"UKRYJ" : L"POKAZ", ACT_CONST_PAGE, 5,
                 false, true, constitution_show_paper);
        g.DrawString(L"PROJEKT KONSTYTUCJI", -1, &f_body, Gdiplus::PointF(x + 14, y + 8), &ink);
        char th[48];
        std::snprintf(th, sizeof(th), "tura %d", parl.turn);
        g.DrawString(utf8_w(th).c_str(), -1, &f_small, Gdiplus::PointF(x + w - 180, y + 12), &dim);
        if (!constitution_show_paper) {
            g.DrawString(L"Papier ukryty - wlacz przyciskiem UKRYJ/POKAZ.", -1, &f_small,
                         Gdiplus::PointF(x + 14, y + 60), &dim);
            return;
        }
        g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 200, 192, 168)),
                        x + 10, y + 32, w - 20, 1.0f);
        const int start_i = std::clamp(page, 0, 4) * 10;
        auto state = g.Save();
        g.SetClip(Gdiplus::RectF(x + 8, y + 38, w - 16, h - 66));
        float ty = y + 42.0f;
        for (int k = 0; k < 10; ++k) {
            const int aidx = start_i + k;
            if (aidx >= 50) break;
            char aid[8];
            std::snprintf(aid, sizeof(aid), "A%02d", aidx + 1);
            std::string title;
            for (const auto& a : parl.constitution.articles)
                if (a.id == aid) { title = a.title_pl; break; }
            std::string text = parl.get_article_text(aid, parl.constitution);
            for (auto& ch : text) if (ch == '\n' || ch == '\r') ch = ' ';
            std::string line = std::string("Art. ") + std::to_string(aidx + 1) + ". " +
                               (title.empty() ? std::string("artykul") : title) + " - " + text;
            if (line.size() > 118) line = line.substr(0, 115) + "...";
            g.DrawString(utf8_w(line).c_str(), -1, &f_small,
                         Gdiplus::PointF(x + 14, ty), &ink);
            ty += 17.0f;
        }
        g.Restore(state);
        g.DrawString(utf8_w(std::string("Ratyfikacja: ") + stage_lbl).c_str(), -1, &f_small,
                     Gdiplus::PointF(x + 14, y + h - 22), &gold);
    }

    // P3: panel reakcji zagranicznych — prognoza przed ratyfikacja
    // (dane: parl.compute_constitution_reactions, kappi).
    void draw_constitution_reactions(Gdiplus::Graphics& g, float x, float y, float w, float h,
                                     const parl::ParliamentEngine& parl,
                                     const Gdiplus::Font& f_body, const Gdiplus::Font& f_small) {
        Gdiplus::SolidBrush panel(Gdiplus::Color(255, 18, 26, 42));
        Gdiplus::SolidBrush white(Gdiplus::Color(255, 230, 236, 245));
        Gdiplus::SolidBrush muted(Gdiplus::Color(255, 140, 160, 190));
        Gdiplus::SolidBrush c_green(Gdiplus::Color(255, 60, 200, 120));
        Gdiplus::SolidBrush c_red(Gdiplus::Color(255, 230, 90, 90));
        Gdiplus::SolidBrush c_gold(Gdiplus::Color(255, 230, 190, 80));
        fill_round_rect(g, panel, x, y, w, h, 6.0f);
        g.DrawString(L"REAKCJE MIEDZYNARODOWE (prognoza)", -1, &f_body,
                     Gdiplus::PointF(x + 12, y + 7), &c_gold);
        draw_btn(g, x + w - 92, y + 4, 80, 20,
                 constitution_show_reactions ? L"UKRYJ" : L"POKAZ", ACT_CONST_PAGE, 6,
                 false, true, constitution_show_reactions);
        if (!constitution_show_reactions) {
            g.DrawString(L"Panel ukryty - wlacz przyciskiem UKRYJ/POKAZ.", -1, &f_small,
                         Gdiplus::PointF(x + 12, y + 30), &muted);
            return;
        }
        std::vector<parl::ForeignReaction> rxns;
        rxns = parl.compute_constitution_reactions(
            parl.regime.const_draft,
            const_cast<d4gse::world::WorldEngine&>(parl.world));
        std::map<std::string, int> totals;
        for (const auto& r : rxns) totals[r.country_id] += r.delta;
        std::vector<std::pair<std::string, int>> rows(totals.begin(), totals.end());
        std::sort(rows.begin(), rows.end(),
                  [](const auto& a, const auto& b) { return std::abs(a.second) > std::abs(b.second); });
        if (rows.empty()) {
            g.DrawString(L"Brak danych reakcji (constitution_reactions.json).", -1, &f_small,
                         Gdiplus::PointF(x + 12, y + 32), &muted);
            return;
        }
        auto state = g.Save();
        g.SetClip(Gdiplus::RectF(x + 4, y + 30, w - 8, h - 38));
        float ry = y + 34.0f;
        const float row_h = 15.0f;
        int shown = 0;
        for (const auto& row : rows) {
            if (ry + row_h > y + h - 6) break;
            std::string cname = row.first;
            for (const auto& c : parl.world.countries)
                if (d4gse::world::WorldEngine::canonical_country_id(c.id) ==
                    d4gse::world::WorldEngine::canonical_country_id(row.first)) {
                    cname = c.name_pl; break;
                }
            g.DrawString(utf8_w(cname).c_str(), -1, &f_small,
                         Gdiplus::PointF(x + 12, ry), &white);
            char dv[24];
            std::snprintf(dv, sizeof(dv), "%+d", row.second);
            const Gdiplus::SolidBrush* dc = row.second > 0 ? &c_green : (row.second < 0 ? &c_red : &c_gold);
            g.DrawString(utf8_w(dv).c_str(), -1, &f_small,
                         Gdiplus::PointF(x + w - 52, ry), dc);
            ry += row_h;
            ++shown;
        }
        g.Restore(state);
        if (shown < static_cast<int>(rows.size())) {
            char more[48];
            std::snprintf(more, sizeof(more), "... i %d innych", static_cast<int>(rows.size()) - shown);
            g.DrawString(utf8_w(more).c_str(), -1, &f_small,
                         Gdiplus::PointF(x + 12, y + h - 18), &muted);
        }
    }

    void render_constitution_modal(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                                   const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                                   const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                   const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                   const Gdiplus::SolidBrush& c_red) {
        const auto& cd = parl.regime.const_draft;
        float mw = PANEL_W - 140.0f, mh = 556.0f;
        float mx = 0.0f, my = 0.0f;
        modal_rect(mw, mh, mx, my);
        modal_scrim(g);
        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 16, 22, 36)), mx, my, mw, mh, 12.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 184, 56), 2.0f), mx, my, mw, mh, 12.0f);
        g.DrawString(L"KREATOR: NOWA KONSTYTUCJA (50 PRZEPIS\u00d3W, 5 STRON)", -1, &f_h2, Gdiplus::PointF(mx + 24, my + 14), &c_gold);
        draw_btn(g, mx + mw - 520, my + 12, 46, 26, L"1", ACT_CONST_PAGE, 0, const_page == 0, true);
        draw_btn(g, mx + mw - 468, my + 12, 46, 26, L"2", ACT_CONST_PAGE, 1, const_page == 1, true);
        draw_btn(g, mx + mw - 416, my + 12, 46, 26, L"3", ACT_CONST_PAGE, 2, const_page == 2, true);
        draw_btn(g, mx + mw - 364, my + 12, 46, 26, L"4", ACT_CONST_PAGE, 3, const_page == 3, true);
        draw_btn(g, mx + mw - 312, my + 12, 46, 26, L"5", ACT_CONST_PAGE, 4, const_page == 4, true);
        draw_btn(g, mx + mw - 246, my + 12, 114, 26, L"RESET PROCEDURY", ACT_CONST_RESET, 0, false,
                 parl.pending_regime_action_id.empty() &&
                 (parl.const_ratification_stage != parl::ConstRatificationStage::NONE || !parl.bills.empty()));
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
        // Kompromis (c): prog wyborczy ma minimum narzucone przez ustroj docelowy.
        std::string thr_floor_name = std::to_string(cd.electoral_threshold_pct) + "%";
        {
            const int thr_floor_ui = parl.regime.min_electoral_threshold_pct_for(cd.target_regime_id);
            if (thr_floor_ui > 0)
                thr_floor_name += " [Ustroj narzuca min. " + std::to_string(thr_floor_ui) + "%]";
        }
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
            {9,  "10. Prog Wyborczy:", thr_floor_name},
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
        // P3: lewy kreator zwezony do kolumny 384 px; prawa kolumna = papier + reakcje.
        const float col_x = mx + 16.0f, col_w = 384.0f;
        float ry = my + 48.0f;
        for (int k = 0; k < 10; ++k) {
            const auto& r = all_rows[start_i + k];
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), col_x, ry, col_w, 34.0f, 5.0f);
            g.DrawString(utf8_w(r.label).c_str(), -1, &f_small, Gdiplus::PointF(col_x + 10, ry + 3), &c_muted);
            g.DrawString(utf8_w(r.val).c_str(), -1, &f_small,
                         Gdiplus::RectF(col_x + 10, ry + 18, col_w - 102, 14.0f), nullptr, &c_white);
            draw_btn(g, col_x + col_w - 86, ry + 4, 36, 26, L"<", ACT_CONST_EDIT, r.field, false, true, false, -1);
            draw_btn(g, col_x + col_w - 44, ry + 4, 36, 26, L">", ACT_CONST_EDIT, r.field, false, true, false, +1);
            ry += 38.0f;
        }

        const char* stage_lbl = "Brak aktywnej procedury";
        if (parl.const_ratification_stage == parl::ConstRatificationStage::SEJM_FIRST) stage_lbl = "Etap 1/5: Glosowanie w Sejmie";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::SENATE_AMENDMENTS) stage_lbl = "Etap 2/5: Poprawki Senatu";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::SEJM_SECOND) stage_lbl = "Etap 3/5: II Glosowanie Sejmu";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::REFERENDUM)
            stage_lbl = parl.pending_regime_action_id.empty() ? "Etap 4/5: Referendum" : "Referendum zmiany ustroju";
        else if (parl.const_ratification_stage == parl::ConstRatificationStage::HEAD_SIGNATURE) stage_lbl = "Etap 5/5: Podpis Glowy Panstwa";
        std::string old_rule_str = std::string("Strona ") + std::to_string(const_page + 1) + "/5  |  " + parl.constitution.status_line() + "  |  Ratyfikacja: " + stage_lbl;
        g.DrawString(utf8_w(old_rule_str).c_str(), -1, &f_small, Gdiplus::PointF(mx + 24, my + 436), &c_green);

        // P3: prawa kolumna — papier konstytucji + reakcje zagraniczne.
        {
            const float cx = mx + 416.0f;
            const float cw = mw - 448.0f;
            draw_constitution_paper(g, cx, my + 44.0f, cw, 236.0f, parl, const_page, f_body, f_small, stage_lbl);
            draw_constitution_reactions(g, cx, my + 290.0f, cw, 134.0f, parl, f_body, f_small);
        }

        const bool has_senate_const = (parl.regime.upper_chamber_mode > 0);
        const float bw4 = (mw - 76.0f) / 4.0f;
        std::string path_miss;
        const bool path_ok = parl.regime.is_constitution_path_unlocked(
            parl.regime.const_draft.target_regime_id, parl.collect_active_policy_ids(), path_miss);
        if (!path_ok) {
            g.DrawString(utf8_w("SCIEZKA USTROJOWA ZABLOKOWANA: " + path_miss).c_str(), -1, &f_small, Gdiplus::PointF(mx + 24, my + 454), &c_red);
        } else if (parl.const_ratification_stage != parl::ConstRatificationStage::NONE &&
                   parl.pending_regime_action_id.empty()) {
            const float nw2 = (mw - 58.0f) * 0.5f;
            draw_btn(g, mx + 24, my + 452, nw2, 22,
                     parl.const_opp_pact_bonus ? L"PAKT Z OPOZYCJ\u0104 [AKTYWNY]" : L"DOGADAJ SI\u0118 Z OPOZYCJ\u0104 (-3 PC)",
                     ACT_CONST_OPP_PACT, 0, parl.const_opp_pact_bonus, !parl.const_opp_pact_bonus && pc_in_game >= 3.0f);
            draw_btn(g, mx + 34 + nw2, my + 452, nw2, 22,
                     parl.const_pres_compromise ? L"KOMPROMIS Z GP [AKTYWNY]" : L"KOMPROMIS Z PREZYDENTEM (-3 PC)",
                     ACT_CONST_PRES_COMP, 0, parl.const_pres_compromise, !parl.const_pres_compromise && pc_in_game >= 3.0f);
        }
        draw_btn(g, mx + 24, my + 480, bw4, 40, L"1. ZGLOS DO SEJMU (-4 PC)", ACT_CONST_SUBMIT, 0, true,
                 path_ok && parl.pending_regime_action_id.empty());
        draw_btn(g, mx + 32 + bw4, my + 480, bw4, 40,
                 has_senate_const ? L"2. G\u0141OSOWANIE SENATU (-1 PC)" : L"2. JEDNOIZBOWY (BEZ SENATU)",
                 ACT_CONST_SENATE, 0, false,
                 has_senate_const && pc_in_game >= 1.0f && parl.const_ratification_stage == parl::ConstRatificationStage::SENATE_AMENDMENTS);
        draw_btn(g, mx + 40 + 2.0f * bw4, my + 480, bw4, 40,
                 parl.pending_regime_action_id.empty() ? L"3. REFERENDUM (-4 PC)" : L"REFERENDUM USTROJOWE (-4 PC)", ACT_CONST_REF, 0, false,
                 pc_in_game >= 4.0f && parl.const_ratification_stage == parl::ConstRatificationStage::REFERENDUM);
        draw_btn(g, mx + 48 + 3.0f * bw4, my + 480, bw4, 40,
                 parl.const_pres_vetoed ? L"4. ODRZU\u0106 WETO GP (-4 PC)" : L"4. PODPIS GP (OCENA)",
                 ACT_CONST_SIGN, 0, true,
                 parl.const_ratification_stage == parl::ConstRatificationStage::HEAD_SIGNATURE);
    }

    void render_tab_economy(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                            float lx, float by, float lw, float bh, float rx, float rw,
                            const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                            const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                            const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                            const Gdiplus::SolidBrush& c_red) {
        const auto& ec = parl.economy;
        static const wchar_t* economy_views[4] = {
            L"WSKA\u0179NIKI", L"BUD\u017bET", L"POLITYKA", L"PROJEKTY"
        };
        const float economy_nav_gap = 6.0f;
        const float economy_nav_w = (lw + rw - 20.0f - economy_nav_gap * 3.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            draw_btn(g, lx + 16.0f + i * (economy_nav_w + economy_nav_gap), by + 8.0f,
                     economy_nav_w, 26.0f, economy_views[i], ACT_ECON_VIEW, i,
                     false, true, economy_view == i);
        }
        g.DrawString(L"GOSPODARKA KRAJOWA", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 44), &c_gold);
        char mline[256];
        std::snprintf(mline, sizeof(mline),
            "Rating: %s | Rez. FX: %.0f mld | Handel: %+.1f%% | Stopy: %.1f%% | Bilans: %+.1f%%",
            ec.credit_rating_str().c_str(), ec.fx_reserves_mld, ec.trade_balance_pct,
            ec.interest_rate_pct, ec.budget_balance_pct);
        g.DrawString(utf8_w(mline).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 68),
                     ec.credit_rating <= 2 ? &c_green : (ec.credit_rating >= 5 ? &c_red : &c_gold));

        char c_line[160];
        std::snprintf(c_line, sizeof(c_line),
            "Cykl: %s  |  PKB: %d%%  |  Bezrob: %d%%  |  Dlug: %d%%  |  RPP: %s",
            ec.cycle_name_pl().c_str(), static_cast<int>(ec.d4_gdp * 100),
            static_cast<int>(ec.d4_unemployment * 100), static_cast<int>(ec.d4_debt * 100),
            ec.rpp_independent ? "Niezalezna" : "Rzadowa");
        g.DrawString(utf8_w(c_line).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 86), &c_white);

        const char* s_names[4] = {"1. Przemysl", "2. Energetyka", "3. Infrastruktura", "4. Technologie"};
        const char* res_names[4] = {"Ziemie Rzadkie", "Gaz i Ropa", "Lit i Baterie", "Polprzewodniki"};
        float sy = by + 106.0f;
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
        draw_btn(g, lx + 16, by + 330, tw3, 28, utf8_w("C\u0142a: " + ec.tariff_name_pl().substr(0, 10)), ACT_ECON_TARIFF, 0, false, true);
        draw_btn(g, lx + 24 + tw3, by + 330, tw3, 28, utf8_w("UMOWA HANDL. (" + std::to_string(ec.trade_deals_count) + "/8)"), ACT_ECON_TRADE_DEAL, 0, true, ec.trade_deals_count < 8);
        draw_btn(g, lx + 32 + 2.0f * tw3, by + 330, tw3, 28, ec.embargo_active ? L"EMBARGO: AKTYWNE" : L"EMBARGO: BRAK", ACT_ECON_EMBARGO, 0, ec.embargo_active, true);
        Gdiplus::StringFormat sf_econ;
        sf_econ.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_econ.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        g.DrawString(utf8_w(ec.budget_impact_summary()).c_str(), -1, &f_small,
                     Gdiplus::RectF(lx + 16, by + 362, lw - 32, 20.0f), &sf_econ, &c_muted);

        const bool dip_ok = parl.regime.international_sanctions > 0 &&
                            (parl.regime.judiciary_mode == 0 || parl.regime.media_freedom_mode == 0) &&
                            pc_in_game >= 4.0f;
        draw_btn(g, lx + 16, by + 386, half_lw, 32,
                 L"MISJA DYPLOMATYCZNA (-4 PC, -12 Sankcji)", ACT_DIPLOMATIC_MISSION, 0, true, dip_ok);
        draw_btn(g, lx + 24 + half_lw, by + 386, half_lw, 32,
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

        if (economy_view == 0) {
            g.DrawString(L"WSKA\u0179NIKI I PROGNOZA", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            struct EconKpi {
                const wchar_t* label;
                float current;
                float gauge;
                Gdiplus::Color color;
            };
            const EconKpi metrics[4] = {
                {L"PKB", ec.d4_gdp * 100.0f, std::clamp(ec.d4_gdp * 100.0f, 0.0f, 100.0f),
                 Gdiplus::Color(255, 56, 189, 248)},
                {L"BEZROBOCIE", ec.d4_unemployment * 100.0f,
                 std::clamp(100.0f - ec.d4_unemployment * 100.0f, 0.0f, 100.0f),
                 Gdiplus::Color(255, 44, 196, 128)},
                {L"D\u0141UG / PKB", ec.d4_debt * 100.0f,
                 std::clamp(100.0f - ec.d4_debt * 100.0f, 0.0f, 100.0f),
                 ec.d4_debt > 0.8f ? Gdiplus::Color(255, 239, 68, 68) : Gdiplus::Color(255, 245, 184, 56)},
                {L"SALDO BUD\u017bETU", ec.budget_balance_pct,
                 std::clamp(50.0f + ec.budget_balance_pct * 4.0f, 0.0f, 100.0f),
                 ec.budget_balance_pct < -5.0f ? Gdiplus::Color(255, 239, 68, 68) : Gdiplus::Color(255, 44, 196, 128)}
            };
            const float card_gap = 8.0f;
            const float card_w = (rw - 40.0f - card_gap) * 0.5f;
            for (int i = 0; i < 4; ++i) {
                const float cx = rx + 16.0f + (i % 2) * (card_w + card_gap);
                const float cy = by + 78.0f + (i / 2) * 102.0f;
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)),
                                cx, cy, card_w, 92.0f, 7.0f);
                g.DrawString(metrics[i].label, -1, &f_small,
                             Gdiplus::PointF(cx + 10, cy + 10), &c_muted);
                char value[64];
                std::snprintf(value, sizeof(value), i == 3 ? "%+.1f%%" : "%.1f%%", metrics[i].current);
                g.DrawString(utf8_w(value).c_str(), -1, &f_h2,
                             Gdiplus::PointF(cx + 10, cy + 33), &c_white);
                draw_kpi_meter(g, cx + 10, cy + 68, card_w - 20, 6.0f,
                               metrics[i].gauge, metrics[i].color);
            }
            char forecast[224];
            std::snprintf(forecast, sizeof(forecast),
                "Inflacja: %.1f%% -> prognoza %.1f%%\nModel: PKB %+.1f%% | Deficyt %+.1f%%",
                ec.d4_inflation * 100.0f, ec.forecast_inflation_pct,
                ec.forecast_gdp_pct, ec.forecast_deficit_pct);
            g.DrawString(utf8_w(forecast).c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 16, by + 282, rw - 32, 38), nullptr, &c_gold);
            g.DrawString(utf8_w(ec.budget_impact_summary()).c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 16, by + 328, rw - 32, 44), nullptr, &c_muted);
            g.DrawString(utf8_w(ec.revenue_total_label()).c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 16, by + 384, rw - 32, 30), nullptr, &c_white);
            g.DrawString(L"Prognoza jest estymacj\u0105; skutki polityki przechodz\u0105 przez bud\u017cet i tury.",
                         -1, &f_small, Gdiplus::RectF(rx + 16, by + 424, rw - 32, 44), nullptr, &c_muted);
            // MIL-KON A1: sekcja OBRONNOSC (design INT+MIL cz. 2 pkt 2.1).
            // Tylko odczyt — zero nowego suwaka; gotowosc liczona raz na ture
            // (DefenceEngine::step_turn w hooku tury, obok sync_budget_to_neurons).
            if (bh >= 570.0f) { // przy trybie protestu (bh=542) sekcja nie zmiesci sie bez kolizji
                const float d_base = by + bh - 94.0f;
                const auto& def = d4gse::defence::DefenceEngine::instance();
                g.DrawString(L"OBRONNO\u015a\u0106", -1, &f_h2, Gdiplus::PointF(rx + 16, d_base), &c_gold);
                const int rdy = def.readiness_int();
                const Gdiplus::Color rdy_c = rdy < def.config().ready_threshold
                    ? Gdiplus::Color(255, 239, 68, 68)
                    : (rdy <= 60 ? Gdiplus::Color(255, 245, 158, 11) : Gdiplus::Color(255, 52, 211, 153));
                char rlbl[48];
                std::snprintf(rlbl, sizeof(rlbl), "Gotowo\u015b\u0107 obronna: %d/100", rdy);
                g.DrawString(utf8_w(rlbl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, d_base + 26), &c_white);
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)),
                                rx + 16, d_base + 42, rw - 32, 10.0f, 4.0f);
                fill_round_rect(g, Gdiplus::SolidBrush(rdy_c),
                                rx + 16, d_base + 42, (rw - 32) * rdy / 100.0f, 10.0f, 4.0f);
                if (def.policy_known) {
                    char pol[96];
                    std::snprintf(pol, sizeof(pol), "Polityka bazowa: Wydatki wojskowe: %.0f%% (odczyt, suwak gry)",
                                  def.policy_component);
                    g.DrawString(utf8_w(pol).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, d_base + 58), &c_muted);
                } else {
                    g.DrawString(L"Polityka bazowa: brak odczytu MilitarySpending (graf nie w grze?)",
                                 -1, &f_small, Gdiplus::PointF(rx + 16, d_base + 58), &c_muted);
                }
                char mod[64];
                std::snprintf(mod, sizeof(mod), "%s%.1f (linia bud\u017cetu Obrona %.1f%% vs baza 8%%)",
                              def.modifier_component >= 0 ? "Modyfikator modu: +" : "Modyfikator modu: ",
                              def.modifier_component, ec.budget_alloc_pct[2]);
                g.DrawString(utf8_w(mod).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, d_base + 74),
                             def.modifier_component >= 0 ? &c_green : &c_red);
            }
            return;
        }
        if (economy_view == 2) {
            g.DrawString(L"DOCHODY I D\u0179WIGNIE POLITYKI", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            float py = by + 76.0f;
            for (int i = 0; i < d4gse::econ::kRevenueSourceCount; ++i) {
                char rl[160];
                std::snprintf(rl, sizeof(rl), "%s: %.0f%% -> %.1f mld",
                              d4gse::econ::EconomyEngine::revenue_source_name(i),
                              ec.revenue_rates[static_cast<size_t>(i)],
                              ec.revenue_mld[static_cast<size_t>(i)]);
                g.DrawString(utf8_w(rl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, py + 3), &c_white);
                draw_btn(g, rx + rw - 58, py, 24, 20, L"-", ACT_ECON_REVENUE, i, false,
                         pc_in_game >= 1.0f && ec.fiscal_rule_cooldown == 0, false, -1);
                draw_btn(g, rx + rw - 30, py, 24, 20, L"+", ACT_ECON_REVENUE, i, true,
                         pc_in_game >= 1.0f && ec.fiscal_rule_cooldown == 0, false, +1);
                py += 23.0f;
            }
            g.DrawString(utf8_w(ec.revenue_total_label()).c_str(), -1, &f_small,
                         Gdiplus::PointF(rx + 16, py + 2), &c_gold);
            py += 24.0f;
            char fc[192];
            std::snprintf(fc, sizeof(fc), "Prognoza: PKB %+.1f%% | Inflacja %+.1f%% | Deficyt %+.1f%%",
                          ec.forecast_gdp_pct, ec.forecast_inflation_pct, ec.forecast_deficit_pct);
            g.DrawString(utf8_w(fc).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, py), &c_white);
            py += 22.0f;
            draw_btn(g, rx + 16, py, rw - 200.0f, 24,
                     utf8_w(std::string("Regu\u0142a fiskalna: ") +
                            d4gse::econ::EconomyEngine::fiscal_rule_name_pl(ec.fiscal_rule)),
                     ACT_ECON_POLICY, 4, false, true);
            g.DrawString(ec.fiscal_rule_breached ? L"NARUSZONA!" : L"OK", -1, &f_small,
                         Gdiplus::PointF(rx + rw - 130, py + 5),
                         ec.fiscal_rule_breached ? &c_red : &c_green);
            py += 30.0f;
            draw_btn(g, rx + 16, py, (rw - 40.0f) * 0.5f, 24,
                     utf8_w("P\u0142aca min.: " + std::to_string(ec.policy.min_wage_index)),
                     ACT_ECON_POLICY, 0, false, true);
            draw_btn(g, rx + 24 + (rw - 40.0f) * 0.5f, py, (rw - 40.0f) * 0.5f, 24,
                     ec.policy.labour_regulation == 0 ? L"Praca: elastyczna" :
                     (ec.policy.labour_regulation == 1 ? L"Praca: standard" : L"Praca: ochronna"),
                     ACT_ECON_POLICY, 1, false, true);
            py += 30.0f;
            draw_btn(g, rx + 16, py, (rw - 40.0f) * 0.5f, 24,
                     utf8_w("OZE: " + std::to_string(ec.policy.renewable_share) + "%"),
                     ACT_ECON_POLICY, 2, false, true);
            const char* stance = ec.policy.stance == d4gse::econ::FiscalStance::STIMULUS ? "Stymulacja" :
                                 (ec.policy.stance == d4gse::econ::FiscalStance::CONSOLIDATION ? "Konsolidacja" : "Neutralna");
            draw_btn(g, rx + 24 + (rw - 40.0f) * 0.5f, py, (rw - 40.0f) * 0.5f, 24.0f,
                     utf8_w(std::string("Polityka: ") + stance), ACT_ECON_POLICY, 3, false, true);
            py += 30.0f;
            g.DrawString(L"Dochody i wydatki licz\u0105 si\u0119 z PKB, stawek i regulacji. Zmiana stawki ma cooldown 2 tury.",
                         -1, &f_small, Gdiplus::RectF(rx + 16, py, rw - 32, 40), nullptr, &c_muted);
            return;
        }
        if (economy_view == 1) {
            g.DrawString(L"USTAWA BUD\u017bETOWA I ALOKACJE", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            float by_cat = by + 78.0f;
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
        g.DrawString(L"PROJEKTY INWESTYCYJNE", -1, &f_h2,
                     Gdiplus::PointF(rx + 16, by + 44), &c_gold);
        const int e_per_page = 5;
        int e_total_pages = std::max(1, (static_cast<int>(ec.projects.size()) + e_per_page - 1) / e_per_page);
        int e_cur_page = std::clamp(econ_page, 0, e_total_pages - 1);
        draw_btn(g, rx + rw - 118.0f, by + 44.0f, 24.0f, 22.0f, L"<", ACT_ECON_PAGE, -1, false, e_cur_page > 0);
        std::wstring ep_lbl = std::to_wstring(e_cur_page + 1) + L"/" + std::to_wstring(e_total_pages);
        g.DrawString(ep_lbl.c_str(), -1, &f_small, Gdiplus::PointF(rx + rw - 88.0f, by + 47.0f), &c_white);
        draw_btn(g, rx + rw - 44.0f, by + 44.0f, 24.0f, 22.0f, L">", ACT_ECON_PAGE, +1, false, e_cur_page + 1 < e_total_pages);

        float py = by + 78.0f;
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

        static const wchar_t* president_views[4] = {
            L"PRZEGL\u0104D", L"KOMPETENCJE", L"DZIA\u0141ANIA", L"AGENDA I RELACJE"
        };
        const float president_nav_gap = 6.0f;
        const float president_nav_w = (lw + rw - 20.0f - president_nav_gap * 3.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            draw_btn(g, lx + 16.0f + i * (president_nav_w + president_nav_gap), by + 8.0f,
                     president_nav_w, 26.0f, president_views[i], ACT_PRES_VIEW, i,
                     false, true, president_view == i);
        }
        if (president_view == 0) {
            std::string party_name = "Niezalezny";
            for (const auto& party : parl.parties)
                if (!reg.head_of_state_party_id.empty() && party.id == reg.head_of_state_party_id) {
                    party_name = party.name; break;
                }
            const std::string head_name = (!parl.head_of_state_name.empty()
                ? parl.head_of_state_name : std::string("Glowa Panstwa")) + " [" + party_name + "]";
            g.DrawString(L"PRZEGL\u0104D G\u0141OWY PA\u0143STWA", -1, &f_h2,
                         Gdiplus::PointF(lx + 16, by + 48), &c_gold);
            const unsigned head_seed = static_cast<unsigned>(std::hash<std::string>{}(reg.head_of_state_party_id));
            draw_official_portrait(g, lx + 18, by + 76, 96, head_seed);
            g.DrawString(utf8_w(head_name).c_str(), -1, &f_h2,
                         Gdiplus::PointF(lx + 128, by + 78), &c_white);
            char meta[256];
            std::snprintf(meta, sizeof(meta), "Model: %s\nKadencja: %d tur | Limit kadencji: %s\nWybory: %s",
                          reg.presidential_model_name_pl(), reg.term_length_turns,
                          reg.max_terms == 0 ? "bez limitu" : std::to_string(reg.max_terms).c_str(),
                          prof.has_elections ? "tak" : "zawieszone");
            g.DrawString(utf8_w(meta).c_str(), -1, &f_small,
                         Gdiplus::RectF(lx + 128, by + 108, lw - 148, 66.0f), nullptr, &c_muted);
            char ap[160];
            std::snprintf(ap, sizeof(ap), "Legitymacja: %d/100 | Wp\u0142yw: %d/100 | Si\u0142a formalna: %d/100",
                          reg.regime_legitimacy, parl.president_influence, prof.executive_power);
            g.DrawString(utf8_w(ap).c_str(), -1, &f_small,
                         Gdiplus::PointF(lx + 16, by + 184), &c_white);
            struct RelRow { const wchar_t* label; int value; };
            const RelRow rows[4] = {
                {L"Premier", parl.president_relations[0]},
                {L"Parlament", parl.president_relations[1]},
                {L"S\u0105dy / TK", parl.president_relations[2]},
                {L"Spo\u0142ecze\u0144stwo", parl.president_relations[5]},
            };
            float ry = by + 212.0f;
            for (const auto& row : rows) {
                g.DrawString(row.label, -1, &f_small, Gdiplus::PointF(lx + 16, ry), &c_white);
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)),
                                lx + 156, ry + 3, lw - 206, 7.0f);
                g.FillRectangle(&Gdiplus::SolidBrush(row.value < 35 ? Gdiplus::Color(255, 239, 68, 68)
                                                                    : Gdiplus::Color(255, 44, 196, 128)),
                                lx + 156, ry + 3, (lw - 206) * (row.value / 100.0f), 7.0f);
                g.DrawString(utf8_w(std::to_string(row.value) + "%").c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + lw - 44, ry - 1), &c_muted);
                ry += 28.0f;
            }
            char agenda[192];
            std::snprintf(agenda, sizeof(agenda), "Priorytet narodowy: %s",
                          parl::ParliamentEngine::president_agenda_name_pl(parl.president_agenda));
            g.DrawString(utf8_w(agenda).c_str(), -1, &f_small,
                         Gdiplus::PointF(lx + 16, by + 334), &c_gold);
            g.DrawString(L"Formalna w\u0142adza i wp\u0142yw polityczny s\u0105 rozdzielone. "
                         L"Szczeg\u00f3\u0142y w zak\u0142adkach AGENDA i KOMPETENCJE.",
                         -1, &f_small, Gdiplus::RectF(lx + 16, by + 360, lw - 32, 52.0f), nullptr, &c_muted);

            g.DrawString(L"KOMPETENCJE FORMALNE", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            const auto decree = reg.current_def().decree_mode;
            char powers[512];
            std::snprintf(powers, sizeof(powers),
                "\u2022 Weto ustawodawcze: %s\n"
                "\u2022 Dekrety: %s\n"
                "\u2022 Rozwi\u0105zanie parlamentu: %s\n"
                "\u2022 Inicjatywa ustawodawcza: %s\n"
                "\u2022 Powo\u0142ywanie rz\u0105du: %s\n"
                "\u2022 U\u0142askawienie: %s",
                reg.veto_power == 0 ? "brak" : (reg.veto_power == 1 ? "zawieszaj\u0105ce (3/5)" : "silne (2/3)"),
                decree == d4gse::regime::DecreeMode::DECREE_FULL ? "pe\u0142ne" :
                    (decree == d4gse::regime::DecreeMode::DECREE_EMERGENCY ? "tylko kryzysowe" : "brak"),
                prof.can_dissolve_parliament ? "tak, pod warunkami ustrojowymi" : "brak",
                prof.has_legislative_initiative ? "tak" : "brak",
                reg.presidential_model() == d4gse::regime::PresidentialModel::PRESIDENTIAL
                    ? "samodzielnie" : (reg.presidential_model() == d4gse::regime::PresidentialModel::SEMI_PRESIDENTIAL
                        ? "z premierem" : "formalnie, przez Sejm"),
                "tak, w granicach konstytucji");
            g.DrawString(utf8_w(powers).c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 16, by + 74, rw - 32, 150.0f), nullptr, &c_white);
            g.DrawString(L"SPORY I OGRANICZENIA", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 236), &c_red);
            char conflicts[288];
            std::snprintf(conflicts, sizeof(conflicts),
                "Kohabitacja: %s\nTarcia z premierem: %d%% | z Sejmem: %d%%\n"
                "Ryzyko przewrotu: %d%% | Op\u00f3r instytucji: %d%%",
                reg.exec_conflict.cohabitation_active ? "TAK" : "NIE",
                reg.exec_conflict.head_vs_pm, reg.exec_conflict.head_vs_sejm,
                reg.coup_risk, reg.institutional_resistance);
            g.DrawString(utf8_w(conflicts).c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 16, by + 266, rw - 32, 80.0f), nullptr,
                         reg.exec_conflict.cohabitation_active ? &c_red : &c_muted);
            g.DrawString(L"OCZEKUJ\u0104CE DECYZJE", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 356), &c_gold);
            std::string pending = "Brak ustaw czekaj\u0105cych na podpis lub weto.";
            if (parl.pending_exec_veto.active)
                pending = "Do decyzji: " + parl.pending_exec_veto.bill.title;
            g.DrawString(utf8_w(pending).c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 16, by + 386, rw - 32, 40.0f), nullptr, &c_white);

            // P7: procedury AI prezydenta — blok read-only (bez ACT).
            g.DrawString(L"AKTYWNOSC AI", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 434), &c_gold);
            std::wstring addr = L"Orędzie: brak";
            if (!parl.pai_last_address_text.empty())
                addr = utf8_w(parl.pai_last_address_text) + L" (T" + std::to_wstring(parl.pai_last_address_turn) + L")";
            std::wstring inv;
            {
                bool inv_billing = false;
                for (const auto& b : parl.bills)
                    if (b.bill_id.rfind("INVEST-", 0) == 0 && b.stage == parl::BillStage::VOTING)
                        inv_billing = true;
                if (inv_billing) inv = L"investitura: glosowanie";
                else if (parl.pai_investiture_due_turn >= 0) {
                    char ib[96];
                    std::snprintf(ib, sizeof(ib), "investitura: oczekuje (tura %d)",
                                  parl.pai_investiture_due_turn);
                    inv = utf8_w(ib);
                } else if (parl.pai_investiture_cooldown > 0) {
                    char ib[96];
                    std::snprintf(ib, sizeof(ib), "investitura: cooldown %d tur",
                                  parl.pai_investiture_cooldown);
                    inv = utf8_w(ib);
                } else inv = L"investitura: brak";
            }
            std::wstring interp = L"interpelacja: brak";
            if (parl.pai_interp_slot >= 0 && parl.pai_interp_slot < (int)parl.ministries.size()
                && parl.pai_interp_due > 0) {
                char ib[160];
                std::snprintf(ib, sizeof(ib), "interpelacja: %s (odpowiedz tura %d)",
                              parl.ministries[parl.pai_interp_slot].name_pl.c_str(), parl.pai_interp_due);
                interp = utf8_w(ib);
            }
            g.DrawString(addr.c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 462), &c_white);
            g.DrawString(inv.c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 480), &c_white);
            g.DrawString(interp.c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 498), &c_white);
            std::wstring last_log;
            if (!parl.presidential_decision_log.empty()) {
                size_t n = parl.presidential_decision_log.size();
                last_log = utf8_w(parl.presidential_decision_log[n - 1]);
                if (n >= 2) last_log += L"  |  " + utf8_w(parl.presidential_decision_log[n - 2]);
            } else last_log = L"log: brak wpisow";
            g.DrawString(last_log.c_str(), -1, &f_small,
                         Gdiplus::RectF(rx + 16, by + 518, rw - 32, 20.0f), nullptr, &c_muted);
            return;
        }
        if (president_view == 1) {
            g.DrawString(L"KOMPETENCJE KONSTYTUCYJNE", -1, &f_h2,
                         Gdiplus::PointF(lx + 16, by + 48), &c_gold);
            const auto prof2 = reg.active_profile();
            g.DrawString(utf8_w("profil: " + prof2.display_name_pl).c_str(), -1, &f_small,
                         Gdiplus::PointF(lx + lw - 220, by + 52), &c_muted);
            // PREZ-2: macierz z tabeli silnika (reg.hpp) — UI tylko renderuje.
            const auto powers = reg.presidential_power_matrix();
            float py = by + 80.0f;
            int shown_informal = 0;
            for (const auto& power : powers) {
                if (py + 48.0f > by + bh) break;
                fill_round_rect(g, Gdiplus::SolidBrush(power.status == 0
                                  ? Gdiplus::Color(255, 30, 31, 42)
                                  : Gdiplus::Color(255, 20, 38, 48)),
                                lx + 16, py, lw - 32, 48.0f, 6.0f);
                g.DrawString(utf8_w(power.label_pl).c_str(), -1, &f_body,
                             Gdiplus::PointF(lx + 26, py + 6), power.status == 0 ? &c_muted : &c_white);
                g.DrawString(utf8_w(power.basis_pl).c_str(), -1, &f_small,
                             Gdiplus::RectF(lx + 26, py + 28, lw - 250, 18.0f), nullptr, &c_muted);
                const wchar_t* chip = power.status == 1 ? L"DOST\u0118PNE"
                    : (power.status == 2 ? L"WARUNKOWE" : L"ZABLOKOWANE");
                g.DrawString(chip, -1, f_badge_.get(),
                             Gdiplus::RectF(lx + lw - 196, py + 6, 176, 18.0f), nullptr,
                             power.status == 1 ? &c_green : (power.status == 2 ? &c_gold : &c_red));
                if (power.status != 1 && !power.status_reason.empty())
                    g.DrawString(utf8_w(power.status_reason).c_str(), -1, &f_small,
                                 Gdiplus::RectF(lx + lw - 196, py + 24, 176, 20.0f), nullptr,
                                 power.status == 2 ? &c_muted : &c_red);
                if (!power.formal) {
                    g.DrawString(L"NIEFORM.", -1, f_tag_.get(),
                                 Gdiplus::RectF(lx + lw - 196, py + 34, 60, 12.0f), nullptr, &c_gold);
                    ++shown_informal;
                }
                py += 56.0f;
            }
            if (shown_informal > 0)
                g.DrawString(L"Nieformalne: nie zmienia praw, efekt przez relacje. Wykonasz w DZIA\u0141ANIA.",
                             -1, &f_small, Gdiplus::RectF(lx + 16, py + 4, lw - 32, 18.0f), nullptr, &c_muted);
            g.DrawString(L"Zmiana ustroju przelicza macierz natychmiast.", -1, &f_small,
                         Gdiplus::RectF(lx + 16, by + bh - 24, lw - 32, 18.0f), nullptr, &c_muted);

            g.DrawString(L"OGRANICZENIA URZ\u0118DU", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            const auto decree = reg.current_def().decree_mode;
            char limits[512];
            std::snprintf(limits, sizeof(limits),
                "Model: %s\nWeto: %s\nDekrety: %s\nKadencja: %d tur | Limit: %s\n"
                "Stan wyj\u0105tkowy: %s\nDymisja rz\u0105du: %s",
                reg.presidential_model_name_pl(),
                reg.veto_power == 0 ? "brak" : (reg.veto_power == 1 ? "zawieszaj\u0105ce" : "silne"),
                decree == d4gse::regime::DecreeMode::DECREE_FULL ? "pe\u0142ne" :
                    (decree == d4gse::regime::DecreeMode::DECREE_EMERGENCY ? "tylko kryzysowe" : "brak"),
                reg.term_length_turns,
                reg.max_terms == 0 ? "bez limitu" : std::to_string(reg.max_terms).c_str(),
                prof.can_declare_emergency ? "wymaga kontroli Sejmu" : "uchwa\u0142a Sejmu",
                reg.presidential_model() == d4gse::regime::PresidentialModel::PRESIDENTIAL
                    ? "uprawnienie wykonawcze" : "premier odpowiada przed Sejmem");
            g.DrawString(utf8_w(limits).c_str(), -1, &f_body,
                         Gdiplus::RectF(rx + 16, by + 78, rw - 32, 170), nullptr, &c_white);
            g.DrawString(L"Blokada pokazuje pow\u00f3d. Dzia\u0142ania wykonasz w zak\u0142adce DZIA\u0141ANIA.",
                         -1, &f_small, Gdiplus::RectF(rx + 16, by + 268, rw - 32, 48), nullptr, &c_muted);
            return;
        }
        if (president_view == 3) {
            const auto model = reg.presidential_model();
            std::string model_name = reg.presidential_model_name_pl();
            g.DrawString(utf8_w("MODEL USTROJOWY: " + model_name).c_str(), -1, &f_h2,
                         Gdiplus::PointF(lx + 16, by + 48), &c_gold);
            g.DrawString(utf8_w(std::string("Formalna si\u0142a urz\u0119du: ") +
                                std::to_string(prof.executive_power) + "/100").c_str(),
                         -1, &f_small, Gdiplus::PointF(lx + 16, by + 72), &c_white);
            draw_kpi_meter(g, lx + 16, by + 94, lw - 32, 7.0f, static_cast<float>(prof.executive_power),
                           Gdiplus::Color(255, 96, 165, 250));
            g.DrawString(L"WP\u0141YW NIEFORMALNY (nie zast\u0119puje kompetencji)", -1, &f_small,
                         Gdiplus::PointF(lx + 16, by + 112), &c_muted);
            draw_kpi_meter(g, lx + 16, by + 132, lw - 32, 7.0f,
                           static_cast<float>(parl.president_influence),
                           Gdiplus::Color(255, 245, 184, 56));
            char ai[192];
            std::snprintf(ai, sizeof(ai), "Agenda: %s | Wp\u0142yw: %d/100 | Kohabitacja: %s",
                          parl::ParliamentEngine::president_agenda_name_pl(parl.president_agenda),
                          parl.president_influence,
                          reg.exec_conflict.cohabitation_active ? "TAK" : "NIE");
            g.DrawString(utf8_w(ai).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 152), &c_gold);
            draw_btn(g, lx + 16, by + 180, 40, 30, L"<", ACT_PRES_AGENDA, -1, false, true);
            draw_btn(g, lx + 62, by + 180, 40, 30, L">", ACT_PRES_AGENDA, +1, false, true);
            g.DrawString(utf8_w("Zmie\u0144 priorytet narodowy (cooldown 2 tury)").c_str(),
                         -1, &f_small, Gdiplus::PointF(lx + 112, by + 188), &c_muted);
            float ry = by + 224.0f;
            static const wchar_t* rel_names[7] = {
                L"Premier", L"Parlament", L"S\u0105dy", L"Wojsko", L"Regiony", L"SPO\u0141ECZE\u0143STWO", L"Zagranica"
            };
            for (int i = 0; i < 7; ++i) {
                g.DrawString(rel_names[i], -1, &f_small, Gdiplus::PointF(lx + 16, ry), &c_white);
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)),
                                lx + 150, ry + 3, lw - 190, 7.0f);
                const int rel = parl.president_relations[static_cast<size_t>(i)];
                g.FillRectangle(&Gdiplus::SolidBrush(rel < 35 ? Gdiplus::Color(255, 239, 68, 68)
                                                             : Gdiplus::Color(255, 44, 196, 128)),
                                lx + 150, ry + 3, (lw - 190) * (rel / 100.0f), 7.0f);
                g.DrawString(utf8_w(std::to_string(rel) + "%").c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + lw - 44, ry - 1), &c_muted);
                ry += 26.0f;
            }
            g.DrawString(L"JAK DZIA\u0141A AGENDA", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            char agenda_effect[256];
            std::snprintf(agenda_effect, sizeof(agenda_effect),
                "Aktywny priorytet: %s\nWp\u0142yw polityczny: %d/100\nZmiana priorytetu: cooldown %d tur",
                parl::ParliamentEngine::president_agenda_name_pl(parl.president_agenda),
                parl.president_influence, parl.president_agenda_cooldown);
            g.DrawString(utf8_w(agenda_effect).c_str(), -1, &f_body,
                         Gdiplus::RectF(rx + 16, by + 78, rw - 32, 88), nullptr, &c_white);
            g.DrawString(L"Priorytet nie zmienia ustaw ani bud\u017cetu sam.\n"
                         L"Zmienia relacje i wskazuje kierunek dzia\u0142a\u0144 urz\u0119du.",
                         -1, &f_small, Gdiplus::RectF(rx + 16, by + 190, rw - 32, 72), nullptr, &c_muted);
            g.DrawString(L"Presja nieformalna jest osobno w widoku DZIA\u0141ANIA.",
                         -1, &f_small, Gdiplus::RectF(rx + 16, by + 280, rw - 32, 44), nullptr, &c_gold);
            return;
        }
        if (president_view == 2) {
        std::string head_party_name = "Niezalezny";
        for (const auto& party : parl.parties)
            if (!reg.head_of_state_party_id.empty() && party.id == reg.head_of_state_party_id) { head_party_name = party.name; break; }
        std::string head_name = (!parl.head_of_state_name.empty() ? parl.head_of_state_name : std::string("Glowa Panstwa")) + " [" + head_party_name + "]";
        const unsigned head_seed = static_cast<unsigned>(std::hash<std::string>{}(reg.head_of_state_party_id));
        draw_official_portrait(g, lx + 18, by + 44, 104, head_seed);
        draw_clipped(g, utf8_w(head_name), f_h2, c_white, lx + 138, by + 46, lw - 154, 20.0f);
        char prof_meta[192];
        std::snprintf(prof_meta, sizeof(prof_meta), "Profil: %s | Sila urzedu: %d%% | Zrodlo: %s (%s)",
                      prof.profile_id.c_str(), prof.executive_power, prof.data_source.c_str(), prof.confidence.c_str());
        draw_clipped(g, utf8_w(prof_meta), f_small, c_gold, lx + 138, by + 77, lw - 154, 16.0f);
        const int authority_score = monarchy ? reg.crown_neutrality : prof.executive_power;
        draw_kpi_meter(g, lx + 138, by + 178, lw - 154, 6.0f,
                       static_cast<float>(authority_score), Gdiplus::Color(255, 96, 165, 250));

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
        float ay = by + 190.0f;
        for (int i = 0; i < 4; ++i) {
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), lx + 16, ay, lw - 32, 58.0f, 8.0f);
            bool available = (pc_in_game >= act_costs[i]);
            if (i == 2 && reg.power_status("constitutional_tribunal", nullptr) == 0) available = false;
            draw_btn(g, lx + 26, ay + 10, lw - 52, 38.0f, act_titles[i], ACT_PRESIDENT_ACT, i, i == 0 || i == 3, available);
            ay += 66.0f;
        }
        const wchar_t* election_action = monarchy ? L"ODNOWIENIE AKTU SUKCESJI (-2 PC)" :
            (!prof.has_elections ? L"ZATWIERDZENIE MANDATU URZ\u0118DU (-2 PC)" :
            (parl.president_selection == 0 ? L"PRZYSPIESZ WYBORY PREZYDENCKIE (-2 PC)" :
            (parl.president_selection == 1 ? L"PRZYSPIESZ GLOSOWANIE PREZYDENCKIE W SEJMIE (-2 PC)" : L"PRZYSPIESZ NOMINACJ\u0118 PREZYDENCK\u0104 (-2 PC)")));
        const bool election_btn_ok = (pc_in_game >= 2.0f);
        draw_btn(g, lx + 16, by + bh - 50, lw - 32, 36, election_action, ACT_PRES_ELECTION, 0, true, election_btn_ok);

        g.DrawString(monarchy ? L"UPRAWNIENIA KORONY" : L"UPRAWNIENIA G\u0141OWY PA\u0143STWA", -1, &f_h2,
                     Gdiplus::PointF(rx + 16, by + 38), &c_gold);
        char powers[320];
        std::snprintf(powers, sizeof(powers),
            "Weto: %s  |  Dekrety: %s  |  Stan Wyjatkowy: %s\nSankcje Miedzynarodowe: %d%%  |  Opor Instytucji: %d%%\nLegitymacja: %d%%  |  Stabilnosc ustroju: %d%%",
            reg.veto_power == 0 ? "Brak" : (reg.veto_power == 1 ? "Zawieszajace (3/5)" : "Silne (2/3)"),
            reg.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_FULL ? "Pelne" :
                (reg.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_EMERGENCY ? "Kryzysowe" : "Brak"),
            reg.emergency_state == d4gse::regime::EmergencyState::NONE ? "Normalny" : "Aktywny!",
            reg.international_sanctions, reg.institutional_resistance,
            reg.regime_legitimacy, reg.regime_stability);
        g.DrawString(utf8_w(powers).c_str(), -1, &f_small, Gdiplus::RectF(rx + 16, by + 68, rw - 32, 76.0f), nullptr, &c_white);
        draw_kpi_meter(g, rx + 16, by + 120, rw - 32, 5.0f,
                       static_cast<float>(reg.regime_legitimacy),
                       reg.regime_legitimacy < 40 ? Gdiplus::Color(255, 248, 113, 113)
                                                  : Gdiplus::Color(255, 44, 196, 128));

        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), rx + 16, by + 130, rw - 32, 128.0f, 8.0f);
        g.DrawString(monarchy ? L"KONTROLA USTAW PRZEZ KORONĘ:" : L"KOLEJKA WETA GŁOWY PAŃSTWA:",
                     -1, &f_small, Gdiplus::PointF(rx + 26, by + 140), &c_gold);
        if (parl.pending_exec_veto.active) {
            draw_clipped(g, utf8_w(parl.pending_exec_veto.bill.title), f_body, c_white, rx + 26, by + 162, rw - 52, 18.0f);
            const auto veto_forecast = parl.estimate_veto_risk(parl.pending_exec_veto.bill);
            std::wstring veto_line = L"Prognoza weta: " + std::to_wstring(veto_forecast.prob_pct) +
                L"% | " + utf8_w(veto_forecast.reason);
            Gdiplus::StringFormat sf_veto;
            sf_veto.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_veto.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(veto_line.c_str(), -1, f_tag_.get(), Gdiplus::RectF(rx + 26, by + 184, rw - 52, 16.0f),
                         &sf_veto, veto_forecast.prob_pct >= 60 ? &c_red : &c_gold);
            draw_btn(g, rx + 26, by + 204, (rw - 64) * 0.5f, 36, L"PODPISZ USTAW\u0118", ACT_EXEC_VETO, 0, true, true);
            draw_btn(g, rx + 34 + (rw - 64) * 0.5f, by + 204, (rw - 64) * 0.5f, 36, L"ZAWETUJ (-3 PC)", ACT_EXEC_VETO, 1, false, pc_in_game >= 3.0f);
        } else {
            g.DrawString(L"Brak ustaw oczekuj\u0105cych na podpis lub weto G\u0142owy Pa\u0144stwa.", -1, &f_small, Gdiplus::PointF(rx + 26, by + 166), &c_muted);
            const std::string relations_line = std::string("Tarcia GP-Sejm: ") +
                std::to_string(reg.exec_conflict.head_vs_sejm) + "% | Kohabitacja: " +
                (reg.exec_conflict.cohabitation_active ? "tak" : "nie");
            g.DrawString(utf8_w(relations_line).c_str(), -1, f_tag_.get(), Gdiplus::PointF(rx + 26, by + 187),
                         reg.exec_conflict.cohabitation_active ? &c_red : &c_muted);
            if (reg.executive_veto_active && !monarchy) {
                draw_btn(g, rx + 26, by + 204, rw - 52, 34,
                         L"ODWO\u0141AJ WETO PREZYDENTA (4/5 Sejmu, bez weta GP, -4 PC)",
                         ACT_REVOKE_PRES_VETO, 0, false, pc_in_game >= 4.0f);
            }
        }

        if (prof.can_dissolve_parliament)
            draw_btn(g, rx + 16, by + 266, rw - 32, 28, L"Z\u0141\u00d3\u017b WNIOSEK O ROZWI\u0104ZANIE SEJMU", ACT_DISSOLVE_PARL, 0, false, true);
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
            draw_clipped(g, utf8_w(it->first), f_small, c_gold, rx + 78 + (rw - 40) * 0.5f, by + 301, (rw - 40) * 0.5f - 58, 18.0f);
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
        const bool pres_card_visible = !parl.presidential_candidates.empty() &&
            (parl.presidential_campaign_phase > 0 ||
             (parl.presidential_head_selection == 1 && prof.has_elections &&
              reg.presidential_election_turns_left > 0 && reg.presidential_election_turns_left <= 3));
        if (prof.has_presidential_campaign && pres_card_visible) {
            // PREZ-1: karta kampanii (design §3.1) — faza 3 tur przed glosowaniem.
            const float cw_top = rx + 14.0f;
            const float cw_w = rw - 28.0f;
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 24, 36, 58)), cw_top, by + 354, cw_w, 132.0f, 8.0f);
            draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 245, 158, 11), 1.2f), cw_top, by + 354, cw_w, 132.0f, 8.0f);
            {
                wchar_t kamp_hdr[96];
                std::swprintf(kamp_hdr, 96, L"KAMPANIA PREZYDENCKA — TURA %d/3",
                              parl.presidential_campaign_phase);
                g.DrawString(kamp_hdr, -1, &f_h2, Gdiplus::PointF(cw_top + 12, by + 360), &c_gold);
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 245, 158, 11)),
                                cw_top + cw_w - 158.0f, by + 364.0f, 144.0f, 16.0f);
                g.DrawString(L"WYB\u00d3R BEZPO\u015aREDNI", -1, &f_small,
                             Gdiplus::PointF(cw_top + cw_w - 154.0f, by + 364.0f), &c_white);
            }
            std::string player_cand;
            float player_poll = 0.0f;
            for (const auto& c : parl.presidential_candidates)
                if (c.party_id == parl.player_party_id) { player_cand = c.name; player_poll = c.poll_pct; break; }
            if (!player_cand.empty()) {
                g.DrawString(utf8_w("Kandydat: " + player_cand + " (Twoja partia) " +
                                    std::to_string(static_cast<int>(player_poll)) + "%").c_str(),
                             -1, &f_body, Gdiplus::PointF(cw_top + 12, by + 386), &c_white);
                draw_btn(g, cw_top + 12, by + 410, 150, 26, L"WSKA\u017b KANDYDATA", ACT_PRES_CANDIDATE, -2, true, true);
            } else {
                g.DrawString(L"Twoja partia nie ma kandydata \u2014 wska\u017c pos\u0142a.", -1, &f_body,
                             Gdiplus::PointF(cw_top + 12, by + 386), &c_red);
                draw_btn(g, cw_top + 12, by + 410, 150, 26, L"WSKA\u017b KANDYDATA", ACT_PRES_CANDIDATE, -2, true, true);
            }
            // Sondaze top-4 (reuse WYB-1 konwencji): kolor partii + nazwa + %.
            {
                std::string poll_line;
                for (size_t ci = 0; ci < parl.presidential_candidates.size() && ci < 4; ++ci) {
                    const auto& c = parl.presidential_candidates[ci];
                    poll_line += (ci ? " | " : "") + c.name.substr(0, 18) + " " +
                                 std::to_string(static_cast<int>(c.poll_pct)) + "%" +
                                 (c.party_id == parl.player_party_id ? " <-- TY" : "");
                }
                draw_clipped(g, utf8_w(poll_line), f_small,
                             parl.presidential_head_selection == 1 ? c_muted : c_gold, cw_top + 172, by + 412, cw_w - 184, 16.0f);
            }
            const bool cd = parl.presidential_campaign_cooldown > 0;
            draw_btn(g, cw_top + 172, by + 434, (cw_w - 184) * 0.5f, 26,
                     cd ? L"KAMPANIA (COOLDOWN)" : L"KAMPANIA (-2 PC)", ACT_PRES_CAMPAIGN, 0, true,
                     !cd && pc_in_game >= 2.0f);
            draw_btn(g, cw_top + 180.0f + (cw_w - 184) * 0.5f, by + 434, (cw_w - 184) * 0.5f, 26,
                     cd ? L"WIEC (COOLDOWN)" : L"WIEC (-2 PC)", ACT_PRES_RALLY, 0, true,
                     !cd && pc_in_game >= 2.0f && parl.presidential_head_selection == 0);
            if (parl.presidential_head_selection == 1) {
                // WOTOWANIE PARLAMENTU: zywa linia za/przeciw (glos parlamentu, bez nowego systemu).
                std::string pv_line = "WOTOWANIE PARLAMENTU: ";
                for (size_t li = 0; li < parl.presidential_pv_lines.size() && li < 2; ++li) {
                    pv_line += (li ? " | " : "") + parl.presidential_pv_lines[li].first.substr(0, 16) +
                               " " + std::to_string(parl.presidential_pv_lines[li].second.first) + "/" +
                               std::to_string(parl.presidential_pv_lines[li].second.second);
                }
                if (parl.presidential_pv_lines.empty()) pv_line += "rozstrzygnie Sejm w dniu wyboru";
                draw_clipped(g, utf8_w(pv_line), f_small, c_muted, cw_top + 12, by + 466, cw_w - 24, 16.0f);
            } else if (reg.exec_conflict.head_vs_pm > 0) {
                wchar_t cohab[96];
                std::swprintf(cohab, 96, L"Kohabitacja: tarcia GP<->Premier %d%%",
                              reg.exec_conflict.head_vs_pm);
                draw_clipped(g, std::wstring(cohab), f_small,
                             reg.exec_conflict.head_vs_pm > 30 ? c_red : c_muted,
                             cw_top + 12, by + 466, cw_w - 24, 16.0f);
            }
        } else if (prof.has_presidential_campaign && !parl.presidential_candidates.empty()) {
            std::string cand_line = "Sondaz kandydatow: ";
            for (size_t ci = 0; ci < parl.presidential_candidates.size() && ci < 3; ++ci) {
                if (ci > 0) cand_line += " | ";
                cand_line += parl.presidential_candidates[ci].name + " " +
                    std::to_string(static_cast<int>(parl.presidential_candidates[ci].poll_pct)) + "%";
            }
            g.DrawString(utf8_w(cand_line).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + bh - 322), &c_gold);
            draw_btn(g, rx + 16, by + bh - 300, rw - 32, 26,
                     parl.presidential_campaign_cooldown == 0 ? L"KAMPANIA KANDYDATA (-2 PC)" : L"KAMPANIA (COOLDOWN)",
                     ACT_PRES_CAMPAIGN, 0, true, parl.presidential_campaign_cooldown == 0 && pc_in_game >= 2.0f);
        }
        // PREZ-1: karta kampanii spycha PRAWO LASKI i rząd akcji o 88 px w dol.
        const bool pres_campaign_card = prof.has_presidential_campaign &&
                                        !parl.presidential_candidates.empty() &&
                                        (parl.presidential_campaign_phase > 0 ||
                                         (parl.presidential_head_selection == 1 && reg.presidential_election_turns_left > 0 &&
                                          reg.presidential_election_turns_left <= 3));
        const float pres_card_shift = pres_campaign_card ? 88.0f : 0.0f;
        if (prof.can_pardon) {
            draw_btn(g, rx + 16, by + bh - 320 + pres_card_shift, rw - 32, 26,
                     parl.pardon_cooldown == 0 ? L"PRAWO LASKI / U\u0141ASKAWIENIE TS (-3 PC)" : L"PRAWO LASKI (COOLDOWN)",
                     ACT_HEAD_PARDON, 0, false, parl.pardon_cooldown == 0 && pc_in_game >= 3.0f);
        }
        const float px3 = (rw - 44.0f) / 3.0f;
        draw_btn(g, rx + 16, by + bh - 320 + pres_card_shift, px3, 24, L"OR\u0118DZIE (-2 PC)", ACT_PRES_EXTRA, 0, false, pc_in_game >= 2.0f);
        draw_btn(g, rx + 22 + px3, by + bh - 320 + pres_card_shift, px3, 24, L"RADA GAB. (-2 PC)", ACT_PRES_EXTRA, 1, false, pc_in_game >= 2.0f);
        draw_btn(g, rx + 28 + 2.0f * px3, by + bh - 320 + pres_card_shift, px3, 24, L"PRE-TK (-2 PC)", ACT_PRES_EXTRA, 2, false, pc_in_game >= 2.0f && !parl.bills.empty());
        if (!monarchy) {
            const float hw2 = (rw - 40.0f) * 0.5f;
            draw_btn(g, rx + 16, by + bh - 112, hw2, 24, L"IMPEACH. PREMIERA (3/5)", ACT_IMPEACH_PM, 0, false,
                     pc_in_game >= 3.0f && reg.power_status("pm_impeachment", nullptr) != 0);
            std::string rbn_reason;
            const bool rbn_ok = reg.power_status("rbn", &rbn_reason) != 0;
            draw_btn(g, rx + 24 + hw2, by + bh - 112, hw2, 24, L"ZWO\u0141AJ RBN (-3 PC)", ACT_CONVENE_RBN, 0, true,
                     pc_in_game >= 3.0f && rbn_ok);
            if (!rbn_ok)
                g.DrawString(utf8_w(rbn_reason).c_str(), -1, &f_small,
                             Gdiplus::PointF(rx + 24 + hw2, by + bh - 128), &c_red);
        } else {
            draw_btn(g, rx + 16, by + bh - 112, rw - 32, 24, L"ZWO\u0141AJ RAD\u0118 BEZPIECZE\u0143STWA (-3 PC)", ACT_CONVENE_RBN, 0, true, pc_in_game >= 3.0f);
        }

        char informal_status[160];
        std::snprintf(informal_status, sizeof(informal_status),
                      "WP\u0141YW NIEFORMALNY | cooldown %d tur | nie zmienia prawa",
                      parl.president_informal_cooldown);
        draw_clipped(g, utf8_w(informal_status), f_small, c_gold, rx + 16, by + bh - 90, rw - 32, 16.0f);
        const float iw = (rw - 38.0f) * 0.5f;
        const bool informal_ready = parl.president_informal_cooldown == 0;
        draw_btn(g, rx + 16, by + bh - 66, iw, 26, L"POPRZYJ USTAW\u0118 (-1 PC)",
                 ACT_PRES_INFORMAL, 0, true, informal_ready && pc_in_game >= 1.0f);
        draw_btn(g, rx + 22 + iw, by + bh - 66, iw, 26, L"APEL O KOMPROMIS (-1 PC)",
                 ACT_PRES_INFORMAL, 1, false, informal_ready && pc_in_game >= 1.0f);
        draw_btn(g, rx + 16, by + bh - 36, iw, 26, L"PROMUJ PRIORYTET (-1 PC)",
                 ACT_PRES_INFORMAL, 2, false, informal_ready && pc_in_game >= 1.0f);
        g.DrawString(L"MEDIACJ\u0119 wykonasz w DZIA\u0141ANIA (g\u0142owny przycisk).", -1, &f_small,
                     Gdiplus::RectF(rx + 22 + iw, by + bh - 36, iw, 26.0f), nullptr, &c_muted);
        return;
        }
    }

    void render_tab_courts(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                           float lx, float by, float lw, float bh, float rx, float rw,
                           const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                           const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                           const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                           const Gdiplus::SolidBrush& c_red) {
        const auto& ce = parl.courts;
        g.DrawString(L"S\u0104DY I TRYBUNA\u0141 KONSTYTUCYJNY", -1, &f_h2, Gdiplus::PointF(lx + 16, by + 12), &c_gold);
        draw_btn(g, rx + rw - 150.0f, by + 8, 134.0f, 22.0f,
                 court_view == 1 ? L"WR\u00d3\u0106 DO WOKANDY" : L"REFORMY I EGZEKWUCJA",
                 ACT_COURT_VIEW, court_view == 1 ? 0 : 1, false, true, court_view == 1);
        if (court_view == 1) {
            g.DrawString(L"METRYKI WYMIARU SPRAWIEDLIWO\u015aCI", -1, &f_h2,
                         Gdiplus::PointF(lx + 16, by + 44), &c_gold);
            struct MetricRow { const wchar_t* name; float value; };
            MetricRow rows[8] = {
                {L"Niezale\u017cno\u015b\u0107 s\u0119dzi\u00f3w", ce.avg_independence_all()},
                {L"Zaufanie publiczne", ce.public_trust},
                {L"Efektywno\u015b\u0107 s\u0105d\u00f3w", ce.efficiency},
                {L"Integralno\u015b\u0107 instytucjonalna", ce.institutional_integrity},
                {L"Zgodno\u015b\u0107 z wyrokami", ce.compliance_rate},
                {L"Zaleg\u0142o\u015bci (0-100)", static_cast<float>(std::min(100, ce.backlog * 5))},
                {L"\u015aredni czas sprawy (0-100)", std::min(100.0f, ce.avg_case_duration * 10.0f)},
                {L"Bud\u017cet s\u0105d\u00f3w (% PKB x10)", std::min(100.0f, ce.court_budget_pct * 10.0f)},
            };
            float my = by + 74.0f;
            for (const auto& r : rows) {
                g.DrawString(r.name, -1, &f_small, Gdiplus::PointF(lx + 16, my), &c_white);
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)),
                                lx + 230, my + 3, lw - 300, 7.0f);
                g.FillRectangle(&Gdiplus::SolidBrush(r.value < 40.0f ? Gdiplus::Color(255, 239, 68, 68)
                                                                     : Gdiplus::Color(255, 44, 196, 128)),
                                lx + 230, my + 3, (lw - 300) * (std::clamp(r.value, 0.0f, 100.0f) / 100.0f), 7.0f);
                g.DrawString(utf8_w(std::to_string(static_cast<int>(r.value))).c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + lw - 50, my - 1), &c_muted);
                my += 28.0f;
            }
            char ch[256];
            std::snprintf(ch, sizeof(ch), "Wakaty: %d | Sprawy wysokoprofilowe: %d | Zignorowane wyroki: %d | Egzekucja: %s",
                          ce.vacancies(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL) +
                          ce.vacancies(d4gse::courts::CourtType::SUPREME_COURT) +
                          ce.vacancies(d4gse::courts::CourtType::STATE_TRIBUNAL),
                          ce.ignored_verdicts + ce.enforced_verdicts, ce.ignored_verdicts,
                          ce.compliance_label_pl().c_str());
            g.DrawString(utf8_w(ch).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 310),
                         ce.compliance_rate < 50.0f ? &c_red : &c_green);
            g.DrawString(L"REFORMY WYMIARU SPRAWIEDLIWO\u015aCI", -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            draw_btn(g, rx + 16, by + 74, rw - 32, 34, L"FINANSOWANIE S\u0104D\u00d3W (-3 PC)",
                     ACT_COURT_REFORM, 0, false, pc_in_game >= 3.0f);
            draw_btn(g, rx + 16, by + 114, rw - 32, 34, L"CYFRYZACJA S\u0104D\u00d3W (-4 PC)",
                     ACT_COURT_REFORM, 1, false, pc_in_game >= 4.0f);
            draw_btn(g, rx + 16, by + 154, rw - 32, 34, L"REFORMA NOMINACJI (-5 PC)",
                     ACT_COURT_REFORM, 2, false, pc_in_game >= 5.0f);
            draw_btn(g, rx + 16, by + 194, rw - 32, 34, L"PROGRAM ANYKORUPCYJNY (-4 PC)",
                     ACT_COURT_REFORM, 3, false, pc_in_game >= 4.0f);
            draw_btn(g, rx + 16, by + 234, rw - 32, 34, L"ORGANIZACJA S\u0104D\u00d3W (-3 PC)",
                     ACT_COURT_REFORM, 4, false, pc_in_game >= 3.0f);
            g.DrawString(L"EGZEKWUCJA WYROK\u00d3W", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 284), &c_red);
            g.DrawString(utf8_w("Zgodno\u015b\u0107: " + std::to_string(static_cast<int>(ce.compliance_rate)) +
                                "% (" + ce.compliance_label_pl() + ")").c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 16, by + 312), &c_white);
            draw_btn(g, rx + 16, by + 338, rw - 32, 34, L"WYMU\u015a WYKONANIE WYROKU (-2 PC)",
                     ACT_COURT_ENFORCE, 0, false, pc_in_game >= 2.0f);
            g.DrawString(L"Reformy dzia\u0142aj\u0105 z op\u00f3\u017anieniem; egzekucja wyroku obni\u017ca ryzyko inwestycyjne.",
                         -1, &f_small, Gdiplus::RectF(rx + 16, by + 382, rw - 32, 40), nullptr, &c_muted);
            return;
        }
        int active_cases = 0, closed_cases = 0, deferred_cases = 0, oldest_active_age = 0;
        for (const auto& court_case : ce.docket) {
            const bool active = court_case.status == d4gse::courts::CaseStatus::OPEN ||
                                court_case.status == d4gse::courts::CaseStatus::IN_PROGRESS;
            if (active) {
                ++active_cases;
                oldest_active_age = std::max(oldest_active_age, std::max(0, parl.turn - court_case.turn_opened));
            } else {
                ++closed_cases;
            }
            if (court_case.deferred_turns > 0) ++deferred_cases;
        }
        char summ[256];
        std::snprintf(summ, sizeof(summ),
            "Niezaleznosc: %.0f%% | Wokanda: %d | Zamkniete: %d | Odroczone: %d | Najstarsza: %d t.",
            ce.avg_independence_all(),
            active_cases, closed_cases, deferred_cases, oldest_active_age);
        g.DrawString(utf8_w(summ).c_str(), -1, &f_small, Gdiplus::PointF(lx + 16, by + 40), &c_white);
        const Gdiplus::Color independence_color = ce.avg_independence_all() >= 60.0f
            ? Gdiplus::Color(255, 44, 196, 128) : Gdiplus::Color(255, 245, 158, 11);
        draw_kpi_meter(g, lx + 16, by + 56, lw - 32, 5.0f, ce.avg_independence_all(), independence_color);

        float cy = by + 64.0f;
        for (int ct = 0; ct < 3; ++ct) {
            auto type = static_cast<d4gse::courts::CourtType>(ct);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 22, 33, 52)), lx + 16, cy, lw - 32, 102.0f, 8.0f);
            char ch[192];
            std::snprintf(ch, sizeof(ch), "%s  (%d/%d sedziow | wakaty: %d | niezaleznosc %.0f%%)",
                          d4gse::courts::CourtEngine::court_name(type), ce.judge_count(type),
                          ce.authorized_seats_dyn(type), ce.vacancies(type), ce.avg_independence(type));
            g.DrawString(utf8_w(ch).c_str(), -1, &f_h2, Gdiplus::PointF(lx + 26, cy + 7), &c_gold);
            const char* procedure = ct == 0 ? "TK: wybor Sejmu, kadencja 9 lat" :
                                    (ct == 1 ? "SN: Prezydent na wniosek KRS" :
                                               "TS: 19 czlonkow, wybor przez Sejm na kadencje");
            g.DrawString(utf8_w(procedure).c_str(), -1, &f_small, Gdiplus::PointF(lx + 26, cy + 29), &c_muted);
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
            g.DrawString(utf8_w(names).c_str(), -1, &f_small, Gdiplus::RectF(lx + 26, cy + 46, lw - 52, 16.0f), &sf_ct, &c_white);
            const auto ctype = static_cast<d4gse::courts::CourtType>(ct);
            const bool vacancy = ce.vacancies(ctype) > 0;
            draw_btn(g, lx + 26, cy + 67, lw - 52, 25,
                vacancy ? L"URUCHOM PROCEDUR\u0118 NOMINACJI (-5 PC)" : L"BRAK WAKATU — KADENCJA TRWA",
                ACT_COURT_APPOINT, ct, false, vacancy && pc_in_game >= 5.0f);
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
        const std::string docket_line = "Najstarsza aktywna sprawa: " + std::to_string(oldest_active_age) + " tur";
        g.DrawString(utf8_w(docket_line).c_str(), -1, f_tag_.get(),
                     Gdiplus::PointF(rx + 210, by + 17), &c_muted);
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
            if (c.status == d4gse::courts::CaseStatus::OPEN || c.status == d4gse::courts::CaseStatus::IN_PROGRESS)
                line += " | otwarta " + std::to_string(std::max(0, parl.turn - c.turn_opened)) + "t";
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
            draw_btn(g, rx + 234.0f, by + 332.0f, 180.0f, 28.0f,
                     sc.evidence_submissions == 0 ? L"DO\u0141\u00d3\u017b DOWODY (+15%, RAZ)" : L"DOWODY Z\u0141O\u017bONE",
                     ACT_COURT_EVIDENCE, raw_idx, false, true, is_open_c && sc.evidence_submissions == 0);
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
        const int ignore_cost = parl.legal_hierarchy >= 2 ? 18 : (parl.legal_hierarchy == 0 ? 8 : 12);
        const bool can_ignore_verdict = struck &&
            (parl.regime.emergency_state != d4gse::regime::EmergencyState::NONE ||
             parl.regime.current_def().election_mode == d4gse::regime::ElectionMode::ELECTIONS_SUSPENDED ||
             parl.regime.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_FULL);
        draw_btn(g, rx + 16, by + bh - 46, rw - 32, 32,
                 !struck ? L"BRAK WYROK\u00d3W DO ZIGNOROWANIA" :
                 (can_ignore_verdict ? L"ZIGNORUJ WYROK TK (TYLKO KRYZYS/AUTORYTARYZM)" : L"WYROK TK WI\u0104\u017b\u0104CY"),
                 ACT_COURT_IGNORE, 0, false, can_ignore_verdict && pc_in_game >= ignore_cost);

        float hy = by + 382.0f;
        const bool show_precedents = ui_density == 2;
        g.DrawString(show_precedents ? L"PRECEDENSY TRYBUNA\u0141U (wp\u0142yw na kolejne sprawy):"
                                     : L"OSTATNIE WYROKI (zapis przechowuje 10):",
                     -1, &f_small, Gdiplus::PointF(rx + 16, hy), &c_gold);
        hy += 20.0f;
        int hn = 0;
        Gdiplus::StringFormat sf_court_history;
        sf_court_history.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_court_history.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        if (show_precedents) {
            for (auto it = ce.legal_precedents.rbegin(); it != ce.legal_precedents.rend() && hn < 2; ++it, ++hn) {
                const std::string precedent = "T" + std::to_string(it->turn) + " | " +
                    (it->policy_id.empty() ? it->legal_basis : it->policy_id) + " | " +
                    (it->outcome > 0 ? "utrzymano" : "uchylono");
                g.DrawString(utf8_w(precedent).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(rx + 22, hy, rw - 44, 14.0f), &sf_court_history, &c_muted);
                hy += 16.0f;
            }
            if (hn == 0)
                g.DrawString(L"Brak precedens\u00f3w konstytucyjnych.", -1, &f_small,
                             Gdiplus::PointF(rx + 22, hy), &c_muted);
        } else {
            const int max_verdicts = ui_density == 0 ? 1 : 2;
            for (auto it = ce.verdict_history.rbegin(); it != ce.verdict_history.rend() && hn < max_verdicts; ++it, ++hn) {
                g.DrawString(utf8_w(*it).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(rx + 22, hy, rw - 44, 14.0f), &sf_court_history, &c_muted);
                hy += 16.0f;
            }
        }
    }

    void render_tab_government(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                               float lx, float by, float lw, float bh, float rx, float rw,
                               const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                               const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                               const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                               const Gdiplus::SolidBrush& c_red) {
        render_government_subnav(g, lx, by, lw);
        if (government_view == 3) {
            g.DrawString(L"RESORTY: BUD\u017bET, KADRY, WYNIKI, KORUPCJA", -1, &f_h2,
                         Gdiplus::PointF(lx + 16, by + 44), &c_gold);
            const int sel = std::clamp(gov_ministry_sel, 0, 14);
            // UX-F0: wysokosc wiersza z bh - 15 resortow ma sie zmiescic
            // w kolumnie (przy bh=542 wchodzi ~30 px zamiast 33).
            const float m_row_h = std::max(26.0f, std::min(33.0f, (bh - 84.0f) / 15.0f));
            float ry = by + 70.0f;
            for (int i = 0; i < 15; ++i) {
                const auto& m = parl.ministries[static_cast<size_t>(i)];
                const bool chosen = (i == sel);
                fill_round_rect(g, Gdiplus::SolidBrush(chosen ? Gdiplus::Color(255, 32, 52, 80)
                                                              : Gdiplus::Color(255, 20, 31, 48)),
                                lx + 16, ry, lw - 32, m_row_h - 3.0f, 6.0f);
                draw_round_rect(g, Gdiplus::Pen(chosen ? Gdiplus::Color(255, 245, 184, 56)
                                                       : Gdiplus::Color(255, 44, 64, 92), 1.0f),
                                lx + 16, ry, lw - 32, m_row_h - 3.0f, 6.0f);
                add_hitbox(lx + 16, ry, lw - 32, m_row_h - 3.0f, ACT_GOV_SELECT, i);
                g.DrawString(utf8_w(m.name_pl).c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + 26, ry + 3), chosen ? &c_gold : &c_white);
                char mrow[128];
                std::snprintf(mrow, sizeof(mrow), "Bud\u017cet %d%% | Kadry %d | Wynik %d | Korupcja %d",
                              m.budget_share, m.capacity, m.performance, m.corruption_risk);
                g.DrawString(utf8_w(mrow).c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + 190, ry + 5), m.corruption_risk >= 60 ? &c_red : &c_muted);
                ry += m_row_h;
            }
            const auto& m = parl.ministries[static_cast<size_t>(sel)];
            g.DrawString(utf8_w("RESORT: " + m.name_pl).c_str(), -1, &f_h2,
                         Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            const std::string minister = (m.minister_slot >= 0 &&
                m.minister_slot < static_cast<int>(parl.cabinet.size()))
                ? parl.cabinet[static_cast<size_t>(m.minister_slot)].minister_name : std::string("Wakat");
            g.DrawString(utf8_w("Minister: " + (minister.empty() ? std::string("Wakat") : minister)).c_str(),
                         -1, &f_small, Gdiplus::PointF(rx + 16, by + 72), &c_white);
            char det[192];
            std::snprintf(det, sizeof(det), "Bud\u017cet: %d%% | Kadry: %d/100 | Wynik: %d/100 | Korupcja: %d/100",
                          m.budget_share, m.capacity, m.performance, m.corruption_risk);
            g.DrawString(utf8_w(det).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 94), &c_muted);
            draw_kpi_meter(g, rx + 16, by + 118, rw - 32, 6.0f, static_cast<float>(m.performance),
                           m.performance >= 60 ? Gdiplus::Color(255, 44, 196, 128) : Gdiplus::Color(255, 245, 158, 11));
            g.DrawString(utf8_w("Decyzja: " + m.pending_decision_pl).c_str(), -1, &f_small,
                         Gdiplus::PointF(rx + 16, by + 134), &c_gold);
            const float mbw = (rw - 44.0f) * 0.5f;
            draw_btn(g, rx + 16, by + 162, mbw, 34, L"BUD\u017bET +1% (-1 PC)", ACT_GOV_MINISTRY, sel, true,
                     pc_in_game >= 1.0f, false, 0);
            draw_btn(g, rx + 28 + mbw, by + 162, mbw, 34, L"AUDYT (-2 PC)", ACT_GOV_MINISTRY, sel, false,
                     pc_in_game >= 2.0f, false, 1);
            draw_btn(g, rx + 16, by + 202, mbw, 34, L"KADRY (-2 PC)", ACT_GOV_MINISTRY, sel, false,
                     pc_in_game >= 2.0f, false, 2);
            draw_btn(g, rx + 28 + mbw, by + 202, mbw, 34, L"PROGRAM (-3 PC)", ACT_GOV_MINISTRY, sel, true,
                     pc_in_game >= 3.0f, false, 3);
            g.DrawString(L"Suma bud\u017cet\u00f3w resortowych jest sta\u0142a: zwi\u0119kszenie jednego obni\u017ca inny.",
                         -1, &f_small, Gdiplus::PointF(rx + 16, by + 250), &c_muted);
            int under = 0;
            for (const auto& mm : parl.ministries) if (mm.performance < 45) ++under;
            char sum2[160];
            std::snprintf(sum2, sizeof(sum2), "Resorty poni\u017cej 45 wyniku: %d/15 | \u015bredni wynik: %d",
                          under, [&]() { int s = 0; for (const auto& mm : parl.ministries) s += mm.performance; return s / 15; }());
            g.DrawString(utf8_w(sum2).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 276),
                         under > 4 ? &c_red : &c_green);
            return;
        }
        if (government_view == 4) {
            g.DrawString(L"PROGRAM RZ\u0104DU: CELE I POST\u0118P Z DANYCH", -1, &f_h2,
                         Gdiplus::PointF(lx + 16, by + 44), &c_gold);
            // UX-F0: wysokosc wiersza celu z bh (min 34 px, max 50 px).
            const int n_targets = static_cast<int>(parl.programme_targets.size());
            const float t_row_h = n_targets > 0
                ? std::clamp((bh - 92.0f) / static_cast<float>(n_targets), 34.0f, 50.0f) : 50.0f;
            float ty = by + 74.0f;
            for (const auto& t : parl.programme_targets) {
                fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 20, 31, 48)),
                                lx + 16, ty, lw - 32, t_row_h - 6.0f, 6.0f);
                g.DrawString(utf8_w(t.name_pl).c_str(), -1, &f_small,
                             Gdiplus::PointF(lx + 26, ty + 3), t.completed ? &c_green : &c_white);
                char tl[128];
                std::snprintf(tl, sizeof(tl), "%.0f / %.0f (%.0f%%)%s", t.current_value, t.target_value,
                              t.progress_pct, t.completed ? "  UKO\u0143CZONY" : "");
                g.DrawString(utf8_w(tl).c_str(), -1, &f_small, Gdiplus::PointF(lx + 26, ty + 18),
                             t.completed ? &c_green : &c_muted);
                const float bar_y = ty + t_row_h - 16.0f;
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)),
                                lx + lw - 200, bar_y, 150.0f, 7.0f);
                g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 56, 189, 248)),
                                lx + lw - 200, bar_y, 150.0f * (t.progress_pct / 100.0f), 7.0f);
                ty += t_row_h;
            }
            g.DrawString(L"PLAN WIELOLETNI", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            char pl[192];
            std::snprintf(pl, sizeof(pl), "Horyzont: %d tur | Cel: %s | Finansowanie: %d%%",
                          parl.government_plan.horizon_turns,
                          parl.government_plan.main_goal < static_cast<int>(parl.programme_targets.size())
                              ? parl.programme_targets[static_cast<size_t>(parl.government_plan.main_goal)].name_pl.c_str()
                              : "brak",
                          parl.government_plan.funding_pct);
            g.DrawString(utf8_w(pl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 74), &c_white);
            draw_kpi_meter(g, rx + 16, by + 98, rw - 32, 6.0f, parl.government_plan.progress_pct,
                           Gdiplus::Color(255, 56, 189, 248));
            char pp[160];
            std::snprintf(pp, sizeof(pp), "Post\u0119p: %.0f%% | Kamienie: %d/3 | Tury: %d/%d | %s",
                          parl.government_plan.progress_pct, parl.government_plan.milestones_done,
                          parl.government_plan.turns_elapsed, parl.government_plan.horizon_turns,
                          parl.government_plan.active ? "AKTYWNY" : "NIEAKTYWNY");
            g.DrawString(utf8_w(pp).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 114), &c_muted);
            const float pw = (rw - 44.0f) * 0.5f;
            draw_btn(g, rx + 16, by + 140, pw, 32, L"HORYZONT", ACT_GOV_PLAN, 0, false, true);
            draw_btn(g, rx + 28 + pw, by + 140, pw, 32, L"CEL G\u0141\u00d3WNY", ACT_GOV_PLAN, 1, false, true);
            draw_btn(g, rx + 16, by + 178, pw, 32, L"DOFINANSUJ (-2 PC)", ACT_GOV_PLAN, 2, true, pc_in_game >= 2.0f);
            draw_btn(g, rx + 28 + pw, by + 178, pw, 32, L"RAPORT", ACT_GOV_PLAN, 3, false, true);
            g.DrawString(L"REAKCJE KRYZYSOWE", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 222), &c_red);
            std::string crisis = "Brak aktywnego kryzysu.";
            if (parl.economy.active_econ_crisis != d4gse::econ::EconCrisisId::NONE)
                crisis = "Kryzys gospodarczy: " + std::string(d4gse::econ::EconomyEngine::econ_crisis_name(parl.economy.active_econ_crisis));
            else if (parl.regime.revolution_risk >= 45) crisis = "Ro\u015bnie ryzyko protest\u00f3w i kryzysu spo\u0142ecznego.";
            else if (parl.coalition_friction >= 40) crisis = "Napi\u0119ta koalicja i ryzyko rozpadu rz\u0105du.";
            g.DrawString(utf8_w(crisis).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 250), &c_gold);
            draw_btn(g, rx + 16, by + 276, rw - 32, 30, L"NEGOCJACJE / PAKT (-2 PC)", ACT_GOV_PLAN, 4, true, pc_in_game >= 2.0f);
            draw_btn(g, rx + 16, by + 312, pw, 30, L"OSZCZ\u0118DNO\u015aCI (-2 PC)", ACT_GOV_PLAN, 5, false, pc_in_game >= 2.0f);
            draw_btn(g, rx + 28 + pw, by + 312, pw, 30, L"STYMULACJA (-3 PC)", ACT_GOV_PLAN, 6, true, pc_in_game >= 3.0f);
            return;
        }
        if (government_view == 2) {
            int government_bill_count = 0;
            int bills_voting = 0, bills_committee = 0, bills_scheduled = 0, bills_upper = 0, total_bill_pc = 0;
            for (const auto& b : parl.bills) {
                if (b.is_opposition_bill) continue;
                ++government_bill_count;
                total_bill_pc += std::max(0, b.pc_spent);
                if (b.stage == parl::BillStage::VOTING) ++bills_voting;
                else if (b.stage == parl::BillStage::COMMITTEE || b.stage == parl::BillStage::READING2) ++bills_committee;
                else if (b.stage == parl::BillStage::SCHEDULED) ++bills_scheduled;
                else if (b.stage == parl::BillStage::UPPER_HOUSE) ++bills_upper;
            }
            g.DrawString(utf8_w("PROGRAM LEGISLACYJNY RZADU (" + std::to_string(government_bill_count) + ")").c_str(),
                         -1, &f_h2, Gdiplus::PointF(lx + 16, by + 44), &c_gold);
            const std::string queue_summary = "Glosowanie: " + std::to_string(bills_voting) +
                " | Komisja: " + std::to_string(bills_committee) + " | Zaplanowane: " +
                std::to_string(bills_scheduled) + " | Izba wyzsza: " + std::to_string(bills_upper) +
                " | Koszt poniesiony: " + std::to_string(total_bill_pc) + " PC";
            g.DrawString(utf8_w(queue_summary).c_str(), -1, &f_small, Gdiplus::PointF(lx + 18, by + 66), &c_muted);
            if (ui_density == 2) {
                g.DrawString(L"HISTORIA G\u0141OSOWA\u0143: wynik, frekwencja i skutek ustawy",
                             -1, f_tag_.get(), Gdiplus::PointF(lx + 18, by + 86), &c_gold);
            } else {
                static const wchar_t* filter_labels[5] = {
                    L"WSZYSTKIE", L"G\u0141OSOWANIE", L"KOMISJE", L"KOLEJKA", L"IZBA WY\u017bSZA"
                };
                const float filter_gap = 5.0f;
                const float filter_w = (lw - 32.0f - filter_gap * 4.0f) / 5.0f;
                for (int fi = 0; fi < 5; ++fi)
                    draw_btn(g, lx + 16.0f + fi * (filter_w + filter_gap), by + 82.0f, filter_w, 21.0f,
                             filter_labels[fi], ACT_GOV_BILL_FILTER, fi, false, true, government_bill_filter == fi);
            }
            float py = by + 108.0f;
            int shown = 0;
            if (ui_density == 2) {
                for (const auto& result : parl.history) {
                    if (shown >= 8) break;
                    fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 20, 31, 48)),
                                    lx + 16, py, lw - 32, 50.0f, 7.0f);
                    Gdiplus::StringFormat sf_result;
                    sf_result.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
                    sf_result.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
                    g.DrawString(utf8_w(result.title).c_str(), -1, &f_small,
                                 Gdiplus::RectF(lx + 26, py + 5, lw - 52, 16), &sf_result, &c_white);
                    const std::string status = std::string(result.passed ? "PRZYJ\u0118TA" : "ODRZUCONA") +
                        " | T" + std::to_string(result.turn) + " | ZA " + std::to_string(result.for_votes) +
                        " / PRZECIW " + std::to_string(result.against_votes) +
                        (result.policy_id.empty() ? "" : (" | suwak " +
                            std::to_string(static_cast<int>(std::lround(result.previous_slider * 100.0f))) + "\u2192" +
                            std::to_string(static_cast<int>(std::lround(result.target_slider * 100.0f)))));
                    g.DrawString(utf8_w(status).c_str(), -1, f_tag_.get(),
                                 Gdiplus::PointF(lx + 26, py + 27),
                                 result.passed ? &c_green : &c_red);
                    py += 56.0f;
                    ++shown;
                }
            } else {
                const int max_rows = ui_density == 0 ? 10 : 8;
                const float row_h = ui_density == 0 ? 38.0f : 50.0f;
                auto matches_filter = [&](const parl::Bill& bill) {
                    if (bill.is_opposition_bill) return false;
                    switch (government_bill_filter) {
                        case 1: return bill.stage == parl::BillStage::VOTING;
                        case 2: return bill.stage == parl::BillStage::COMMITTEE ||
                                       bill.stage == parl::BillStage::READING2;
                        case 3: return bill.stage == parl::BillStage::DRAFT ||
                                       bill.stage == parl::BillStage::NEGOTIATION ||
                                       bill.stage == parl::BillStage::SCHEDULED;
                        case 4: return bill.stage == parl::BillStage::UPPER_HOUSE;
                        default: return true;
                    }
                };
                for (const auto& b : parl.bills) {
                    if (!matches_filter(b)) continue;
                    if (shown >= max_rows) break;
                    fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 20, 31, 48)),
                                    lx + 16, py, lw - 32, row_h, 7.0f);
                    Gdiplus::StringFormat sf_bill;
                    sf_bill.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
                    sf_bill.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
                    g.DrawString(utf8_w(b.title).c_str(), -1, &f_small,
                                 Gdiplus::RectF(lx + 26, py + 5, lw - 52, 16), &sf_bill, &c_white);
                    std::string timing = "termin nieustalony";
                    if (b.stage == parl::BillStage::VOTING) {
                        timing = "glosowanie T" + std::to_string(parl.turn);
                    } else if (b.stage == parl::BillStage::SCHEDULED ||
                               b.stage == parl::BillStage::COMMITTEE ||
                               b.stage == parl::BillStage::READING2) {
                        timing = "glosowanie planowane T" + std::to_string(parl.turn + 1);
                    } else if (b.stage == parl::BillStage::UPPER_HOUSE) {
                        timing = "oczekuje na Izbe wyzsza";
                    }
                    const std::wstring stage_line = std::wstring(L"Etap: ") + bill_stage_name_pl(b.stage) +
                        L" | Zgloszono T" + std::to_wstring(b.proposed_turn) +
                        L" | " + utf8_w(timing) + L" | " + std::to_wstring(b.pc_spent) + L" PC";
                    Gdiplus::StringFormat sf_stage;
                    sf_stage.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
                    sf_stage.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
                    g.DrawString(stage_line.c_str(), -1, f_tag_.get(),
                                 Gdiplus::RectF(lx + 26, py + 22, lw - 52, 14), &sf_stage, &c_muted);
                    if (ui_density != 0 && row_h > 40.0f) {
                        std::wstring detail = L"Rodzaj: " + std::wstring(bill_type_name_pl(b.type));
                        if (b.type == parl::BillType::NEW_POLICY || b.type == parl::BillType::AMEND_POLICY ||
                            b.type == parl::BillType::REPEAL_POLICY) {
                            detail = L"Po przyjeciu: suwak " +
                                std::to_wstring(static_cast<int>(std::lround(b.current_slider * 100.0f))) +
                                L" \u2192 " + std::to_wstring(static_cast<int>(std::lround(b.target_slider * 100.0f))) +
                                L" | wdrozenie po " +
                                std::to_wstring(std::max(1, b.original_impl_turns)) + L" turach";
                        }
                        g.DrawString(detail.c_str(), -1, f_tag_.get(),
                                     Gdiplus::RectF(lx + 26, py + 37, lw - 52, 14), &sf_stage, &c_muted);
                    }
                    py += row_h + (ui_density == 0 ? 4.0f : 6.0f);
                    ++shown;
                }
            }
            if (shown == 0)
                g.DrawString(ui_density == 2 ? L"Brak zapisanych wynikow glosowan." :
                             L"Brak projektow w wybranym etapie.",
                             -1, &f_small, Gdiplus::PointF(lx + 20, py), &c_muted);
            else if (ui_density != 2 && government_bill_filter == 0 && government_bill_count > shown)
                g.DrawString(L"Pozosta\u0142e projekty s\u0105 dost\u0119pne w zak\u0142adce USTAWY.",
                             -1, &f_small, Gdiplus::PointF(lx + 20, py + 2), &c_muted);

            g.DrawString(L"KOALICJA / RZ\u0104D MNIEJSZO\u015aCIOWY", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 44), &c_gold);
            const int gseats = parl.government_seats();
            const int need = parl.total_seats / 2 + 1;
            char mline[192];
            std::snprintf(mline, sizeof(mline), "Mandaty rzadu: %d / %d (prog wiekszosci: %d, brak: %d)",
                          gseats, parl.total_seats, need, std::max(0, need - gseats));
            g.DrawString(utf8_w(mline).c_str(), -1, &f_small, Gdiplus::PointF(rx + 16, by + 76), gseats >= need ? &c_green : &c_gold);
            if (parl.coalition_pact.active || !parl.partner_pacts.empty()) {
                const parl::CoalitionPact* mp_pact = parl.coalition_pact.active ? &parl.coalition_pact
                    : &parl.partner_pacts.front();
                g.DrawString(utf8_w("Pakt koalicyjny: " + mp_pact->partner_name +
                    (parl.partner_pacts.empty() ? "" : " (+" + std::to_string(parl.partner_pacts.size()) + " innych)") +
                    " | Satysfakcja: " + std::to_string(mp_pact->partner_satisfaction) + "%").c_str(),
                    -1, &f_small, Gdiplus::PointF(rx + 16, by + 104), &c_white);
                g.DrawString(utf8_w(mp_pact->last_kpi_note).c_str(),
                    -1, &f_small, Gdiplus::PointF(rx + 16, by + 126), &c_muted);
            } else {
                g.DrawString(gseats >= need ? L"Rzad samodzielnej wiekszosci parlamentarnej."
                                            : L"Rzad mniejszosciowy — ustawy wymagaja poparcia klubow lub koncesji.",
                             -1, &f_small, Gdiplus::PointF(rx + 16, by + 104), &c_muted);
            }
            draw_btn(g, rx + 16, by + 164, rw - 32, 36, L"PRIORYTET RZADOWY (-2 PC -> POD GLOSOWANIE)",
                     ACT_GOV_FAST_PROGRAM, 0, true, pc_in_game >= 2.0f && parl.has_prioritizable_gov_bill());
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
                if (parl.parties[i].status == parl::PartyStatus::GOV_LEAD) { sel_p = static_cast<int>(i); break; }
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
            draw_clipped(g, utf8_w(sl.title_pl), f_small, c_white, x + 62, y + 7, card_w - 70, 15.0f);
            const std::string official = vacant ? "Wakat" : sl.minister_name;
            draw_clipped(g, utf8_w(official), f_small, vacant ? c_gold : (sl.scandal_active ? c_red : c_green),
                         x + 62, y + 27, card_w - 70, 15.0f);
            draw_clipped(g, utf8_w(vacant ? "wybierz nominata" : sl.party_name), f_small, c_muted,
                         x + 62, y + 45, card_w - 70, 15.0f);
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
        draw_clipped(g, utf8_w(std::string(majority ? "WIEKSZOSC" : "Mniejszosc") + " | " +
            std::to_string(gov_seats) + "/" + std::to_string(parl.total_seats) + " | Stabilnosc: " +
            std::to_string(stability.score) + "/100 (" + stability.label + ")"),
            f_small, majority ? c_green : c_gold, rx + 16, by + 64, rw - 32, 15.0f);
        const Gdiplus::Color stability_color = stability.score < 35 ? Gdiplus::Color(255, 248, 113, 113) :
            (stability.score < 65 ? Gdiplus::Color(255, 245, 158, 11) : Gdiplus::Color(255, 44, 196, 128));
        draw_kpi_meter(g, rx + 16, by + 82, rw - 32, 6.0f, static_cast<float>(stability.score), stability_color);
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
            const float minister_action_w = (rw - 46.0f) * 0.5f;
            draw_btn(g, rx + 20, by + 266, minister_action_w, 30, L"WOTUM NIEUFNO\u015aCI",
                ACT_MINISTER_NOCONF, static_cast<int>(active_slot), false, !vacant_slot);
            draw_btn(g, rx + 26 + minister_action_w, by + 266, minister_action_w, 30, L"REKONSTR. (-3 PC)",
                ACT_CAB_RESHUFFLE, static_cast<int>(active_slot), true,
                !vacant_slot && pc_in_game >= 3.0f);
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

        int staffed_ministers = 0, cabinet_scandals = 0, competence_total = 0;
        for (const auto& slot : parl.cabinet) {
            if (slot.party_id == "WAKAT" || slot.minister_name.empty()) continue;
            ++staffed_ministers;
            competence_total += slot.competence;
            if (slot.scandal_active) ++cabinet_scandals;
        }
        const int average_competence = staffed_ministers > 0 ? competence_total / staffed_ministers : 0;
        const std::string cabinet_readiness = "OBSADA GABINETU: " + std::to_string(staffed_ministers) +
            "/" + std::to_string(parl.cabinet.size()) + " | kompetencja zmienia efekt nowych ustaw: " +
            std::to_string(average_competence) + "% | aktywne afery: " + std::to_string(cabinet_scandals);
        draw_clipped(g, utf8_w(cabinet_readiness), f_small, cabinet_scandals > 0 ? c_red : c_muted,
                     rx + 20, by + 506, rw - 40, 16.0f);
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
        const int row_weights[5] = {12, 16, 20, 24, 28};
        int row_cnts[5] = {};
        int assigned_rows = 0;
        float row_remainders[5] = {};
        for (int r = 0; r < rows; ++r) {
        const float exact = static_cast<float>(tot_sen * row_weights[r]) / 100.0f;
        row_cnts[r] = static_cast<int>(std::floor(exact));
        row_remainders[r] = exact - row_cnts[r];
        assigned_rows += row_cnts[r];
        }
        while (assigned_rows < tot_sen) {
        int best_row = 0;
        for (int r = 1; r < rows; ++r)
            if (row_remainders[r] > row_remainders[best_row]) best_row = r;
        ++row_cnts[best_row];
        row_remainders[best_row] = -1.0f;
        ++assigned_rows;
        }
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

        std::vector<int> party_dot_counts(parl.senate_parties.size(), 0);
        std::vector<float> party_remainders(parl.senate_parties.size(), 0.0f);
        int party_seat_sum = 0;
        for (const auto& sp : parl.senate_parties) party_seat_sum += std::max(0, sp.seats);
        int assigned_party_dots = 0;
        if (party_seat_sum > 0) {
            for (size_t i = 0; i < parl.senate_parties.size(); ++i) {
                const int party_seats = std::max(0, parl.senate_parties[i].seats);
                const float exact = static_cast<float>(tot_sen * party_seats) / party_seat_sum;
                party_dot_counts[i] = static_cast<int>(std::floor(exact));
                party_remainders[i] = exact - party_dot_counts[i];
                assigned_party_dots += party_dot_counts[i];
            }
            while (assigned_party_dots < tot_sen) {
                size_t best_party = 0;
                for (size_t i = 1; i < party_remainders.size(); ++i)
                    if (party_remainders[i] > party_remainders[best_party]) best_party = i;
                ++party_dot_counts[best_party];
                party_remainders[best_party] = -1.0f;
                ++assigned_party_dots;
            }
        }
        std::vector<Gdiplus::Color> seat_cols;
        seat_cols.reserve(static_cast<size_t>(tot_sen));
        for (size_t i = 0; i < parl.senate_parties.size(); ++i) {
            const auto& sp = parl.senate_parties[i];
            for (int k = 0; k < party_dot_counts[i]; ++k)
                seat_cols.emplace_back(255, sp.r, sp.g, sp.b);
        }
        while (seat_cols.size() < static_cast<size_t>(tot_sen))
            seat_cols.emplace_back(255, 100, 116, 139);

        for (int i = 0; i < tot_sen && i < static_cast<int>(slots.size()); ++i) {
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
        draw_clipped(g, utf8_w(rbuf), f_small, c_gold, lx + 16, by + bh - 64, lw - 32, 15.0f);
        const float sbw = (lw - 50.0f) / 4.0f;
        draw_btn(g, lx + 16, by + bh - 36, sbw, 26, L"INICJATYWA", ACT_SENATE_INITIATIVE, 0, true, true);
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
            const bool snap_election = b.type == parl::BillType::SNAP_ELECTION;
            if (b.amendments_applied > 0 && !snap_election)
                sfor = std::min(parl.senate_total_seats - sagainst, sfor + 10);
            const int abstentions = std::max(0, parl.senate_total_seats - sfor - sagainst);
            const bool forecast_pass = snap_election
                ? (sfor + sagainst > 0 && sfor * 3 >= (sfor + sagainst) * 2)
                : (sfor > sagainst);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 20, 31, 48)), rx + 16, qy, rw - 32, 92.0f, 7.0f);
            Gdiplus::StringFormat sf_sbt;
            sf_sbt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
            sf_sbt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
            g.DrawString(utf8_w(b.title).c_str(), -1, &f_small, Gdiplus::RectF(rx + 26, qy + 6, rw - 52, 18.0f), &sf_sbt, &c_white);
            char fl[160];
            std::snprintf(fl, sizeof(fl), "Prognoza: %d ZA / %d PRZECIW / %d WSTRZ. | %s",
                          sfor, sagainst, abstentions,
                          snap_election ? (forecast_pass ? "2/3 OK" : "BRAK 2/3") :
                          (forecast_pass ? "WIEKSZOSC" : "ODRZUCENIE"));
            g.DrawString(utf8_w(fl).c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, qy + 26),
                         forecast_pass ? &c_green : &c_gold);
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

    // MAP-GS (plan v2 V6-v2): tura = kwartal — ZALOZENIE ROBOCZE (Gate 1).
    // Jedna funkcja formatujaca czasu dla wszystkich odliczan MAP-GS/FOCUS/PROG.
    static std::wstring format_turns_quarters(int turns) {
        if (turns < 0) return std::to_wstring(turns);
        return std::to_wstring(turns) + L" tur (~" + std::to_wstring(turns / 4) + L" lata)";
    }

    // MAP-2 KON (plan 2010 T2.1): styl wizualny mapy z data\d4gse\map_style.ini
    // (load raz na sesje; brak pliku = wartosci domyslne). Degradacja tez
    // w danych: coast_shadow=0 / double_border=0 wylacza warstwy bez zmian kodu.
    struct MapStyle {
        Gdiplus::Color water_top{255, 11, 20, 36};
        Gdiplus::Color water_bottom{255, 16, 29, 50};
        Gdiplus::Color border_dark{255, 15, 23, 42};
        float border_width = 2.0f;          // granica panstwa (px, pod spodem)
        float region_border_width = 1.2f;   // granica regionu (px)
        bool coast_shadow = true;           // fake-cien wybrzezy (2. obrys alpha)
        BYTE coast_alpha = 70;
        float coast_extra = 1.5f;           // dodatkowa szerokosc cienia
        bool double_border = true;          // ciemny obrys pod jasnym fill
        bool label_shadow = true;           // cien pod etykietami
    };
    MapStyle map_style_cache_;
    bool map_style_tried_ = false;

    const MapStyle& map_style(const parl::ParliamentEngine& parl) {
        if (!map_style_tried_) {
            map_style_tried_ = true;
            auto parse_rgb = [](const std::string& s, const Gdiplus::Color& def) {
                int r = 0, gg = 0, b = 0;
                if (std::sscanf(s.c_str(), " %d , %d , %d", &r, &gg, &b) == 3)
                    return Gdiplus::Color(255, std::clamp(r, 0, 255), std::clamp(gg, 0, 255), std::clamp(b, 0, 255));
                return def;
            };
            auto parse_f = [](const std::string& s, float def) {
                const float v = std::strtof(s.c_str(), nullptr);
                return v > 0.0f ? v : def;
            };
            auto [ms_game_dir, ms_mod_dir] = parl.read_paths_ini();
            const std::string& base = !ms_mod_dir.empty() ? ms_mod_dir : ms_game_dir;
            if (!base.empty()) {
                std::ifstream f(base + "\\data\\d4gse\\map_style.ini");
                std::string ln;
                while (std::getline(f, ln)) {
                    if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                    if (ln.empty() || ln[0] == '#' || ln[0] == '[') continue;
                    const size_t eq = ln.find('=');
                    if (eq == std::string::npos) continue;
                    const std::string k = ln.substr(0, eq);
                    const std::string v = ln.substr(eq + 1);
                    if (k == "water_top_rgb") map_style_cache_.water_top = parse_rgb(v, map_style_cache_.water_top);
                    else if (k == "water_bottom_rgb") map_style_cache_.water_bottom = parse_rgb(v, map_style_cache_.water_bottom);
                    else if (k == "border_dark_rgb") map_style_cache_.border_dark = parse_rgb(v, map_style_cache_.border_dark);
                    else if (k == "border_width") map_style_cache_.border_width = parse_f(v, map_style_cache_.border_width);
                    else if (k == "region_border_width") map_style_cache_.region_border_width = parse_f(v, map_style_cache_.region_border_width);
                    else if (k == "coast_shadow") map_style_cache_.coast_shadow = v.find('0') != 0;
                    else if (k == "coast_alpha") map_style_cache_.coast_alpha = static_cast<BYTE>(std::clamp((int)parse_f(v, map_style_cache_.coast_alpha), 0, 255));
                    else if (k == "coast_extra") map_style_cache_.coast_extra = parse_f(v, map_style_cache_.coast_extra);
                    else if (k == "double_border") map_style_cache_.double_border = v.find('0') != 0;
                    else if (k == "label_shadow") map_style_cache_.label_shadow = v.find('0') != 0;
                }
            }
        }
        return map_style_cache_;
    }

    // W3a (2026-12-07): wspolna petla renderu warstwy mapy - jedno zrodlo dla
    // karty MAPA i mapy pelnoekranowej (wymog opti T-H8: diff pikselowy).
    // Rysuje wode, poligony, etykiety i nakladki w prostokacie (x,y,w,h) i
    // ustawia map_canvas_* na ten prostokat (zoom/pan/hitboxy licza od niego).
    void render_map_canvas_layer(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                 float x, float y, float w, float h,
                                 const std::string& view_country, const std::string& active_cid,
                                 const std::vector<int>& reg_idxs,
                                 const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                                 const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                                 const Gdiplus::SolidBrush& c_red) {
        map_canvas_x = x;
        map_canvas_y = y;
        map_canvas_w = w;
        map_canvas_h = h;
        // MAP-2 KON: woda — jednolite tlo kontrastowe pod poligonami (styl z map_style.ini).
        const MapStyle& mstyle = map_style(parl);
        fill_grad_rect(g, mstyle.water_top, mstyle.water_bottom,
                       map_canvas_x, map_canvas_y, map_canvas_w, map_canvas_h, 8.0f);
        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 51, 65, 85), 1.2f),
                        map_canvas_x, map_canvas_y, map_canvas_w, map_canvas_h, 8.0f);
        add_hitbox(map_canvas_x, map_canvas_y, map_canvas_w, map_canvas_h, ACT_MAP_CANVAS_CLICK, 0);

        Gdiplus::Pen grid_pen(Gdiplus::Color(28, 148, 163, 184), 1.0f);
        for (int gi = 1; gi < 4; ++gi) {
            float gx = map_canvas_x + map_canvas_w * (gi * 0.25f);
            float gy = map_canvas_y + map_canvas_h * (gi * 0.25f);
            g.DrawLine(&grid_pen, gx, map_canvas_y + 4, gx, map_canvas_y + map_canvas_h - 4);
            g.DrawLine(&grid_pen, map_canvas_x + 4, gy, map_canvas_x + map_canvas_w - 4, gy);
        }
        const Gdiplus::GraphicsState map_graphics_state = g.Save();
        g.SetClip(Gdiplus::RectF(map_canvas_x, map_canvas_y, map_canvas_w, map_canvas_h));
        // MAP-2 KON (W2): poligony mapy dotad rysowane domyslna jakoscia —
        // AA przed petla (koszt pilnuje Gate M1; degradacja: SmoothingMode bez).
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        Gdiplus::StringFormat sf_lbl;
        sf_lbl.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf_lbl.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        // Etykiety musza zostac w granicach wlasnego kafelka; ellipsis zamiast
        // wylewania sie na sasiednie kraje/regiony.
        sf_lbl.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_lbl.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);

        const auto map_t0 = std::chrono::steady_clock::now();

        if (map_world_mode) {
            int sel_c = parl.world.map_countries.empty() ? -1 : std::clamp(selected_map_country, 0, static_cast<int>(parl.world.map_countries.size()) - 1);
            map_current_aspect = 2.0f;
            const auto view = map_view_rect();
            // MAP-DIP soczewka 8: wybrana organizacja (podswietlenie czlonkow).
            const d4gse::orgs::InternationalOrganization* sel_org = nullptr;
            if (map_color_mode == 8 && map_insp_org >= 0 &&
                map_insp_org < static_cast<int>(parl.orgs.organizations.size()))
                sel_org = &parl.orgs.organizations[static_cast<size_t>(map_insp_org)];
            // MAP-2 KON: warstwy granic (cien wybrzezy -> ciemny obrys ->
            // jasny fill -> podswietlenie zaznaczenia). Stale z map_style.ini.
            const Gdiplus::Pen coast_pen(
                Gdiplus::Color(mstyle.coast_alpha, mstyle.border_dark.GetR(),
                               mstyle.border_dark.GetG(), mstyle.border_dark.GetB()),
                mstyle.border_width + mstyle.coast_extra);
            const Gdiplus::Pen dark_pen(mstyle.border_dark, mstyle.border_width);
            const Gdiplus::SolidBrush label_shadow_brush(Gdiplus::Color(170, 2, 6, 12));
            for (int ci = 0; ci < static_cast<int>(parl.world.map_countries.size()); ++ci) {
                const auto& wc = parl.world.map_countries[static_cast<size_t>(ci)];
                if (wc.world_poly_parts.empty()) continue;
                Gdiplus::Color fill_c(210, wc.r, wc.g, wc.b);
                if (wc.id == active_cid) {
                    fill_c = Gdiplus::Color(235, 34, 197, 94);
                } else if (map_color_mode == 6) {
                    // RELACJE: skala czerwien<->zielen wg relacji -100..+100.
                    fill_c = diplo_band_color(wc.relations_with_player);
                } else if (map_color_mode == 7) {
                    // TRAKTATY: wypelnienie neutralne, plakietki traktatow przy etykiecie.
                    fill_c = Gdiplus::Color(210, 44, 62, 88);
                } else if (map_color_mode == 8) {
                    // ORGANIZACJE: czlonkowie wybraniej organizacji, reszta przygaszona.
                    const std::string nid = d4gse::world::WorldEngine::canonical_country_id(wc.id);
                    const bool member = sel_org &&
                        std::find(sel_org->members.begin(), sel_org->members.end(), nid) != sel_org->members.end();
                    fill_c = member ? Gdiplus::Color(225, 14, 116, 144) : Gdiplus::Color(120, 58, 66, 88);
                } else if (map_gs_lens == 0) {
                    // MAP-GS A4: warstwa WPLYW — skala czerwien<->zielen wg score
                    // liczonego raz na ture (step_influence_scores); kraje bez
                    // score (start sesji) = neutralne wypelnienie.
                    fill_c = wc.infl_score >= 0 ? influence_band_color(wc.infl_score)
                                                : Gdiplus::Color(210, 44, 62, 88);
                }
                Gdiplus::SolidBrush fbr(fill_c);
                Gdiplus::Pen bpen(Gdiplus::Color(255, 250, 204, 21), 2.0f); // podswietlenie zaznaczenia
                for (const auto& polygon : wc.world_poly_parts) {
                    if (polygon.size() < 3) continue;
                    std::vector<Gdiplus::PointF> pts;
                    pts.reserve(polygon.size());
                    for (const auto& p : polygon) {
                        pts.emplace_back(view.x + p.first * view.w, view.y + p.second * view.h);
                    }
                    // MAP-2 KON: granica dwuwarstwowa — cien i ciemny obrys 2px
                    // pod spodem (wystaja poza jasny fill), fill na wierzchu.
                    if (mstyle.coast_shadow)
                        g.DrawPolygon(&coast_pen, pts.data(), static_cast<INT>(pts.size()));
                    if (mstyle.double_border)
                        g.DrawPolygon(&dark_pen, pts.data(), static_cast<INT>(pts.size()));
                    g.FillPolygon(&fbr, pts.data(), static_cast<INT>(pts.size()));
                    if (ci == sel_c)
                        g.DrawPolygon(&bpen, pts.data(), static_cast<INT>(pts.size()));
                }
                const auto& label_poly = wc.world_poly;
                std::vector<Gdiplus::PointF> pts;
                pts.reserve(label_poly.size());
                for (const auto& p : label_poly) {
                    pts.emplace_back(view.x + p.first * view.w, view.y + p.second * view.h);
                }
                if (pts.empty()) continue;
                float bx0 = pts[0].X, bx1 = pts[0].X, by0 = pts[0].Y, by1 = pts[0].Y;
                for (const auto& pt : pts) {
                    bx0 = std::min(bx0, pt.X); bx1 = std::max(bx1, pt.X);
                    by0 = std::min(by0, pt.Y); by1 = std::max(by1, pt.Y);
                }
                float cy = (by0 + by1) * 0.5f;
                // MAP-2 KON: cien pod etykieta (czytelnosc na jasnym fill).
                if (mstyle.label_shadow)
                    g.DrawString(utf8_w(wc.iso3).c_str(), -1, f_tag_.get(),
                                 Gdiplus::RectF(bx0 + 2.0f, cy - 7.0f, std::max(6.0f, bx1 - bx0 - 2.0f), 16.0f),
                                 &sf_lbl, &label_shadow_brush);
                g.DrawString(utf8_w(wc.iso3).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(bx0 + 1.0f, cy - 8.0f, std::max(6.0f, bx1 - bx0 - 2.0f), 16.0f),
                             &sf_lbl, &c_white);
                // MAP-DIP soczewka TRAKTATY: plakietki 12x12 T/N/S/O przy etykiecie.
                if (map_color_mode == 7) {
                    float cbx = bx0 + 2.0f;
                    if (wc.trade_agreement) { draw_treaty_badge(g, cbx, cy + 9.0f, L"T", Gdiplus::Color(255, 56, 189, 248)); cbx += 14.0f; }
                    if (wc.non_aggression_pact) { draw_treaty_badge(g, cbx, cy + 9.0f, L"N", Gdiplus::Color(255, 148, 163, 184)); cbx += 14.0f; }
                    if (wc.alliance) { draw_treaty_badge(g, cbx, cy + 9.0f, L"S", Gdiplus::Color(255, 62, 214, 132)); cbx += 14.0f; }
                    if (wc.defensive_pact) { draw_treaty_badge(g, cbx, cy + 9.0f, L"O", Gdiplus::Color(255, 250, 204, 21)); }
                }
            }

            // MAP-GS A4: legenda warstwy WPLYW (pasek gradientu 0/50/100)
            // wewnatrz canvasu — 2. rzad soczewek zabral 30 px pionu.
            if (map_gs_lens == 0) {
                const float lg_x = map_canvas_x + 12.0f, lg_y = map_canvas_y + 10.0f;
                const float lg_w = 120.0f, lg_h = 8.0f;
                const int steps = 30;
                for (int i = 0; i < steps; ++i) {
                    Gdiplus::SolidBrush seg(influence_band_color(static_cast<int>(100.0f * i / (steps - 1))));
                    g.FillRectangle(&seg, lg_x + lg_w * i / steps, lg_y, lg_w / steps + 0.5f, lg_h);
                }
                g.DrawString(L"0", -1, f_tag_.get(), Gdiplus::PointF(lg_x - 2.0f, lg_y + 9.0f), &c_muted);
                g.DrawString(L"50", -1, f_tag_.get(), Gdiplus::PointF(lg_x + lg_w * 0.5f - 6.0f, lg_y + 9.0f), &c_muted);
                g.DrawString(L"100", -1, f_tag_.get(), Gdiplus::PointF(lg_x + lg_w - 12.0f, lg_y + 9.0f), &c_muted);
            }

            // MAP-DIP 6.4: strumienie misji (sankcje czerwone, pomoc zielone)
            // i pinezki diplo_log na centroidach krajow.
            {
                const std::string own_id = d4gse::world::WorldEngine::canonical_country_id(parl.world.active_country_id);
                const d4gse::world::WorldCountry* own_c = nullptr;
                for (const auto& wc : parl.world.map_countries)
                    if (d4gse::world::WorldEngine::canonical_country_id(wc.id) == own_id) { own_c = &wc; break; }
                auto wc_centroid = [&](const d4gse::world::WorldCountry& cc) {
                    return Gdiplus::PointF(view.x + cc.cx * view.w, view.y + cc.cy * view.h);
                };
                if (own_c) {
                    const Gdiplus::PointF own_pt = wc_centroid(*own_c);
                    Gdiplus::Pen san_pen(Gdiplus::Color(220, 248, 113, 113), 1.5f);
                    san_pen.SetDashStyle(Gdiplus::DashStyleDash);
                    Gdiplus::Pen aid_pen(Gdiplus::Color(220, 62, 214, 132), 1.5f);
                    aid_pen.SetDashStyle(Gdiplus::DashStyleDash);
                    for (const auto& wc : parl.world.map_countries) {
                        if (wc.id == own_c->id || wc.world_poly_parts.empty()) continue;
                        if (wc.sanctioned_by_player && wc.sanctions_turns_remaining > 0) {
                            const Gdiplus::PointF tgt = wc_centroid(wc);
                            g.DrawLine(&san_pen, own_pt, tgt);
                            wchar_t tag[24];
                            std::swprintf(tag, 24, L"SANKCJE %dt", wc.sanctions_turns_remaining);
                            Gdiplus::PointF mid((own_pt.X + tgt.X) * 0.5f, (own_pt.Y + tgt.Y) * 0.5f - 6.0f);
                            g.DrawString(tag, -1, f_tag_.get(), mid, &c_red);
                        }
                    }
                    for (const auto& ap : parl.world.aid_packages) {
                        if (ap.turns_remaining <= 0) continue;
                        for (const auto& wc : parl.world.map_countries) {
                            if (d4gse::world::WorldEngine::canonical_country_id(wc.id) != ap.recipient ||
                                wc.world_poly_parts.empty())
                                continue;
                            const Gdiplus::PointF tgt = wc_centroid(wc);
                            g.DrawLine(&aid_pen, own_pt, tgt);
                            wchar_t tag[24];
                            std::swprintf(tag, 24, L"POMOC %dt", ap.turns_remaining);
                            Gdiplus::PointF mid((own_pt.X + tgt.X) * 0.5f, (own_pt.Y + tgt.Y) * 0.5f - 6.0f);
                            g.DrawString(tag, -1, f_tag_.get(), mid, &c_green);
                            break;
                        }
                    }
                }
                // Pinezki: najnowszy wpis diplo_log per kraj (log jest newest-first).
                for (int ci = 0; ci < static_cast<int>(parl.world.map_countries.size()); ++ci) {
                    const auto& wc = parl.world.map_countries[static_cast<size_t>(ci)];
                    if (wc.world_poly_parts.empty()) continue;
                    const auto it = std::find_if(parl.world.diplo_log.begin(), parl.world.diplo_log.end(),
                        [&](const auto& e) { return e.country_pl == wc.name_pl; });
                    if (it == parl.world.diplo_log.end()) continue;
                    const Gdiplus::PointF pt = wc_centroid(wc);
                    const Gdiplus::Color pin_c = it->relation_delta >= 0
                        ? Gdiplus::Color(255, 245, 158, 11) : Gdiplus::Color(255, 240, 77, 110);
                    g.FillRectangle(&Gdiplus::SolidBrush(pin_c), pt.X - 4.0f, pt.Y - 4.0f, 8.0f, 8.0f);
                    g.DrawRectangle(&Gdiplus::Pen(Gdiplus::Color(255, 15, 23, 42), 1.0f), pt.X - 4.0f, pt.Y - 4.0f, 8.0f, 8.0f);
                    add_hitbox(pt.X - 5.0f, pt.Y - 5.0f, 12.0f, 12.0f, ACT_MAP_DIPLO_PIN, ci);
                }
            }

            // WOJ-1 KON UI (plan 2010 T2.2; silnik = vappi ACT 230-234): fronty
            // wojen — linia przerywana miedzy centroidami stron, ringi na
            // centroidach, tag WOJNA. Wojna gracza wyrazista, AI-vs-AI
            // przygaszona (degradacja: obserwacja). Kontrakt: world.wars.
            if (map_war_layer && !parl.world.wars.empty()) {
                const std::string own_war_id =
                    d4gse::world::WorldEngine::canonical_country_id(parl.world.active_country_id);
                auto war_centroid = [&](const std::string& raw_id, Gdiplus::PointF& out) -> const d4gse::world::WorldCountry* {
                    const std::string nid = d4gse::world::WorldEngine::canonical_country_id(raw_id);
                    for (const auto& cc : parl.world.map_countries) {
                        if (d4gse::world::WorldEngine::canonical_country_id(cc.id) != nid ||
                            cc.world_poly_parts.empty())
                            continue;
                        out = Gdiplus::PointF(view.x + cc.cx * view.w, view.y + cc.cy * view.h);
                        return &cc;
                    }
                    return nullptr;
                };
                int shown_wars = 0;
                int hidden_wars = 0;
                for (const auto& w : parl.world.wars) {
                    if (w.state != 0) continue;
                    Gdiplus::PointF pa, pb;
                    const auto* ca = war_centroid(w.a, pa);
                    const auto* cb = war_centroid(w.b, pb);
                    if (!ca || !cb) continue;
                    const bool mine = (w.a == own_war_id || w.b == own_war_id);
                    Gdiplus::Pen front_pen(Gdiplus::Color(mine ? 235 : 130, 239, 68, 68), mine ? 2.5f : 1.5f);
                    front_pen.SetDashStyle(Gdiplus::DashStyleDash);
                    g.DrawLine(&front_pen, pa, pb);
                    Gdiplus::Pen ring(Gdiplus::Color(mine ? 255 : 160, 239, 68, 68), mine ? 2.6f : 1.6f);
                    g.DrawEllipse(&ring, pa.X - 9.0f, pa.Y - 9.0f, 18.0f, 18.0f);
                    g.DrawEllipse(&ring, pb.X - 9.0f, pb.Y - 9.0f, 18.0f, 18.0f);
                    const Gdiplus::PointF mid((pa.X + pb.X) * 0.5f, (pa.Y + pb.Y) * 0.5f);
                    g.DrawString(L"WOJNA", -1, f_tag_.get(),
                                 Gdiplus::RectF(mid.X - 24.0f, mid.Y - 8.0f, 48.0f, 14.0f), &sf_lbl, &c_red);
                    if (shown_wars < 2) ++shown_wars; else ++hidden_wars;
                }
                // Baner statusu wojny na mapie (dla Design): max 2 linie + licznik.
                if (shown_wars > 0) {
                    float wby = map_canvas_y + 34.0f;
                    const float wbw = 380.0f;
                    const float wbx = map_canvas_x + (map_canvas_w - wbw) * 0.5f;
                    for (const auto& w : parl.world.wars) {
                        if (w.state != 0 || shown_wars <= 0) continue;
                        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(190, 69, 10, 10)), wbx, wby, wbw, 18.0f, 5.0f);
                        char wln[160];
                        std::snprintf(wln, sizeof(wln), "WOJNA: %s - %s | od T%d%s%s",
                                      w.a.c_str(), w.b.c_str(), w.start_turn,
                                      w.casus_id.empty() ? "" : " | casus: ", w.casus_id.c_str());
                        g.DrawString(utf8_w(wln).c_str(), -1, f_tag_.get(),
                                     Gdiplus::RectF(wbx + 8.0f, wby + 2.0f, wbw - 16.0f, 14.0f), &sf_lbl, &c_white);
                        wby += 21.0f;
                        --shown_wars;
                    }
                    if (hidden_wars > 0) {
                        wchar_t more[32];
                        std::swprintf(more, 32, L"+%d wojen", hidden_wars);
                        g.DrawString(more, -1, f_tag_.get(), Gdiplus::PointF(wbx, wby + 2.0f), &c_red);
                    }
                }
            }
        } else {
            int sel_r = reg_idxs.empty() ? -1 : selected_map_region;
            bool sel_found = false;
            for (int ridx : reg_idxs) if (ridx == sel_r) { sel_found = true; break; }
            if (!sel_found && !reg_idxs.empty()) sel_r = reg_idxs[0];
            const auto country_it = std::find_if(parl.world.countries.begin(), parl.world.countries.end(),
                [&](const auto& country) { return country.id == active_cid; });
            map_current_aspect = country_it == parl.world.countries.end() ? 1.35f : country_it->local_aspect;
            const auto view = map_view_rect();

            // MAP-2 KON: te same warstwy granic dla regionow (cieńsza granica
            // regionu wg map_style.ini; smuklejszy rim nie zjada etykiet).
            const Gdiplus::Pen region_coast_pen(
                Gdiplus::Color(mstyle.coast_alpha, mstyle.border_dark.GetR(),
                               mstyle.border_dark.GetG(), mstyle.border_dark.GetB()),
                mstyle.region_border_width + mstyle.coast_extra);
            const Gdiplus::Pen region_dark_pen(mstyle.border_dark, mstyle.region_border_width);
            const Gdiplus::SolidBrush region_label_shadow_brush(Gdiplus::Color(170, 2, 6, 12));

            for (int ridx : reg_idxs) {
                const auto& reg = parl.world.regions[static_cast<size_t>(ridx)];
                if (reg.poly_parts.empty()) continue;
                Gdiplus::Color fc(220, 30, 88, 148);
                if (!map_world_mode && map_gs_lens == 0) {
                    // MAP-GS fala B: WPLYW w widoku regionow — band score'u
                    // kontrolera (gotowe liczby z step_influence_scores).
                    const auto* ctrl = parl.world.find_country_state(reg.controller_country_id);
                    fc = (ctrl && ctrl->infl_score >= 0) ? influence_band_color(ctrl->infl_score)
                                                         : Gdiplus::Color(210, 44, 62, 88);
                } else if (!map_world_mode && map_gs_lens == 1) {
                    // MAP-GS fala B: KONTROLA TER. — wypelnienie wg kontrolera
                    // (design 1245 sekcja 1.3): gracz zielony, sojusznik cyjan,
                    // rywal/wrog czerwony, neutralny szary.
                    switch (parl.world.controller_bucket(reg.controller_country_id)) {
                        case 0: fc = Gdiplus::Color(225, 22, 163, 74); break;
                        case 1: fc = Gdiplus::Color(225, 34, 211, 238); break;
                        case 2: fc = Gdiplus::Color(225, 220, 38, 38); break;
                        default: fc = Gdiplus::Color(225, 100, 116, 139); break;
                    }
                } else if (map_color_mode == 0) {
                    fc = reg.is_occupied ? Gdiplus::Color(225, 185, 68, 34) : Gdiplus::Color(225, 22, 118, 96);
                } else if (map_color_mode == 1) {
                    int gcol = std::clamp(reg.current_output * 2, 40, 210);
                    fc = Gdiplus::Color(225, 24, static_cast<BYTE>(gcol), 96);
                } else if (map_color_mode == 2) {
                    int bcol = std::clamp(reg.avg_infra() * 2 + 20, 50, 230);
                    fc = Gdiplus::Color(225, 36, 120, static_cast<BYTE>(bcol));
                } else if (map_color_mode == 3) {
                    int rcol = std::clamp(45 + reg.unrest * 2, 45, 225);
                    fc = Gdiplus::Color(225, static_cast<BYTE>(rcol), 52, 64);
                } else if (map_color_mode == 4) {
                    const int zone = std::clamp(reg.senate_zone, 0, 4);
                    const int loyalty = std::clamp(parl.regime.region_loyalty[static_cast<size_t>(zone)], 0, 100);
                    const int gcol = std::clamp(50 + loyalty * 15 / 10, 50, 200);
                    fc = Gdiplus::Color(225, 58, static_cast<BYTE>(gcol), 72);
                } else if (map_color_mode == 5) {
                    int gcol = std::clamp(static_cast<int>(std::lround(reg.population_m * 20.0f)), 40, 220);
                    fc = Gdiplus::Color(225, 42, static_cast<BYTE>(gcol), 160);
                } else {
                    // MAP-DIP: soczewki 6-8 (dyplo) dotycza tylko mapy swiata;
                    // w widoku regionow pozostaje neutralne wypelnienie.
                    fc = Gdiplus::Color(220, 30, 88, 148);
                }
                Gdiplus::SolidBrush fbr(fc);
                Gdiplus::Pen bpen(Gdiplus::Color(255, 250, 204, 21), 2.0f); // podswietlenie zaznaczenia
                // MAP-GS fala B: okupacja = kreskowanie 45 stopni na kolorze
                // kontrolera, w TEJ SAMEJ petli poligonow (bez drugiego przebiegu).
                const bool hatch_occupation = !map_world_mode && map_gs_lens == 1 && reg.is_occupied;
                Gdiplus::HatchBrush occupation_brush(Gdiplus::HatchStyleBackwardDiagonal,
                                                     Gdiplus::Color(190, 15, 23, 42),
                                                     Gdiplus::Color(0, 0, 0, 0));
                std::vector<Gdiplus::PointF> pts;
                for (const auto& polygon : reg.poly_parts) {
                    if (polygon.size() < 3) continue;
                    pts.clear();
                    pts.reserve(polygon.size());
                    for (const auto& p : polygon) {
                        pts.emplace_back(view.x + p.first * view.w, view.y + p.second * view.h);
                    }
                    // MAP-2 KON: cien + ciemny rim pod spodem, fill na wierzchu.
                    if (mstyle.coast_shadow)
                        g.DrawPolygon(&region_coast_pen, pts.data(), static_cast<INT>(pts.size()));
                    if (mstyle.double_border)
                        g.DrawPolygon(&region_dark_pen, pts.data(), static_cast<INT>(pts.size()));
                    g.FillPolygon(&fbr, pts.data(), static_cast<INT>(pts.size()));
                    if (hatch_occupation)
                        g.FillPolygon(&occupation_brush, pts.data(), static_cast<INT>(pts.size()));
                    if (ridx == sel_r)
                        g.DrawPolygon(&bpen, pts.data(), static_cast<INT>(pts.size()));
                }
                pts.clear();
                pts.reserve(reg.poly.size());
                for (const auto& p : reg.poly) {
                    pts.emplace_back(view.x + p.first * view.w, view.y + p.second * view.h);
                }
                if (pts.empty()) continue;
                float bx0 = pts[0].X, bx1 = pts[0].X, by0 = pts[0].Y, by1 = pts[0].Y;
                for (const auto& pt : pts) {
                    bx0 = std::min(bx0, pt.X); bx1 = std::max(bx1, pt.X);
                    by0 = std::min(by0, pt.Y); by1 = std::max(by1, pt.Y);
                }
                const float bw = std::max(8.0f, bx1 - bx0 - 4.0f);
                const float bh = std::max(8.0f, by1 - by0);
                const float cy = (by0 + by1) * 0.5f;
                const bool has_room = (bw >= 78.0f && bh >= 42.0f);
                // MAP-2 KON: cien pod etykieta regionu.
                if (mstyle.label_shadow)
                    g.DrawString(utf8_w(reg.name_pl).c_str(), -1, f_tag_.get(),
                                 Gdiplus::RectF(bx0 + 3.0f, cy - (has_room ? 11.0f : 6.0f), bw, 15.0f),
                                 &sf_lbl, &region_label_shadow_brush);
                g.DrawString(utf8_w(reg.name_pl).c_str(), -1, f_tag_.get(),
                             Gdiplus::RectF(bx0 + 2.0f, cy - (has_room ? 12.0f : 7.0f), bw, 15.0f),
                             &sf_lbl, &c_white);
                if (has_room) {
                    std::string sub_n = std::to_string(reg.current_output) + "% | " + std::to_string(reg.avg_infra()) + "i";
                    g.DrawString(utf8_w(sub_n).c_str(), -1, f_tag_.get(),
                                 Gdiplus::RectF(bx0 + 2.0f, cy + 2.0f, bw, 13.0f), &sf_lbl, &c_gold);
                }
                // MAP-GS fala B: kryzys regionalny — czerwony ring 14px na
                // centroidzie + licznik "N kw." (tura=kwartal).
                if (!reg.crisis_type.empty() && reg.crisis_turns_left > 0) {
                    const Gdiplus::PointF rc(view.x + reg.cx * view.w, view.y + reg.cy * view.h);
                    Gdiplus::Pen crisis_ring(Gdiplus::Color(255, 239, 68, 68), 2.4f);
                    g.DrawEllipse(&crisis_ring, rc.X - 7.0f, rc.Y - 7.0f, 14.0f, 14.0f);
                    wchar_t cdown[24];
                    std::swprintf(cdown, 24, L"%d kw.", reg.crisis_turns_left);
                    g.DrawString(cdown, -1, f_tag_.get(), Gdiplus::PointF(rc.X + 9.0f, rc.Y - 7.0f), &c_red);
                }
            }
        }
        g.Restore(map_graphics_state);
        // MAP-2 KON: wynik pomiaru Gate M1 (mikrosekundy, cala sekcja poligonow).
        map_render_us_last = std::chrono::duration<double, std::micro>(
            std::chrono::steady_clock::now() - map_t0).count();
        // MAP-GS fala B: legenda soczewki KONTROLA TER. (widok REGIONY).
        if (!map_world_mode && map_gs_lens == 1) {
            const wchar_t* bkt_lbl[4] = {L"GRACZ", L"SOJUSZNIK", L"WROGI", L"NEUTRALNY"};
            const Gdiplus::Color bkt_col[4] = {
                Gdiplus::Color(255, 22, 163, 74), Gdiplus::Color(255, 34, 211, 238),
                Gdiplus::Color(255, 220, 38, 38), Gdiplus::Color(255, 100, 116, 139)};
            float blx = map_canvas_x + 12.0f;
            const float bly = map_canvas_y + 32.0f;
            for (int bi = 0; bi < 4; ++bi) {
                g.FillRectangle(&Gdiplus::SolidBrush(bkt_col[bi]), blx, bly, 10.0f, 10.0f);
                g.DrawString(bkt_lbl[bi], -1, f_tag_.get(), Gdiplus::PointF(blx + 13.0f, bly - 1.0f), &c_muted);
                blx += 92.0f;
            }
            g.DrawString(L"KRESKOWANIE: OKUPACJA", -1, f_tag_.get(),
                         Gdiplus::PointF(blx, bly - 1.0f), &c_muted);
        }
    }


    // W3a: inspektor mapy (panstwo/region) wydzielony z render_tab_map, zeby
    // pelny ekran uzywal TYCH SAMYCH blokow (zero nowych komponentow).
    void render_map_inspector(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                              float rx, float rw, float by, float bh,
                              const std::string& active_cid, const std::vector<int>& reg_idxs,
                              const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                              const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                              const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                              const Gdiplus::SolidBrush& c_red) {
        const bool is_own_country = (active_cid == d4gse::world::WorldEngine::canonical_country_id(parl.country));
        // Prawy panel: Inspektor regionu lub panstwa swiata
        if (map_world_mode) {
            g.DrawString(L"INSPEKTOR PA\u0143STWA", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
            if (!parl.world.map_countries.empty()) {
                int sel_c = std::clamp(selected_map_country, 0, static_cast<int>(parl.world.map_countries.size()) - 1);
                const auto& wc = parl.world.map_countries[static_cast<size_t>(sel_c)];
                // MAP-DIP + MAP-GS A4: wiersz trybow inspektora (wzor: diplo_view).
                const wchar_t* insp_lbl[4] = {L"RELACJE", L"TRAKTATY", L"ORGANIZACJE", L"WP\u0141YW"};
                const float iseg_w = (rw - 44.0f) / 4.0f;
                for (int v = 0; v < 4; ++v)
                    draw_btn(g, rx + 16.0f + v * (iseg_w + 6.0f), by + 46.0f, iseg_w, 28.0f, insp_lbl[v],
                             ACT_MAP_INSP_MODE, v, v == 0, true, map_insp_mode == v);
                const bool is_own = d4gse::world::WorldEngine::canonical_country_id(wc.id) ==
                    d4gse::world::WorldEngine::canonical_country_id(parl.country);
                const float bar_x = rx + 18.0f;
                const float bar_w = rw - 36.0f;

                if (map_insp_mode == 0) {
                    // RELACJE — bez listy panstw; wybor wylacznie kliknieciem na mapie.
                    g.DrawString(utf8_w(wc.name_pl + "  [" + wc.iso3 + "]").c_str(), -1, &f_h2,
                                 Gdiplus::PointF(rx + 18, by + 86), &c_white);
                    g.DrawString(utf8_w("Kontynent: " + wc.continent + "  |  " +
                                 (wc.campaign_available ? "Ustroj: " + wc.base_regime : "Poza kampania")).c_str(),
                                 -1, &f_small, Gdiplus::PointF(rx + 18, by + 118), &c_muted);
                    char cinfo[128];
                    std::snprintf(cinfo, sizeof(cinfo), "Populacja: %.1f mln  |  PKB: %.0f mld $",
                                  wc.base_pop_m, wc.base_gdp_b);
                    g.DrawString(utf8_w(cinfo).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 136), &c_muted);
                    // WOJ-1 KON UI: status wojny z tym krajem (kontrakt WarState
                    // w world.hpp; silnik = vappi, ACT 230-234).
                    if (const auto* war_st = parl.world.find_war(parl.country, wc.id)) {
                        char wstat[128];
                        std::snprintf(wstat, sizeof(wstat), "STAN WOJNY od T%d%s%s",
                                      war_st->start_turn,
                                      war_st->casus_id.empty() ? "" : " | casus: ",
                                      war_st->casus_id.c_str());
                        g.DrawString(utf8_w(wstat).c_str(), -1, f_tag_.get(),
                                     Gdiplus::PointF(rx + 18, by + 140.0f), &c_red);
                    }
                    char rel_lbl[32];
                    std::snprintf(rel_lbl, sizeof(rel_lbl), "RELACJE %+d", wc.relations_with_player);
                    g.DrawString(utf8_w(rel_lbl).c_str(), -1, f_tag_.get(), Gdiplus::PointF(bar_x, by + 154.0f),
                                 nullptr, wc.relations_with_player >= 0 ? &c_green : &c_red);
                    Gdiplus::SolidBrush relation_track(Gdiplus::Color(255, 24, 35, 54));
                    Gdiplus::SolidBrush relation_fill(wc.relations_with_player < 0
                        ? Gdiplus::Color(255, 248, 113, 113) : Gdiplus::Color(255, 52, 211, 153));
                    g.FillRectangle(&relation_track, bar_x, by + 168.0f, bar_w, 7.0f);
                    const float relation_progress = bar_w * std::abs(wc.relations_with_player) / 200.0f;
                    const float relation_zero = bar_x + bar_w * 0.5f;
                    g.FillRectangle(&relation_fill,
                        wc.relations_with_player < 0 ? relation_zero - relation_progress : relation_zero,
                        by + 168.0f, relation_progress, 7.0f);
                    g.DrawLine(&Gdiplus::Pen(Gdiplus::Color(255, 148, 163, 184), 1.0f),
                               relation_zero, by + 166.0f, relation_zero, by + 177.0f);
                    g.DrawString(utf8_w("WP\u0141YWY: " + std::to_string(wc.influence_with_player) + "%").c_str(),
                                 -1, f_tag_.get(), Gdiplus::PointF(bar_x, by + 180.0f), nullptr, &c_muted);
                    fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 24, 35, 54)), bar_x, by + 194.0f, bar_w, 7.0f, 3.0f);
                    fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 96, 165, 250)),
                        bar_x, by + 194.0f, bar_w * std::clamp(wc.influence_with_player / 100.0f, 0.0f, 1.0f), 7.0f, 3.0f);
                    // MAP-DIP F-B: trend relacji per kraj (probki sesji, ring 40).
                    g.DrawString(L"TREND RELACJI (SESJA)", -1, f_tag_.get(), Gdiplus::PointF(bar_x, by + 208.0f), nullptr, &c_muted);
                    {
                        const float tc_x = bar_x, tc_y = by + 222.0f, tc_w = bar_w, tc_h = 58.0f;
                        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 19, 26, 41)), tc_x, tc_y, tc_w, tc_h, 6.0f);
                        draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 42, 60, 88), 1.0f), tc_x, tc_y, tc_w, tc_h, 6.0f);
                        const float mid_y = tc_y + tc_h * 0.5f;
                        g.DrawLine(&Gdiplus::Pen(Gdiplus::Color(255, 133, 153, 181), 1.0f), tc_x + 6, mid_y, tc_x + tc_w - 6, mid_y);
                        const auto& trend = wc.relation_trend;
                        if (trend.size() >= 2) {
                            std::vector<Gdiplus::PointF> pts;
                            for (size_t i = 0; i < trend.size(); ++i) {
                                const float px = tc_x + 6 + (tc_w - 12) * (static_cast<float>(i) /
                                    static_cast<float>(std::max<size_t>(1, trend.size() - 1)));
                                const float py = mid_y - (tc_h * 0.5f - 5.0f) * (std::clamp(trend[i], -100, 100) / 100.0f);
                                pts.push_back(Gdiplus::PointF(px, py));
                            }
                            Gdiplus::Pen series_pen(Gdiplus::Color(255, 56, 189, 248), 1.6f);
                            g.DrawLines(&series_pen, pts.data(), static_cast<int>(pts.size()));
                        } else {
                            g.DrawString(L"Pr\u00f3bki zbieraj\u0105 si\u0119 z up\u0142ywem tur.", -1, f_tag_.get(),
                                         Gdiplus::PointF(tc_x + 10, tc_y + 8), &c_muted);
                        }
                    }
                    // Ostatnie zdarzenia diplo_log dla tego kraju (max 4).
                    {
                        int shown = 0;
                        float ly = by + 288.0f;
                        for (const auto& e : parl.world.diplo_log) {
                            if (e.country_pl != wc.name_pl) continue;
                            char ln[160];
                            std::snprintf(ln, sizeof(ln), "T%d: %s", e.turn, e.action_pl.c_str());
                            g.DrawString(utf8_w(ln).c_str(), -1, f_tag_.get(), Gdiplus::PointF(bar_x, ly), nullptr, &c_white);
                            char d_buf[16];
                            std::snprintf(d_buf, sizeof(d_buf), "%+d", e.relation_delta);
                            g.DrawString(utf8_w(d_buf).c_str(), -1, f_tag_.get(),
                                         Gdiplus::RectF(rx + rw - 66.0f, ly, 48.0f, 14.0f), sf_right_.get(),
                                         e.relation_delta >= 0 ? &c_green : &c_red);
                            ly += 16.0f;
                            if (++shown >= 4) break;
                        }
                        if (shown == 0)
                            g.DrawString(L"Brak zdarzen dla tego kraju.", -1, f_tag_.get(),
                                         Gdiplus::PointF(bar_x, ly), &c_muted);
                    }
                    // WAI-KON (plan v2 A2, design 1245 sekcja 4.1): zdarzenia
                    // wewnetrzne ida do diplo_log (lista wyzej, etykiety typow z
                    // domestic_events.json); tu metryki kraju pelnego — read-only,
                    // zero hitboxow (blok C3 w fali B doklada ROZWAŻ POMOC).
                    {
                        float wy = by + 362.0f; // pod rezerwacja listy zdarzen (4 x 16 od by+288)
                        g.DrawString(L"WYDARZENIA WEWNETRZNE", -1, f_tag_.get(),
                                     Gdiplus::PointF(bar_x, wy), nullptr, &c_gold);
                        wy += 16.0f;
                        const std::string wai_cid =
                            d4gse::world::WorldEngine::canonical_country_id(wc.id);
                        if (parl.wai.is_full_country(wai_cid)) {
                            if (const auto* ws = parl.wai.state_of(wai_cid)) {
                                char mbuf[128];
                                std::snprintf(mbuf, sizeof(mbuf),
                                              "Stabilno\u015b\u0107 %d \u2022 Popularno\u015b\u0107 %d \u2022 Kurs reform %d",
                                              ws->stability, ws->popularity, ws->reform_course);
                                g.DrawString(utf8_w(mbuf).c_str(), -1, f_tag_.get(),
                                             Gdiplus::PointF(bar_x, wy), nullptr, &c_white);
                            }
                        } else {
                            g.DrawString(L"Kraj uproszczony — bez metryk wewn\u0119trznych.", -1, f_tag_.get(),
                                         Gdiplus::PointF(bar_x, wy), nullptr, &c_muted);
                        }
                    }
                } else if (map_insp_mode == 1) {
                    // TRAKTATY — statusy umow z terminami + status rokowan.
                    struct TreatyRow { const wchar_t* letter; Gdiplus::Color col; std::wstring label; bool active; int turns; };
                    const TreatyRow rows[4] = {
                        {L"T", Gdiplus::Color(255, 56, 189, 248), L"UMOWA HANDLOWA", wc.trade_agreement, wc.trade_turns_remaining},
                        {L"N", Gdiplus::Color(255, 148, 163, 184), L"PAKT O NIEAGRESJI", wc.non_aggression_pact, wc.non_aggression_turns_remaining},
                        {L"S", Gdiplus::Color(255, 62, 214, 132), L"SOJUSZ", wc.alliance, wc.alliance_turns_remaining},
                        {L"O", Gdiplus::Color(255, 250, 204, 21), L"PAKT OBRONNY", wc.defensive_pact, wc.defensive_pact_turns_remaining},
                    };
                    float ty = by + 90.0f;
                    for (const auto& tr : rows) {
                        draw_treaty_badge(g, rx + 18, ty + 1, tr.letter, tr.col);
                        std::wstring line = tr.label + L" \u2014 " + (tr.active
                            ? (L"AKTYWNY" + std::wstring(tr.turns > 0 ? L" (" + std::to_wstring(tr.turns) + L" t.)" : L""))
                            : L"BRAK");
                        g.DrawString(line.c_str(), -1, &f_small, Gdiplus::PointF(rx + 38, ty),
                                     tr.active ? &c_green : &c_muted);
                        ty += 24.0f;
                    }
                    if (wc.sanctioned_by_player) {
                        draw_treaty_badge(g, rx + 18, ty + 1, L"K", Gdiplus::Color(255, 240, 77, 110));
                        std::wstring line = L"SANKCJE GRACZA \u2014 AKTYWNE (" + std::to_wstring(wc.sanctions_turns_remaining) + L" t.)";
                        g.DrawString(line.c_str(), -1, &f_small, Gdiplus::PointF(rx + 38, ty), &c_red);
                        ty += 24.0f;
                    }
                    const std::string negotiation_status = wc.negotiation_stage == 1
                        ? "KONTROFERTA: " + std::to_string(wc.negotiation_aid_cost) + " PC, " +
                          std::to_string(wc.negotiation_duration) + " tur"
                        : "AI: " + d4gse::world::WorldEngine::diplomacy_ai_stance(wc) +
                          " | progi: handel +25, pakt +45, sojusz +70";
                    g.DrawString(utf8_w(negotiation_status).c_str(), -1, &f_small,
                                 Gdiplus::RectF(rx + 18, ty + 14.0f, rw - 36, 34.0f), nullptr, &c_muted);
                    if (wc.negotiation_stage == 2)
                        g.DrawString(L"OFERTA W OCENIE AI \u2014 odpowied\u017a w nast\u0119pnej turze.", -1, &f_small,
                                     Gdiplus::PointF(rx + 18, ty + 50.0f), &c_gold);
                } else if (map_insp_mode == 2) {
                    // ORGANIZACJE — wybor organizacji + karta (dane z OrgEngine, read-only).
                    const auto& org_list = parl.orgs.organizations;
                    const int ocount = static_cast<int>(org_list.size());
                    if (ocount == 0) {
                        g.DrawString(L"Organizacje pojawi\u0105 si\u0119 po pierwszej turze.", -1, &f_small,
                                     Gdiplus::PointF(rx + 18, by + 90), &c_muted);
                    } else {
                        map_insp_org = std::clamp(map_insp_org, 0, ocount - 1);
                        const float ochip_w = (rw - 56.0f) / 3.0f;
                        for (int i = 0; i < ocount; ++i) {
                            const int col = i % 3, row = i / 3;
                            draw_btn(g, rx + 18.0f + col * (ochip_w + 8.0f), by + 86.0f + row * 32.0f, ochip_w, 26.0f,
                                     utf8_w(org_list[static_cast<size_t>(i)].abbreviation), ACT_MAP_ORG_SELECT, i,
                                     i == map_insp_org, true, map_insp_org == i);
                        }
                        const int chip_rows = (ocount + 2) / 3;
                        const float card_y = by + 86.0f + chip_rows * 32.0f + 10.0f;
                        const auto& org = org_list[static_cast<size_t>(map_insp_org)];
                        g.DrawString(utf8_w(org.name_pl).c_str(), -1, &f_small,
                                     Gdiplus::RectF(rx + 18, card_y, rw - 36, 18.0f), nullptr, &c_white);
                        const Gdiplus::SolidBrush* status_br = !org.player_member ? &c_red :
                            (org.player_suspended ? &c_gold : &c_green);
                        g.DrawString(utf8_w(std::string("STATUS: ") + d4gse::orgs::membership_status_pl(org) +
                                     " | " + std::to_string(org.member_count()) + " czl.").c_str(),
                                     -1, &f_small, Gdiplus::PointF(rx + 18, card_y + 20.0f), status_br);
                        char org_buf[128];
                        std::snprintf(org_buf, sizeof(org_buf), "Skladka: %.2f%% PKB/tura | zaleglosci: %d | prestiz: %d",
                                      org.annual_contribution_pct, org.player_arrears, org.prestige);
                        g.DrawString(utf8_w(org_buf).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, card_y + 38.0f), &c_muted);
                        if (!org.active_resolution.id.empty()) {
                            g.DrawString(L"AKTYWNA REZOLUCJA:", -1, &f_small, Gdiplus::PointF(rx + 18, card_y + 58.0f), &c_gold);
                            g.DrawString(utf8_w(shortened_utf8(org.active_resolution.title_pl, 46)).c_str(), -1, &f_small,
                                         Gdiplus::PointF(rx + 18, card_y + 74.0f), &c_white);
                            g.DrawString(org.active_resolution.resolved
                                         ? (org.active_resolution.passed ? L"WYNIK: PRZYJETA" : L"WYNIK: ODRZUCONA")
                                         : L"GLOSOWANIE W TOKU",
                                         -1, &f_small, Gdiplus::PointF(rx + 18, card_y + 90.0f),
                                         org.active_resolution.resolved
                                             ? (org.active_resolution.passed ? &c_green : &c_red) : &c_gold);
                        } else {
                            g.DrawString(L"BRAK AKTYWNEJ REZOLUCJI", -1, &f_small, Gdiplus::PointF(rx + 18, card_y + 58.0f), &c_muted);
                        }
                    }
                } else if (map_insp_mode == 3) {
                    // MAP-GS A4: WPŁYW GRACZA — score z kroku tury + rozbicie
                    // (design MAP-GS cz. 1 pkt 1.2). Wagi/nazwa strefy z danych;
                    // rywale WAI pojawia sie w fali B (A2) — bez nich strefa
                    // z progow defence.ini, bez nazwy rywala.
                    g.DrawString(L"WP\u0141YW GRACZA", -1, &f_h2, Gdiplus::PointF(rx + 18, by + 86), &c_gold);
                    if (is_own) {
                        g.DrawString(L"W\u0142asny kraj \u2014 pe\u0142na kontrola.", -1, &f_small,
                                     Gdiplus::PointF(rx + 18, by + 120), &c_muted);
                    } else if (wc.infl_score < 0) {
                        g.DrawString(L"Score policzy si\u0119 przy nast\u0119pnym kroku tury.", -1, &f_small,
                                     Gdiplus::PointF(rx + 18, by + 120), &c_muted);
                    } else {
                        const auto& def = d4gse::defence::DefenceEngine::instance();
                        const int zone = def.influence_zone(wc.infl_score);
                        const wchar_t* zone_lbl[3] = {L"DOMINACJA", L"KULA WP\u0141YWU", L"MARGINES"};
                        const Gdiplus::SolidBrush* zone_br[3] = {&c_green, &c_gold, &c_red};
                        g.DrawString((L"STREFA: " + std::wstring(zone_lbl[zone])).c_str(), -1, &f_small,
                                     Gdiplus::PointF(rx + rw - 150, by + 92), zone_br[zone]);
                        char sbuf[32];
                        std::snprintf(sbuf, sizeof(sbuf), "SCORE %d/100", wc.infl_score);
                        g.DrawString(utf8_w(sbuf).c_str(), -1, f_tag_.get(),
                                     Gdiplus::PointF(rx + 18, by + 124), nullptr, &c_white);
                        fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 24, 35, 54)),
                                        rx + 18, by + 140, rw - 36, 10.0f, 4.0f);
                        fill_round_rect(g, Gdiplus::SolidBrush(influence_band_color(wc.infl_score)),
                                        rx + 18, by + 140, (rw - 36) * wc.infl_score / 100.0f, 10.0f, 4.0f);
                        // Rozbicie score (2 kolumny) — wartosci skladnikow z kroku tury.
                        char b1[64], b2[64];
                        std::snprintf(b1, sizeof(b1), "Relacje: %d", wc.infl_rel);
                        std::snprintf(b2, sizeof(b2), "Traktaty: %d", wc.infl_treaties);
                        g.DrawString(utf8_w(b1).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 162), &c_white);
                        g.DrawString(utf8_w(b2).c_str(), -1, &f_small, Gdiplus::PointF(rx + 24 + (rw - 44) * 0.5f, by + 162), &c_white);
                        std::snprintf(b1, sizeof(b1), "Pomoc: %d", wc.infl_aid);
                        std::snprintf(b2, sizeof(b2), "Organizacje: %d", wc.infl_orgs);
                        g.DrawString(utf8_w(b1).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 182), &c_white);
                        g.DrawString(utf8_w(b2).c_str(), -1, &f_small, Gdiplus::PointF(rx + 24 + (rw - 44) * 0.5f, by + 182), &c_white);
                        g.DrawString(L"Strefy z nazwami rywali \u2014 fala B (WAI).", -1, &f_small,
                                     Gdiplus::PointF(rx + 18, by + 208), &c_muted);
                    }
                }

                // Stopka akcji (wspolna dla wszystkich trybow inspektora) —
                // wszystkie akcje conduct_diplomacy pozostaja dostepne (wymog planu).
                const float action_x = rx + 18.0f;
                const float action_w = rw - 36.0f;
                const float half_w = (rw - 44.0f) * 0.5f;
                const float grid_y = by + 356.0f;
                const bool can_improve = !is_own &&
                    (wc.relations_with_player < 100 || wc.influence_with_player < 100);
                draw_btn(g, action_x, grid_y, half_w, 30.0f, L"ROZWI\u0143 RELACJE (-2 PC)",
                         ACT_DIPLOMACY_ACTION, 0, true, can_improve && pc_in_game >= 2.0f, false, sel_c);
                draw_btn(g, rx + 26.0f + half_w, grid_y, half_w, 30.0f,
                         wc.trade_agreement ? L"HANDEL: AKTYWNY" : L"UMOWA HANDLOWA (-4 PC)",
                         ACT_DIPLOMACY_ACTION, 1, false, !is_own && !wc.trade_agreement && wc.relations_with_player >= 25 && pc_in_game >= 4.0f,
                         wc.trade_agreement, sel_c);
                draw_btn(g, action_x, grid_y + 34.0f, half_w, 30.0f,
                         wc.non_aggression_pact ? L"NIEAGRESJA: AKTYWNA" : L"PAKT NIEAGRESJI (-5 PC)",
                         ACT_DIPLOMACY_ACTION, 2, false,
                         !is_own && !wc.non_aggression_pact && wc.trade_agreement && wc.relations_with_player >= 45 && pc_in_game >= 5.0f,
                         wc.non_aggression_pact, sel_c);
                draw_btn(g, rx + 26.0f + half_w, grid_y + 34.0f, half_w, 30.0f,
                         wc.alliance ? L"SOJUSZ: AKTYWNY" : L"ZAWRZYJ SOJUSZ (-8 PC)",
                         ACT_DIPLOMACY_ACTION, 3, true,
                         !is_own && !wc.alliance && wc.trade_agreement && wc.non_aggression_pact &&
                             wc.relations_with_player >= 70 && wc.influence_with_player >= 40 && pc_in_game >= 8.0f,
                         wc.alliance, sel_c);
                draw_btn(g, action_x, grid_y + 68.0f, action_w, 30.0f,
                         wc.sanctioned_by_player ? L"SANKCJE HANDLOWE: AKTYWNE" : L"NA\u0141\u00d3\u017b SANKCJE (-4 PC / 5 TUR)",
                         ACT_DIPLOMACY_ACTION, 4, true,
                         !is_own && !wc.sanctioned_by_player && !wc.alliance &&
                             wc.influence_with_player >= 35 && pc_in_game >= 4.0f,
                         wc.sanctioned_by_player, sel_c);
                // WOJ-1 KON: stan wojny + ustawowa wypowiedzenie / bialy pokoj.
                {
                    const auto& war_e = parl.wars;
                    const bool at_war = war_e.any_war_involving(wc.id);
                    std::string w_region;
                    const std::string w_casus = at_war ? std::string()
                        : war_e.casus_belli_check(wc.id, parl.world, w_region);
                    // Powod BLOKADY w etykiecie (wzorzec hotfixu FOCUS): gracz
                    // widzi, czego brakuje, zamiast martwego przycisku.
                    std::wstring wlbl;
                    if (at_war) wlbl = L"WOJNA: AKTYWNA \u2014 BIA\u0141Y POK\u00d3J (-3 PC)";
                    else if (w_casus.empty())
                        wlbl = (parl.world.get_relation(
                                    parl.world.canonical_country_id(parl.world.active_country_id),
                                    parl.world.canonical_country_id(wc.id))
                                > war_e.casus_relations_threshold)
                            ? L"WOJNA: BRAK CASUS BELLI (wymagane relacje <= -50)"
                            : L"WOJNA: BRAK CASUS BELLI (wymagany kryzys na granicy)";
                    else wlbl = L"WYPOWIEDZ WOJN\u0118 (ustawa, -5 PC)";
                    if (at_war) {
                        // W1 kappi: wiersz WOJNA dzieli sie na BIALY POKOJ + DZIENNIK WOJNY.
                        draw_btn(g, action_x, grid_y + 102.0f, half_w, 30.0f, wlbl,
                                 ACT_WAR_PEACE, 0, true, !is_own && pc_in_game >= 3.0f, false, sel_c);
                        draw_btn(g, rx + 26.0f + half_w, grid_y + 102.0f, half_w, 30.0f,
                                 L"DZIENNIK WOJNY", ACT_WAR_DIARY_OPEN, -2, false, true, false, sel_c);
                    } else {
                        draw_btn(g, action_x, grid_y + 102.0f, action_w, 30.0f, wlbl,
                                 ACT_WAR_DECLARE, 0, true,
                                 !is_own && !w_casus.empty() &&
                                     pc_in_game >= static_cast<float>(war_e.player_declare_pc_cost),
                                 false, sel_c);
                    }
                }
                if (wc.negotiation_stage == 1) {
                    draw_btn(g, rx + 18, by + 500, half_w, 34.0f,
                             L"PRZYJMIJ KONTROFERT\u0118", ACT_DIPLOMACY_ACTION, 6, true,
                             pc_in_game >= static_cast<float>(wc.negotiation_aid_cost), false, sel_c);
                    draw_btn(g, rx + 26 + half_w, by + 500, half_w, 34.0f,
                             L"ODRZU\u0106 KONTROFERT\u0118", ACT_DIPLOMACY_ACTION, 7, false, true, false, sel_c);
                } else if (wc.campaign_available) {
                    draw_btn(g, rx + 18, by + 500, half_w, 36.0f, L"POKA\u017b REGIONY",
                             ACT_MAP_VIEW_MODE, 2, true, true, false, sel_c);
                    draw_btn(g, rx + 26 + half_w, by + 500, half_w, 36.0f, L"ROKOWANIA (-2 PC)",
                             ACT_DIPLOMACY_ACTION, 5, false, pc_in_game >= 2.0f, false, sel_c);
                } else {
                    draw_btn(g, rx + 18, by + 500, rw - 36, 36.0f, L"ROKOWANIA (-2 PC)",
                             ACT_DIPLOMACY_ACTION, 5, false, pc_in_game >= 2.0f, false, sel_c);
                }
                // W1 kappi: blok AKCJE DYPLOMATYCZNE (tryb RELACJE) — przycisk
                // zwijany na dole + rozwijalny panel-overlay (brak miejsca inline:
                // stopka konczy sie na by+536, body do by+576).
                if (map_insp_mode == 0) {
                    draw_btn(g, rx + 18, by + 540, rw - 36, 32.0f,
                             diplo_actions_open ? L"AKCJE DYPLOMATYCZNE \u2014 ZWI\u0143"
                                                : L"AKCJE DYPLOMATYCZNE \u2014 ROZWI\u0143",
                             ACT_DIPLO_ACTIONS_TOGGLE, 0, false, true, diplo_actions_open, sel_c);
                }
                if (map_insp_mode == 0 && diplo_actions_open) {
                    const auto& war_e = parl.wars;
                    const int turn = parl.turn;
                    const float mult = parl.bridges.in1_mult(war_e.last_democracy);
                    const int jcost = std::max(1, static_cast<int>(std::lround(
                        static_cast<float>(war_e.justify_pc_cost) * mult)));
                    const bool at_war = war_e.any_war_involving(wc.id);
                    const int jcd = war_e.justify_cooldown_left(wc.id, turn);
                    const int readiness = d4gse::defence::DefenceEngine::instance().readiness_int();
                    const bool guaranteed = war_e.is_guaranteed(wc.id);
                    // Panel-overlay nad stopka (rysowany ostatni = hitboxy na wierzchu).
                    const float px = rx + 8.0f, py = by + bh - 272, pw = rw - 16.0f, ph = 272.0f;
                    fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(250, 14, 22, 38)), px, py, pw, ph, 12.0f);
                    draw_round_rect(g, Gdiplus::Pen(Gdiplus::Color(255, 56, 189, 248), 2.0f), px, py, pw, ph, 12.0f);
                    g.DrawString(L"AKCJE DYPLOMATYCZNE", -1, &f_h2, Gdiplus::PointF(px + 12, py + 8), &c_gold);
                    float ay = py + 40.0f;
                    auto reason_line = [&](const std::wstring& txt) {
                        g.DrawString(txt.c_str(), -1, &f_small, Gdiplus::PointF(px + 16, ay + 34), &c_muted);
                    };
                    // 1) UZASADNIJ CEL WOJNY (modal; koszt = baza x pasmo z danych).
                    {
                        std::wstring jr;
                        bool jok = true;
                        if (war_e.has_pending_justify()) {
                            jok = false;
                            jr = L"Justyfikacja w toku (cel: " + utf8_w(war_e.justify_state().target) + L")";
                        } else if (jcd > 0) {
                            jok = false;
                            jr = L"Cooldown na ten cel: jeszcze " + format_turns_quarters(jcd);
                        } else if (readiness < war_e.player_declare_readiness_req) {
                            jok = false;
                            jr = L"Gotowosc " + std::to_wstring(readiness) + L"/" +
                                 std::to_wstring(war_e.player_declare_readiness_req) + L" — za nisko";
                        } else if (pc_in_game < static_cast<float>(jcost)) {
                            jok = false;
                            jr = L"Brakuje " + std::to_wstring(jcost - static_cast<int>(pc_in_game)) + L" PC";
                        } else {
                            jr = L"Koszt " + std::to_wstring(jcost) + L" PC, timer z modalu; delta M8 po UKO\u0143CZONYM uzasadnieniu";
                        }
                        draw_btn(g, px + 16, ay, pw - 32, 34.0f, L"UZASADNIJ CEL WOJNY",
                                 ACT_WAR_JUSTIFY_OPEN, sel_c, true, !is_own && jok, false, sel_c);
                        reason_line(jr);
                        ay += 58.0f;
                    }
                    // 2) DEKLARUJ WOJNE (wymaga casusu — ten sam handler ACT_WAR_DECLARE).
                    {
                        std::string w_region;
                        const std::string w_casus = war_e.casus_belli_check(wc.id, parl.world, w_region);
                        std::wstring dr;
                        bool dok = !is_own && !at_war && !w_casus.empty() &&
                                   pc_in_game >= static_cast<float>(war_e.player_declare_pc_cost);
                        if (at_war) dr = L"Cel jest juz w stanie wojny";
                        else if (w_casus.empty()) dr = L"Brak casus belli (kryzys + relacje <= -50)";
                        else if (pc_in_game < static_cast<float>(war_e.player_declare_pc_cost))
                            dr = L"Brakuje " +
                                 std::to_wstring(war_e.player_declare_pc_cost - static_cast<int>(pc_in_game)) +
                                 L" PC na ustawe";
                        else dr = L"Casus: " + utf8_w(w_casus) + L" — ustawa wypowiadajaca wojne";
                        draw_btn(g, px + 16, ay, pw - 32, 34.0f, L"DEKLARUJ WOJN\u0118",
                                 ACT_WAR_DECLARE, sel_c, true, dok, false, sel_c);
                        reason_line(dr);
                        ay += 58.0f;
                    }
                    // 3) GWARANCJA NIEPODLEGLOSCI (M9: FR +0,03 raz na cel).
                    {
                        std::wstring gr;
                        bool gok = !is_own && !guaranteed && !at_war &&
                                   pc_in_game >= static_cast<float>(war_e.guarantee_pc_cost);
                        if (is_own) gr = L"Wlasnego kraju nie gwarantuje sie";
                        else if (guaranteed) gr = L"Gwarancja juz obowiazuje";
                        else if (at_war) gr = L"Kraj w stanie wojny — gwarancja niemozliwa";
                        else if (pc_in_game < static_cast<float>(war_e.guarantee_pc_cost))
                            gr = L"Brakuje " +
                                 std::to_wstring(war_e.guarantee_pc_cost - static_cast<int>(pc_in_game)) +
                                 L" PC";
                        else gr = L"Koszt " + std::to_wstring(war_e.guarantee_pc_cost) +
                                  L" PC; +0,03 ForeignRelations raz na cel";
                        draw_btn(g, px + 16, ay, pw - 32, 34.0f, L"GWARANCJA NIEPODLEG\u0141O\u015aCI",
                                 ACT_GUARANTEE, sel_c, true, gok, guaranteed, sel_c);
                        reason_line(gr);
                        ay += 58.0f;
                    }
                    // 4) Postep justyfikacji + DZIENNIK WOJNY (gdy cel w wojnie).
                    if (war_e.has_pending_justify()) {
                        const auto& js = war_e.justify_state();
                        g.DrawString((L"UZASADNIENIE W TOKU (cel: " + utf8_w(js.target) + L") — casus za " +
                                      format_turns_quarters(std::max(0, js.end_turn - turn))).c_str(),
                                     -1, &f_small, Gdiplus::PointF(px + 16, ay + 6), &c_gold);
                    } else if (at_war) {
                        draw_btn(g, px + 16, ay, pw - 32, 34.0f, L"DZIENNIK WOJNY",
                                 ACT_WAR_DIARY_OPEN, -2, false, true, false, sel_c);
                    }
                }
            }
            return;
        }

        g.DrawString(L"INSPEKTOR REGIONU", -1, &f_h2, Gdiplus::PointF(rx + 16, by + 12), &c_gold);
        if (reg_idxs.empty()) {
            g.DrawString(L"Brak regionow dla wybranego kraju.", -1, &f_small, Gdiplus::PointF(rx + 18, by + 48), &c_muted);
            return;
        }
        int sel_r = selected_map_region;
        bool valid_r = false;
        for (int ridx : reg_idxs) if (ridx == sel_r) { valid_r = true; break; }
        if (!valid_r) sel_r = reg_idxs[0];
        const auto& reg = parl.world.regions[static_cast<size_t>(sel_r)];

        Gdiplus::StringFormat sf_rn;
        sf_rn.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        sf_rn.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        g.DrawString(utf8_w(reg.name_pl + " [" + reg.id + "]").c_str(), -1, &f_body,
                     Gdiplus::RectF(rx + 18, by + 44, rw - 36, 24.0f), &sf_rn, &c_white);
        char rstat[192];
        std::snprintf(rstat, sizeof(rstat), "Pop: %.1fM | Prod: %d/100 (baza %d) | Waga: %d/10 | %s",
                      reg.population_m, reg.current_output, reg.base_output, reg.strategic_value,
                      reg.is_occupied ? "OKUPACJA" : "RDZENNY");
        g.DrawString(utf8_w(rstat).c_str(), -1, &f_small, Gdiplus::RectF(rx + 18, by + 70, rw - 36, 20.0f), &sf_rn,
                     reg.is_occupied ? &c_red : &c_green);

        char rust[160];
        std::snprintf(rust, sizeof(rust), "Niepokoje: %d%% | Autonomia: %d%% | Poparcie: %d%%",
                      reg.unrest, reg.autonomy, reg.citizen_support());
        g.DrawString(utf8_w(rust).c_str(), -1, &f_small, Gdiplus::PointF(rx + 18, by + 94),
                     reg.unrest >= 40 ? &c_red : &c_gold);
        const int zone = std::clamp(reg.senate_zone, 0, 4);
        char forecast[192];
        std::snprintf(forecast, sizeof(forecast), "Prognoza rzadu ~%d%% | Lojalnosc: %d%% | Kampania: %+.0f pp",
                      parl.forecast_regional_government_support(zone),
                      parl.regime.region_loyalty[static_cast<size_t>(zone)],
                      parl.election_campaign_momentum * 100.0f);
        g.DrawString(utf8_w(forecast).c_str(), -1, f_tag_.get(),
                     Gdiplus::RectF(rx + 18, by + 110.0f, rw - 36, 12.0f), &sf_rn,
                     parl.forecast_regional_government_support(zone) >= 50 ? &c_green : &c_gold);

        // MAP-GS fala B: KRYZYS REGIONALNY w inspektorze (design 1245 sekcja 1.3).
        // Blok warunkowy — bez aktywnego kryzysu w regionie inspektor bez zmian.
        float cris_off = 0.0f;
        if (!reg.crisis_type.empty() && reg.crisis_turns_left > 0) {
            cris_off = 96.0f;
            const float cy0 = by + 124.0f;
            g.DrawString((L"KRYZYS REGIONALNY: " + utf8_w(reg.name_pl)).c_str(), -1, f_tag_.get(),
                         Gdiplus::PointF(rx + 18, cy0), &c_red);
            const auto* cdef = parl.world.find_crisis_def(reg.crisis_type);
            const std::wstring cdesc = cdef ? utf8_w(cdef->label_pl + " - " + cdef->desc_pl)
                                            : utf8_w(reg.crisis_type);
            g.DrawString(cdesc.c_str(), -1, f_tag_.get(), Gdiplus::PointF(rx + 18, cy0 + 14.0f), &c_white);
            const int nq = reg.crisis_turns_left;
            wchar_t cdown[96];
            std::swprintf(cdown, 96, L"Rozstrzygni\u0119cie za %d kw. (~%.1f roku)", nq, nq / 4.0f);
            g.DrawString(cdown, -1, f_tag_.get(), Gdiplus::PointF(rx + 18, cy0 + 28.0f), &c_gold);
            const auto& defence_e = d4gse::defence::DefenceEngine::instance();
            const int req = cdef ? cdef->readiness_req : defence_e.config().ready_threshold;
            const int cur = defence_e.readiness_int();
            wchar_t rdy[96];
            std::swprintf(rdy, 96, L"Wymagana gotowo\u015b\u0107: %d | Gotowo\u015b\u0107: %d", req, cur);
            g.DrawString(rdy, -1, f_tag_.get(), Gdiplus::PointF(rx + 18, cy0 + 42.0f),
                         cur >= req ? &c_green : &c_red);
            // INTERWENCJA — mechanizm poza zakresem fali B: przycisk nieaktywny z powodem.
            draw_btn(g, rx + 18.0f, cy0 + 56.0f, 200.0f, 36.0f, L"INTERWENCJA",
                     ACT_MAP_GS_LENS, 0, true, false);
            std::wstring ireason = L"Interwencja: wdro\u017cenie w kolejnej fali";
            if (!defence_e.ready_for_intervention()) ireason += L" (brak gotowo\u015bci)";
            g.DrawString(ireason.c_str(), -1, f_tag_.get(),
                         Gdiplus::PointF(rx + 226.0f, cy0 + 70.0f), &c_muted);
        }

        // 4 paski infrastruktury
        const char* inf_names[4] = {"Drogi", "Kolej", "Energia", "Porty/Log."};
        int inf_vals[4] = {reg.infra_roads, reg.infra_rail, reg.infra_power, reg.infra_ports};
        float iy = by + 122.0f + cris_off;
        float iw = (rw - 44.0f) * 0.5f;
        for (int k = 0; k < 4; ++k) {
            float ix = rx + 18.0f + (k % 2) * (iw + 8.0f);
            float iyy = iy + (k / 2) * 34.0f;
            g.DrawString(utf8_w(std::string(inf_names[k]) + ": " + std::to_string(inf_vals[k]) + "/100").c_str(),
                         -1, &f_small, Gdiplus::PointF(ix, iyy), &c_white);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 12, 18, 30)), ix, iyy + 18.0f, iw, 8.0f);
            g.FillRectangle(&Gdiplus::SolidBrush(Gdiplus::Color(255, 56, 189, 248)), ix, iyy + 18.0f, iw * (inf_vals[k] / 100.0f), 8.0f);
        }

        // Surowce regionu
        char resb[192];
        std::snprintf(resb, sizeof(resb), "Surowce: Ziemie Rz. %d | Gaz/Ropa %d | Lit %d | Polprzew. %d",
                      reg.resources[0], reg.resources[1], reg.resources[2], reg.resources[3]);
        g.DrawString(utf8_w(resb).c_str(), -1, &f_small, Gdiplus::RectF(rx + 18, by + 196 + cris_off, rw - 36, 20.0f), &sf_rn, &c_gold);
        g.DrawString(utf8_w("Budzet lokalny: " + std::to_string(reg.local_budget) + "/100 pkt.").c_str(),
                     -1, &f_small, Gdiplus::PointF(rx + 18, by + 210 + cris_off), &c_gold);

        // Aktywny projekt regionalny
        float py_proj = by + 224.0f + cris_off;
        if (reg.active_project >= 0 && reg.project_turns_left > 0) {
            auto pt = static_cast<d4gse::world::RegionProjectType>(reg.active_project);
            fill_round_rect(g, Gdiplus::SolidBrush(Gdiplus::Color(255, 20, 44, 62)), rx + 18, py_proj, rw - 36, 36.0f, 6.0f);
            std::wstring pmsg = L"W budowie: " + utf8_w(d4gse::world::WorldEngine::project_name_pl(pt)) +
                                L" (" + std::to_wstring(reg.project_turns_left) + L" t.)";
            g.DrawString(pmsg.c_str(), -1, &f_small, Gdiplus::PointF(rx + 26, py_proj + 10.0f), &c_green);
        } else {
            g.DrawString(L"INWESTYCJE REGIONALNE:", -1, &f_small, Gdiplus::PointF(rx + 18, py_proj), &c_muted);
        }

        const bool no_proj = (reg.active_project < 0 || reg.project_turns_left <= 0);
        const float pbw = (rw - 44.0f) * 0.5f;
        struct ProjBtn { d4gse::world::RegionProjectType pt; const wchar_t* lbl; };
        const ProjBtn pbtns[5] = {
            {d4gse::world::RegionProjectType::RAIL_CORRIDOR, L"KOLEJ (-4 PC/-30 B)"},
            {d4gse::world::RegionProjectType::POWER_GRID, L"ENERGIA (-4 PC/-35 B)"},
            {d4gse::world::RegionProjectType::INDUSTRIAL_HUB, L"PRZEMYS\u0141 (-5 PC/-45 B)"},
            {d4gse::world::RegionProjectType::TECH_PARK, L"TECH PARK (-5 PC/-45 B)"},
            {d4gse::world::RegionProjectType::PORT_LOGISTICS, L"DROGI/PORTY (-3 PC/-25 B)"},
        };
        for (int pi = 0; pi < 5; ++pi) {
            int pcost = d4gse::world::WorldEngine::project_pc_cost(pbtns[pi].pt);
            float bx = rx + 18.0f + (pi % 2) * (pbw + 8.0f);
            float bby = by + 268.0f + cris_off + (pi / 2) * 34.0f;
            float wbtn = (pi == 4) ? (rw - 36.0f) : pbw;
            draw_btn(g, bx, bby, wbtn, 28.0f, pbtns[pi].lbl, ACT_MAP_PROJECT, sel_r, true,
                     is_own_country && no_proj &&
                         reg.local_budget >= d4gse::world::WorldEngine::project_budget_cost(pbtns[pi].pt) &&
                         pc_in_game >= static_cast<float>(pcost), false, static_cast<int>(pbtns[pi].pt));
        }

        draw_btn(g, rx + 18.0f, by + 336.0f + cris_off, rw - 36.0f, 30.0f,
                 L"DOTACJA BUD\u017bETU LOKALNEGO (+35 B, -1 PC)",
                 ACT_MAP_PROJECT, sel_r, true, is_own_country && reg.local_budget < 100 && pc_in_game >= 1.0f,
                 false, static_cast<int>(d4gse::world::RegionProjectType::LOCAL_BUDGET_GRANT));
        draw_btn(g, rx + 18.0f, by + bh - 54.0f, pbw, 34.0f, L"AUTONOMIA (-2 PC)",
                 ACT_MAP_AUTONOMY, sel_r, false, is_own_country && pc_in_game >= 2.0f, false, 1);
        draw_btn(g, rx + 26.0f + pbw, by + bh - 54.0f, pbw, 34.0f, L"STABILIZACJA (-3 PC)",
                 ACT_MAP_AUTONOMY, sel_r, false, is_own_country && pc_in_game >= 3.0f, false, 0);
    }


    void render_tab_map(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                        float lx, float by, float lw, float bh, float rx, float rw,
                        const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                        const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                        const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                        const Gdiplus::SolidBrush& c_red) {
        std::wstring map_title = map_world_mode
            ? (L"MAPA \u015aWIATA \u2022 T" + std::to_wstring(parl.turn))
            : std::wstring(L"MAPA KRAJU I REGIONY");
        // W3a: tytul przyciety, zeby zmiescil sie trzeci przycisk naglowka.
        draw_clipped(g, map_title, f_h2, c_gold, lx + 16, by + 12, 280.0f, 24.0f);
        draw_btn(g, lx + lw - 268.0f, by + 8.0f, 78.0f, 26.0f, L"REGIONY", ACT_MAP_VIEW_MODE, 0, !map_world_mode, true);
        draw_btn(g, lx + lw - 186.0f, by + 8.0f, 78.0f, 26.0f, L"\u015aWIAT", ACT_MAP_VIEW_MODE, 1, map_world_mode, true);
        draw_btn(g, lx + lw - 104.0f, by + 8.0f, 96.0f, 26.0f, L"PE\u0141NY EKRAN", ACT_MAP_FULLSCREEN, 0, false, true);

        // MAP-DIP: soczewki 6->9 (RELACJE / TRAKTATY / ORGANIZACJE na mapie swiata).
        const wchar_t* lens_lbl[9] = {L"KONTROLA", L"PRODUKCJA", L"INFRA.", L"NIEPOKOJE", L"LOJAL.", L"POPULACJA", L"RELACJE", L"TRAKTATY", L"ORG."};
        const float lcw = (lw - 80.0f) / 9.0f;
        for (int li = 0; li < 9; ++li) {
            draw_btn(g, lx + 16 + li * (lcw + 6.0f), by + 42.0f, lcw, 24.0f, lens_lbl[li],
                     ACT_MAP_COLOR_MODE, li, map_color_mode == li && map_gs_lens < 0, true);
        }

        // MAP-GS fala A: 2. rzad WARSTWY STRATEGICZNE (design cz. 1 pkt 1.1).
        // Fala B (design 1245 sekcja 1.3): rzad widoczny w OBU trybach.
        // REGIONY: WPLYW + KONTROLA TER. aktywne (dane per region);
        // SWIAT: KONTROLA TER. wylaczona (dane regionalne). LOGISTYKA/
        // LOKALIZACJE disabled z powodu w obu trybach (graf sasiedztwa
        // Fala B/D) — nie znikaja.
        {
            const wchar_t* gs_lbl[4] = {L"WP\u0141YW", L"KONTROLA TER.", L"LOGISTYKA", L"LOKALIZACJE"};
            const float gcw = (lw - 80.0f) / 4.0f;
            for (int gi = 0; gi < 4; ++gi) {
                const bool gs_enabled = (gi == 0) || (!map_world_mode && gi == 1);
                draw_btn(g, lx + 16 + gi * (gcw + 6.0f), by + 72.0f, gcw, 24.0f, gs_lbl[gi],
                         ACT_MAP_GS_LENS, gi, false, gs_enabled, map_gs_lens == gi);
            }
        }
        const std::string& view_country = (!map_world_mode && !map_inspect_country.empty())
            ? map_inspect_country : parl.country;
        const std::string active_cid = d4gse::world::WorldEngine::canonical_country_id(view_country);
        auto reg_idxs = filtered_map_region_indices(parl.world, view_country);
        render_map_canvas_layer(g, parl, lx + 16.0f, by + 102.0f, lw - 32.0f, bh - 198.0f,
                                view_country, active_cid, reg_idxs,
                                c_white, c_gold, c_muted, c_green, c_red);
        // WOJ-1 KON UI: przelacznik warstwy frontow (istotny w widoku SWIAT).
        draw_btn(g, map_canvas_x + map_canvas_w - 200.0f, map_canvas_y + 8.0f, 80.0f, 24.0f,
                 L"FRONTY", ACT_MAP_WAR_TOGGLE, 0, false, map_world_mode, map_war_layer);
        draw_btn(g, map_canvas_x + map_canvas_w - 116.0f, map_canvas_y + 8.0f, 30.0f, 24.0f,
                 L"+", ACT_MAP_ZOOM, 1, false, map_zoom < 4.0f);
        draw_btn(g, map_canvas_x + map_canvas_w - 80.0f, map_canvas_y + 8.0f, 30.0f, 24.0f,
                 L"\u2212", ACT_MAP_ZOOM, -1, false, map_zoom > 1.0f);
        draw_btn(g, map_canvas_x + map_canvas_w - 44.0f, map_canvas_y + 8.0f, 36.0f, 24.0f,
                 L"1:1", ACT_MAP_ZOOM, 0, false, true);
        wchar_t zoom_label[24];
        std::swprintf(zoom_label, 24, L"ZOOM %.0f%%", map_zoom * 100.0f);
        g.DrawString(zoom_label, -1, f_tag_.get(), Gdiplus::PointF(map_canvas_x + 12.0f, map_canvas_y + 12.0f), nullptr, &c_white);
        g.DrawString(L"SCROLL: ZOOM  |  DRAG: PAN",
                     -1, f_tag_.get(), Gdiplus::PointF(map_canvas_x + 96.0f, map_canvas_y + 12.0f), nullptr, &c_muted);
        if (!map_world_mode) {
            const std::wstring search_label = map_region_search.empty()
                ? L"SZUKAJ REGIONU" : L"SZUKAJ: " + utf8_w(map_region_search);
            const float search_x = map_canvas_x + std::max(176.0f, map_canvas_w - 332.0f);
            draw_btn(g, search_x, map_canvas_y + 7.0f, 142.0f, 26.0f,
                     search_label, ACT_MAP_SEARCH_FOCUS, 0, false, true, map_search_focused);
            draw_btn(g, search_x + 146.0f, map_canvas_y + 7.0f, 24.0f, 26.0f,
                     L"X", ACT_MAP_SEARCH_CLEAR, 0, false, true);
        }

        // Dolne podsumowanie narodowe pod mapa
        auto aggr = const_cast<d4gse::world::WorldEngine&>(parl.world).recompute_national_aggregates(view_country);
        char sbuf[192];
        std::snprintf(sbuf, sizeof(sbuf),
            "Regiony: %d (okup. %d) | Pop: %.1fM | Sr. prod: %.0f | Sr. infra: %.0f | Koszt bezp: %.1f%%",
            aggr.owned_regions + aggr.occupied_regions, aggr.occupied_regions,
            aggr.total_pop_m, aggr.effective_output_avg, aggr.avg_infra, aggr.security_cost_pct);
        g.DrawString(utf8_w(sbuf).c_str(), -1, &f_small, Gdiplus::RectF(lx + 16, by + bh - 82.0f, lw - 32, 20.0f), nullptr, &c_gold);

        if (!map_world_mode && !reg_idxs.empty()) {
            const bool paged = reg_idxs.size() > 6;
            const int page_size = paged ? 5 : 6;
            const int page_count = std::max(1, (static_cast<int>(reg_idxs.size()) + page_size - 1) / page_size);
            map_region_page = std::clamp(map_region_page, 0, page_count - 1);
            const int first = map_region_page * page_size;
            const int nshow = std::min(page_size, static_cast<int>(reg_idxs.size()) - first);
            const float list_x = lx + 16.0f;
            const float list_w = lw - 32.0f;
            const float gap = 5.0f;
            const float nav_w = paged ? 28.0f : 0.0f;
            const float pw = (list_w - (nshow - 1) * gap - (paged ? 2.0f * (nav_w + gap) : 0.0f)) /
                             static_cast<float>(nshow);
            if (paged) {
                draw_btn(g, list_x, by + bh - 50.0f, nav_w, 30.0f, L"<",
                         ACT_MAP_REGION_PAGE, -1, false, map_region_page > 0);
            }
            const float items_x = list_x + (paged ? nav_w + gap : 0.0f);
            for (int i = 0; i < nshow; ++i) {
                int ridx = reg_idxs[static_cast<size_t>(first + i)];
                std::wstring plbl = utf8_w(shortened_utf8(parl.world.regions[static_cast<size_t>(ridx)].name_pl, 9));
                draw_btn(g, items_x + i * (pw + gap), by + bh - 50.0f, pw, 30.0f, plbl,
                         ACT_MAP_SELECT_LIST, ridx, selected_map_region == ridx, true);
            }
            if (paged) {
                draw_btn(g, list_x + list_w - nav_w, by + bh - 50.0f, nav_w, 30.0f, L">",
                         ACT_MAP_REGION_PAGE, 1, false, map_region_page + 1 < page_count);
            }
        }

        render_map_inspector(g, parl, pc_in_game, rx, rw, by, bh, active_cid, reg_idxs,
                             f_h2, f_body, f_small, c_white, c_gold, c_muted, c_green, c_red);
    }

public:
    // W3a: deklaracje metod zdefiniowanych w d4gse_map_fullscreen.hpp.
    // Publiczne: jedna z drzew renderu (dostep takze dla testu offline T-H8/EN-0).
    void render_map_fullscreen(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl, float pc_in_game,
                               const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body, const Gdiplus::Font& f_small,
                               const Gdiplus::SolidBrush& c_white, const Gdiplus::SolidBrush& c_gold,
                               const Gdiplus::SolidBrush& c_muted, const Gdiplus::SolidBrush& c_green,
                               const Gdiplus::SolidBrush& c_red);
    void draw_map_region_layer(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl);

};

// W3a: mapa pelnoekranowa (definicje metod NativeSejmUI)
#include "d4gse_map_fullscreen.hpp"

} // namespace d4gse::ui
