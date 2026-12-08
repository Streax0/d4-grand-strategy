#pragma once
// D4GSE - sekcja 12: realna karta sadów i Trybunalu Konstytucyjnego.
// Struktury sedziow, wokandy i wyrokow; kazde pole ma konsumenta w kodzie
// (sady wplywaja na legitymizacje, korupcje, demokracje i stabilnosc).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

using std::clamp;

namespace d4gse::courts {

enum class CourtType { CONSTITUTIONAL_TRIBUNAL = 0, SUPREME_COURT = 1, STATE_TRIBUNAL = 2, LOWER_COURTS = 3 };
enum class CaseType {
    CONSTITUTIONAL_REVIEW = 0,
    ELECTION_VALIDITY = 1,
    MINISTER_TRIAL = 2,
    IMMUNITY_LIFT = 3,
    COMPETENCE_DISPUTE = 4,
    WHISTLEBLOWER_PROTECTION = 5
};
enum class CaseStatus { OPEN = 0, IN_PROGRESS = 1, VERDICT_UPHELD = 2, VERDICT_STRUCK = 3, DISMISSED = 4 };

struct Judge {
    std::string id;
    std::string name;
    std::string party_id;
    CourtType court = CourtType::CONSTITUTIONAL_TRIBUNAL;
    float independence = 60.0f;
    float loyalty = 50.0f;
    int term_end = 0;
    std::string appointed_by;
};

struct CourtCase {
    std::string id;
    std::string signature;    // np. TK-01/T4, SN-02/T4
    CourtType court = CourtType::CONSTITUTIONAL_TRIBUNAL;
    CaseType type = CaseType::CONSTITUTIONAL_REVIEW;
    CaseStatus status = CaseStatus::OPEN;
    int verdict = 0;          // 0=brak, 1=utrzymany, 2=uchylony, 3=oddalony, 4=odroczony
    int turn_opened = 0;
    int turn_closed = 0;
    int bill_idx = -1;
    int minister_slot = -1;
    float evidence = 50.0f;
    std::string subject;
    std::string applicant = "Grupa Poslow / Organ";
    std::string legal_basis = "Art. 15 Konstytucji";
    std::string rationale;
    int bench_for = 0;
    int bench_against = 0;
    int deferred_turns = 0;   // odroczenie utraty mocy obowiazujacej (TK)
    bool partial_strike = false;
    std::string policy_id;
    int policy_bill_type = 0;
    float previous_slider = 0.0f;
    float target_slider = 0.0f;
    bool ignored = false;
    bool appealed = false;
    std::vector<std::string> judge_votes_log;
    int enforcement_status = 0; // 0=nieegzekwowany, 1=w toku, 2=zakonczony, 3=zablokowany
    int evidence_submissions = 0; // liczba zlozonych dowodow
};

class CourtEngine {
public:
    std::vector<Judge> judges;
    std::vector<CourtCase> docket;
    std::vector<std::string> verdict_history; // ostatnie 10 wyrokow (UI)
    int next_case_seq = 1;
    bool roster_seeded = false;
    int tk_seats_limit = 9;
    int sn_seats_limit = 5;
    // Efekty neuronowe do wypchniecia przez overlay (nazwa, delta).
    std::vector<std::pair<std::string, float>> pending_neuron_effects;
    std::vector<CourtCase> pending_policy_reversals;
    
    struct LegalPrecedent {
        int turn = 0;
        std::string policy_id;
        std::string legal_basis;
        int outcome = 0; // 1=utrzymano, 0=uchylono
    };
    std::vector<LegalPrecedent> legal_precedents; // orzecznictwo
    
    // Metryki sadów
    float compliance_rate = 75.0f;     // % zgodnosc z konstytucja
    float public_trust = 65.0f;        // zaufanie spoleczne
    float institutional_integrity = 80.0f; // integralnosc instytucjonalna
    int ignored_verdicts = 0;         // zignorowane wyroki
    int enforced_verdicts = 0;        // egzekwowane wyroki
    int backlog = 0;                  // zaleglosci
    float avg_case_duration = 1.0f;   // sredni czas sprawy (w turach)
    float court_budget_pct = 1.5f;    // budzet sadow (% PKB)
    float efficiency = 70.0f;         // efektywnosc
    
    std::string compliance_label_pl() const {
        if (compliance_rate >= 80.0f) return "Wysoka";
        if (compliance_rate >= 60.0f) return "Dobra";
        if (compliance_rate >= 40.0f) return "Srednia";
        if (compliance_rate >= 20.0f) return "Niska";
        return "Krytyczna";
    }

    static const char* court_name(CourtType t) {
        switch (t) {
            case CourtType::CONSTITUTIONAL_TRIBUNAL: return "Trybunal Konstytucyjny";
            case CourtType::SUPREME_COURT: return "Sad Najwyzszy";
            case CourtType::STATE_TRIBUNAL: return "Trybunal Stanu";
            default: return "Sady Powszechne";
        }
    }
    static const char* case_name(CaseType t) {
        switch (t) {
            case CaseType::CONSTITUTIONAL_REVIEW: return "Kontrola konstytucyjnosci";
            case CaseType::ELECTION_VALIDITY: return "Waznosc wyborow";
            case CaseType::MINISTER_TRIAL: return "Proces ministra";
            case CaseType::IMMUNITY_LIFT: return "Uchylenie immunitetu";
            case CaseType::COMPETENCE_DISPUTE: return "Spor kompetencyjny";
            default: return "Ochrona sygnalisty";
        }
    }
    static const char* status_name(CaseStatus s) {
        switch (s) {
            case CaseStatus::OPEN: return "OTWARTA";
            case CaseStatus::IN_PROGRESS: return "W TOKU";
            case CaseStatus::VERDICT_UPHELD: return "UTRZYMANY";
            case CaseStatus::VERDICT_STRUCK: return "UCHYLONY";
            default: return "ODDALONY";
        }
    }

    void seed(int turn, uint32_t campaign_seed, int term_length = 12, int tribunal_term = 12) {
        if (roster_seeded) return;
        if (!judges.empty()) { roster_seeded = true; return; }
        static const char* first[] = {"Andrzej", "Maria", "Piotr", "Katarzyna", "Jan", "Ewa",
                                      "Tomasz", "Malgorzata", "Krzysztof", "Anna", "Marek", "Zofia"};
        static const char* last[] = {"Nowak", "Wisniewski", "Wojcik", "Kowalczyk", "Kaminski",
                                     "Zielinski", "Szymanski", "Lewandowski", "Dabrowski", "Kozlowski"};
        uint32_t h = campaign_seed ? campaign_seed : 2166136261u;
        auto rnd = [&]() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return h; };
        struct Def { CourtType t; int n; const char* by; };
        Def defs[] = {{CourtType::CONSTITUTIONAL_TRIBUNAL, 9, "Sejm"},
                      {CourtType::SUPREME_COURT, 5, "Prezydent"},
                      {CourtType::STATE_TRIBUNAL, 7, "Sejm"}};
        int seq = 0;
        for (const auto& d : defs) {
            for (int i = 0; i < d.n; ++i) {
                Judge j;
                j.id = "J" + std::to_string(++seq);
                j.name = std::string(first[rnd() % 12]) + " " + last[rnd() % 10];
                j.court = d.t;
                j.independence = 45.0f + static_cast<float>(rnd() % 41); // 45-85
                j.loyalty = 30.0f + static_cast<float>(rnd() % 41);
                j.term_end = turn + term_length + static_cast<int>(rnd() % 13);
                j.appointed_by = d.by;
                judges.push_back(std::move(j));
            }
        }
        roster_seeded = true;
    }

    void clear() {
        judges.clear();
        docket.clear();
        verdict_history.clear();
        pending_neuron_effects.clear();
        pending_policy_reversals.clear();
        next_case_seq = 1;
        roster_seeded = false;
    }

    float avg_independence(CourtType t) const {
        float sum = 0.0f;
        int n = 0;
        for (const auto& j : judges)
            if (j.court == t) { sum += j.independence; ++n; }
        return n ? sum / static_cast<float>(n) : 50.0f;
    }
    float avg_independence_all() const {
        float sum = 0.0f;
        for (const auto& j : judges) sum += j.independence;
        return judges.empty() ? 50.0f : sum / static_cast<float>(judges.size());
    }
    int judge_count(CourtType t) const {
        int n = 0;
        for (const auto& j : judges) if (j.court == t) ++n;
        return n;
    }
    int authorized_seats_dyn(CourtType t) const {
        switch (t) {
            case CourtType::CONSTITUTIONAL_TRIBUNAL: return std::clamp(tk_seats_limit, 5, 21);
            case CourtType::SUPREME_COURT: return std::clamp(sn_seats_limit, 5, 21);
            case CourtType::STATE_TRIBUNAL: return 7;
            default: return 0;
        }
    }
    static int authorized_seats(CourtType t) {
        switch (t) {
            case CourtType::CONSTITUTIONAL_TRIBUNAL: return 9;
            case CourtType::SUPREME_COURT: return 5;
            case CourtType::STATE_TRIBUNAL: return 7;
            default: return 0;
        }
    }
    int vacancies(CourtType t) const { return std::max(0, authorized_seats_dyn(t) - judge_count(t)); }

    static CourtType canonical_court(CaseType type, CourtType requested) {
        switch (type) {
            case CaseType::CONSTITUTIONAL_REVIEW: return CourtType::CONSTITUTIONAL_TRIBUNAL;
            case CaseType::ELECTION_VALIDITY:
            case CaseType::COMPETENCE_DISPUTE:
            case CaseType::IMMUNITY_LIFT:
            case CaseType::WHISTLEBLOWER_PROTECTION: return CourtType::SUPREME_COURT;
            case CaseType::MINISTER_TRIAL: return CourtType::STATE_TRIBUNAL;
            default: return requested;
        }
    }

    static const char* default_legal_basis(CaseType type) {
        switch (type) {
            case CaseType::CONSTITUTIONAL_REVIEW: return "Art. 15 i Art. 26 Konstytucji (kontrola norm)";
            case CaseType::ELECTION_VALIDITY: return "Art. 11 i Kodeks Wyborczy (waznosc wyborow)";
            case CaseType::MINISTER_TRIAL: return "Art. 25 Konstytucji (odpowiedzialnosc przed TS)";
            case CaseType::IMMUNITY_LIFT: return "Art. 25 Konstytucji (uchylenie immunitetu)";
            case CaseType::COMPETENCE_DISPUTE: return "Art. 23 i Art. 29 Konstytucji (spor kompetencyjny)";
            default: return "Art. 30 Konstytucji (ochrona prawna)";
        }
    }

    CourtCase& open_case(CourtType court, CaseType type, int turn, int bill_idx, int minister_slot,
                         const std::string& subject, float evidence = 50.0f,
                         const std::string& applicant = "", const std::string& legal_basis = "") {
        CourtCase c;
        const int seq = next_case_seq++;
        const CourtType actual_court = canonical_court(type, court);
        const char* prefix = (actual_court == CourtType::CONSTITUTIONAL_TRIBUNAL) ? "TK"
                           : (actual_court == CourtType::SUPREME_COURT ? "SN" : "TS");
        c.id = "C" + std::to_string(seq) + "-" + std::to_string(turn);
        c.signature = std::string(prefix) + "-" + std::to_string(seq) + "/T" + std::to_string(turn);
        c.court = actual_court;
        c.type = type;
        c.status = CaseStatus::OPEN;
        c.turn_opened = turn;
        c.bill_idx = bill_idx;
        c.minister_slot = minister_slot;
        c.subject = subject;
        c.evidence = std::clamp(evidence, 0.0f, 100.0f);
        c.applicant = applicant.empty() ? "Wnioskodawca instytucjonalny" : applicant;
        c.legal_basis = legal_basis.empty() ? default_legal_basis(type) : legal_basis;
        docket.push_back(c);
        if (docket.size() > 60) docket.erase(docket.begin(), docket.begin() + (docket.size() - 60));
        return docket.back();
    }

    bool has_open_case(CourtType court, CaseType type) const {
        for (const auto& c : docket)
            if (c.court == court && c.type == type &&
                (c.status == CaseStatus::OPEN || c.status == CaseStatus::IN_PROGRESS))
                return true;
        return false;
    }

    // Imienne glosowanie skladu orzekajacego (kazdy powolany sedzia glosuje wg niezaleznosci i dowodow).
    std::pair<int, int> roll_call_bench(CourtType ct, float evidence, float violation_bonus, int turn,
                                        std::vector<std::string>* out_log = nullptr) const {
        if (out_log) out_log->clear();
        int b_for = 0, b_against = 0;
        const int seats = std::max(3, authorized_seats_dyn(ct));
        int counted = 0;
        for (size_t ji = 0; ji < judges.size() && counted < seats; ++ji) {
            const auto& j = judges[ji];
            if (j.court != ct) continue;
            uint32_t h = 2166136261u ^ static_cast<uint32_t>(ji * 131 + turn * 17);
            for (unsigned char ch : j.name) { h ^= ch; h *= 16777619u; }
            const float jitter = static_cast<float>(static_cast<int>(h % 13u) - 6); // [-6, +6]
            const float vote_score = j.independence * 0.45f + evidence * 0.55f + violation_bonus + jitter;
            const bool v_for = (vote_score >= 58.0f);
            if (v_for) ++b_for; else ++b_against;
            if (out_log && out_log->size() < 4)
                out_log->push_back(j.name + (v_for ? " [ZA]" : " [PRZECIW]"));
            ++counted;
        }
        const float fallback_ind = avg_independence(ct);
        while (counted < seats) {
            const float vote_score = fallback_ind * 0.45f + evidence * 0.55f + violation_bonus;
            if (vote_score >= 58.0f) ++b_for;
            else ++b_against;
            ++counted;
        }
        return {b_for, b_against};
    }

    bool submit_evidence(int case_idx, std::string& out_msg) {
        if (case_idx < 0 || case_idx >= static_cast<int>(docket.size())) return false;
        auto& c = docket[static_cast<size_t>(case_idx)];
        if (c.status != CaseStatus::OPEN && c.status != CaseStatus::IN_PROGRESS) {
            out_msg = "Sprawa " + c.signature + " jest juz zamknieta (uzyj apelacji).";
            return false;
        }
        c.evidence = std::min(100.0f, c.evidence + 15.0f);
        out_msg = "Zlozono nowe dowody w sprawie " + c.signature + " (dowody: " +
                  std::to_string(static_cast<int>(c.evidence)) + "%).";
        return true;
    }

    // Sad rozstrzyga sprawe po 1 turze. Zwraca liczbe zamknietych spraw.
    int step(int turn) {
        int closed = 0;
        for (auto& c : docket) {
            if (c.status != CaseStatus::OPEN && c.status != CaseStatus::IN_PROGRESS) continue;
            if (turn - c.turn_opened < 1) {
                c.status = CaseStatus::IN_PROGRESS;
                continue;
            }
            c.status = CaseStatus::IN_PROGRESS;
            const int seats = std::max(3, judge_count(c.court));
            if (c.type == CaseType::CONSTITUTIONAL_REVIEW) {
                if (c.deferred_turns > 0) {
                    c.deferred_turns--;
                    if (c.deferred_turns == 0) {
                        c.verdict = 2;
                        c.status = CaseStatus::VERDICT_STRUCK;
                        c.rationale = "Termin odroczenia TK uplynal bez naprawy ustawy; przepis traci moc.";
                        record(c.signature + ": uplynal termin naprawy -> UCHYLONO (t" + std::to_string(turn) + ")");
                        if (!c.policy_id.empty()) pending_policy_reversals.push_back(c);
                        c.turn_closed = turn;
                        ++closed;
                    }
                    continue;
                }
                const float indep = avg_independence(CourtType::CONSTITUTIONAL_TRIBUNAL);
                const auto [rc_for, rc_ag] = roll_call_bench(CourtType::CONSTITUTIONAL_TRIBUNAL, c.evidence, 4.0f, turn, &c.judge_votes_log);
                const float score = c.evidence * 0.62f + indep * 0.38f;
                if (c.evidence < 22.0f && indep < 55.0f) {
                    c.verdict = 3;
                    c.status = CaseStatus::DISMISSED;
                    c.bench_for = rc_for;
                    c.bench_against = rc_ag;
                    c.rationale = "Brak podstawy formalnej i dostatecznych dowodow naruszenia Konstytucji.";
                    record(c.signature + ": wniosek odrzucony jako niedopuszczalny (t" + std::to_string(turn) + ")");
                } else if (score >= 74.0f && rc_for > rc_ag) {
                    c.verdict = 2;
                    c.partial_strike = false;
                    c.status = CaseStatus::VERDICT_STRUCK;
                    c.bench_for = rc_for;
                    c.bench_against = rc_ag;
                    c.rationale = "Wyrok TK (" + std::to_string(rc_for) + ":" + std::to_string(rc_ag) + "): niezgodnosc z " + c.legal_basis + " — uchylenie calosci aktu.";
                    record(c.signature + " (" + c.subject + ") -> UCHYLONO CALOSC (t" + std::to_string(turn) + ")");
                    pending_neuron_effects.push_back({"Democracy", +0.03f});
                    pending_neuron_effects.push_back({"Stability", -0.02f});
                    if (!c.policy_id.empty()) pending_policy_reversals.push_back(c);
                } else if (score >= 60.0f && rc_for >= rc_ag) {
                    c.verdict = 2;
                    c.partial_strike = true;
                    c.status = CaseStatus::VERDICT_STRUCK;
                    c.bench_for = std::max(rc_for, seats / 2 + 1);
                    c.bench_against = std::max(0, seats - c.bench_for);
                    c.rationale = "Wyrok TK (" + std::to_string(c.bench_for) + ":" + std::to_string(c.bench_against) + "): uchylenie czesciowe (-40% zakresu regulacji).";
                    record(c.signature + " (" + c.subject + ") -> UCHYLONO FRAGMENT (t" + std::to_string(turn) + ")");
                    pending_neuron_effects.push_back({"Democracy", +0.02f});
                    if (!c.policy_id.empty()) pending_policy_reversals.push_back(c);
                } else if (score >= 52.0f && indep >= 55.0f) {
                    c.verdict = 4;
                    c.deferred_turns = 2;
                    c.status = CaseStatus::IN_PROGRESS;
                    c.bench_for = rc_for;
                    c.bench_against = rc_ag;
                    c.rationale = "Wyrok TK: odroczenie utraty mocy o 2 tury — termin na nowelizacje naprawcza.";
                    record(c.signature + " (" + c.subject + ") -> ODROCZONO 2t (t" + std::to_string(turn) + ")");
                    continue;
                } else {
                    c.verdict = 1;
                    c.status = CaseStatus::VERDICT_UPHELD;
                    c.bench_for = rc_for;
                    c.bench_against = std::max(rc_ag, seats / 2 + 1);
                    c.rationale = "Wyrok TK (" + std::to_string(c.bench_for) + ":" + std::to_string(c.bench_against) + "): akt zgodny z " + c.legal_basis + " (utrzymany w mocy).";
                    pending_neuron_effects.push_back({"Stability", +0.01f});
                    record(c.signature + " (" + c.subject + ") -> UTRZYMANO (t" + std::to_string(turn) + ")");
                }
            } else if (c.type == CaseType::IMMUNITY_LIFT) {
                float indep = avg_independence(CourtType::SUPREME_COURT);
                bool lifted = indep + c.evidence * 0.55f >= 85.0f;
                c.verdict = lifted ? 2 : 1;
                c.status = lifted ? CaseStatus::VERDICT_STRUCK : CaseStatus::VERDICT_UPHELD;
                c.bench_for = lifted ? (seats / 2 + 1) : (seats / 3);
                c.bench_against = std::max(0, seats - c.bench_for);
                c.rationale = lifted ? "SN uznal material dowodowy za wystarczajacy do uchylenia immunitetu."
                                     : "SN odmowil uchylenia immunitetu z powodu zbyt slabych dowodow.";
                record(c.signature + " (immunitet): " + c.subject + " -> " +
                       (lifted ? "UCHYLONO" : "ODMOWA") + " (t" + std::to_string(turn) + ")");
            } else if (c.type == CaseType::MINISTER_TRIAL) {
                float indep = avg_independence(CourtType::STATE_TRIBUNAL);
                bool guilty = c.evidence + indep * 0.35f >= 75.0f;
                c.verdict = guilty ? 2 : 1;
                c.status = guilty ? CaseStatus::VERDICT_STRUCK : CaseStatus::VERDICT_UPHELD;
                c.bench_for = guilty ? (seats / 2 + 2) : (seats / 3);
                c.bench_against = std::max(0, seats - c.bench_for);
                c.rationale = guilty ? "Trybunal Stanu stwierdzil naruszenie prawa przez ministra."
                                     : "Trybunal Stanu uniewinnil ministra z braku przeslanek winy.";
                record(c.signature + " (TS): " + c.subject + " -> " +
                       (guilty ? "SKAZANY" : "UNIEWINNIONY") + " (t" + std::to_string(turn) + ")");
                if (guilty) pending_neuron_effects.push_back({"Corruption", -0.08f});
            } else if (c.type == CaseType::ELECTION_VALIDITY) {
                float indep = avg_independence(CourtType::SUPREME_COURT);
                // G5: SN uniewaznia wybory WYŁĄCZNIE po przekroczeniu materialnego progu naruszen (evidence >= 65).
                const float material_score = c.evidence * 0.72f + indep * 0.28f;
                bool invalid = (c.evidence >= 65.0f) && (material_score >= 68.0f);
                c.verdict = invalid ? 2 : 1;
                c.status = invalid ? CaseStatus::VERDICT_STRUCK : CaseStatus::VERDICT_UPHELD;
                c.bench_for = invalid ? (seats / 2 + 1) : (seats / 4);
                c.bench_against = std::max(0, seats - c.bench_for);
                c.rationale = invalid
                    ? "SN stwierdzil istotne naruszenia wyborcze (>=65% progu dowodowego) — zarzadzono powtorke."
                    : "SN potwierdzil waznosc wyborow (brak materialnego progu naruszen < 65%).";
                record(c.signature + " (SN wybory) -> " +
                       (invalid ? "UNIEWAZNIONE" : "POTWIERDZONE") + " (t" + std::to_string(turn) + ")");
                if (invalid) {
                    pending_neuron_effects.push_back({"Stability", -0.10f});
                    pending_neuron_effects.push_back({"Democracy", +0.02f});
                }
            } else if (c.type == CaseType::COMPETENCE_DISPUTE) {
                const float indep = avg_independence(CourtType::SUPREME_COURT);
                const float head_claim_strength = c.evidence * 0.65f + indep * 0.35f;
                const bool head_wins = head_claim_strength >= 62.0f;
                c.verdict = head_wins ? 2 : 1;
                c.status = head_wins ? CaseStatus::VERDICT_STRUCK : CaseStatus::VERDICT_UPHELD;
                c.bench_for = head_wins ? (seats / 2 + 1) : (seats / 3);
                c.bench_against = std::max(0, seats - c.bench_for);
                c.rationale = head_wins
                    ? "SN rozstrzygnal spor kompetencyjny na rzecz Glowy Panstwa na podstawie " + c.legal_basis
                    : "SN rozstrzygnal spor kompetencyjny na rzecz Rzadu i Sejmu.";
                record(c.signature + " (SN spor) -> " +
                    (head_wins ? "GLOWA PANSTWA" : "RZAD/SEJM") +
                    " (t" + std::to_string(turn) + ")");
            } else {
                c.verdict = 1;
                c.status = CaseStatus::VERDICT_UPHELD;
                c.bench_for = seats / 2 + 1;
                c.bench_against = std::max(0, seats - c.bench_for);
                c.rationale = "Sad rozstrzygnal sprawe proceduralna zgodnie z wlasciwoscia.";
                record(c.signature + ": " + c.subject + " -> ROZSTRZYGNIETO");
            }
            c.turn_closed = turn;
            ++closed;
        }
        judges.erase(std::remove_if(judges.begin(), judges.end(), [turn](const Judge& judge) {
            return judge.term_end > 0 && turn >= judge.term_end;
        }), judges.end());
        return closed;
    }

    // Efekt niezaleznych/zaleznych sadow, co ture.
    void apply_lawfulness_effects() {
        float indep = avg_independence_all();
        if (indep > 60.0f) {
            pending_neuron_effects.push_back({"Corruption", -0.005f});
            pending_neuron_effects.push_back({"ForeignInvestment", +0.003f});
            pending_neuron_effects.push_back({"Democracy", +0.002f});
        } else if (indep < 40.0f) {
            pending_neuron_effects.push_back({"Corruption", +0.005f});
            pending_neuron_effects.push_back({"Democracy", -0.003f});
        }
    }

    bool has_unresolved_struck() const {
        for (const auto& c : docket)
            if (c.status == CaseStatus::VERDICT_STRUCK && !c.ignored) return true;
        return false;
    }
    int first_unresolved_struck() const {
        for (size_t i = 0; i < docket.size(); ++i)
            if (docket[i].status == CaseStatus::VERDICT_STRUCK && !docket[i].ignored)
                return static_cast<int>(i);
        return -1;
    }
    void mark_ignored(int idx) {
        if (idx >= 0 && idx < static_cast<int>(docket.size())) docket[static_cast<size_t>(idx)].ignored = true;
    }

    // Powolanie sedziego: 5 PC, kandydat niezalezny albo partyjny.
    bool appoint_judge(size_t court_idx, bool independent, int turn, uint32_t roll, int term_length) {
        if (court_idx > static_cast<size_t>(CourtType::STATE_TRIBUNAL)) return false;
        CourtType t = static_cast<CourtType>(court_idx);
        if (vacancies(t) <= 0) return false;
        Judge j;
        j.id = "J" + std::to_string(judges.size() + 1) + "a" + std::to_string(turn);
        static const char* first[] = {"Marta", "Piotr", "Anna", "Tomasz", "Ewa", "Jan", "Irena", "Pawel"};
        static const char* last[] = {"Kowal", "Nowak", "Zielinski", "Mazur", "Wojcik", "Kaczmarek", "Lis", "Dabrowski"};
        j.name = std::string(first[roll % 8u]) + " " + last[(roll / 11u) % 8u];
        j.court = t;
        j.independence = independent ? 75.0f + static_cast<float>(roll % 16) : 25.0f + static_cast<float>(roll % 16);
        j.loyalty = independent ? 35.0f + static_cast<float>(roll % 16) : 80.0f + static_cast<float>(roll % 16);
        j.term_end = turn + term_length;
        j.appointed_by = independent ? "Eksperci" : "Partia rzadzaca";
        judges.push_back(std::move(j));
        record(std::string("POWOLANIE: ") + judges.back().name + " do " + court_name(t));
        return true;
    }

    bool appeal_case(int case_idx, int turn, std::string& out_msg) {
        if (case_idx < 0 || case_idx >= static_cast<int>(docket.size())) return false;
        auto& c = docket[static_cast<size_t>(case_idx)];
        if (c.status == CaseStatus::OPEN || c.status == CaseStatus::IN_PROGRESS) {
            out_msg = "Sprawa " + c.signature + " jest jeszcze w toku.";
            return false;
        }
        if (c.appealed) {
            out_msg = "Wyrok w sprawie " + c.signature + " jest juz prawomocny (wykorzystano apelacje).";
            return false;
        }
        c.appealed = true;
        c.status = CaseStatus::IN_PROGRESS;
        c.verdict = 0;
        c.turn_opened = turn;
        c.evidence = std::clamp(c.evidence + 12.0f, 0.0f, 100.0f);
        c.rationale = "Skierowano do ponownego rozpatrzenia w trybie apelacji (pelny sklad).";
        record("APELACJA: " + c.signature + " -> ponowne rozpoznanie (t" + std::to_string(turn) + ")");
        out_msg = "Apelacja przyjeta w sprawie " + c.signature + " — orzeczenie zapadnie w kolejnej turze.";
        return true;
    }

    static std::string case_consequence_label(const CourtCase& c) {
        if (c.status == CaseStatus::OPEN || c.status == CaseStatus::IN_PROGRESS)
            return "Skutek: Oczekuje na wyrok (kolejna tura)";
        if (c.status == CaseStatus::VERDICT_STRUCK) {
            if (c.type == CaseType::CONSTITUTIONAL_REVIEW) return "Skutek: Uchylenie w D4, -Legitymizacja przy ignorowaniu";
            if (c.type == CaseType::MINISTER_TRIAL) return "Skutek: Wyrok skazujacy TS (dymisja / kara polityczna)";
            if (c.type == CaseType::ELECTION_VALIDITY) return "Skutek: Powtorne wybory i -10% Stabilnosci";
            if (c.type == CaseType::COMPETENCE_DISPUTE) return "Skutek: Rozstrzygnieto na rzecz wnioskodawcy";
        }
        if (c.status == CaseStatus::VERDICT_UPHELD) return "Skutek: Akt utrzymany w mocy (+praworzadnosc)";
        return "Skutek: Wniosek oddalony (brak naruszenia)";
    }

    void record(const std::string& s) {
        verdict_history.push_back(s);
        if (verdict_history.size() > 10) verdict_history.erase(verdict_history.begin());
    }

    std::vector<std::string> serialize_lines() const {
        std::vector<std::string> out;
        out.push_back(std::string("courtseeded|") + (roster_seeded ? "1" : "0"));
        auto clean = [](std::string v) {
            for (char& c : v) if (c == '|' || c == '\n' || c == '\r') c = '/';
            return v;
        };
        for (const auto& j : judges) {
            out.push_back("judge|" + j.id + "|" + clean(j.name) + "|" + j.party_id + "|" +
                          std::to_string(static_cast<int>(j.court)) + "|" +
                          std::to_string(static_cast<int>(j.independence)) + "|" +
                          std::to_string(static_cast<int>(j.loyalty)) + "|" +
                          std::to_string(j.term_end) + "|" + clean(j.appointed_by));
        }
        for (const auto& c : docket) {
            out.push_back("case|" + c.id + "|" + std::to_string(static_cast<int>(c.court)) + "|" +
                          std::to_string(static_cast<int>(c.type)) + "|" +
                          std::to_string(static_cast<int>(c.status)) + "|" + std::to_string(c.verdict) + "|" +
                          std::to_string(c.turn_opened) + "|" + std::to_string(c.turn_closed) + "|" +
                          std::to_string(c.bill_idx) + "|" + std::to_string(c.minister_slot) + "|" +
                          std::to_string(static_cast<int>(c.evidence)) + "|" +
                          (c.ignored ? "1" : "0") + "|" + clean(c.subject) + "|" + c.policy_id + "|" +
                          std::to_string(c.previous_slider) + "|" + std::to_string(c.target_slider) + "|" +
                          std::to_string(c.policy_bill_type) + "|" + clean(c.signature) + "|" +
                          clean(c.applicant) + "|" + clean(c.legal_basis) + "|" + clean(c.rationale) + "|" +
                          std::to_string(c.bench_for) + "|" + std::to_string(c.bench_against) + "|" +
                          std::to_string(c.deferred_turns) + "|" + (c.partial_strike ? "1" : "0"));
        }
        for (const auto& v : verdict_history)
            out.push_back("vhist|" + clean(v));
        return out;
    }

    bool deserialize_line(const std::string& ln) {
        auto starts = [&](const char* p) { return ln.rfind(p, 0) == 0; };
        if (starts("courtseeded|")) {
            roster_seeded = ln.size() > 12 && ln[12] == '1';
            return true;
        }
        if (starts("judge|")) {
            std::stringstream ss(ln);
            std::string tag, id, name, party, court, indep, loy, term, by;
            std::getline(ss, tag, '|'); std::getline(ss, id, '|'); std::getline(ss, name, '|');
            std::getline(ss, party, '|'); std::getline(ss, court, '|'); std::getline(ss, indep, '|');
            std::getline(ss, loy, '|'); std::getline(ss, term, '|'); std::getline(ss, by, '|');
            if (id.empty()) return true;
            Judge j;
            j.id = id; j.name = name; j.party_id = party;
            j.court = static_cast<CourtType>(std::clamp(std::atoi(court.c_str()), 0, 3));
            j.independence = std::clamp(static_cast<float>(std::atoi(indep.c_str())), 0.0f, 100.0f);
            j.loyalty = std::clamp(static_cast<float>(std::atoi(loy.c_str())), 0.0f, 100.0f);
            j.term_end = std::atoi(term.c_str());
            j.appointed_by = by;
            if (judges.size() < 64) judges.push_back(std::move(j));
            roster_seeded = true;
            return true;
        }
        if (starts("case|")) {
            std::stringstream ss(ln);
            std::string tag, id, court, type, status, verdict, top, tcl, bill, mins, ev, ign, subj, pid, prev, targ, btype;
            std::string sig, app, lbas, rat, bfor, bag, def_t, pstr;
            std::getline(ss, tag, '|'); std::getline(ss, id, '|'); std::getline(ss, court, '|');
            std::getline(ss, type, '|'); std::getline(ss, status, '|'); std::getline(ss, verdict, '|');
            std::getline(ss, top, '|'); std::getline(ss, tcl, '|'); std::getline(ss, bill, '|');
            std::getline(ss, mins, '|'); std::getline(ss, ev, '|'); std::getline(ss, ign, '|');
            std::getline(ss, subj, '|'); std::getline(ss, pid, '|');
            std::getline(ss, prev, '|'); std::getline(ss, targ, '|'); std::getline(ss, btype, '|');
            std::getline(ss, sig, '|'); std::getline(ss, app, '|'); std::getline(ss, lbas, '|');
            std::getline(ss, rat, '|'); std::getline(ss, bfor, '|'); std::getline(ss, bag, '|');
            std::getline(ss, def_t, '|'); std::getline(ss, pstr, '|');
            if (id.empty()) return true;
            CourtCase c;
            c.id = id;
            c.court = static_cast<CourtType>(std::clamp(std::atoi(court.c_str()), 0, 3));
            c.type = static_cast<CaseType>(std::clamp(std::atoi(type.c_str()), 0, 5));
            c.status = static_cast<CaseStatus>(std::clamp(std::atoi(status.c_str()), 0, 4));
            c.verdict = std::atoi(verdict.c_str());
            c.turn_opened = std::atoi(top.c_str());
            c.turn_closed = std::atoi(tcl.c_str());
            c.bill_idx = std::atoi(bill.c_str());
            c.minister_slot = std::atoi(mins.c_str());
            c.evidence = std::clamp(static_cast<float>(std::atoi(ev.c_str())), 0.0f, 100.0f);
            c.ignored = (std::atoi(ign.c_str()) != 0);
            c.subject = subj;
            c.policy_id = pid;
            if (!btype.empty()) c.policy_bill_type = std::clamp(std::atoi(btype.c_str()), 0, 4);
            if (!prev.empty()) c.previous_slider = std::clamp(std::strtof(prev.c_str(), nullptr), 0.0f, 1.0f);
            if (!targ.empty()) c.target_slider = std::clamp(std::strtof(targ.c_str(), nullptr), 0.0f, 1.0f);
            c.signature = sig.empty() ? c.id : sig;
            c.applicant = app.empty() ? "Wnioskodawca instytucjonalny" : app;
            c.legal_basis = lbas.empty() ? default_legal_basis(c.type) : lbas;
            c.rationale = rat;
            if (!bfor.empty()) c.bench_for = std::max(0, std::atoi(bfor.c_str()));
            if (!bag.empty()) c.bench_against = std::max(0, std::atoi(bag.c_str()));
            if (!def_t.empty()) c.deferred_turns = std::clamp(std::atoi(def_t.c_str()), 0, 6);
            if (!pstr.empty()) c.partial_strike = (std::atoi(pstr.c_str()) != 0);
            if (docket.size() < 60) docket.push_back(std::move(c));
            return true;
        }
        if (starts("vhist|")) {
            std::string v = ln.substr(6);
            if (!v.empty() && verdict_history.size() < 10) verdict_history.push_back(v);
            return true;
        }
        return false;
    }

    std::vector<std::pair<std::string, float>> drain_neuron_effects() {
        auto out = pending_neuron_effects;
        pending_neuron_effects.clear();
        return out;
    }
    std::vector<CourtCase> drain_policy_reversals() {
        auto out = std::move(pending_policy_reversals);
        pending_policy_reversals.clear();
        return out;
    }
    
    void refresh_metrics(int turn) {
        compliance_rate = std::clamp(compliance_rate, 0.0f, 100.0f);
        public_trust = std::clamp(public_trust, 0.0f, 100.0f);
        institutional_integrity = std::clamp(institutional_integrity, 0.0f, 100.0f);
    }
    
    void apply_reform(int kind) {
        switch (kind) {
            case 0: compliance_rate += 5.0f; break;
            case 1: public_trust += 4.0f; break;
            case 2: institutional_integrity += 3.0f; break;
        }
    }
};

} // namespace d4gse::courts
