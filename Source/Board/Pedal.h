#pragma once
// PEDAL BOARD - interface comum de um pedal. Cada produto (SUSTAIN, VALORIA, ...) ganha um "adaptador" que implementa isto.
// Os parametros ficam em atomics (a interface escreve, o audio le). process() nao aloca, nao usa locks, nao faz I/O.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace pb {

enum class Kind { Continuous, Toggle, Choice };

struct ParamDesc {
    const char* id;            // identificador estavel (usado para salvar o estado)
    const char* name;          // nome na interface
    float lo, hi, def;         // faixa e valor padrao (unidade natural: dB, %, ms ...)
    Kind kind = Kind::Continuous;
    const char* choices = "";  // Choice: opcoes separadas por '|' (ex.: "FET|OPTO|TUBE"); o valor e o indice 0..n-1
    const char* unit = "";     // texto da unidade ("dB", "%", "ms", "Hz")
    bool logScale = false;     // a interface usa escala logaritmica
};

class Pedal {
public:
    virtual ~Pedal() = default;
    virtual const char* name() const = 0;
    virtual const char* id() const = 0;                       // identificador estavel do pedal ("sustain", "valoria")

    int numParams() const noexcept { return (int) descs.size(); }
    const ParamDesc& desc(int i) const { return descs[(size_t) i]; }
    int indexOf(const char* pid) const noexcept {
        for (size_t i = 0; i < descs.size(); ++i) if (std::strcmp(descs[i].id, pid) == 0) return (int) i;
        return -1;
    }
    float get(int i) const noexcept { return values[(size_t) i].load(std::memory_order_relaxed); }
    // Qualquer valor e aceito: fora de faixa e limitado; NaN/infinito volta ao padrao; Toggle/Choice arredondam para inteiro.
    void set(int i, float v) noexcept {
        if (i < 0 || i >= numParams()) return;
        values[(size_t) i].store(sanitize(descs[(size_t) i], v), std::memory_order_relaxed);
        ver.fetch_add(1, std::memory_order_release);
    }
    void set(const char* pid, float v) noexcept { set(indexOf(pid), v); }
    float get(const char* pid) const noexcept { const int i = indexOf(pid); return i < 0 ? 0.f : get(i); }
    void resetToDefaults() noexcept { for (int i = 0; i < numParams(); ++i) set(i, descs[(size_t) i].def); }
    uint32_t version() const noexcept { return ver.load(std::memory_order_acquire); }

    static float sanitize(const ParamDesc& d, float v) noexcept {
        if (!std::isfinite(v)) return d.def;
        v = std::clamp(v, d.lo, d.hi);
        if (d.kind != Kind::Continuous) v = std::round(v);
        return v;
    }

    std::atomic<bool> bypass{false};                           // contorno do pedal (tratado pela Board, com crossfade)

    virtual void prepare(double sampleRate, int maxBlock) = 0;
    // Processa um bloco estereo no lugar. l e r sempre validos (guitarra mono = l == r).
    virtual void process(float* l, float* r, int n) noexcept = 0;
    virtual void midiCC(int /*cc*/, int /*value*/) noexcept {}
    // true: o pedal trata o proprio bypass (rampa, dry alinhado, cauda/trails, gravador vivo) -> a Board SEMPRE chama process() e usa a saida dele
    virtual bool handlesBypass() const noexcept { return false; }
    // Atraso que o pedal introduz, em amostras (oversampling, lookahead, formant...). 0 = nenhum. Soma-se na leitura de latencia do app.
    virtual int latencySamples() const noexcept { return 0; }
    // Estado interno extra (efeitos externos VST3/AU guardam o preset deles aqui). Vazio = nao ha. Thread da interface.
    virtual std::string saveBlob() const { return {}; }
    virtual void loadBlob(const std::string& /*base64*/) {}

protected:
    void define(std::vector<ParamDesc> d) {
        descs = std::move(d);
        values = std::make_unique<std::atomic<float>[]>(descs.size());
        for (size_t i = 0; i < descs.size(); ++i) values[i].store(descs[i].def);
    }
private:
    std::vector<ParamDesc> descs;
    std::unique_ptr<std::atomic<float>[]> values;
    std::atomic<uint32_t> ver{1};
};

} // namespace pb
