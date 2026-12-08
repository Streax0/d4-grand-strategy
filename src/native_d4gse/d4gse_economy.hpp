#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

namespace d4gse::econ {

constexpr int kRevenueSourceCount = 8;

enum class BusinessCycle {
    BOOM = 0,
    EXPANSION = 1,
    STAGNATION = 2,
    RECESSION = 3,
};

enum class BudgetPriority {
    BALANCED = 0,
    INDUSTRY_ENERGY = 1,
    TECH_RD = 2,
    INFRASTRUCTURE = 3,
    AUSTERITY = 4,
};

enum class EconCrisisId {
    NONE = 0,
    DEBT_SPIRAL = 1,
    CURRENCY_CRASH = 2,
    STAGFLATION = 3,
    ENERGY_SHOCK = 4,
    BANKING_FREEZE = 5,
    TRADE_EMBARGO = 6,
    SUPPLY_CHAIN_BREAK = 7,
    LABOR_STRIKE_WAVE = 8,
    TECH_BRAIN_DRAIN = 9,
};

enum class FiscalStance {
    NEUTRAL = 0,
    STIMULUS = 1,
    CONSOLIDATION = 2,
};

struct StrategicProject {
    std::string id;
    std::string title_pl;
    std::string sector_name;
    int sector_idx = 0; // 0:Przemysl, 1:Energia, 2:Infrastruktura, 3:Technologie
    int total_turns = 4;
    int progress_turns = 0;
    int pc_cost = 14;
    bool approved_by_sejm = false;
    bool active = false;
    bool completed = false;
    std::string d4_policy_id;
    float d4_policy_targ = 0.85f;
    int capacity_required = 20;
    float maintenance_pct = 0.4f;
    int risk_pct = 15;
    int phase = 0; // 0=Nierozpoczety, 1=Faza 1 (Sejm), 2=Budowa (time-out), 3=Faza 2 (Przelom/Decyzja), 4=Ukonczony
    int phase_event_choice = 0; // 0=Brak, 1=Standard, 2=Przyspieszenie FX, 3=Eko/Spoleczny
    float final_gdp_bonus = 0.015f;
};

class EconomyEngine {
public:
    // Dane makro z D4 (0..1 z SIM_Neuron)
    float d4_gdp = 0.55f;
    float d4_unemployment = 0.18f;
    float d4_debt = 0.35f;
    float d4_inflation = 0.20f;

    // 4 Sektory Strategiczne (0..100) + Macierz 12 Sektorow (0..100)
    std::array<int, 4> sectors = {55, 52, 50, 48}; // Przemysl, Energia, Infrastruktura, Technologie
    std::array<int, 12> sectors_12 = {55, 52, 50, 48, 54, 56, 52, 46, 53, 55, 51, 45};
    // 14-kategorialny budzet (suma = 100.0%)
    std::array<float, 14> budget_alloc_pct = {12.0f, 11.0f, 8.0f, 16.0f, 9.0f, 6.0f, 5.0f, 6.0f, 5.0f, 4.0f, 3.0f, 4.0f, 5.0f, 6.0f};
    EconCrisisId active_econ_crisis = EconCrisisId::NONE;
    int econ_crisis_turns = 0;
    // 4 Surowce Strategiczne (0..100): Ziemie Rzadkie, Gaz/Ropa, Lit/Baterie, Polprzewodniki
    std::array<int, 4> resources = {42, 48, 40, 44};

    BusinessCycle cycle = BusinessCycle::EXPANSION;
    BudgetPriority priority = BudgetPriority::BALANCED;
    float budget_balance_pct = 0.0f;
    float interest_rate_pct = 3.5f;

    // Phase 4: Rating kredytowy, rezerwy walutowe, bilans handlowy, polityka RPP
    int credit_rating = 2; // 0=AAA, 1=AA, 2=A, 3=BBB, 4=BB, 5=B, 6=CCC
    float fx_reserves_mld = 115.0f;
    float trade_balance_pct = 1.2f;
    bool rpp_independent = true;

    int budget_turns_left = 4;
    bool budget_bill_pending = false;
    int last_budget_passed = 1; // 1=OK, 0=Odrzucony

    // Handel zagraniczny: cla, umowy handlowe, embargo
    int tariff_level = 1; // 0=Otwarte, 1=Umiarkowane, 2=Ochronne
    int trade_deals_count = 0;
    bool embargo_active = false;
    
    // Polityka fiskalna
    struct FiscalPolicy {
        FiscalStance stance = FiscalStance::NEUTRAL;
        int min_wage_index = 50;
        int labour_regulation = 50;
        int renewable_share = 30;
        int energy_import_dependency = 20;
        int fiscal_rule = 0;
    };
    FiscalPolicy policy;
    
    // Dochody i prognozy
    float forecast_deficit_pct = 0.0f;
    int fiscal_rule_cooldown = 0;
    std::array<float, 8> revenue_rates = {15.0f, 23.0f, 10.0f, 8.0f, 19.0f, 6.0f, 3.0f, 2.0f};
    std::array<float, 8> revenue_mld = {120.0f, 85.0f, 45.0f, 28.0f, 62.0f, 18.0f, 12.0f, 8.0f};
    
    std::vector<StrategicProject> projects;
    std::vector<std::string> pending_completed_policies;

    EconomyEngine() {
        reset();
    }

    void reset() {
        sectors = {55, 52, 50, 48};
        sectors_12 = {55, 52, 50, 48, 54, 56, 52, 46, 53, 55, 51, 45};
        budget_alloc_pct = {12.0f, 11.0f, 8.0f, 16.0f, 9.0f, 6.0f, 5.0f, 6.0f, 5.0f, 4.0f, 3.0f, 4.0f, 5.0f, 6.0f};
        active_econ_crisis = EconCrisisId::NONE;
        econ_crisis_turns = 0;
        resources = {42, 48, 40, 44};
        cycle = BusinessCycle::EXPANSION;
        priority = BudgetPriority::BALANCED;
        budget_balance_pct = 0.0f;
        interest_rate_pct = 3.5f;
        credit_rating = 2;
        fx_reserves_mld = 115.0f;
        trade_balance_pct = 1.2f;
        rpp_independent = true;
        budget_turns_left = 4;
        budget_bill_pending = false;
        last_budget_passed = 1;
        tariff_level = 1;
        trade_deals_count = 0;
        embargo_active = false;
        pending_completed_policies.clear();
        projects = {
            {"PROJ_NUC",  "Budowa Elektrowni Jadrowej",     "Energia",        1, 4, 0, 16, false, false, false, "NuclearPowerExpansion", 0.85f},
            {"PROJ_KDP",  "Kolej Duzych Predkosci (KDP)",   "Infrastruktura", 2, 4, 0, 14, false, false, false, "HighSpeedRailNetwork", 0.85f},
            {"PROJ_SEMI", "Dolina Polprzewodnikow i R&D",   "Technologie",    3, 3, 0, 14, false, false, false, "StrategicTechRnDGrants", 0.85f},
            {"PROJ_GRID", "Modernizacja Sieci OZE/Energet.", "Energia",       1, 3, 0, 12, false, false, false, "RenewableGridModernization", 0.85f},
            {"PROJ_IND",  "Centralny Okreg Przemyslowy",    "Przemysl",       0, 4, 0, 15, false, false, false, "HeavyIndustrySubsidies", 0.85f},
            {"PROJ_DEF",  "Krajowy Kompleks Zbrojeniowy",   "Przemysl",       0, 3, 0, 15, false, false, false, "DefenseIndustrialComplex", 0.85f},
            {"PROJ_HYD",  "Program Zielonego Wodoru",       "Energia",        1, 3, 0, 14, false, false, false, "GreenHydrogenProgram", 0.85f},
            {"PROJ_RE",   "Rafineria Ziem Rzadkich",        "Technologie",    3, 4, 0, 15, false, false, false, "SovereignRareEarthRefinery", 0.85f},
            {"PROJ_PORT", "Glebokowodny Port Kontenerowy",  "Infrastruktura", 2, 4, 0, 15, false, false, false, "DeepwaterContainerPort", 0.85f},
            {"PROJ_AI",   "Narodowy Kampus AI i Chmury",    "Technologie",    3, 3, 0, 14, false, false, false, "NationalAIAndCloudCampus", 0.85f},
            {"PROJ_LNG",  "Terminal LNG i Magazyny Gazu",   "Energia",        1, 3, 0, 14, false, false, false, "StrategicGasAndLNGTerminal", 0.85f},
            {"PROJ_BAT",  "Gigafabryka Baterii Litowych",   "Przemysl",       0, 4, 0, 16, false, false, false, "NationalLithiumBatteryGigafactory", 0.85f},
        };
    }

    int industrial_power() const {
        return (sectors[0] + sectors[1] + sectors[2] + sectors[3]) / 4;
    }

    int resource_security() const {
        return (resources[0] + resources[1] + resources[2] + resources[3]) / 4;
    }

    std::string credit_rating_str() const {
        static const char* kRatings[] = {"AAA", "AA", "A", "BBB", "BB", "B", "CCC"};
        return kRatings[std::clamp(credit_rating, 0, 6)];
    }

    std::string priority_name_pl() const {
        switch (priority) {
            case BudgetPriority::INDUSTRY_ENERGY: return "Przemysl i Energia";
            case BudgetPriority::TECH_RD: return "Technologie i R&D";
            case BudgetPriority::INFRASTRUCTURE: return "Infrastruktura i Kolej";
            case BudgetPriority::AUSTERITY: return "Oszczednosci i Dlug";
            default: return "Zrownowazony";
        }
    }

    std::string cycle_name_pl() const {
        switch (cycle) {
            case BusinessCycle::BOOM: return "BOOM GOSPODARCZY";
            case BusinessCycle::EXPANSION: return "STABILNY WZROST";
            case BusinessCycle::STAGNATION: return "SPOWOLNIENIE";
            case BusinessCycle::RECESSION: return "RECESJA";
        }
        return "STABILNY WZROST";
    }

    void step_turn(float gdp, float unemp, float debt, float infl, const std::string& regime_id,
                   const std::vector<std::string>& active_policies, int sanctions = 0, int stability = 75) {
        d4_gdp = std::clamp(gdp, 0.0f, 1.0f);
        d4_unemployment = std::clamp(unemp, 0.0f, 1.0f);
        d4_debt = std::clamp(debt, 0.0f, 2.5f);
        d4_inflation = std::clamp(infl, 0.0f, 1.0f);

        auto has_pol = [&](const std::string& p) {
            for (const auto& ap : active_policies) if (ap == p) return true;
            return false;
        };

        if (has_pol("CentralBankIndependenceAct"))
            rpp_independent = true;

        // Asymetryczne modyfikatory sektorowe z ustroju
        int d_ind = 0, d_en = 0, d_inf = 0, d_tech = 0;
        if (regime_id == "COMMUNIST_STATE" || regime_id == "SOCIALIST_STATE") {
            d_ind += 2; d_tech -= 1;
        } else if (regime_id == "FASCIST_STATE" || regime_id == "MILITARY_JUNTA") {
            d_ind += 1; d_en += 1; d_tech -= 1;
        } else if (regime_id == "PARLIAMENTARY_DEMOCRACY" || regime_id == "PRESIDENTIAL_DEMOCRACY") {
            d_tech += 1;
        }
        if (has_pol("NationalDevelopmentBank")) { d_ind += 1; d_inf += 1; }
        if (has_pol("SpecialEconomicZones")) { d_ind += 1; d_tech += 1; }
        if (has_pol("StrategicTechRnDGrants")) d_tech += 2;
        if (has_pol("NuclearPowerExpansion")) d_en += 2;
        if (has_pol("HighSpeedRailNetwork")) d_inf += 2;
        if (has_pol("DeepwaterContainerPort")) d_inf += 2;
        if (has_pol("NationalAIAndCloudCampus")) d_tech += 2;
        if (has_pol("StrategicGasAndLNGTerminal")) d_en += 2;
        if (has_pol("NationalLithiumBatteryGigafactory")) d_ind += 2;
        if (priority == BudgetPriority::INDUSTRY_ENERGY) { d_ind += 2; d_en += 2; }
        else if (priority == BudgetPriority::TECH_RD) { d_tech += 3; }
        else if (priority == BudgetPriority::INFRASTRUCTURE) { d_inf += 3; }
        else if (priority == BudgetPriority::AUSTERITY) { d_ind -= 1; d_inf -= 1; }

        // 4 Surowce Strategiczne: Ziemie Rzadkie, Gaz/Ropa, Lit/Baterie, Polprzewodniki
        int dr0 = has_pol("SovereignRareEarthRefinery") ? 3 : 0;
        int dr1 = (has_pol("StrategicGasAndLNGTerminal") ? 3 : 0) + (has_pol("NuclearPowerExpansion") ? 1 : 0);
        int dr2 = (has_pol("NationalLithiumBatteryGigafactory") ? 3 : 0) + (has_pol("GreenHydrogenProgram") ? 1 : 0);
        int dr3 = (has_pol("StrategicTechRnDGrants") ? 2 : 0) + (has_pol("NationalAIAndCloudCampus") ? 2 : 0);
        int sanc_res_pen = (sanctions >= 40) ? -2 : ((sanctions >= 15) ? -1 : 0);
        int raw_fund_bonus = has_pol("StrategicMineralRoyalties") ? 1 : 0;
        resources[0] = std::clamp(resources[0] + dr0 + raw_fund_bonus + sanc_res_pen, 5, 100);
        resources[1] = std::clamp(resources[1] + dr1 + raw_fund_bonus + sanc_res_pen, 5, 100);
        resources[2] = std::clamp(resources[2] + dr2 + raw_fund_bonus + sanc_res_pen, 5, 100);
        resources[3] = std::clamp(resources[3] + dr3 + raw_fund_bonus + sanc_res_pen, 5, 100);

        float eff_infl = has_pol("ConsumerRights") ? (d4_inflation * 0.55f) : d4_inflation;
        // Bilans handlowy (%) i rezerwy walutowe (mld)
        float tariff_tb = (tariff_level == 2) ? 1.4f : (tariff_level == 0 ? -0.6f : 0.3f);
        float deals_tb = std::min(3.5f, trade_deals_count * 0.65f);
        float embargo_tb = embargo_active ? -2.2f : 0.0f;
        float tb = (industrial_power() - 50) * 0.08f
                 + (has_pol("DeepwaterContainerPort") ? 1.8f : 0.0f)
                 + (has_pol("IndustrialExportCredits") ? 1.4f : 0.0f)
                 + (has_pol("StrategicTradeProtectionTariffs") ? 0.8f : 0.0f)
                 + tariff_tb + deals_tb + embargo_tb
                 - sanctions * 0.06f
                 - eff_infl * 2.5f;
        trade_balance_pct = std::clamp(tb, -14.0f, 14.0f);

        float fx_delta = trade_balance_pct * 1.4f - (rpp_independent ? 0.0f : 2.2f) - sanctions * 0.05f + (has_pol("StrategicForeignExchangeReserve") ? 2.5f : 0.0f);
        fx_reserves_mld = std::clamp(fx_reserves_mld + fx_delta, 8.0f, 450.0f);

        // Rating Kredytowy (AAA=0 .. CCC=6)
        float rating_score = 72.0f
            + (d4_gdp - 0.50f) * 35.0f
            - d4_debt * 28.0f
            - eff_infl * 24.0f
            + (fx_reserves_mld - 80.0f) * 0.12f
            + trade_balance_pct * 1.1f
            + (stability - 60) * 0.25f
            - sanctions * 0.35f
            + (rpp_independent ? 8.0f : -10.0f)
            + (has_pol("FiscalStabilityAnchorRule") ? 10.0f : 0.0f)
            + (has_pol("SovereignCreditRatingDefenseFund") ? 6.0f : 0.0f)
            + (last_budget_passed ? 4.0f : -12.0f);
        if (rating_score >= 86.0f) credit_rating = 0;      // AAA
        else if (rating_score >= 74.0f) credit_rating = 1; // AA
        else if (rating_score >= 62.0f) credit_rating = 2; // A
        else if (rating_score >= 48.0f) credit_rating = 3; // BBB
        else if (rating_score >= 34.0f) credit_rating = 4; // BB
        else if (rating_score >= 20.0f) credit_rating = 5; // B
        else credit_rating = 6;                            // CCC

        int active_proj_cnt = 0;
        for (const auto& pr : projects) if (pr.active) active_proj_cnt++;
        float spread = credit_rating * 0.65f;
        float rpp_base = rpp_independent ? (1.8f + d4_inflation * 7.2f) : (1.2f + d4_inflation * 3.5f);
        interest_rate_pct = std::clamp(rpp_base + d4_debt * 3.0f + spread, 0.5f, 18.0f);

        float prio_cost = (priority == BudgetPriority::AUSTERITY) ? -1.4f : (priority == BudgetPriority::BALANCED ? 0.0f : 0.8f);
        float debt_service_drag = d4_debt * (interest_rate_pct * 0.35f);
        budget_balance_pct = std::clamp((d4_gdp - 0.50f) * 8.0f - debt_service_drag - active_proj_cnt * 0.55f - prio_cost + (has_pol("FiscalStabilityAnchorRule") ? 1.1f : 0.0f), -14.0f, 8.0f);

        // Postep zatwierdzonych projektow inwestycyjnych (wielofazowy)
        int construction_jobs_cnt = 0;
        for (auto& pr : projects) {
            if (pr.active && !pr.completed) {
                if (pr.phase == 0) pr.phase = 2;
                if (pr.phase == 2) {
                    pr.progress_turns++;
                    construction_jobs_cnt++;
                    sectors[pr.sector_idx] = std::clamp(sectors[pr.sector_idx] + 3, 0, 100);
                    if (pr.progress_turns >= pr.total_turns) {
                        // Przejscie do Fazy 2 (przelom/decyzja finalizacyjna gracza)
                        pr.phase = 3;
                    }
                }
            }
        }
        (void)construction_jobs_cnt;

        int base_drift = (d4_gdp >= 0.65f) ? 1 : ((d4_gdp < 0.40f) ? -1 : 0);
        int res_drag = (resource_security() < 25) ? -1 : 0;
        sectors[0] = std::clamp(sectors[0] + base_drift + d_ind + res_drag, 10, 100);
        sectors[1] = std::clamp(sectors[1] + base_drift + d_en + res_drag, 10, 100);
        sectors[2] = std::clamp(sectors[2] + base_drift + d_inf, 10, 100);
        sectors[3] = std::clamp(sectors[3] + base_drift + d_tech + res_drag, 10, 100);
        sectors_12[0] = sectors[0];
        sectors_12[1] = sectors[1];
        sectors_12[2] = sectors[2];
        sectors_12[3] = sectors[3];
        for (int s = 4; s < 12; ++s)
            sectors_12[s] = std::clamp(sectors_12[s] + base_drift + (budget_alloc_pct[s % 14] > 7.0f ? 1 : 0), 10, 100);

        step_economic_crises(sanctions);

        // Cykl koniunkturalny
        float macro_score = d4_gdp - 0.5f * d4_unemployment - 0.3f * d4_debt +
                            ((sectors[0] + sectors[1] + sectors[2] + sectors[3]) / 400.0f) * 0.25f +
                            (rpp_independent ? 0.0f : 0.03f) - sanctions * 0.002f;
        if (macro_score >= 0.68f) cycle = BusinessCycle::BOOM;
        else if (macro_score >= 0.48f) cycle = BusinessCycle::EXPANSION;
        else if (macro_score >= 0.34f) cycle = BusinessCycle::STAGNATION;
        else cycle = BusinessCycle::RECESSION;

        if (budget_turns_left > 0) budget_turns_left--;
    }

    static const char* budget_category_name(int idx) {
        static const char* kNames[14] = {
            "Zdrowie", "Edukacja", "Obrona", "Socjal", "Infrastruktura", "Energia", "Nauka/R&D",
            "Bezpieczenstwo", "Administracja", "Rolnictwo", "Kultura", "Srodowisko", "Obsluga Dlugu", "Rezerwy"
        };
        return kNames[std::clamp(idx, 0, 13)];
    }

    static const char* econ_crisis_name(EconCrisisId c) {
        switch (c) {
            case EconCrisisId::DEBT_SPIRAL: return "Spirala Dlugu";
            case EconCrisisId::CURRENCY_CRASH: return "Krach Walutowy";
            case EconCrisisId::STAGFLATION: return "Stagflacja";
            case EconCrisisId::ENERGY_SHOCK: return "Szok Energetyczny";
            case EconCrisisId::BANKING_FREEZE: return "Zamrozenie Kredytu";
            case EconCrisisId::TRADE_EMBARGO: return "Embargo Handlowe";
            case EconCrisisId::SUPPLY_CHAIN_BREAK: return "Zerwanie Lancuchow Dostaw";
            case EconCrisisId::LABOR_STRIKE_WAVE: return "Fala Strajkow";
            case EconCrisisId::TECH_BRAIN_DRAIN: return "Drenaz Mozgow";
            default: return "Brak kryzysu";
        }
    }

    bool adjust_budget_category(int cat_idx, float delta_pct) {
        if (cat_idx < 0 || cat_idx >= 13) return false;
        static constexpr float kBase[14] = {12.0f, 11.0f, 8.0f, 16.0f, 9.0f, 6.0f, 5.0f, 6.0f, 5.0f, 4.0f, 3.0f, 4.0f, 5.0f, 6.0f};
        float min_v = kBase[cat_idx] * 0.60f;
        float max_v = kBase[cat_idx] * 1.40f;
        float new_v = std::clamp(budget_alloc_pct[cat_idx] + delta_pct, min_v, max_v);
        float diff = new_v - budget_alloc_pct[cat_idx];
        if (std::fabs(diff) < 0.01f) return false;
        if (budget_alloc_pct[13] - diff < 1.0f || budget_alloc_pct[13] - diff > 25.0f) return false;
        budget_alloc_pct[cat_idx] = new_v;
        budget_alloc_pct[13] -= diff;
        return true;
    }

    void step_economic_crises(int sanctions) {
        if (active_econ_crisis == EconCrisisId::NONE) {
            if (d4_debt > 0.72f && credit_rating >= 4) active_econ_crisis = EconCrisisId::DEBT_SPIRAL;
            else if (fx_reserves_mld < 35.0f) active_econ_crisis = EconCrisisId::CURRENCY_CRASH;
            else if (d4_inflation > 0.45f && d4_gdp < 0.42f) active_econ_crisis = EconCrisisId::STAGFLATION;
            else if (sectors_12[1] < 32) active_econ_crisis = EconCrisisId::ENERGY_SHOCK;
            else if (sectors_12[0] < 30 || sectors_12[4] < 30) active_econ_crisis = EconCrisisId::SUPPLY_CHAIN_BREAK;
            else if (sanctions > 55) active_econ_crisis = EconCrisisId::TRADE_EMBARGO;
            if (active_econ_crisis != EconCrisisId::NONE) econ_crisis_turns = 3;
        } else {
            econ_crisis_turns--;
            // N4: Lancuchy kryzysowe
            if (econ_crisis_turns <= 0) {
                if (active_econ_crisis == EconCrisisId::ENERGY_SHOCK && d4_inflation > 0.35f) {
                    active_econ_crisis = EconCrisisId::STAGFLATION;
                    econ_crisis_turns = 2;
                } else if (active_econ_crisis == EconCrisisId::DEBT_SPIRAL && credit_rating >= 5) {
                    active_econ_crisis = EconCrisisId::BANKING_FREEZE;
                    econ_crisis_turns = 2;
                } else if (active_econ_crisis == EconCrisisId::CURRENCY_CRASH && trade_balance_pct < -2.0f) {
                    active_econ_crisis = EconCrisisId::SUPPLY_CHAIN_BREAK;
                    econ_crisis_turns = 2;
                } else {
                    active_econ_crisis = EconCrisisId::NONE;
                }
            }
        }
    }

    std::vector<std::string> serialize_lines() const {
        std::vector<std::string> out;
        out.push_back("econ|" + std::to_string(sectors[0]) + "|" + std::to_string(sectors[1]) + "|" +
                      std::to_string(sectors[2]) + "|" + std::to_string(sectors[3]) + "|" +
                      std::to_string(static_cast<int>(cycle)) + "|" + std::to_string(budget_turns_left) + "|" +
                      std::to_string(last_budget_passed) + "|" + std::to_string(static_cast<int>(priority)) + "|" +
                      std::to_string(credit_rating) + "|" + std::to_string(fx_reserves_mld) + "|" +
                      std::to_string(trade_balance_pct) + "|" + std::to_string(rpp_independent ? 1 : 0) + "|" +
                      std::to_string(resources[0]) + "|" + std::to_string(resources[1]) + "|" +
                      std::to_string(resources[2]) + "|" + std::to_string(resources[3]));
        for (const auto& pr : projects) {
            out.push_back("eproj|" + pr.id + "|" + std::to_string(pr.progress_turns) + "|" +
                          std::to_string(pr.approved_by_sejm ? 1 : 0) + "|" +
                          std::to_string(pr.active ? 1 : 0) + "|" + std::to_string(pr.completed ? 1 : 0) + "|" +
                          std::to_string(pr.phase) + "|" + std::to_string(pr.phase_event_choice));
        }
        std::string b_line = "ebudget";
        for (float bv : budget_alloc_pct) b_line += "|" + std::to_string(bv);
        out.push_back(b_line);
        std::string s_line = "esec12";
        for (int sv : sectors_12) s_line += "|" + std::to_string(sv);
        s_line += "|" + std::to_string(static_cast<int>(active_econ_crisis)) + "|" + std::to_string(econ_crisis_turns);
        out.push_back(s_line);
        out.push_back("etrade|" + std::to_string(tariff_level) + "|" + std::to_string(trade_deals_count) + "|" +
                      std::to_string(embargo_active ? 1 : 0));
        return out;
    }

    std::string tariff_name_pl() const {
        if (tariff_level == 0) return "Otwarte (Wolny Handel)";
        if (tariff_level == 2) return "Ochronne (Wysokie Cla)";
        return "Umiarkowane (Standard)";
    }

    void cycle_tariff() { tariff_level = (tariff_level + 1) % 3; }

    bool sign_trade_deal() {
        if (trade_deals_count >= 8) return false;
        trade_deals_count++;
        trade_balance_pct = std::clamp(trade_balance_pct + 0.65f, -14.0f, 14.0f);
        fx_reserves_mld = std::clamp(fx_reserves_mld + 4.0f, 8.0f, 450.0f);
        return true;
    }

    void toggle_embargo() { embargo_active = !embargo_active; }

    std::string budget_impact_summary() const {
        float growth_est = (budget_alloc_pct[2] + budget_alloc_pct[8] + budget_alloc_pct[9] - 18.0f) * 0.12f;
        float soc_infl = (budget_alloc_pct[3] + budget_alloc_pct[0] - 25.0f) * 0.08f;
        float tariff_gdp = (tariff_level == 0) ? 0.4f : (tariff_level == 2 ? -0.3f : 0.0f);
        char buf[160];
        std::snprintf(buf, sizeof(buf), "Wplyw budzetu: PKB %+.2f%% | Inflacja %+.2f%% | Umowy: %d | Embargo: %s",
                      growth_est + tariff_gdp + trade_deals_count * 0.15f, soc_infl,
                      trade_deals_count, embargo_active ? "TAK" : "NIE");
        return std::string(buf);
    }

    bool deserialize_line(const std::string& ln) {
        if (ln.rfind("econ|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, s0, s1, s2, s3, cyc, bt, lbp, pr_s, cr, fx, tb, rpp, r0, r1, r2, r3;
            std::getline(ss, tag, '|'); std::getline(ss, s0, '|'); std::getline(ss, s1, '|');
            std::getline(ss, s2, '|'); std::getline(ss, s3, '|'); std::getline(ss, cyc, '|');
            std::getline(ss, bt, '|'); std::getline(ss, lbp, '|'); std::getline(ss, pr_s, '|');
            std::getline(ss, cr, '|'); std::getline(ss, fx, '|'); std::getline(ss, tb, '|');
            std::getline(ss, rpp, '|'); std::getline(ss, r0, '|'); std::getline(ss, r1, '|');
            std::getline(ss, r2, '|'); std::getline(ss, r3, '|');
            if (!s0.empty()) sectors[0] = std::clamp(std::atoi(s0.c_str()), 10, 100);
            if (!s1.empty()) sectors[1] = std::clamp(std::atoi(s1.c_str()), 10, 100);
            if (!s2.empty()) sectors[2] = std::clamp(std::atoi(s2.c_str()), 10, 100);
            if (!s3.empty()) sectors[3] = std::clamp(std::atoi(s3.c_str()), 10, 100);
            if (!cyc.empty()) cycle = static_cast<BusinessCycle>(std::clamp(std::atoi(cyc.c_str()), 0, 3));
            if (!bt.empty()) budget_turns_left = std::clamp(std::atoi(bt.c_str()), 0, 8);
            if (!lbp.empty()) last_budget_passed = std::atoi(lbp.c_str());
            if (!pr_s.empty()) priority = static_cast<BudgetPriority>(std::clamp(std::atoi(pr_s.c_str()), 0, 4));
            if (!cr.empty()) credit_rating = std::clamp(std::atoi(cr.c_str()), 0, 6);
            if (!fx.empty()) fx_reserves_mld = std::clamp(static_cast<float>(std::atof(fx.c_str())), 8.0f, 450.0f);
            if (!tb.empty()) trade_balance_pct = std::clamp(static_cast<float>(std::atof(tb.c_str())), -14.0f, 14.0f);
            if (!rpp.empty()) rpp_independent = (std::atoi(rpp.c_str()) != 0);
            if (!r0.empty()) resources[0] = std::clamp(std::atoi(r0.c_str()), 5, 100);
            if (!r1.empty()) resources[1] = std::clamp(std::atoi(r1.c_str()), 5, 100);
            if (!r2.empty()) resources[2] = std::clamp(std::atoi(r2.c_str()), 5, 100);
            if (!r3.empty()) resources[3] = std::clamp(std::atoi(r3.c_str()), 5, 100);
            return true;
        }
        if (ln.rfind("eproj|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, pid, pt, app, act, cmp, ph, phc;
            std::getline(ss, tag, '|'); std::getline(ss, pid, '|'); std::getline(ss, pt, '|');
            std::getline(ss, app, '|'); std::getline(ss, act, '|'); std::getline(ss, cmp, '|');
            std::getline(ss, ph, '|'); std::getline(ss, phc, '|');
            for (auto& pr : projects) {
                if (pr.id == pid) {
                    if (!pt.empty()) pr.progress_turns = std::clamp(std::atoi(pt.c_str()), 0, pr.total_turns);
                    if (!app.empty()) pr.approved_by_sejm = (std::atoi(app.c_str()) != 0);
                    if (!act.empty()) pr.active = (std::atoi(act.c_str()) != 0);
                    if (!cmp.empty()) pr.completed = (std::atoi(cmp.c_str()) != 0);
                    if (!ph.empty()) pr.phase = std::clamp(std::atoi(ph.c_str()), 0, 4);
                    else pr.phase = pr.completed ? 4 : (pr.active ? 2 : 0);
                    if (!phc.empty()) pr.phase_event_choice = std::clamp(std::atoi(phc.c_str()), 0, 3);
                    break;
                }
            }
            return true;
        }
        if (ln.rfind("ebudget|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, tok;
            std::getline(ss, tag, '|');
            for (int i = 0; i < 14 && std::getline(ss, tok, '|'); ++i) {
                if (!tok.empty()) budget_alloc_pct[i] = std::clamp(static_cast<float>(std::atof(tok.c_str())), 0.5f, 40.0f);
            }
            return true;
        }
        if (ln.rfind("esec12|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, tok;
            std::getline(ss, tag, '|');
            for (int i = 0; i < 12 && std::getline(ss, tok, '|'); ++i) {
                if (!tok.empty()) sectors_12[i] = std::clamp(std::atoi(tok.c_str()), 10, 100);
            }
            if (std::getline(ss, tok, '|') && !tok.empty())
                active_econ_crisis = static_cast<EconCrisisId>(std::clamp(std::atoi(tok.c_str()), 0, 9));
            if (std::getline(ss, tok, '|') && !tok.empty())
                econ_crisis_turns = std::clamp(std::atoi(tok.c_str()), 0, 10);
            return true;
        }
        if (ln.rfind("etrade|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, tl, td, emb;
            std::getline(ss, tag, '|'); std::getline(ss, tl, '|'); std::getline(ss, td, '|'); std::getline(ss, emb, '|');
            if (!tl.empty()) tariff_level = std::clamp(std::atoi(tl.c_str()), 0, 2);
            if (!td.empty()) trade_deals_count = std::clamp(std::atoi(td.c_str()), 0, 12);
            if (!emb.empty()) embargo_active = (std::atoi(emb.c_str()) != 0);
            return true;
        }
        return false;
    }

    struct MacroWriteback {
        float gdp_delta = 0.0f;
        float debt_delta = 0.0f;
        float inflation_delta = 0.0f;
        float unemployment_delta = 0.0f;
    };

    MacroWriteback compute_macro_writeback() const {
        MacroWriteback wb;
        // 1. GDP: business cycle + 12-sector average + R&D/Infra/Energy budget + crisis drag
        float sec_avg = 0.0f;
        for (int s : sectors_12) sec_avg += static_cast<float>(s);
        sec_avg /= 12.0f;
        float cycle_gdp = (cycle == BusinessCycle::BOOM) ? 0.012f
                        : (cycle == BusinessCycle::EXPANSION ? 0.004f
                        : (cycle == BusinessCycle::STAGNATION ? -0.005f : -0.016f));
        float growth_alloc = (budget_alloc_pct[4] + budget_alloc_pct[5] + budget_alloc_pct[6]) - 20.0f;
        wb.gdp_delta = cycle_gdp + (sec_avg - 52.0f) * 0.0003f + growth_alloc * 0.0008f;
        if (sectors_12[0] < 30 || sectors_12[1] < 30 || sectors_12[4] < 30) wb.gdp_delta -= 0.010f;
        if (active_econ_crisis != EconCrisisId::NONE) wb.gdp_delta -= 0.018f;
        wb.gdp_delta = std::clamp(wb.gdp_delta, -0.05f, 0.05f);

        // 2. Debt: budget balance + debt spiral crisis + debt service allocation
        wb.debt_delta = (-budget_balance_pct) * 0.0025f;
        if (active_econ_crisis == EconCrisisId::DEBT_SPIRAL) wb.debt_delta += 0.025f;
        wb.debt_delta = std::clamp(wb.debt_delta, -0.05f, 0.05f);

        // 3. Inflation: RPP interest rate stance + RPP independence + energy/stagflation shock
        wb.inflation_delta = (3.5f - interest_rate_pct) * 0.0035f + (rpp_independent ? 0.0f : 0.012f);
        if (active_econ_crisis == EconCrisisId::STAGFLATION || active_econ_crisis == EconCrisisId::ENERGY_SHOCK)
            wb.inflation_delta += 0.020f;
        wb.inflation_delta = std::clamp(wb.inflation_delta, -0.04f, 0.05f);

        // 4. Unemployment: cycle + strike wave + labor/industry sectors
        wb.unemployment_delta = (cycle == BusinessCycle::BOOM) ? -0.012f
                              : (cycle == BusinessCycle::RECESSION ? 0.016f : 0.0f);
        if (active_econ_crisis == EconCrisisId::LABOR_STRIKE_WAVE) wb.unemployment_delta += 0.018f;
        wb.unemployment_delta = std::clamp(wb.unemployment_delta, -0.04f, 0.04f);
        return wb;
    }
    
    void apply_one_off_spend_pct(float pct) {
        budget_balance_pct = std::clamp(budget_balance_pct - pct, -14.0f, 8.0f);
    }
    
    bool adjust_revenue_rate(int idx, float delta) {
        if (idx < 0 || idx >= 8) return false;
        if (fiscal_rule_cooldown > 0) return false;
        revenue_rates[idx] = std::clamp(revenue_rates[idx] + delta, 0.0f, 50.0f);
        fiscal_rule_cooldown = 3;
        recalc_revenues();
        return true;
    }
    
    void recalc_revenues() {
        float total = 0.0f;
        for (float r : revenue_mld) total += r;
        forecast_deficit_pct = std::clamp((d4_debt * 100.0f) - (total * 0.01f), -15.0f, 25.0f);
    }
    void recompute_forecast() {
        recalc_revenues();
    }
    void cycle_fiscal_stance() {
        policy.stance = static_cast<FiscalStance>((static_cast<int>(policy.stance) + 1) % 3);
    }
    void cycle_fiscal_rule() {
        policy.fiscal_rule = (policy.fiscal_rule + 1) % 4;
    }
    static std::string fiscal_rule_name_pl(int rule) {
        static const char* names[] = {"Brak reguły", "Reguła wydatkowa", "Limit deficytu 3%", "Złoty standard"};
        return names[std::clamp(rule, 0, 3)];
    }
    int fiscal_rule = 0;
    void cycle_min_wage(int dir) {}
    void cycle_labour_regulation(int dir) {}
    void cycle_renewable_share(int dir) {}
    void apply_regional_aggregates(float effective_output_avg, float avg_infra, const std::array<int, 4>& resource_avgs, float security_cost_pct) {}
    float forecast_gdp_pct = 0.0f;
    float forecast_inflation_pct = 0.0f;
    bool fiscal_rule_breached = false;
    
    static const char* revenue_source_name(int idx) {
        static const char* names[8] = {
            "PIT", "CIT", "VAT", "Akcyza", "Skladki ZUS", "Opłaty celne", "Dochody majatkowe", "Inne"
        };
        return names[std::clamp(idx, 0, 7)];
    }
    
    std::string revenue_total_label() const {
        float total = 0.0f;
        for (float r : revenue_mld) total += r;
        return std::to_string(static_cast<int>(total)) + " mld PLN";
    }
};

} // namespace d4gse::econ
