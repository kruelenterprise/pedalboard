#pragma once
// PEDAL BOARD - cadeia de pedais: guitarra -> [pedal 1] -> [pedal 2] -> ... -> saida.
// Ordem trocavel e bypass por pedal com crossfade (sem estalo). Tudo no caminho de audio e sem alocacao nem locks.
#include "Pedal.h"
#include <array>

namespace pb {

class Board {
public:
    static constexpr int kMaxPedals = 8;

    // Antes de prepare(). Retorna o indice do pedal (ou -1 se a cadeia estiver cheia).
    int add(std::unique_ptr<Pedal> p) {
        if (count >= kMaxPedals || !p) return -1;
        pedals[(size_t) count] = std::move(p);
        setOrderPacked(pack(identityOrder(count + 1), count + 1));
        return count++;
    }
    int size() const noexcept { return count; }
    Pedal& pedal(int i) { return *pedals[(size_t) i]; }
    const Pedal& pedal(int i) const { return *pedals[(size_t) i]; }

    void prepare(double sr, int maxBlock) {
        maxBlk = std::max(16, maxBlock);
        scrL.assign((size_t) maxBlk, 0.f); scrR.assign((size_t) maxBlk, 0.f);
        for (int i = 0; i < count; ++i) { pedals[(size_t) i]->prepare(sr, maxBlk); mix[(size_t) i] = pedals[(size_t) i]->bypass.load() ? 0.f : 1.f; }
    }

    // ---- ordem (posicao 0 = primeiro pedal depois da guitarra)
    std::vector<int> order() const {
        std::vector<int> o; const uint32_t p = packed.load(std::memory_order_acquire);
        for (int s = 0; s < count; ++s) o.push_back((int) ((p >> (4 * s)) & 0xF));
        return o;
    }
    // Aceita so permutacoes validas de 0..size()-1; retorna false (e nao muda nada) caso contrario.
    bool setOrder(const std::vector<int>& o) {
        if ((int) o.size() != count) return false;
        std::array<bool, kMaxPedals> seen{};
        for (int v : o) { if (v < 0 || v >= count || seen[(size_t) v]) return false; seen[(size_t) v] = true; }
        setOrderPacked(pack(o, count)); return true;
    }
    bool moveEarlier(int pos) { auto o = order(); if (pos <= 0 || pos >= count) return false; std::swap(o[(size_t) pos], o[(size_t) pos - 1]); return setOrder(o); }
    bool moveLater(int pos)   { auto o = order(); if (pos < 0 || pos >= count - 1) return false; std::swap(o[(size_t) pos], o[(size_t) pos + 1]); return setOrder(o); }

    void midiCC(int cc, int value) noexcept { for (int i = 0; i < count; ++i) pedals[(size_t) i]->midiCC(cc, value); }

    // ---- audio (thread de audio)
    std::atomic<float> inGainDb{0.f}, outGainDb{0.f};          // -24..+24 dB
    std::atomic<float> inPeak{0.f}, outPeak{0.f};              // pico do ultimo bloco (para medidores)

    void process(float* l, float* r, int n) noexcept {
        while (n > 0) { const int k = std::min(n, maxBlk); processBlock(l, r, k); l += k; r += k; n -= k; }
    }

private:
    void processBlock(float* l, float* r, int n) noexcept {
        const float gi = dbToLin(inGainDb.load()), go = dbToLin(outGainDb.load());
        float pi = 0.f;
        for (int i = 0; i < n; ++i) { l[i] = fin(l[i]) * gi; r[i] = fin(r[i]) * gi; pi = std::max(pi, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
        inPeak.store(pi, std::memory_order_relaxed);
        const uint32_t p = packed.load(std::memory_order_acquire);
        for (int s = 0; s < count; ++s) {
            const int idx = (int) ((p >> (4 * s)) & 0xF); Pedal& ped = *pedals[(size_t) idx];
            const float target = ped.bypass.load(std::memory_order_relaxed) ? 0.f : 1.f; float& m = mix[(size_t) idx];
            if (target == 0.f && m == 0.f) continue;                       // contornado: o sinal passa direto
            if (target == 1.f && m == 1.f) { ped.process(l, r, n); continue; }
            std::memcpy(scrL.data(), l, sizeof(float) * (size_t) n); std::memcpy(scrR.data(), r, sizeof(float) * (size_t) n);
            ped.process(scrL.data(), scrR.data(), n);                      // transicao: crossfade linear ao longo do bloco
            for (int i = 0; i < n; ++i) { const float a = m + (target - m) * (float) (i + 1) / (float) n;
                l[i] = (1.f - a) * l[i] + a * fin(scrL[(size_t) i]); r[i] = (1.f - a) * r[i] + a * fin(scrR[(size_t) i]); }
            m = target;
        }
        float po = 0.f;
        for (int i = 0; i < n; ++i) { l[i] = std::clamp(fin(l[i]) * go, -1.f, 1.f); r[i] = std::clamp(fin(r[i]) * go, -1.f, 1.f); po = std::max(po, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
        outPeak.store(po, std::memory_order_relaxed);
    }
    static float fin(float x) noexcept { return std::isfinite(x) ? x : 0.f; }
    static float dbToLin(float db) noexcept { return std::isfinite(db) ? std::pow(10.f, std::clamp(db, -24.f, 24.f) / 20.f) : 1.f; }
    static std::vector<int> identityOrder(int n) { std::vector<int> o; for (int i = 0; i < n; ++i) o.push_back(i); return o; }
    static uint32_t pack(const std::vector<int>& o, int n) { uint32_t p = 0; for (int s = 0; s < n; ++s) p |= (uint32_t) (o[(size_t) s] & 0xF) << (4 * s); return p; }
    void setOrderPacked(uint32_t p) { packed.store(p, std::memory_order_release); }

    std::array<std::unique_ptr<Pedal>, kMaxPedals> pedals;
    std::array<float, kMaxPedals> mix{};
    std::atomic<uint32_t> packed{0};
    std::vector<float> scrL, scrR;
    int count = 0, maxBlk = 4096;
};

} // namespace pb
