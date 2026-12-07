// opti: bench cache nazwa->ptr w read_neuron_value (przed/po) — standalone.
// Sztuczny wektor neuronow w pamieci wlasnego procesu (safe_read czyta przez
// SEH-memcpy, wiec adresy wprocesowe dzialaja bez podpinania gry).
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <cmath>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "d4gse_engine.hpp"

using d4gse::engine::GameBridge;
using d4gse::engine::off::NEURON_TARG;

static constexpr int kNeurons = 64;

// Kopia STAREJ implementacji (skan liniowy bez cache) do porownania.
static float read_neuron_value_linear(uintptr_t exe_base, const std::string& name, float fallback) {
    if (!exe_base || name.empty()) return fallback;
    uintptr_t vec_beg = 0, vec_end = 0;
    if (!d4gse::engine::safe_read(exe_base + d4gse::engine::RVA_NEURON_VEC_BEGIN, vec_beg) ||
        !d4gse::engine::safe_read(exe_base + d4gse::engine::RVA_NEURON_VEC_END, vec_end) ||
        vec_beg < 0x10000 || vec_end <= vec_beg)
        return fallback;
    size_t count = std::min<size_t>(2048, (vec_end - vec_beg) / 4);
    for (size_t i = 0; i < count; ++i) {
        uintptr_t np = 0;
        if (!d4gse::engine::safe_read(vec_beg + i * 4, np) || np < 0x10000) continue;
        std::string nname = d4gse::engine::read_msvc_string(np + 0x20);
        if (nname == name) {
            float v = fallback;
            if (d4gse::engine::safe_read(np + NEURON_TARG, v) && v >= -1.0f && v <= 2.0f)
                return std::clamp(v, 0.0f, 1.0f);
            return fallback;
        }
    }
    return fallback;
}

int main() {
    // Strona pamieci jako sztuczny exe_base (RVA wektora neuronow ~0x3F80E0).
    const uintptr_t region = reinterpret_cast<uintptr_t>(
        VirtualAlloc(nullptr, 0x500000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!region) { std::cerr << "FAIL: VirtualAlloc\n"; return 1; }

    // Wektor wskaznikow neuronow: tablica w regionie (0x100000), jej adres pod
    // exe_base+RVA_NEURON_VEC_BEGIN/END (tak trzyma to gra).
    uintptr_t neuron_ptrs[kNeurons];
    for (int i = 0; i < kNeurons; ++i) {
        uintptr_t np = region + 0x2000 + static_cast<size_t>(i) * 0x100;
        neuron_ptrs[i] = np;
        unsigned char n[0x100];
        std::memset(n, 0, 0x100);
        // MSVC string inline (cap < 16): [0x20..0x2F] znaki, +0x30 size, +0x34 cap.
        const std::string name = "Neuron" + std::to_string(i);
        std::memcpy(n + 0x20, name.c_str(), name.size());
        const uint32_t size = static_cast<uint32_t>(name.size());
        const uint32_t cap = 15;
        std::memcpy(n + 0x30, &size, 4);
        std::memcpy(n + 0x34, &cap, 4);
        const float val = 0.5f + 0.001f * i; // NEURON_TARG = +0x5C
        std::memcpy(n + NEURON_TARG, &val, 4);
        std::memcpy(reinterpret_cast<void*>(np), n, 0x100); // pod adres skanowany
    }
    const uintptr_t vec_storage = region + 0x100000;
    std::memcpy(reinterpret_cast<void*>(vec_storage), neuron_ptrs, sizeof(neuron_ptrs));
    const uintptr_t vec_beg_addr = region + d4gse::engine::RVA_NEURON_VEC_BEGIN;
    std::memcpy(reinterpret_cast<void*>(vec_beg_addr), &vec_storage, sizeof(vec_storage));
    const uintptr_t vec_end_addr = region + d4gse::engine::RVA_NEURON_VEC_END;
    const uintptr_t vec_end_val = vec_storage + sizeof(neuron_ptrs);
    std::memcpy(reinterpret_cast<void*>(vec_end_addr), &vec_end_val, sizeof(vec_end_val));

    GameBridge gb;
    gb.exe_base = region;
    const std::string target = "Neuron63"; // najgorszy przypadek (koniec skanu)

    // Poprawnosc: stara i nowa droga zwracaja to samo (i to NIE jest fallback).
    const float old_v = read_neuron_value_linear(gb.exe_base, target, 0.5f);
    const float new_v = gb.read_neuron_value(target, 0.5f);
    const float expected = 0.5f + 0.001f * 63;
    if (old_v != new_v) { std::cerr << "FAIL: rozjazd wartosci " << old_v << " != " << new_v << "\n"; return 1; }
    if (std::fabs(old_v - expected) > 1e-4f) {
        std::cerr << "FAIL: sztuczny neuron nieznaleziony (zwrocono " << old_v << ")\n";
        return 1;
    }

    // Pomiar: 2000 odczytow (SEH x86 jest drogi — srednia na odczyt), najgorszy przypadek.
    constexpr int kIter = 2000;
    auto t0 = std::chrono::steady_clock::now();
    double acc = 0.0;
    for (int i = 0; i < kIter; ++i) acc += read_neuron_value_linear(gb.exe_base, target, 0.5f);
    auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < kIter; ++i) acc += gb.read_neuron_value(target, 0.5f);
    auto t2 = std::chrono::steady_clock::now();
    const double ns_old = std::chrono::duration<double, std::nano>(t1 - t0).count() / kIter;
    const double ns_new = std::chrono::duration<double, std::nano>(t2 - t1).count() / kIter;

    std::printf("BEFORE (skan liniowy): %.0f ns/odczyt\n", ns_old);
    std::printf("AFTER  (cache ptr):    %.0f ns/odczyt\n", ns_new);
    std::printf("przyspieszenie: %.1fx (acc=%.1f, suma kontrolna)\n", ns_old / ns_new, acc);

    if (ns_new >= ns_old) { std::cerr << "FAIL: cache nie szybszy\n"; return 1; }
    std::cout << "ALL_NEURON_CACHE_BENCH_PASSED\n";
    VirtualFree(reinterpret_cast<void*>(region), 0, MEM_RELEASE);
    return 0;
}
