#pragma once
// Adaptador do ED AUDIO AETHER (reverb hibrido de dois engines + gravador integrado) para a cadeia. Usa o motor e o gravador do repositorio reverb (e o gravador do chorus).
// O pedal trata o PROPRIO bypass (rampa de 20 ms, dry alinhado pela latencia, TRAILS: a cauda continua sem nova excitacao) e mantem o gravador vivo mesmo contornado.
// Parametros = tabela unica do repositorio (ids estaveis). O snapshot B do MORPH e as referencias das IRs de usuario vao no "blob" do estado, junto com o id da instancia (pasta dos takes).
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include "Pedal.h"
#include "Aether/AetherChannel.h"

namespace pb {

class AetherPedal : public Pedal {
public:
    AetherPedal() {
        std::vector<ParamDesc> d; d.reserve((size_t) aether::kNumParams); for (int i = 0; i < aether::kNumParams; ++i) { const auto& a = aether::def(i); d.push_back({ a.id, a.name, a.lo, a.hi, a.def, a.kind == aether::Kind::Continuous ? Kind::Continuous : (a.kind == aether::Kind::Toggle ? Kind::Toggle : Kind::Choice), a.choices, a.unit, a.log }); }
        define(std::move(d)); instanceId = newId(); morphB = aether::Params();
    }
    ~AetherPedal() override { stopWorker(); }
    const char* name() const override { return "AETHER"; }
    const char* id() const override { return "aether"; }
    bool handlesBypass() const noexcept override { return true; }
    void prepare(double sr, int maxBlock) override { stopWorker(); fs = sr; ch.prepare(sr, storageDir(), maxBlock); applyNow(); for (int i = 0; i < 2; ++i) if (!irPaths[(size_t) i].empty()) loadIr(i, irPaths[(size_t) i]); startWorker(); }
    void process(float* l, float* r, int n) noexcept override { ch.eng.bypassReq.store(bypass.load(std::memory_order_relaxed), std::memory_order_relaxed); ch.process(l, r, n); mIn.store(std::max(ch.eng.inPeakL.load(), ch.eng.inPeakR.load())); mOut.store(std::max(ch.eng.outPeakL.load(), ch.eng.outPeakR.load())); mCpu.store(ch.eng.cpu.load()); }
    int latencySamples() const noexcept { return ch.eng.latencySamples(); } double sampleRate() const noexcept { return fs; }
    aether::Channel& channel() noexcept { return ch; }
    std::string storageDir() const { return storageBase + "/" + instanceId; } void setStorageBase(const std::string& b) { storageBase = b; } std::string instance() const { return instanceId; }
    std::atomic<float> mIn{0.f}, mOut{0.f}, mCpu{0.f};
    aether::Params toParams() const { aether::Params p; for (int i = 0; i < aether::kNumParams; ++i) p.v[(size_t) i] = get(i); return p; }
    void fromParams(const aether::Params& p) { for (int i = 0; i < aether::kNumParams; ++i) if (std::fabs(get(i) - p.v[(size_t) i]) > 1e-6f) set(i, p.v[(size_t) i]); }
    aether::Params morph() const { std::lock_guard<std::mutex> lk(mx); return morphB; } void setMorph(const aether::Params& b) { { std::lock_guard<std::mutex> lk(mx); morphB = b; } ver2.fetch_add(1); }
    std::string irPath(int slot) const { std::lock_guard<std::mutex> lk(mx); return irPaths[(size_t) (slot & 1)]; } void setIrPath(int slot, const std::string& p) { std::lock_guard<std::mutex> lk(mx); irPaths[(size_t) (slot & 1)] = p; }
    // estado extra: id da instancia | snapshot B (csv) | IRs (percent-encoded). Takes e transporte NAO fazem parte do estado.
    std::string saveBlob() const override { std::string s = instanceId + "|"; const auto b = morph(); for (int i = 0; i < aether::kNumParams; ++i) { char t[32]; std::snprintf(t, sizeof t, "%.6g", (double) b.v[(size_t) i]); s += t; if (i + 1 < aether::kNumParams) s += ","; } for (int i = 0; i < 2; ++i) s += "|" + enc(irPath(i)); return s; }
    void loadBlob(const std::string& blob) override {
        std::vector<std::string> parts; size_t a = 0; for (;;) { const size_t q = blob.find('|', a); parts.push_back(blob.substr(a, q == std::string::npos ? std::string::npos : q - a)); if (q == std::string::npos) break; a = q + 1; } if (parts.empty() || parts[0].empty() || parts[0].size() > 64) return; for (char c : parts[0]) if (!std::isalnum((unsigned char) c)) return;
        if (parts[0] != instanceId) { instanceId = parts[0]; if (fs > 0) ch.prepare(fs, storageDir(), 512); }
        if (parts.size() >= 2) { aether::Params b; size_t pos = 0; for (int i = 0; i < aether::kNumParams; ++i) { const size_t q = parts[1].find(',', pos); const std::string tok = parts[1].substr(pos, q == std::string::npos ? std::string::npos : q - pos); try { b.set(i, std::stof(tok)); } catch (...) {} if (q == std::string::npos) break; pos = q + 1; } setMorph(b); }
        for (int i = 0; i < 2 && (size_t) (2 + i) < parts.size(); ++i) { const std::string p = dec(parts[(size_t) (2 + i)]); setIrPath(i, p); if (fs > 0 && !p.empty()) loadIr(i, p); }
    }
    void loadIr(int slot, const std::string& path) { std::string err; auto raw = aether::loadWavIr(path, err, 30.0); if (raw) { raw->name = path; ch.eng.setIrLayer(slot, raw); } }
private:
    static std::string newId() { std::random_device rd; std::mt19937_64 g(((uint64_t) rd() << 32) ^ rd()); char b[40]; std::snprintf(b, sizeof b, "%016llx", (unsigned long long) g()); return b; }
    static std::string enc(const std::string& s) { std::string o; for (unsigned char c : s) { if (c == '|' || c == '%' || c < 32) { char t[8]; std::snprintf(t, sizeof t, "%%%02X", c); o += t; } else o += (char) c; } return o; }
    static std::string dec(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '%' && i + 2 < s.size() + 0 && std::isxdigit((unsigned char) s[i + 1]) && std::isxdigit((unsigned char) s[i + 2])) { o += (char) std::stoi(s.substr(i + 1, 2), nullptr, 16); i += 2; } else o += s[i]; } return o; }
    void applyNow() { const auto b = morph(); ch.eng.setParams(toParams(), &b); applied = version(); appliedB = ver2.load(); }
    void startWorker() { std::lock_guard<std::mutex> lk(wm); quit = false; worker = std::thread([this] { loop(); }); }
    void stopWorker() { { std::lock_guard<std::mutex> lk(wm); quit = true; } wcv.notify_all(); if (worker.joinable()) worker.join(); }
    void loop() { std::unique_lock<std::mutex> lk(wm); while (!quit) { wcv.wait_for(lk, std::chrono::milliseconds(8)); if (quit) break; const uint32_t v = version(), v2 = ver2.load(); if (v != applied || v2 != appliedB) { lk.unlock(); applyNow(); lk.lock(); } ch.service(); } }
    aether::Channel ch; double fs = 48000.0; uint32_t applied = 0, appliedB = 0; std::atomic<uint32_t> ver2{0}; mutable std::mutex mx; aether::Params morphB; std::array<std::string, 2> irPaths;
    std::string instanceId, storageBase = (std::getenv("HOME") ? std::string(std::getenv("HOME")) : std::string("/tmp")) + "/Library/Application Support/PEDALBOARD/aether-takes";
    std::thread worker; std::mutex wm; std::condition_variable wcv; bool quit = true;
};

} // namespace pb
