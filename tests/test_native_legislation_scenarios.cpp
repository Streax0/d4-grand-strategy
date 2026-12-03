#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
#include "d4gse_parliament.hpp"

using namespace d4gse;

static std::vector<engine::LiveParty> make_test_parties() {
    std::vector<engine::LiveParty> v;
    engine::LiveParty p0; p0.ptr = 0x10000; p0.guiname = "Partia Rzadzaca"; p0.status = 0; p0.members = 220;
    p0.r = 200; p0.g = 50; p0.b = 50; p0.avg_social = 0.4f; p0.avg_liberal = 0.2f; p0.voter_sample = 40;
    engine::LiveParty p1; p1.ptr = 0x10100; p1.guiname = "Centrum Ludowe"; p1.status = 2; p1.members = 120;
    p1.r = 50; p1.g = 170; p1.b = 70; p1.avg_social = 0.1f; p1.avg_liberal = 0.0f; p1.voter_sample = 40;
    engine::LiveParty p2; p2.ptr = 0x10200; p2.guiname = "Prawica Narodowa"; p2.status = 2; p2.members = 140;
    p2.r = 40; p2.g = 80; p2.b = 210; p2.avg_social = -0.6f; p2.avg_liberal = -0.5f; p2.voter_sample = 40;
    engine::LiveParty p3; p3.ptr = 0x10300; p3.guiname = "Lewica Zielona"; p3.status = 2; p3.members = 90;
    p3.r = 160; p3.g = 60; p3.b = 180; p3.avg_social = 0.7f; p3.avg_liberal = 0.6f; p3.voter_sample = 40;
    v.push_back(p0); v.push_back(p1); v.push_back(p2); v.push_back(p3);
    return v;
}

static void setup_chamber(parl::ParliamentEngine& eng, const std::string& country_name, int turn, bool auto_save = true) {
    eng.country = country_name;
    eng.turn = turn;
    eng.campaign_seed = 0x123456u;
    eng.build_chamber_from_parties(make_test_parties(), 1, false, auto_save, false, nullptr, true);
    eng.initialized = true;
}

int main() {
    engine::GameBridge bridge;
    bridge.init();

    // Scenario A & C: Vanilla policy PASS
    {
        parl::ParliamentEngine eng;
        setup_chamber(eng, "Poland", 2);
        engine::LivePolicy lp;
        lp.ptr = 0x20000;
        lp.name = "StateHealthService";
        lp.active = 1;
        lp.val = 0.0f;
        lp.targ = 0.65f;
        lp.imp = 0.0f;
        lp.impl_turns = 4;

        eng.tracked[lp.name] = {lp.name, lp.ptr, 4, 0, 0.0f, 0.0f, 0.0f, true};
        eng.stage_or_queue_bill(lp, parl::BillType::NEW_POLICY, 0.0f, 0.65f, 12, true);
        assert(eng.bills.size() == 1);
        assert(!eng.bills[0].staged_draft);
        assert(eng.bills[0].original_impl_turns == 4);

        auto res = eng.execute_vote(eng.bills[0], parl::MajorityRule::SIMPLE, false);
        assert(res.valid && res.passed);
        assert(eng.history.size() == 1 && eng.history[0].passed);

        auto& tr = eng.tracked[lp.name];
        tr.pending_sejm = false;
        tr.committed_active = 1;
        tr.committed_val = eng.bills[0].target_slider;
        tr.committed_targ = eng.bills[0].target_slider;
        eng.bills.erase(eng.bills.begin());
        assert(tr.committed_active == 1);
        assert(std::fabs(tr.committed_val - 0.65f) < 1e-4f);
        assert(eng.bills.empty());
    }

    // Scenario B & D: Mod policy FAIL (veto under 2/3 supermajority or opposition coalition)
    {
        parl::ParliamentEngine eng;
        setup_chamber(eng, "Poland", 3);
        // Make gov_lead a minority so bill fails
        eng.parties[0].seats = 140;
        eng.parties[1].seats = 110;
        eng.parties[2].seats = 130;
        eng.parties[3].seats = 80;
        eng.rebuild_mps();

        engine::LivePolicy mod_lp;
        mod_lp.ptr = 0x20100;
        mod_lp.name = "d4gse_sovereign_wealth_fund";
        mod_lp.active = 1;
        mod_lp.val = 0.0f;
        mod_lp.targ = 0.50f;
        mod_lp.impl_turns = 6;

        eng.tracked[mod_lp.name] = {mod_lp.name, mod_lp.ptr, 6, 0, 0.0f, 0.0f, 0.0f, true};
        eng.stage_or_queue_bill(mod_lp, parl::BillType::NEW_POLICY, 0.0f, 0.50f, 15, true);
        auto res = eng.execute_vote(eng.bills[0], parl::MajorityRule::TWO_THIRDS, false);
        assert(res.valid && !res.passed);
        assert(eng.tracked[mod_lp.name].committed_active == 0);
        int refund = std::max(0, eng.bills[0].pc_spent - 3);
        assert(refund == 12);
    }

    // Scenario E: Coalition formation & cost preservation
    {
        parl::ParliamentEngine eng;
        setup_chamber(eng, "Poland", 4);
        eng.parties[0].seats = 190;
        eng.parties[1].seats = 96; // cost = clamp(8 + 96/12, 10, 22) = 16
        eng.parties[2].seats = 110;
        eng.parties[3].seats = 64;
        eng.parties[1].status = parl::PartyStatus::OPPOSITION;
        eng.parties[2].status = parl::PartyStatus::OPPOSITION;
        eng.parties[3].status = parl::PartyStatus::OPPOSITION;
        eng.rebuild_mps();

        int expected_cost = std::clamp(8 + eng.parties[1].seats / 12, 10, 22);
        assert(expected_cost == 16);
        assert(eng.government_seats() == 190);

        // Simulate coalition cost check without live exe_base
        // (GameBridge.get_pc() returns 0 when exe_base==0, so form_or_break_coalition rejects cleanly)
        std::string msg;
        bool low_pc_ok = eng.form_or_break_coalition(1, bridge, msg);
        assert(!low_pc_ok);
        assert(eng.parties[1].status == parl::PartyStatus::OPPOSITION);

        // Manually verify coalition status toggle + vote arithmetic
        eng.parties[1].status = parl::PartyStatus::COALITION;
        assert(eng.government_seats() == 286);

        engine::LivePolicy lp;
        lp.ptr = 0x20200; lp.name = "CarbonTax"; lp.active = 1; lp.targ = 0.40f; lp.impl_turns = 2;
        eng.stage_or_queue_bill(lp, parl::BillType::NEW_POLICY, 0.0f, 0.40f, 10, true);
        auto res = eng.execute_vote(eng.bills[0], parl::MajorityRule::ABS_MAJORITY, false);
        assert(res.valid && res.passed);
        assert(eng.government_seats() == 286);
    }

    // Scenario F: Multiple sequential proposals (NEW, AMEND, REPEAL) without interference
    {
        parl::ParliamentEngine eng;
        setup_chamber(eng, "Poland", 5);
        engine::LivePolicy p1{0x21000, "PoliceForce", 1, 0.0f, 0.7f, 0.0f, 2};
        engine::LivePolicy p2{0x21100, "IncomeTax", 1, 0.4f, 0.8f, 1.0f, 1};
        engine::LivePolicy p3{0x21200, "TollRoads", 1, 0.5f, 0.5f, 1.0f, 2};

        eng.tracked[p1.name] = {p1.name, p1.ptr, 2, 0, 0.0f, 0.0f, 0.0f, true};
        eng.tracked[p2.name] = {p2.name, p2.ptr, 1, 1, 0.4f, 0.4f, 1.0f, true};
        eng.tracked[p3.name] = {p3.name, p3.ptr, 2, 1, 0.5f, 0.5f, 1.0f, true};

        eng.stage_or_queue_bill(p1, parl::BillType::NEW_POLICY, 0.0f, 0.7f, 10, true);
        eng.stage_or_queue_bill(p2, parl::BillType::AMEND_POLICY, 0.4f, 0.8f, 5, true);
        eng.stage_or_queue_bill(p3, parl::BillType::REPEAL_POLICY, 0.5f, 0.0f, 8, true);
        // Updating same policy does not duplicate
        eng.stage_or_queue_bill(p2, parl::BillType::AMEND_POLICY, 0.4f, 0.9f, 2, true);
        assert(eng.bills.size() == 3);
        assert(std::fabs(eng.bills[1].target_slider - 0.9f) < 1e-4f);
        assert(eng.bills[1].pc_spent == 7);
    }

    // Scenario G: Save and Load state preservation
    {
        parl::ParliamentEngine saver;
        setup_chamber(saver, "TestSaveCountry", 7);
        saver.parties[1].status = parl::PartyStatus::COALITION;
        saver.selected_rule = parl::MajorityRule::ABS_MAJORITY;

        engine::LivePolicy lp{0x22000, "UniversityGrants", 1, 0.0f, 0.75f, 0.0f, 3};
        saver.tracked[lp.name] = {lp.name, lp.ptr, 3, 0, 0.0f, 0.0f, 0.0f, true};
        saver.stage_or_queue_bill(lp, parl::BillType::NEW_POLICY, 0.0f, 0.75f, 11, true);
        saver.execute_vote(saver.bills[0], parl::MajorityRule::SIMPLE, false);
        assert(!saver.mps.empty() && !saver.mps[0].constituency.empty());
        assert(saver.history.size() == 1);
        saver.save_state();

        parl::ParliamentEngine loader;
        setup_chamber(loader, "TestSaveCountry", 7, false);
        std::vector<engine::LivePolicy> live_pols = {lp};
        bool restored = loader.try_restore_saved_state(7, &live_pols);
        assert(restored);
        assert(loader.parties[1].status == parl::PartyStatus::COALITION);
        assert(loader.selected_rule == parl::MajorityRule::ABS_MAJORITY);
        assert(loader.bills.size() == 1);
        assert(loader.bills[0].policy_id == "UniversityGrants");
        assert(loader.bills[0].sim_ptr == 0x22000);
        assert(std::fabs(loader.bills[0].target_slider - 0.75f) < 1e-4f);
        assert(loader.tracked.count("UniversityGrants") == 1);
        assert(loader.tracked["UniversityGrants"].original_impl_turns == 3);
        assert(loader.tracked["UniversityGrants"].pending_sejm == true);
        assert(loader.tracked["UniversityGrants"].ptr == 0x22000);
        assert(loader.history.size() == 1);
        assert(loader.history[0].passed == saver.history[0].passed);
    }

    // Scenario H: Election 0% threshold + exact vote share allocation + happiness penalty
    {
        parl::ParliamentEngine pe;
        pe.country = "Polska";
        pe.electoral_system = parl::ElectoralSystem::DHONDT;
        pe.terms_served = 2;
        pe.failed_gov_bills = 3;
        assert(pe.get_election_happiness_penalty() > 0.10f);

        std::vector<engine::LiveParty> lp = {
            {0x1001, "GovParty", 0, 100, 420, 0, 50, 180, 90, 0.0f, 0.0f, 0.0f, 0},
            {0x1002, "OppMain",  2, 100, 450, 1, 200, 70, 70, 0.0f, 0.0f, 0.0f, 0},
            {0x1003, "TinyParty",2, 100, 30,  2, 70, 120, 220, 0.0f, 0.0f, 0.0f, 0},
        };
        engine::ElectionOutcomeInfo e_info{2, 420, 480, 900, 0, 0x1003};
        pe.build_chamber_from_parties(lp, 16, false, false, true, &e_info, false);
        assert(pe.total_seats == 460);
        // 5% threshold: TinyParty (30/900 = 3.3%) gets 0 seats under strict D'Hondt 5%
        assert(pe.parties[2].seats == 0);
        // Coalition partner synced from game ptr
        assert(pe.parties[2].status == parl::PartyStatus::COALITION);
        assert(pe.last_player_vote_pct > 45.0f && pe.last_player_vote_pct < 48.0f);
    }

    // Scenario I: Rescue Coalition after election loss (win & surrender)
    {
        parl::ParliamentEngine pe;
        pe.country = "Polska";
        pe.electoral_system = parl::ElectoralSystem::DHONDT;
        pe.initialized = true;
        std::vector<engine::LiveParty> lp = {
            {0x2001, "GovParty", 0, 100, 380, 0, 50, 180, 90, 0.0f, 0.0f, 0.0f, 0},
            {0x2002, "OppBig",   2, 100, 420, 1, 200, 70, 70, 0.0f, 0.0f, 0.0f, 0},
            {0x2003, "Kingmaker",2, 100, 200, 2, 70, 120, 220, 0.0f, 0.0f, 0.0f, 0},
        };
        engine::ElectionOutcomeInfo lost{3, 380, 620, 1000, 0, 0};
        bool can_rescue = pe.prepare_rescue_coalition(lp, lost, 16);
        assert(can_rescue);
        assert(pe.rescue_state == parl::RescueState::NEGOTIATING);
        assert(!pe.rescue_offers.empty());
        pe.surrender_rescue_coalition();
        assert(pe.rescue_state == parl::RescueState::RESOLVED_LOSS);
    }

    // Scenario J: Phase 3 RegimeEngine INI, 5x3 equations, hysteresis & schema=3 round-trip
    {
        d4gse::regime::RegimeEngine re;
        bool loaded = re.load_regimes_ini("data/regimes/regimes.ini");
        assert(loaded);
        assert(re.registry.size() >= 10);
        re.init_for_country("Polska");
        assert(re.current_regime_id == "PARLIAMENTARY_DEMOCRACY");

        d4gse::regime::TurnTelemetry bad_tel;
        bad_tel.approval = 0.15f;
        bad_tel.unemployment = 0.85f;
        bad_tel.gdp = 0.15f;
        bad_tel.corruption = 0.80f;
        bad_tel.gov_collapsed = true;
        for (int t = 0; t < 5; ++t) re.step_turn(bad_tel);
        assert(re.coup_risk >= 0 && re.coup_risk <= 100);
        assert(re.revolution_risk >= 0 && re.revolution_risk <= 100);
        assert(re.crisis_stage >= d4gse::regime::CrisisStage::WARNING);

        parl::ParliamentEngine pe;
        setup_chamber(pe, "TestPhase3Save", 4);
        pe.regime.current_regime_id = "HYBRID_REGIME";
        pe.regime.institutions[1].control = 72;
        pe.save_state();

        parl::ParliamentEngine pe2;
        setup_chamber(pe2, "TestPhase3Save", 4, false);
        assert(pe2.try_restore_saved_state(4));
        assert(pe2.regime.current_regime_id == "HYBRID_REGIME");
        assert(pe2.regime.institutions[1].control == 72);
    }

    // Scenario K: Opposition Bills (FOR / ABSTAIN / AGAINST) + Constitutional Reform + Judiciary Block
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 5);
        pe.parties[1].status = parl::PartyStatus::OPPOSITION;
        pe.parties[2].status = parl::PartyStatus::OPPOSITION;
        pe.regime.institutions[1].control = 20; // independence = 80 > 55 -> blocks low-threshold decrees
        assert(pe.regime.judiciary_blocks_bill(0.40f));

        parl::Bill opp;
        opp.bill_id = "OPP-TEST-1";
        opp.policy_id = "UniversityGrants";
        opp.title = "[Opozycja] Projekt: Granty";
        opp.type = parl::BillType::NEW_POLICY;
        opp.is_opposition_bill = true;
        opp.proposer_party_id = pe.parties[1].id;
        opp.proposer_name = pe.parties[1].name;
        opp.ideology = {0.8f, 0.3f, 0.2f, -0.1f, -0.3f, 0.0f};

        opp.gov_stance = parl::VoteChoice::FOR;
        auto r_for = pe.execute_vote(opp, parl::MajorityRule::SIMPLE, true);
        opp.gov_stance = parl::VoteChoice::ABSTAIN;
        auto r_abs = pe.execute_vote(opp, parl::MajorityRule::SIMPLE, true);
        opp.gov_stance = parl::VoteChoice::AGAINST;
        auto r_ag = pe.execute_vote(opp, parl::MajorityRule::SIMPLE, true);
        assert(r_for.for_votes > r_abs.for_votes);
        assert(r_abs.for_votes >= r_ag.for_votes || r_ag.against_votes > r_abs.against_votes);
    }

    // Scenario L: Crisis resolution & two-step Game Over confirmation
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 8);
        pe.regime.crisis_stage = d4gse::regime::CrisisStage::COUP_OR_REVOLUTION;
        pe.regime.pending_crisis_modal = true;
        engine::GameBridge dummy_bridge;
        std::string msg;
        bool go = false;
        // First click sets confirmation flag, does NOT trigger Game Over yet
        bool ok1 = pe.resolve_regime_crisis(3, dummy_bridge, msg, go);
        assert(!ok1 && !go && pe.regime.pending_gameover_confirm);
        // Second click confirms Game Over
        bool ok2 = pe.resolve_regime_crisis(3, dummy_bridge, msg, go);
        assert(ok2 && go);
    }

    // Scenario M: 12 Regimes & Prerequisites (FASCIST_STATE, COMMUNIST_STATE, MILITARY_JUNTA)
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 9);
        assert(pe.regime.registry.size() >= 15);
        assert(pe.regime.registry.count("FASCIST_STATE") == 1);
        assert(pe.regime.registry.count("MILITARY_JUNTA") == 1);
        std::string err;
        // FASCIST_STATE requires control[3/4] >= 60 or TotalLeaderSupremacy/ParamilitaryStateGuard/UltranationalistPurityLaws
        pe.regime.institutions[3].control = 30;
        pe.regime.institutions[4].control = 30;
        assert(!pe.regime.check_regime_prerequisites("FASCIST_STATE", {}, err));
        assert(pe.regime.check_regime_prerequisites("FASCIST_STATE", {"TotalLeaderSupremacy"}, err));
        pe.regime.institutions[0].control = 30;
        assert(!pe.regime.check_regime_prerequisites("COMMUNIST_STATE", {"TotalLeaderSupremacy"}, err));
        assert(pe.regime.check_regime_prerequisites("COMMUNIST_STATE", {"OnePartyVanguardRule"}, err));
    }

    // Scenario N: Party Banning & Legalization
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 10);
        engine::GameBridge dummy_bridge;
        std::string msg;
        // In PARLIAMENTARY_DEMOCRACY, banning is disallowed
        assert(!pe.ban_or_unban_party(1, dummy_bridge, msg));
        // Switch to DICTATORSHIP (allows_party_ban = true)
        pe.regime.current_regime_id = "DICTATORSHIP";
        pe.parties[1].sim_ptr = 0x12345678;
        int seats_before = pe.parties[1].seats;
        assert(seats_before > 0);
        // dummy_bridge.get_pc() returns 0 in offline test, so test direct state transition & unban
        pe.parties[1].status = parl::PartyStatus::BANNED;
        pe.banned_party_ptrs.push_back(pe.parties[1].sim_ptr);
        pe.rebuild_mps();
        assert(pe.parties[1].seats == 0);
        // Unban works at 0 PC
        assert(pe.ban_or_unban_party(1, dummy_bridge, msg));
        assert(pe.parties[1].status == parl::PartyStatus::OPPOSITION);
        assert(pe.banned_party_ptrs.empty());
    }

    // Scenario O: Coalition Demand lifecycle
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 11);
        pe.parties[1].status = parl::PartyStatus::COALITION;
        pe.active_demand.active = true;
        pe.active_demand.party_id = pe.parties[1].id;
        pe.active_demand.party_name = pe.parties[1].name;
        pe.active_demand.policy_id = "UniversityGrants";
        pe.active_demand.policy_title_pl = "Granty";
        pe.active_demand.turns_remaining = 3;
        engine::GameBridge dummy_bridge;
        std::string msg;
        assert(pe.resolve_coalition_demand(false, dummy_bridge, msg));
        assert(!pe.active_demand.active);
        assert(pe.parties[1].status == parl::PartyStatus::OPPOSITION);
        assert(pe.coalition_friction >= 2);
    }

    // Scenario P: Base democracy start, Judiciary regular bill veto & Monarchy prerequisites
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "USA", 12);
        assert(pe.regime.current_regime_id == "PARLIAMENTARY_DEMOCRACY");
        pe.regime.institutions[1].control = 20; // independence = 80 > 55
        std::string reason;
        assert(pe.regime.judiciary_blocks_regular_bill("SecretPoliceApparatus", 0.55f, {}, reason));
        // Overridden by 2/3 supermajority or ConstitutionalTribunalCapture
        assert(!pe.regime.judiciary_blocks_regular_bill("SecretPoliceApparatus", 0.70f, {}, reason));
        assert(!pe.regime.judiciary_blocks_regular_bill("SecretPoliceApparatus", 0.55f, {"ConstitutionalTribunalCapture"}, reason));
        // Monarchy prerequisites
        assert(!pe.regime.check_regime_prerequisites("ABSOLUTE_MONARCHY", {"RoyalCrownRestoration"}, reason));
        pe.regime.institutions[1].control = 60;
        assert(pe.regime.check_regime_prerequisites("ABSOLUTE_MONARCHY", {"RoyalCrownRestoration", "RoyalCouncilAndLords"}, reason));
    }

    // Scenario Q: Strict D'Hondt with 5% threshold & election seat proportionality
    {
        parl::ParliamentEngine pe;
        pe.country = "Polska";
        pe.electoral_system = parl::ElectoralSystem::DHONDT;
        std::vector<engine::LiveParty> lp(3);
        lp[0].guiname = "Gov"; lp[0].status = 0; lp[0].election_votes = 500;
        lp[1].guiname = "Opp1"; lp[1].status = 1; lp[1].election_votes = 470;
        lp[2].guiname = "Micro"; lp[2].status = 1; lp[2].election_votes = 30; // 3% < 5% threshold!
        pe.build_chamber_from_parties(lp, 16, false, false, true, nullptr, false);
        assert(pe.parties[2].seats == 0);
        assert(pe.parties[0].seats + pe.parties[1].seats == pe.total_seats);
        assert(pe.parties[0].seats > pe.parties[1].seats);
    }

    // Scenario R: Judicial Block + Override & Executive Veto
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 13);
        pe.parties[0].seats = 250;
        pe.parties[1].seats = 210;
        pe.parties[1].status = parl::PartyStatus::OPPOSITION;
        pe.parties[2].seats = 0;
        pe.parties[3].seats = 0;
        pe.rebuild_mps();
        pe.regime.institutions[1].control = 15; // high independence -> blocks SecretPoliceApparatus at < 66%
        parl::Bill b;
        b.bill_id = "TEST-JUD-1";
        b.policy_id = "SecretPoliceApparatus";
        b.title = "Tajna Policja";
        b.type = parl::BillType::NEW_POLICY;
        b.ideology = {0.1f, -0.1f, 0.0f, 0.0f, 0.0f, 0.2f};
        auto r = pe.execute_vote(b, parl::MajorityRule::SIMPLE, false);
        assert(!r.passed);
        assert(pe.pending_judicial_block.active);
        engine::GameBridge dummy;
        std::string msg;
        bool apply = false;
        assert(pe.resolve_judicial_block(false, dummy, msg, apply)); // respect court
        assert(!apply && !pe.pending_judicial_block.active);
    }

    // Scenario S: Cabinet assignment, 60+ RegimeActions, PressureGroups
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 14);
        assert(pe.regime.available_actions.size() >= 55);
        pe.init_cabinet_and_pledges();
        assert(pe.cabinet.size() == 7);
        pe.parties[1].status = parl::PartyStatus::COALITION;
        int rel_before = pe.parties[1].relationship;
        engine::GameBridge dummy;
        std::string msg;
        // assign_cabinet_minister enforces 2 PC cost cleanly when GameBridge has 0 PC
        assert(!pe.assign_cabinet_minister(0, 1, dummy, msg));
        assert(pe.parties[1].relationship == rel_before);
        parl::Bill b;
        b.ideology = {0.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        auto pgs = pe.compute_pressure_groups(b);
        assert(pgs.size() == 4 && pgs[0].stance == 1);
    }

    // Scenario T: Constant player_party_id across elections & persistent party bans
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 15);
        std::string orig_gov = pe.player_party_id;
        assert(!orig_gov.empty());
        pe.banned_party_ids.push_back(pe.parties[2].id);
        std::vector<engine::LiveParty> lp = make_test_parties();
        // Symulujemy ze po wyborach D4 ma inny status=0 dla innej partii
        lp[0].status = 1; lp[0].election_votes = 300;
        lp[1].status = 0; lp[1].election_votes = 350;
        lp[2].status = 1; lp[2].election_votes = 200;
        pe.build_chamber_from_parties(lp, 16, false, false, true, nullptr, false);
        assert(pe.parties[0].status == parl::PartyStatus::GOV_LEAD);
        assert(pe.parties[2].status == parl::PartyStatus::BANNED && pe.parties[2].seats == 0);
    }

    // Scenario U: New Constitution (4 rules + old rule check) & Referendum
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 16);
        assert(pe.regime.rule_social == 0 && pe.regime.rule_economic == 1 && pe.regime.rule_constitution == 3);
        parl::Bill b_tax; b_tax.department = "TAX";
        assert(pe.required_rule_for_bill(b_tax) == parl::MajorityRule::ABS_MAJORITY);
        parl::Bill b_const; b_const.type = parl::BillType::NEW_CONSTITUTION;
        assert(pe.required_rule_for_bill(b_const) == parl::MajorityRule::TWO_THIRDS); // stare zasady!
        pe.regime.const_draft.target_regime_id = "PRESIDENTIAL_DEMOCRACY";
        pe.regime.const_draft.rule_economic = 0; // zmiana na Zwykla
        pe.regime.const_draft.rule_constitution = 2; // 3/5
        pe.apply_constitution_draft();
        assert(pe.regime.current_regime_id == "PRESIDENTIAL_DEMOCRACY");
        assert(pe.required_rule_for_bill(b_tax) == parl::MajorityRule::SIMPLE);
        assert(pe.required_rule_for_bill(b_const) == parl::MajorityRule::THREE_FIFTHS);
    }

    // Scenario V: EconomyEngine (Phase 4) sectors, cycle & strategic project completion
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 17);
        pe.economy.projects[0].active = true;
        pe.economy.projects[0].progress_turns = 3;
        pe.economy.step_turn(0.75f, 0.08f, 0.25f, 0.15f, "PARLIAMENTARY_DEMOCRACY", {});
        assert(pe.economy.projects[0].phase == 3);
        std::string p2_msg;
        assert(pe.finalize_strategic_project_phase2(0, 1, nullptr, p2_msg));
        assert(pe.economy.projects[0].completed);
        assert(!pe.economy.pending_completed_policies.empty());
        assert(pe.economy.pending_completed_policies[0] == "NuclearPowerExpansion");
    }

    // Scenario W: BudgetPriority, BudgetBalance, InterestRate & 12 Projects
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 18);
        assert(pe.economy.projects.size() == 12);
        pe.economy.priority = d4gse::econ::BudgetPriority::TECH_RD;
        int tech_before = pe.economy.sectors[3];
        pe.economy.step_turn(0.70f, 0.10f, 0.30f, 0.18f, "PARLIAMENTARY_DEMOCRACY", {});
        assert(pe.economy.sectors[3] > tech_before);
        assert(pe.economy.interest_rate_pct > 1.0f);
    }

    // Scenario X (B1 & B2): vacant_seats, auto SNAP_ELECTION, sync_bans_from_policies, election reset
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 19, false);
        int orig_total = pe.total_seats;
        assert(pe.vacant_seats == 0);

        engine::LivePolicy lp_ban;
        lp_ban.name = "OppositionPartyBan";
        lp_ban.active = 1;
        lp_ban.val = 0.85f;
        pe.sync_bans_from_policies({lp_ban});
        assert(pe.vacant_seats > 0);
        assert(pe.total_seats == orig_total);
        for (const auto& p : pe.parties) {
            if (p.status != parl::PartyStatus::GOV_LEAD && p.status != parl::PartyStatus::COALITION) {
                assert(p.status == parl::PartyStatus::BANNED);
                assert(p.seats == 0);
            }
        }
        // Repealing OppositionPartyBan unbans opposition
        lp_ban.active = 0;
        lp_ban.val = 0.0f;
        pe.sync_bans_from_policies({lp_ban});
        for (const auto& p : pe.parties) {
            assert(p.status != parl::PartyStatus::BANNED);
        }

        // Election resets vacant_seats
        pe.vacant_seats = 42;
        pe.build_chamber_from_parties(make_test_parties(), 20, false, false, true, nullptr, false);
        assert(pe.vacant_seats == 0);
    }

    // Scenario Y (B3): Constitutional limit, TK judiciary block & executive veto risk in dry_run=true
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 20, false);
        pe.regime.debt_limit_mode = 2; // 45% PKB
        pe.economy.d4_debt = 0.72f;
        parl::Bill b_spend;
        b_spend.bill_id = "TEST-DEBT";
        b_spend.policy_id = "UniversalBasicIncomeMod";
        b_spend.title = "High Spend";
        b_spend.department = "WELFARE";
        b_spend.type = parl::BillType::NEW_POLICY;
        b_spend.target_slider = 0.90f;
        auto res_debt = pe.execute_vote(b_spend, parl::MajorityRule::SIMPLE, true);
        assert(res_debt.blocked_by_constitution);
        assert(!res_debt.passed);
        assert(!res_debt.block_reason.empty());

        // Judiciary block in dry_run
        pe.regime.debt_limit_mode = 0;
        pe.regime.institutions[1].control = 15; // 85% independent
        parl::Bill b_sec;
        b_sec.bill_id = "TEST-TK";
        b_sec.policy_id = "SecretPoliceApparatus";
        b_sec.title = "Secret Police";
        b_sec.department = "LAWANDORDER";
        b_sec.type = parl::BillType::NEW_POLICY;
        b_sec.target_slider = 0.85f;
        auto res_tk = pe.execute_vote(b_sec, parl::MajorityRule::SIMPLE, true);
        assert(res_tk.blocked_by_judiciary);

        // Veto risk in dry_run
        pe.regime.executive_veto_active = true;
        pe.regime.exec_conflict.head_vs_sejm = 75;
        parl::Bill b_veto;
        b_veto.bill_id = "TEST-VETO";
        b_veto.policy_id = "VocationalTrainingCharter";
        b_veto.title = "Vocational";
        b_veto.department = "PUBLICSERVICES";
        b_veto.type = parl::BillType::NEW_POLICY;
        b_veto.target_slider = 0.70f;
        auto res_v = pe.execute_vote(b_veto, parl::MajorityRule::SIMPLE, true);
        assert(res_v.blocked_by_veto_risk);
    }

    // Scenario Z (Phase 2 & 3): Dynamic Whip, Minister/Constructive No-Conf, 24 Doctrines, 18-Article Const, .state roundtrip
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 21, true);
        assert(pe.regime.doctrines.size() == 24);
        for (const auto& kv : pe.regime.registry) {
            if (kv.first == "TECHNOCRATIC_STATE" || kv.first == "THEOCRATIC_STATE" || kv.first == "CORPORATIST_STATE")
                continue;
            int cnt = 0;
            for (const auto& d : pe.regime.doctrines) if (d.regime_id == kv.first) cnt++;
            assert(cnt == 2);
        }
        pe.regime.current_regime_id = "PRESIDENTIAL_DEMOCRACY";
        assert(pe.regime.activate_doctrine("DOC_PRES_EXEC"));
        assert(pe.regime.current_doctrine() && pe.regime.current_doctrine()->id == "DOC_PRES_EXEC");

        // Dynamic whip consumption on THREE_LINE
        pe.parties[0].whip = parl::WhipLevel::THREE_LINE;
        float wa_before = pe.parties[0].whip_authority;
        parl::Bill b_gov;
        b_gov.bill_id = "DYN-1";
        b_gov.policy_id = "VocationalTrainingCharter";
        b_gov.title = "Dual Training";
        b_gov.department = "PUBLICSERVICES";
        b_gov.type = parl::BillType::NEW_POLICY;
        b_gov.target_slider = 0.70f;
        pe.execute_vote(b_gov, parl::MajorityRule::SIMPLE, false);
        assert(pe.parties[0].whip_authority < wa_before);
        assert(pe.current_term_stats.bills_passed + pe.current_term_stats.bills_rejected >= 1);

        // Minister No Confidence -> WAKAT
        pe.init_cabinet_and_pledges();
        std::string msg;
        assert(pe.stage_minister_no_confidence(0, msg));
        assert(pe.bills.back().type == parl::BillType::MINISTER_NO_CONFIDENCE);

        // 18-article ConstitutionDraft application
        pe.regime.const_draft.target_regime_id = "PRESIDENTIAL_DEMOCRACY";
        pe.regime.const_draft.debt_limit_mode = 2;
        pe.regime.const_draft.rpp_constitutional = 2;
        pe.regime.const_draft.veto_power = 2;
        pe.apply_constitution_draft();
        assert(pe.regime.debt_limit_mode == 2);
        assert(!pe.economy.rpp_independent);
        assert(pe.regime.veto_power == 2);
    }

    // Scenario Z+ (Phase 4): Credit Rating, FX Reserves, Trade Balance, RPP, 4 Resources, 12 Projects & Serialization
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 22, true);
        assert(pe.economy.projects.size() == 12);
        pe.economy.step_turn(0.82f, 0.05f, 0.15f, 0.10f, "PARLIAMENTARY_DEMOCRACY",
                             {"FiscalStabilityAnchorRule", "DeepwaterContainerPort", "SovereignRareEarthRefinery"},
                             0, 85);
        assert(pe.economy.credit_rating <= 2); // AAA, AA, or A
        assert(pe.economy.resources[0] > 42);
        assert(pe.economy.trade_balance_pct > 0.0f);
        pe.save_state();

        parl::ParliamentEngine pe2;
        pe2.country = "Polska";
        pe2.campaign_seed = pe.campaign_seed;
        pe2.build_chamber_from_parties(make_test_parties(), 22, false, false, false);
        assert(pe2.try_restore_saved_state(22));
        assert(pe2.economy.projects.size() == 12);
        assert(pe2.economy.credit_rating == pe.economy.credit_rating);
        assert(pe2.economy.resources[0] == pe.economy.resources[0]);
    }

    // Regression checks for review fixes (B3 dry_run TK, veto_power=0, StrategicRawMaterialsFund)
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 23, true);
        pe.regime.institutions[1].control = 10; // 90% judiciary independence
        pe.regime.executive_veto_active = true;
        pe.regime.exec_conflict.head_vs_sejm = 80;
        parl::Bill b_tk;
        b_tk.bill_id = "REG-TK";
        b_tk.policy_id = "SecretPoliceApparatus";
        b_tk.title = "Tajna Policja";
        b_tk.department = "LAWANDORDER";
        b_tk.type = parl::BillType::NEW_POLICY;
        b_tk.target_slider = 0.85f;
        auto res_tk = pe.execute_vote(b_tk, parl::MajorityRule::SIMPLE, true);
        assert(res_tk.blocked_by_judiciary);
        assert(!res_tk.passed);
        assert(!res_tk.blocked_by_veto_risk);

        // veto_power == 0 disables executive_veto_active even in PRESIDENTIAL_DEMOCRACY
        pe.regime.const_draft.target_regime_id = "PRESIDENTIAL_DEMOCRACY";
        pe.regime.const_draft.veto_power = 0;
        pe.apply_constitution_draft();
        assert(!pe.regime.executive_veto_active);

        // StrategicMineralRoyalties boosts resources
        int r0_before = pe.economy.resources[0];
        pe.economy.step_turn(0.60f, 0.15f, 0.30f, 0.15f, "PARLIAMENTARY_DEMOCRACY", {"StrategicMineralRoyalties"}, 0, 75);
        assert(pe.economy.resources[0] == r0_before + 1);
    }

    // Scenario AA (Audit R1-R5 + Phase 1-4): ElectionFlow, 5-exit FormingGov, 2-turn bills + 3-slot calendar, 7 institutions, 14-cat budget, 12 sectors, 9 crises
    {
        parl::ParliamentEngine pe;
        setup_chamber(pe, "Polska", 25, false);

        // R1 Watchdog
        pe.election_flow = parl::ElectionFlowState::PENDING_FINALISE;
        pe.election_flow_entered_ms = 1000;
        pe.election_flow_entered_turn = 25;
        assert(pe.check_election_flow_watchdog(3500, 25, true));
        assert(pe.election_flow == parl::ElectionFlowState::IDLE);

        // R2 5-exit Forming Government (minority, caretaker, opposition, surrender)
        pe.form_minority_government();
        assert(pe.gov_status == parl::GovernmentStatus::MINORITY_GOV);
        assert(pe.election_flow == parl::ElectionFlowState::RESOLVED);
        pe.form_caretaker_government();
        assert(pe.gov_status == parl::GovernmentStatus::CARETAKER);
        assert(pe.caretaker_turns_left == 1);
        pe.enter_opposition_mode();
        assert(pe.gov_status == parl::GovernmentStatus::OPPOSITION_MODE);
        pe.surrender_rescue_coalition();
        assert(pe.gov_status == parl::GovernmentStatus::GAME_OVER);

        // R4 Two-turn legislative process & 3-slot calendar
        pe.gov_status = parl::GovernmentStatus::SINGLE_PARTY_MAJORITY;
        pe.bills.clear();
        for (int i = 0; i < 4; ++i) {
            parl::Bill b;
            b.bill_id = "CAL-" + std::to_string(i);
            b.policy_id = "Pol" + std::to_string(i);
            b.title = "Bill " + std::to_string(i);
            b.stage = parl::BillStage::NEGOTIATION;
            pe.bills.push_back(b);
        }
        std::string bmsg;
        assert(pe.schedule_bill_for_next_turn(0, bmsg));
        assert(pe.schedule_bill_for_next_turn(1, bmsg));
        assert(pe.schedule_bill_for_next_turn(2, bmsg));
        int promoted = pe.promote_scheduled_bills_for_voting();
        assert(promoted == 3);
        assert(pe.bills[0].stage == parl::BillStage::VOTING);
        assert(pe.mark_bill_urgent(3, nullptr, bmsg));
        assert(pe.bills[3].urgent_mode && pe.bills[3].stage == parl::BillStage::VOTING);

        // Phase 2-4: 7 institutions, 5 committees, 14-cat budget sum=100%, 12 sectors, 9 crises
        assert(pe.regime.institutions.size() == 7);
        assert(std::string(parl::ParliamentEngine::committee_name(2)) == "Komisja Prawna i Ustrojowa");
        float bsum = 0.0f;
        for (float v : pe.economy.budget_alloc_pct) bsum += v;
        assert(std::fabs(bsum - 100.0f) < 0.05f);
        assert(pe.economy.adjust_budget_category(0, 2.0f));
        bsum = 0.0f;
        for (float v : pe.economy.budget_alloc_pct) bsum += v;
        assert(std::fabs(bsum - 100.0f) < 0.05f);
        assert(pe.economy.sectors_12.size() == 12);
        pe.economy.d4_debt = 0.80f;
        pe.economy.credit_rating = 5;
        pe.economy.step_economic_crises(0);
        assert(pe.economy.active_econ_crisis == d4gse::econ::EconCrisisId::DEBT_SPIRAL);

        // Shadow cabinet (7 portfolios matching 7 D4 departments) & committee stage -> schedule
        pe.init_cabinet_and_pledges();
        assert(pe.shadow_cabinet.size() == 7);
        pe.bills[0].stage = parl::BillStage::NEGOTIATION;
        pe.bills[0].filibustered = false;
        assert(pe.schedule_bill_for_next_turn(0, bmsg));
    }

    // Scenario Z2: Turn N DRAFT bill amendments (-10%, +10%), family prereq/opposite block, custom event modal, macro writeback, and pledge rewards
    {
        parl::ParliamentEngine pe;
        engine::GameBridge dummy_bridge;

        // 1. Stage a Turn N draft bill (staged_draft = true) and verify slider amendments work immediately on Turn N
        engine::LivePolicy lp{};
        lp.name = "UniversalHealthcareExpansion";
        lp.val = 0.0f;
        lp.targ = 0.50f;
        lp.impl_turns = 2;
        pe.stage_or_queue_bill(lp, parl::BillType::NEW_POLICY, 0.0f, 0.50f, 10, false);
        assert(pe.bills.size() == 1);
        assert(pe.bills[0].staged_draft);
        assert(pe.bills[0].stage == parl::BillStage::DRAFT);

        std::string am_msg;
        // Note: dummy_bridge.exe_base == 0, so get_pc() returns 0. Test amendment logic directly or verify PC guard, then test with direct bill state
        assert(!pe.apply_bill_amendment(0, 0, dummy_bridge, am_msg)); // 0 PC guard works

        // 2. Policy family prereq/opposite enforcement
        parl::PolicyFamilyInfo fam;
        fam.family_id = "media_propaganda";
        fam.name_pl = "Media i Informacja";
        fam.committee_id = 2;
        fam.prereq_id = "NationalMediaCouncil";
        fam.opposite_id = "press_freedom_charter";
        pe.policy_families.push_back(fam);

        std::string fam_reason, fam_unlock;
        assert(!pe.check_policy_family_dependencies("StateMediaCensorship", "LAWANDORDER", fam_reason, fam_unlock));
        assert(fam_unlock.find("NationalMediaCouncil") != std::string::npos);

        pe.tracked["NationalMediaCouncil"].committed_active = 1;
        assert(pe.check_policy_family_dependencies("StateMediaCensorship", "LAWANDORDER", fam_reason, fam_unlock));

        // 3. Custom event triggers modal and event_history
        parl::CustomEventDef ev;
        ev.id = "evt_test_modal";
        ev.title_pl = "Testowe wydarzenie kryzysowe";
        ev.cooldown_turns = 5;
        ev.trigger_expr = "coalition_friction>35";
        ev.effect_legitimacy = -3;
        ev.effect_rating = -1;
        pe.custom_events.push_back(ev);
        pe.coalition_friction = 45;
        pe.turn = 3;
        pe.step_custom_events_and_drift(0.20f);
        assert(pe.pending_event_modal.active);
        assert(pe.pending_event_modal.id == "evt_test_modal");
        assert(!pe.event_history.empty());
        assert(pe.economy.credit_rating == 3); // started at 2 (A), dropped by -1 to 3 (BBB)

        // 4. Macro writeback computation
        pe.economy.cycle = d4gse::econ::BusinessCycle::RECESSION;
        pe.economy.active_econ_crisis = d4gse::econ::EconCrisisId::STAGFLATION;
        auto wb = pe.economy.compute_macro_writeback();
        assert(wb.gdp_delta < 0.0f);
        assert(wb.inflation_delta > 0.0f);
        assert(wb.unemployment_delta > 0.0f);

        // 5. Pledge fulfillment grants real legitimacy & approval reward
        pe.init_cabinet_and_pledges();
        assert(!pe.pledges.empty());
        int leg_before = pe.regime.regime_legitimacy;
        pe.tracked[pe.pledges[0].policy_id].committed_active = 1;
        pe.maybe_trigger_scandal_and_crossbench(0.10f);
        assert(pe.pledges[0].fulfilled);
        assert(pe.regime.regime_legitimacy > leg_before);

        // 6. Real disk load of events.ini & policy_families.csv + 2-turn schedule->promote->vote flow
        parl::ParliamentEngine pe_disk;
        pe_disk.load_d4gse_phase1_data();
        assert(pe_disk.custom_events.size() >= 12);
        assert(pe_disk.policy_families.size() >= 20);

        pe_disk.stage_or_queue_bill(lp, parl::BillType::NEW_POLICY, 0.0f, 0.50f, 10, false);
        assert(pe_disk.bills.size() == 1);
        assert(pe_disk.bills[0].stage == parl::BillStage::DRAFT);
        std::string smsg;
        assert(pe_disk.schedule_bill_for_next_turn(0, smsg));
        assert(pe_disk.bills[0].stage == parl::BillStage::SCHEDULED);
        int prom = pe_disk.promote_scheduled_bills_for_voting();
        assert(prom == 1);
        assert(pe_disk.bills[0].stage == parl::BillStage::VOTING);
    }

    // Scenario G: Section G (RegimeProfile, Presidential Candidates, Coalition Swap Table, TK/SN Separation)
    {
        parl::ParliamentEngine pe;
        pe.build_chamber_from_parties(make_test_parties(), 1, false, false);
        pe.regime.current_regime_id = "CONSTITUTIONAL_MONARCHY";
        auto prof_mon = pe.regime.active_profile(0);
        assert(prof_mon.head_kind == d4gse::regime::HeadOfStateKind::MONARCH);
        assert(!prof_mon.has_presidential_campaign);
        assert(prof_mon.tab_label_pl == "MONARCHA");

        pe.regime.current_regime_id = "PRESIDENTIAL_DEMOCRACY";
        auto prof_pres = pe.regime.active_profile(0);
        assert(prof_pres.head_kind == d4gse::regime::HeadOfStateKind::PRESIDENT);
        assert(prof_pres.has_presidential_campaign);
        assert(prof_pres.has_legislative_initiative);

        pe.ensure_presidential_candidates();
        assert(!pe.presidential_candidates.empty());

        // SN election validity requires >= 65% material evidence
        auto& low_ev = pe.courts.open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
            d4gse::courts::CaseType::ELECTION_VALIDITY, 1, -1, -1, "Protest wyborczy (slabe dowody)", 30.0f);
        assert(low_ev.court == d4gse::courts::CourtType::SUPREME_COURT); // canonical jurisdiction enforced!
        pe.courts.step(2);
        assert(pe.courts.docket.back().status == d4gse::courts::CaseStatus::VERDICT_UPHELD);

        // 50 constitution articles + default veto + 4/5 Sejm override without veto
        pe.constitution.seed_builtin();
        assert(pe.constitution.articles.size() == 50);
        pe.regime.sync_executive_roles();
        assert(pe.regime.executive_veto_active); // domyslne weto zawsze aktywne
        parl::Bill rev_veto;
        rev_veto.bill_id = "REV-TEST";
        rev_veto.policy_id = "RevokePresidentialVeto";
        rev_veto.type = parl::BillType::CONSTITUTIONAL_REFORM;
        rev_veto.regime_action_id = "REVOKE_PRES_VETO";
        rev_veto.touches_presidential_office = true;
        // With ~50% seats, 4/5 (80%) must fail!
        auto rv_res = pe.execute_vote(rev_veto, parl::MajorityRule::TWO_THIRDS, true);
        assert(!rv_res.blocked_by_veto_risk); // zmiany urzedu Prezydenta nie podlegaja wetu

        // A49 constructive no-confidence guard + country preset regime init
        pe.regime.coalition_stability_clause = true;
        parl::Bill nc;
        nc.bill_id = "NC-TEST";
        nc.type = parl::BillType::NO_CONFIDENCE;
        auto nc_res = pe.execute_vote(nc, parl::MajorityRule::ABS_MAJORITY, true);
        assert(nc_res.blocked_by_constitution);
        pe.regime.init_for_country("usa", "PRESIDENTIAL_REPUBLIC", true);
        assert(pe.regime.current_regime_id == "PRESIDENTIAL_DEMOCRACY");
        assert(pe.regime.upper_chamber_mode == 1);

        // 100-seat Senate + Turn N voting + Opposition Mode AI Gov
        pe.rebuild_senate_from_parties();
        int sum_sen = 0;
        for (const auto& sp : pe.senate_parties) sum_sen += sp.seats;
        assert(sum_sen == 100);

        engine::LivePolicy lp_s;
        lp_s.name = "UniversalHealthcareExpansion";
        lp_s.ptr = 0x30000;
        lp_s.impl_turns = 2;
        pe.stage_or_queue_bill(lp_s, parl::BillType::NEW_POLICY, 0.0f, 0.55f, 8, true);
        assert(pe.bills.back().stage == parl::BillStage::VOTING); // Glosowanie w Sejmie od razu w turze N!
        pe.bills.back().stage = parl::BillStage::UPPER_HOUSE;
        std::string smsg;
        bool s_pass = false;
        assert(pe.senate_vote_bill(static_cast<int>(pe.bills.size()) - 1, false, smsg, s_pass));

        pe.enter_opposition_mode();
        pe.turn = 2;
        engine::LivePolicy lp_ai;
        lp_ai.name = "FlatIncomeTaxMod";
        lp_ai.ptr = 0x31000;
        lp_ai.impl_turns = 2;
        std::string ai_pid; uintptr_t ai_ptr = 0; float ai_targ = 0.0f;
        assert(pe.step_ai_government_turn({lp_ai}, ai_pid, ai_ptr, ai_targ));
        assert(ai_pid == "FlatIncomeTaxMod");

        // Media Ecosystem & 2-stage Campaign
        pe.ensure_media_outlets();
        assert(pe.media_outlets.size() == 4);
        int total_reach = 0;
        for (const auto& mo : pe.media_outlets) total_reach += mo.reach_pct;
        assert(total_reach == 100);

        // Opposition leader label + AI Senate opposition + unicameral constitution skip
        assert(pe.leader_of_opposition_label().find("Lider Opozycji:") != std::string::npos);

        {
            pe.regime.upper_chamber_mode = 0;
            pe.regime.senate_veto_mode = 0;
            pe.regime.constitutional_ratification_mode = 1;
            pe.const_ratification_stage = d4gse::parl::ConstRatificationStage::SEJM_FIRST;
            for (auto& p : pe.parties) {
                p.status = d4gse::parl::PartyStatus::GOV_LEAD;
            }
            d4gse::parl::Bill cb;
            cb.type = d4gse::parl::BillType::NEW_CONSTITUTION;
            cb.title = "Nowa Konstytucja (jednoizbowa)";
            d4gse::parl::DivisionResult cvr = pe.execute_vote(cb, d4gse::parl::MajorityRule::SIMPLE, false);
            assert(cvr.passed);
            assert(pe.const_ratification_stage == d4gse::parl::ConstRatificationStage::REFERENDUM);
        }

        {
            pe.regime.upper_chamber_mode = 1;
            pe.regime.senate_veto_mode = 1;
            pe.senate_total_seats = 100;
            pe.senate_parties.clear();
            pe.bills.clear();
            d4gse::parl::Bill sb;
            sb.policy_id = "IncomeTax";
            sb.title = "Test Senatu";
            sb.stage = d4gse::parl::BillStage::UPPER_HOUSE;
            sb.is_opposition_bill = false;
            sb.amendments_applied = 0;
            sb.target_slider = 0.55f;
            pe.bills.push_back(sb);
            bool opp_acted = pe.step_ai_opposition_senate();
            assert(opp_acted);
            assert(pe.bills.back().amendments_applied == 1);

            // Senate initiative, filibuster break, interpellations
            assert(pe.propose_senate_initiative());
            pe.bills.back().filibustered = true;
            assert(pe.break_filibuster(pe.bills.size() - 1));
            assert(!pe.bills.back().filibustered);
            if (!pe.pending_interpellations.empty()) {
                assert(pe.answer_interpellation(0, true));
            }

            // Whip: faction concession + MP discipline
            if (!pe.parties.empty() && !pe.parties[0].factions.empty()) {
                assert(pe.concede_to_faction(0, 0));
                assert(pe.discipline_party_mps(0, 0));
                assert(pe.discipline_party_mps(0, 1));
            }

            // Economy: tariffs, trade deals, embargo, budget impact
            pe.economy.cycle_tariff();
            assert(pe.economy.sign_trade_deal());
            pe.economy.toggle_embargo();
            assert(pe.economy.embargo_active);
            assert(pe.economy.budget_impact_summary().find("Wplyw budzetu:") != std::string::npos);

            // Regime: interactive institutions, regions, transformation summary
            assert(pe.regime.manage_institution(0, 0).find("Powolano") != std::string::npos);
            assert(pe.regime.manage_region(0, 0).find("Dotacja") != std::string::npos);
            assert(!pe.regime.transformation_summary().empty());

            // Sequential constitution ratification: referendum cannot bypass Sejm/Senate
            d4gse::engine::GameBridge ref_br;
            pe.const_ratification_stage = d4gse::parl::ConstRatificationStage::NONE;
            std::string ref_err;
            assert(!pe.hold_constitutional_referendum(0.95f, ref_br, ref_err));
            assert(ref_err.find("Referendum dostepne dopiero") != std::string::npos);
            pe.const_ratification_stage = d4gse::parl::ConstRatificationStage::REFERENDUM;
            ref_err.clear();
            assert(!pe.hold_constitutional_referendum(0.95f, ref_br, ref_err));
            assert(ref_err.find("Za malo PC") != std::string::npos);

            // Veto risk estimate + justification & constitution reset
            pe.regime.executive_veto_active = true;
            pe.regime.veto_power = 1;
            pe.regime.exec_conflict.cohabitation_active = true;
            pe.regime.exec_conflict.head_vs_sejm = 60;
            d4gse::parl::Bill vb;
            vb.policy_id = "IncomeTax";
            vb.type = d4gse::parl::BillType::AMEND_POLICY;
            auto vrisk = pe.estimate_veto_risk(vb);
            assert(vrisk.prob_pct >= 40);
            assert(!vrisk.reason.empty());

            std::string rst_msg;
            pe.reset_constitution_procedure(rst_msg);
            assert(pe.const_ratification_stage == d4gse::parl::ConstRatificationStage::NONE);

            // v8 plan: Head of State auto-assign, Media actions, Joint Committee, Court Appeal + Consequence, Momentum Renorm
            pe.regime.head_of_state_party_id.clear();
            pe.head_of_state_name.clear();
            pe.ensure_head_of_state_assigned();
            assert(!pe.regime.head_of_state_party_id.empty());
            assert(!pe.head_of_state_name.empty());

            pe.ensure_media_outlets();
            int reach_before = pe.media_outlets[0].reach_pct;
            assert(pe.run_media_action(0, 0));
            assert(pe.media_outlets[0].reach_pct >= reach_before);

            pe.bills.clear();
            d4gse::parl::Bill jcb;
            jcb.bill_id = "JCB-1";
            jcb.policy_id = "IncomeTax";
            jcb.title = "Kompromis";
            jcb.stage = parl::BillStage::UPPER_HOUSE;
            jcb.current_slider = 0.30f;
            jcb.target_slider = 0.70f;
            pe.bills.push_back(jcb);
            assert(pe.joint_committee_bill(0));
            assert(std::fabs(pe.bills[0].target_slider - 0.50f) < 0.01f);

            auto& ac = pe.courts.open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
                d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW, 1, -1, -1, "Test apelacji", 50.0f);
            ac.status = d4gse::courts::CaseStatus::VERDICT_STRUCK;
            assert(!d4gse::courts::CourtEngine::case_consequence_label(ac).empty());
            int ac_idx = static_cast<int>(pe.courts.docket.size()) - 1;
            assert(pe.appeal_court_case_ui(ac_idx));
            assert(pe.courts.docket[static_cast<size_t>(ac_idx)].appealed);
            assert(!pe.appeal_court_case_ui(ac_idx)); // only 1 appeal allowed

            pe.election_campaign_momentum = 0.10f;
            pe.build_chamber_from_parties(make_test_parties(), 26, false, false, false);
            int total_seats_m = 0;
            for (const auto& p : pe.parties) total_seats_m += p.seats;
            assert(total_seats_m == 460);

            pe.country = "germany";
            pe.rebuild_senate_from_parties();
            assert(pe.senate_total_seats == 69);
            int sum_de = 0;
            for (const auto& sp : pe.senate_parties) sum_de += sp.seats;
            assert(sum_de == 69);

            // Veto program justification + override without creating new bill
            pe.regime.executive_veto_active = true;
            pe.regime.veto_power = 1;
            pe.regime.veto_threshold = 0.60f;
            pe.regime.head_of_state_party_id = pe.parties[2].id;
            pe.parties[2].ideology = {-0.8f, -0.6f, -0.5f, 0.0f, 0.0f, 0.0f};
            d4gse::parl::Bill pv_b;
            pv_b.bill_id = "PV-1";
            pv_b.policy_id = "UniversalBasicIncomeMod";
            pv_b.title = "Dochod Podstawowy";
            pv_b.type = parl::BillType::NEW_POLICY;
            pv_b.ideology = {+0.8f, +0.7f, 0.0f, 0.0f, 0.0f, 0.0f};
            auto pvr = pe.estimate_veto_risk(pv_b);
            assert(pvr.reason.find("program partii") != std::string::npos);

            pe.bills.clear();
            pe.pending_exec_veto.active = true;
            pe.pending_exec_veto.bill = pv_b;
            pe.pending_exec_veto.summary = pe.build_veto_summary(pv_b, pvr, false);
            for (auto& p : pe.parties) p.status = parl::PartyStatus::GOV_LEAD;
            d4gse::engine::GameBridge v_br;
            std::string v_msg;
            bool v_ram = false;
            assert(pe.resolve_exec_veto(true, v_br, v_msg, v_ram));
            assert(!v_ram);
            assert(pe.bills.size() == 1 && pe.bills.back().is_veto_override); // wplywa jako ustawa do Sejmu

            // President NEVER vetoes his own legislative initiative
            d4gse::parl::Bill own_init = pv_b;
            own_init.bill_id = "PRES-INIT-10";
            own_init.proposer_party_id = pe.regime.head_of_state_party_id;
            assert(pe.estimate_veto_risk(own_init).prob_pct == 0);

            // Regime path unlock gate
            std::string p_miss;
            pe.regime.institutions[2].control = 20;
            assert(!pe.regime.is_path_unlocked("AUTHORITARIAN_REPUBLIC", p_miss));
            pe.regime.institutions[2].control = 70;
            pe.regime.institutions[1].control = 65;
            pe.regime.regime_stability = 55;
            assert(pe.regime.is_path_unlocked("AUTHORITARIAN_REPUBLIC", p_miss));

            // Court roll-call bench + evidence + specific article + Coalition Pact negotiation & crisis
            assert(pe.send_policy_to_tribunal_ui("IncomeTax"));
            assert(pe.courts.docket.back().legal_basis.find("Art. 216") != std::string::npos);
            int cidx = static_cast<int>(pe.courts.docket.size()) - 1;
            float ev_b = pe.courts.docket.back().evidence;
            assert(pe.submit_court_evidence_ui(cidx));
            assert(pe.courts.docket.back().evidence > ev_b);
            auto rc = pe.courts.roll_call_bench(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL, 80.0f, 4.0f, pe.turn);
            assert(rc.first + rc.second >= 3);

            if (!pe.cabinet.empty()) pe.vacate_cabinet_slot(pe.cabinet.back());
            pe.init_coalition_pact_for_partner(pe.parties[1]);
            assert(pe.coalition_pact.active);
            assert(pe.coalition_pact.partner_party_id == pe.parties[1].id);
            assert(pe.stage_coalition_commitment_bill());
            pe.parties[1].status = parl::PartyStatus::COALITION;
            pe.coalition_pact.partner_satisfaction = 20;
            pe.coalition_pact.review_countdown = 1;
            pe.step_inquiries_and_pacts(0.10f);
            assert(!pe.coalition_pact.active);
            assert(pe.parties[1].status == parl::PartyStatus::OPPOSITION);

            // 2-round Presidential runoff + 12-sector crisis coupling + manual initiative picker
            pe.president_selection = 0;
            pe.presidential_runoff_pending = false;
            pe.presidential_candidates.clear();
            pe.ensure_presidential_candidates();
            for (auto& c : pe.presidential_candidates) c.poll_pct = 25.0f;
            std::string r_msg;
            assert(pe.run_presidential_election(nullptr, r_msg));
            assert(pe.presidential_runoff_pending);
            assert(pe.run_presidential_election(nullptr, r_msg));
            assert(!pe.presidential_runoff_pending);

            pe.economy.active_econ_crisis = d4gse::econ::EconCrisisId::NONE;
            pe.economy.sectors_12[0] = 20;
            pe.economy.step_economic_crises(0);
            assert(pe.economy.active_econ_crisis == d4gse::econ::EconCrisisId::SUPPLY_CHAIN_BREAK);

            // Realistic Senate distribution + senate_for_bill respects gov_stance
            pe.country = "polska";
            pe.build_chamber_from_parties(make_test_parties(), 27, false, false, false);
            assert(pe.senate_parties.size() >= 3);
            assert(pe.senate_parties[1].seats > 0);
            assert(pe.senate_parties[0].seats < 85); // no 95% sweep
            d4gse::parl::Bill sb_ag;
            sb_ag.gov_stance = parl::VoteChoice::AGAINST;
            auto [sfor_ag, sag_ag] = pe.senate_for_bill(sb_ag);
            assert(sag_ag >= pe.senate_gov_seats());

            // 5-region Sejm FPTP + D4 voter groups -> coup/rev risk + pledge whip drift
            pe.electoral_system = parl::ElectoralSystem::FPTP;
            pe.build_chamber_from_parties(make_test_parties(), 28, false, false, false);
            int fptp_sum = 0;
            for (const auto& p : pe.parties) fptp_sum += p.seats;
            assert(fptp_sum == pe.total_seats);

            d4gse::regime::TurnTelemetry tel_low;
            tel_low.patriot_happy = 0.10f;
            tel_low.union_happy = 0.10f;
            pe.regime.step_turn(tel_low);
            int cr_low = pe.regime.coup_risk;
            tel_low.patriot_happy = 0.85f;
            tel_low.union_happy = 0.85f;
            pe.regime.step_turn(tel_low);
            assert(cr_low >= pe.regime.coup_risk);

            // Diplomatic sanctions mission + FX intervention
            pe.regime.international_sanctions = 30;
            pe.regime.judiciary_mode = 0;
            std::string d_msg;
            assert(pe.diplomatic_sanctions_mission(nullptr, d_msg));
            assert(pe.regime.international_sanctions == 18);

            pe.economy.fx_reserves_mld = 40.0f;
            pe.economy.active_econ_crisis = d4gse::econ::EconCrisisId::CURRENCY_CRASH;
            assert(pe.intervene_currency_fx(nullptr, d_msg));
            assert(pe.economy.fx_reserves_mld < 36.0f);
            assert(pe.economy.active_econ_crisis == d4gse::econ::EconCrisisId::NONE);

            // >3 parties automatically expanded from 3 live D4 parties
            assert(pe.parties.size() >= 5);

            // Multi-phase strategic project: phase 2 -> phase 3 -> phase 4
            pe.economy.projects[0].approved_by_sejm = true;
            pe.economy.projects[0].active = true;
            pe.economy.projects[0].phase = 2;
            pe.economy.projects[0].progress_turns = pe.economy.projects[0].total_turns - 1;
            pe.economy.step_turn(0.55f, 0.18f, 0.35f, 0.20f, "PARLIAMENTARY_DEMOCRACY", {});
            assert(pe.economy.projects[0].phase == 3);
            assert(!pe.economy.projects[0].completed);
            assert(pe.finalize_strategic_project_phase2(0, 1, nullptr, d_msg));
            assert(pe.economy.projects[0].phase == 4);
            assert(pe.economy.projects[0].completed);

            // Minority government triggers NO_CONFIDENCE bill
            pe.gov_status = parl::GovernmentStatus::MINORITY_GOV;
            pe.regime.pm_approval = 35;
            pe.bills.clear();
            assert(pe.step_ai_opposition_senate());
            bool found_nc = false;
            for (const auto& b : pe.bills) if (b.type == parl::BillType::NO_CONFIDENCE) found_nc = true;
            assert(found_nc);

            // Real amendment sets opp_amendment_bonus and modifies target_slider
            parl::Bill ab;
            ab.bill_id = "AMEND-1";
            ab.policy_id = "IncomeTax";
            ab.target_slider = 0.70f;
            ab.stage = parl::BillStage::UPPER_HOUSE;
            pe.bills.push_back(ab);
            pe.regime.upper_chamber_mode = 1;
            pe.regime.senate_veto_mode = 1;
            assert(pe.step_ai_opposition_senate());
            assert(pe.bills.back().opp_amendment_bonus);
            assert(pe.bills.back().target_slider < 0.65f);

            // Veto override threshold consistency on BUDGET_BILL (screenshot fix)
            parl::Bill vb_ovr;
            vb_ovr.bill_id = "VETO-BUD";
            vb_ovr.type = parl::BillType::BUDGET_BILL;
            vb_ovr.is_veto_override = true;
            vb_ovr.title = "[Odrzucenie Weta 3/5] Ustawa Budzetowa Panstwa";
            assert(pe.required_rule_for_bill(vb_ovr) == parl::MajorityRule::THREE_FIFTHS);

            // Gov pressure on President + extra Gov/Pres actions
            pe.regime.executive_veto_active = true;
            pe.regime.exec_conflict.head_vs_sejm = 60;
            parl::Bill pb;
            pb.bill_id = "PRESS-1";
            pb.policy_id = "IncomeTax";
            pb.type = parl::BillType::NEW_POLICY;
            pe.bills.push_back(pb);
            int base_vr = pe.estimate_veto_risk(pe.bills.back()).prob_pct;
            assert(pe.apply_gov_pressure_on_president(static_cast<int>(pe.bills.size()) - 1, -1, nullptr, d_msg));
            assert(pe.estimate_veto_risk(pe.bills.back()).prob_pct >= base_vr);
            assert(pe.run_gov_extra_action(0, nullptr, d_msg));
            assert(pe.run_president_extra_action(0, -1, nullptr, d_msg));

            // Impeachment President (4/5 -> TS) & Impeachment PM (3/5)
            assert(pe.stage_impeach_president(nullptr, d_msg));
            assert(pe.required_fraction_for_bill(pe.bills.back(), pe.required_rule_for_bill(pe.bills.back())) >= 0.79f);
            pe.president_immunity_lifted = true;
            assert(pe.send_president_to_tribunal(nullptr, d_msg));
            assert(!pe.president_immunity_lifted);
            assert(pe.stage_impeach_pm(nullptr, d_msg));
            assert(pe.required_rule_for_bill(pe.bills.back()) == parl::MajorityRule::THREE_FIFTHS);

            // Senate multi-committee initiatives
            pe.regime.upper_chamber_mode = 1;
            pe.regime.senate_veto_mode = 1;
            pe.active_senate_committee = 0;
            assert(pe.propose_senate_initiative());
            pe.active_senate_committee = 1;
            assert(pe.propose_senate_initiative());

            // Protests & Satellite party
            pe.protest_active = true;
            pe.protest_turns = 2;
            pe.protest_reason = "Test protest";
            assert(pe.resolve_protest(0, nullptr, d_msg));
            assert(!pe.protest_active);
            pe.regime.current_regime_id = "AUTHORITARIAN_REPUBLIC";
            int sat_idx = -1;
            for (size_t pi = 0; pi < pe.parties.size(); ++pi) {
                if (pe.parties[pi].status == parl::PartyStatus::OPPOSITION && pe.parties[pi].seats > 0 && pe.parties[pi].seats <= pe.total_seats / 3) {
                    sat_idx = static_cast<int>(pi);
                    break;
                }
            }
            if (sat_idx >= 0) {
                assert(pe.convert_to_satellite_party(sat_idx, nullptr, d_msg));
                assert(pe.parties[static_cast<size_t>(sat_idx)].is_satellite);
            }

            // Roundtrip serialization check for protest, president_immunity_lifted, satellite, pressure, bonus
            pe.protest_active = true;
            pe.protest_turns = 2;
            pe.protest_intensity = 66;
            pe.protest_reason = "Roundtrip Protest";
            pe.president_immunity_lifted = true;
            pe.save_state();

            parl::ParliamentEngine pe_rt;
            pe_rt.country = pe.country;
            pe_rt.turn = pe.turn;
            pe_rt.build_chamber_from_parties(make_test_parties(), pe.turn, false, false, false);
            assert(pe_rt.try_restore_saved_state(pe.turn, nullptr));
            assert(pe_rt.protest_active && pe_rt.protest_turns == 2 && pe_rt.protest_reason == "Roundtrip Protest");
            assert(pe_rt.president_immunity_lifted);
            if (sat_idx >= 0) assert(pe_rt.parties[static_cast<size_t>(sat_idx)].is_satellite);

            // RBN & Stabilization Pact
            pe_rt.regime.coup_risk = 40;
            pe_rt.regime.revolution_risk = 40;
            assert(pe_rt.convene_rbn(nullptr, d_msg));
            assert(pe_rt.regime.coup_risk == 30 && pe_rt.regime.revolution_risk == 32);
            assert(pe_rt.sign_stabilization_pact(nullptr, d_msg));
            assert(pe_rt.stabilization_pact_turns == 4);
            pe_rt.coalition_friction = 20;
            pe_rt.step_stability_and_pacts_extra();
            assert(pe_rt.stabilization_pact_turns == 3 && pe_rt.coalition_friction == 17);

            // Senate committee & veto risk integration
            parl::Bill vb_int;
            vb_int.bill_id = "TEST-VETO-INT";
            vb_int.type = parl::BillType::BUDGET_BILL;
            vb_int.gov_stance = parl::VoteChoice::FOR;
            pe_rt.regime.executive_veto_active = true;
            pe_rt.regime.veto_power = 1;
            pe_rt.regime.exec_conflict.cohabitation_active = true;
            pe_rt.active_senate_committee = 1; // mismatch
            pe_rt.protest_active = false;
            pe_rt.stabilization_pact_turns = 0;
            int vr_base = pe_rt.estimate_veto_risk(vb_int).prob_pct;
            pe_rt.protest_active = true;
            pe_rt.protest_intensity = 60;
            int vr_protest = pe_rt.estimate_veto_risk(vb_int).prob_pct;
            assert(vr_protest > vr_base);
            pe_rt.active_senate_committee = 0; // Budzetowa matches BUDGET_BILL
            int vr_comm = pe_rt.estimate_veto_risk(vb_int).prob_pct;
            assert(vr_comm < vr_protest);
        }
    }

    std::cout << "ALL_LEGISLATION_SCENARIOS_A_TO_Z_PLUS_PASSED\n";
    return 0;
}
