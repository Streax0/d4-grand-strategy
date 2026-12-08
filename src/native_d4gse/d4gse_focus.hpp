// D4GSE — FocusEngine: wspolny rdzen wezlow programow strategicznych (FOCUS-KON).
// Wezly, koszty, czasy, wymagania i odblokowania zyja w danych
// (data\d4gse\focus_tree.json); w C++ tylko interpreter. Rekomendacja opti
// (2026-12-06-1234, pkt 3): rdzen projektowany pod reuzyt dla PROG (fala B) —
// typ wezla w danych, nie osobny silnik per mechanika.
// Parsowanie raz przy init; krok co ture w istniejacym punkcie step.
#pragma once

#include "d4gse_json.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <ostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace d4gse::focus {

enum class NodeStatus : int { LOCKED = 0, AVAILABLE = 1, IN_PROGRESS = 2, COMPLETED = 3, EXCLUDED = 4 };

struct FocusRequirement {
    std::string kind;   // "legitimacy" | "stability" | "node" | "turn" | "relations" (FOCUS-AMB)
    std::string param;  // dla kind="node": id poprzedniego wezla; dla "relations": id kraju
    int value = 0;      // prog (legitymizacja/stabilnosc/tura/relacje)
};

struct FocusNode {
    std::string id;
    std::string name_pl;
    std::string desc_pl;
    std::string path_id;
    int level = 0;              // kolumna drzewa
    int row = 0;                // wiersz (0..1)
    int cost_pc = 2;            // skala sensi: 2-6 PC/wezel
    int duration_turns = 12;    // 12-40 tur (V6-v2: tura = kwartal)
    std::vector<FocusRequirement> requires;
    std::vector<std::string> excludes;   // pary wzajemnie wylaczne
    std::vector<std::string> unlocks_pl; // odblokowania NIEKONSTYTUCYJNE (opisy z danych)
    // M1 (MIN): delty neuronow gry przy ukonczeniu wezla (dane w JSON; nazwy tylko
    // z simulation.csv; max 2 na wezel, |delta| <= 0.04 — cap wpisany w danych).
    std::vector<std::pair<std::string, float>> neuron_deltas;
};

struct FocusPath {
    std::string id;
    std::string name_pl;
    std::string desc_pl;
    int milestone_turns = 10;   // kamien milowy sciezki co n tur (opis)
};

// Liczniki silnika ustroju/gry czytane przy sprawdzaniu statusu.
// FOCUS-AMB: country_relations = mapa kraj -> relacje z graczem (-100..100)
// (wypelniana z WorldEngine; nullptr = wymogi "relations" traktowane jak brak).
struct FocusContext {
    int legitimacy = 0;
    int stability = 0;
    int turn = 0;
    const std::map<std::string, int>* country_relations = nullptr;
};

class FocusEngine {
public:
    std::vector<FocusNode> nodes;
    std::vector<FocusPath> paths;
    std::set<std::string> completed;
    std::vector<std::string> excluded; // wezly wylaczone wyborem galezi exclusive
    struct Run {
        std::string node_id;
        int turns_left = 0;
    };
    std::vector<Run> active;
    // M1 (MIN): delty ukonczonych w tym kroku wezlow (kasowane na poczatku step_turn;
    // parlament przepuszcza je przez bridges.queue_m1 -> drain -> cap akumulatora).
    std::vector<std::pair<std::string, float>> last_completion_deltas;

    static constexpr size_t kMaxActive = 4;      // cap stanu (opti pkt 4.4)
    static constexpr size_t kMaxCompleted = 64;
    static constexpr size_t kMaxExcluded = 8;

    bool data_ok() const { return loaded_ && !nodes.empty(); }
    size_t max_level() const {
        size_t m = 0;
        for (const auto& n : nodes) m = std::max<size_t>(m, static_cast<size_t>(std::max(0, n.level)));
        return m;
    }

    const FocusNode* find(const std::string& id) const {
        for (const auto& n : nodes)
            if (n.id == id) return &n;
        return nullptr;
    }
    int index_of(const std::string& id) const {
        for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes[i].id == id) return static_cast<int>(i);
        return -1;
    }

    // Status wezla + powod pierwszego niespelnionego wymogu (design 2.5:
    // nigdy sam "BLOKADA" bez tekstu).
    NodeStatus status_of(const FocusNode& n, const FocusContext& ctx, std::string& reason) const {
        reason.clear();
        if (completed.count(n.id)) return NodeStatus::COMPLETED;
        for (const auto& r : active)
            if (r.node_id == n.id) return NodeStatus::IN_PROGRESS;
        for (const auto& ex : n.excludes) {
            const FocusNode* other = find(ex);
            if (!other) continue;
            const bool other_chosen = completed.count(ex) > 0 ||
                std::any_of(active.begin(), active.end(), [&](const Run& r) { return r.node_id == ex; });
            if (other_chosen) {
                reason = "Wybrano galezi: " + other->name_pl;
                return NodeStatus::EXCLUDED;
            }
        }
        for (const auto& req : n.requires) {
            if (req.kind == "legitimacy" && ctx.legitimacy < req.value) {
                reason = "Wymaga legitymizacji >= " + std::to_string(req.value) +
                         " (jest " + std::to_string(ctx.legitimacy) + ")";
                return NodeStatus::LOCKED;
            }
            if (req.kind == "stability" && ctx.stability < req.value) {
                reason = "Wymaga stabilnosci >= " + std::to_string(req.value) +
                         " (jest " + std::to_string(ctx.stability) + ")";
                return NodeStatus::LOCKED;
            }
            if (req.kind == "turn" && ctx.turn < req.value) {
                reason = "Dostepne od tury " + std::to_string(req.value);
                return NodeStatus::LOCKED;
            }
            // FOCUS-AMB: fokus dyplomatyczny reaguje na stan swiata (relacje z graczem).
            if (req.kind == "relations") {
                int rel = -101;
                if (ctx.country_relations) {
                    const auto it = ctx.country_relations->find(req.param);
                    if (it != ctx.country_relations->end()) rel = it->second;
                }
                if (rel == -101) {
                    reason = "Brak danych o kraju: " + req.param;
                    return NodeStatus::LOCKED;
                }
                if (rel < req.value) {
                    reason = "Wymaga relacji z " + req.param + " >= " + std::to_string(req.value) +
                             " (jest " + std::to_string(rel) + ")";
                    return NodeStatus::LOCKED;
                }
            }
            if (req.kind == "node") {
                const FocusNode* prev = find(req.param);
                if (!prev) {
                    reason = "Nieznany wymog: wezel " + req.param;
                    return NodeStatus::LOCKED;
                }
                if (!completed.count(prev->id)) {
                    const auto it = std::find_if(active.begin(), active.end(),
                                                 [&](const Run& r) { return r.node_id == prev->id; });
                    reason = "Poprzedni wezel: " + prev->name_pl +
                             (it != active.end() ? " (W TOKU: " + std::to_string(it->turns_left) + " tur)"
                                                 : " (brak)");
                    return NodeStatus::LOCKED;
                }
            }
        }
        return NodeStatus::AVAILABLE;
    }

    // Start programu (PC pobiera caller); zwraca false z powodem.
    bool start(const FocusNode& n, std::string& reason) {
        if (active.size() >= kMaxActive) {
            reason = "Limit aktywnych programow (" + std::to_string(kMaxActive) + ").";
            return false;
        }
        active.push_back({n.id, n.duration_turns});
        return true;
    }

    // Krok co ture (wpiety w istniejacy step, nie nowa petla). Zwraca komunikaty.
    std::vector<std::string> step_turn() {
        std::vector<std::string> msgs;
        last_completion_deltas.clear();
        for (size_t i = active.size(); i-- > 0;) {
            auto& r = active[i];
            if (--r.turns_left > 0) continue;
            const FocusNode* n = find(r.node_id);
            if (n) {
                completed.insert(n->id);
                // M1 (MIN): delty neuronow z danych (puste = most milczy).
                for (const auto& [neuron, delta] : n->neuron_deltas)
                    last_completion_deltas.emplace_back(neuron, delta);
                msgs.push_back("Program ukończony: " + n->name_pl);
            }
            active.erase(active.begin() + static_cast<long>(i));
        }
        // kaskada wykluczen: ukonczenie galezi wylacza wezly z nia sparowane
        for (const auto& n : nodes) {
            if (excluded.size() >= kMaxExcluded) break;
            if (completed.count(n.id)) continue;
            for (const auto& ex : n.excludes) {
                if (!completed.count(ex)) continue;
                if (std::find(excluded.begin(), excluded.end(), n.id) == excluded.end()) {
                    excluded.push_back(n.id);
                    msgs.push_back("Galezi wylaczona: " + n.name_pl + " (wybrano: " +
                                   (find(ex) ? find(ex)->name_pl : ex) + ")");
                }
                break;
            }
        }
        return msgs;
    }

    // --- serializacja (append-only, tolerancja pustych pol) ---
    void save(std::ostream& f) const {
        for (const auto& id : completed) f << "focus|done|" << id << "\n";
        for (const auto& r : active) f << "focus|run|" << r.node_id << "|" << r.turns_left << "\n";
        for (const auto& id : excluded) f << "focus|excl|" << id << "\n";
    }

    // ln = tresc po prefiksie "focus|". Zwraca true, gdy linia obsluzona.
    bool load_line(const std::string& ln) {
        std::stringstream ss(ln);
        std::string tag, id, tl;
        std::getline(ss, tag, '|');
        std::getline(ss, id, '|');
        std::getline(ss, tl, '|');
        if (id.empty()) return false;
        if (tag == "done") {
            if (completed.size() < kMaxCompleted) completed.insert(id);
            return true;
        }
        if (tag == "run") {
            if (active.size() < kMaxActive) active.push_back({id, tl.empty() ? 1 : std::clamp(std::atoi(tl.c_str()), 1, 240)});
            return true;
        }
        if (tag == "excl") {
            if (excluded.size() < kMaxExcluded) excluded.push_back(id);
            return true;
        }
        return false;
    }

    // --- wczytanie drzewa z danych (RAZ przy init) ---
    bool load_tree_json(const std::string& path) {
        std::string txt;
        if (!jsonutil::read_file(path, txt)) return false;
        nodes.clear();
        paths.clear();

        for (const auto& obj : jsonutil::extract_obj_arr(txt, "paths")) {
            FocusPath p;
            p.id = jsonutil::extract_str(obj, "id");
            p.name_pl = jsonutil::extract_str(obj, "name_pl", p.id);
            p.desc_pl = jsonutil::extract_str(obj, "desc_pl");
            p.milestone_turns = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "milestone_turns", 10)), 1, 240);
            if (!p.id.empty() && !find_path(p.id)) paths.push_back(std::move(p));
        }

        std::set<std::string> seen_ids;
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "nodes")) {
            FocusNode n;
            n.id = jsonutil::extract_str(obj, "id");
            if (n.id.empty() || seen_ids.count(n.id)) continue; // walidacja: unikalne id
            n.name_pl = jsonutil::extract_str(obj, "name_pl", n.id);
            n.desc_pl = jsonutil::extract_str(obj, "desc_pl");
            n.path_id = jsonutil::extract_str(obj, "path_id");
            n.level = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "level", 0)), 0, 15);
            n.row = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "row", 0)), 0, 1);
            n.cost_pc = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "cost_pc", 2)), 0, 20);
            n.duration_turns = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "duration_turns", 12)), 1, 240);
            for (const auto& robj : jsonutil::extract_obj_arr(obj, "requires")) {
                FocusRequirement req;
                req.kind = jsonutil::extract_str(robj, "kind");
                req.param = jsonutil::extract_str(robj, "param");
                req.value = static_cast<int>(jsonutil::extract_num(robj, "value", 0));
                if (!req.kind.empty()) n.requires.push_back(std::move(req));
            }
            n.excludes = jsonutil::extract_str_arr(obj, "excludes");
            n.unlocks_pl = jsonutil::extract_str_arr(obj, "unlocks_pl");
            n.neuron_deltas = jsonutil::extract_neuron_deltas(obj, "neuron_deltas"); // M1 (MIN)
            seen_ids.insert(n.id);
            nodes.push_back(std::move(n));
        }
        loaded_ = !nodes.empty();
        return loaded_;
    }

    const FocusPath* find_path(const std::string& id) const {
        for (const auto& p : paths)
            if (p.id == id) return &p;
        return nullptr;
    }

private:
    bool loaded_ = false;
};

} // namespace d4gse::focus
