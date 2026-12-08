// d4gse_json.hpp - proste helpery do parsowania JSON (wzor: d4gse_world.hpp)
#pragma once

#include <string>
#include <vector>
#include <fstream>
#include <sstream>

namespace jsonutil {

inline bool read_file(const std::string& path, std::string& out) {
    std::ifstream f(path);
    if (!f) return false;
    out.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return !out.empty();
}

inline std::string extract_str(const std::string& obj, const std::string& key, const std::string& def = "") {
    std::string pat = "\"" + key + "\"";
    size_t p = obj.find(pat);
    if (p == std::string::npos) return def;
    p = obj.find(':', p + pat.size());
    if (p == std::string::npos) return def;
    size_t q1 = obj.find('"', p + 1);
    if (q1 == std::string::npos) return def;
    size_t q2 = obj.find('"', q1 + 1);
    if (q2 == std::string::npos) return def;
    return obj.substr(q1 + 1, q2 - q1 - 1);
}

inline float extract_num(const std::string& obj, const std::string& key, float def = 0.0f) {
    std::string pat = "\"" + key + "\"";
    size_t p = obj.find(pat);
    if (p == std::string::npos) return def;
    p = obj.find(':', p + pat.size());
    if (p == std::string::npos) return def;
    while (p + 1 < obj.size() && (obj[p + 1] == ' ' || obj[p + 1] == '\t')) ++p;
    return static_cast<float>(std::atof(obj.c_str() + p + 1));
}

inline std::string find_array_slice(const std::string& txt, const std::string& key) {
    const std::string pat = "\"" + key + "\"";
    size_t p = txt.find(pat);
    if (p == std::string::npos) return "";
    const size_t b1 = txt.find('[', p + pat.size());
    if (b1 == std::string::npos) return "";
    int depth = 0;
    for (size_t i = b1; i < txt.size(); ++i) {
        if (txt[i] == '[') ++depth;
        else if (txt[i] == ']') {
            --depth;
            if (depth == 0) return txt.substr(b1, i - b1 + 1);
        }
    }
    return "";
}

inline std::vector<std::string> split_objects(const std::string& arr_txt) {
    std::vector<std::string> objs;
    int depth = 0;
    size_t start = std::string::npos;
    for (size_t i = 0; i < arr_txt.size(); ++i) {
        if (arr_txt[i] == '{') {
            if (depth == 0) start = i;
            ++depth;
        } else if (arr_txt[i] == '}') {
            --depth;
            if (depth == 0 && start != std::string::npos) {
                objs.push_back(arr_txt.substr(start, i - start + 1));
                start = std::string::npos;
            }
        }
    }
    return objs;
}

inline std::vector<std::string> extract_obj_arr(const std::string& txt, const std::string& key) {
    std::vector<std::string> out;
    std::string pat = "\"" + key + "\"";
    size_t p = txt.find(pat);
    if (p == std::string::npos) return out;
    size_t b1 = txt.find('[', p);
    size_t b2 = txt.rfind(']');
    if (b1 == std::string::npos || b2 == std::string::npos) return out;
    std::string arr = txt.substr(b1 + 1, b2 - b1 - 1);
    int depth = 0;
    size_t start = 0;
    for (size_t i = 0; i < arr.size(); ++i) {
        if (arr[i] == '{') {
            if (depth == 0) start = i;
            ++depth;
        } else if (arr[i] == '}') {
            --depth;
            if (depth == 0) {
                out.push_back(arr.substr(start, i - start + 1));
            }
        }
    }
    return out;
}

inline std::vector<std::string> extract_str_arr(const std::string& obj, const std::string& key) {
    std::vector<std::string> out;
    std::string pat = "\"" + key + "\"";
    size_t p = obj.find(pat);
    if (p == std::string::npos) return out;
    size_t b1 = obj.find('[', p);
    size_t b2 = obj.find(']', b1);
    if (b1 == std::string::npos || b2 == std::string::npos) return out;
    std::string arr = obj.substr(b1 + 1, b2 - b1 - 1);
    std::stringstream ss(arr);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        size_t q1 = tok.find('"');
        size_t q2 = tok.rfind('"');
        if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1) {
            out.push_back(tok.substr(q1 + 1, q2 - q1 - 1));
        }
    }
    return out;
}

inline std::vector<std::pair<std::string, float>> extract_neuron_deltas(const std::string& obj, const std::string& key) {
    std::vector<std::pair<std::string, float>> out;
    for (const auto& e : extract_obj_arr(obj, key)) {
        const std::string n = extract_str(e, "neuron");
        if (n.empty()) continue;
        float d = extract_num(e, "delta", 0.0f);
        if (std::fabs(d) > 0.04f) d = d > 0.0f ? 0.04f : -0.04f;
        if (std::fabs(d) < 1e-4f) continue;
        out.emplace_back(n, d);
        if (out.size() >= 2) break;
    }
    return out;
}

} // namespace jsonutil
