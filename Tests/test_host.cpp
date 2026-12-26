// Teste da hospedagem de efeitos externos (VST3): escanear, registrar na biblioteca, processar na cadeia, parametros, estado.
#include "Board/Board.h"
#include "Board/State.h"
#include "Board/PluginHost.h"
#include <cstdio>
using namespace pb;
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    juce::File plugin; { auto all = juce::File(TESTPLUGIN_DIR).findChildFiles(juce::File::findDirectories, true, "TestDrive.vst3"); if (!all.isEmpty()) plugin = all[0]; } std::printf("plugin: %s (existe: %d)\n", plugin.getFullPathName().toRawUTF8(), (int) plugin.exists());
    auto store = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pb_test_effects.xml"); store.deleteFile();
    ExternalEffects ext(store);
    juce::String err; auto found = ext.scan(plugin, err); std::printf("encontrados: %d %s\n", found.size(), err.toRawUTF8()); CHECK(found.size() == 1); if (found.isEmpty()) return 1;
    CHECK(found[0].name == "TestDrive"); CHECK(!found[0].isInstrument);
    juce::String err2; CHECK(ext.scan(juce::File("/nao/existe.vst3"), err2).isEmpty()); CHECK(err2.isNotEmpty());
    const size_t antes = effects().size(); const auto id = ext.add(found[0], Category::Distortion); CHECK(effects().size() == antes + 1);
    const auto* info = findEffect(juce::String(id)); CHECK(info && info->external && info->category == Category::Distortion && info->name == "TESTDRIVE");
    // na cadeia: sinal processado = tanh(ganho*x) com Drive padrao (0,5 -> ganho 11), Level 1
    Board b; b.prepare(FS, 256); auto p = info->make(); CHECK(p != nullptr); if (!p) return 1;
    CHECK(p->numParams() == 4); CHECK(p->indexOf("p0") >= 0);
    std::printf("parametros: %s | %s | %s | %s\n", p->desc(0).name, p->desc(1).name, p->desc(2).name, p->desc(3).name);
    CHECK(std::string(p->desc(2).name) == "Invert" && p->desc(2).kind == Kind::Toggle); CHECK(p->desc(3).kind == Kind::Choice && std::string(p->desc(3).choices) == "SOFT|HARD|FOLD");
    CHECK(std::fabs(p->get(0) - 50.f) < 0.5f);
    CHECK(b.insert(2, std::move(p)));
    auto run = [&](float amp) { std::vector<float> l(256), r(256); for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = amp * std::sin(0.05f * (float) i); auto in = l; for (int k = 0; k < 4; ++k) b.process(l.data(), r.data(), 256);
        for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = amp * std::sin(0.05f * (float) i); auto in2 = l; b.process(l.data(), r.data(), 256); return std::make_pair(in2, l); };
    { auto [in, out] = run(0.2f); double maxerr = 0; for (size_t i = 0; i < in.size(); ++i) maxerr = std::max(maxerr, (double) std::fabs(out[i] - std::tanh(in[i] * 11.f))); std::printf("erro vs tanh (drive 50%%): %.5f\n", maxerr); CHECK(maxerr < 1e-3); }
    b.pedal(2)->set("p2", 1.f);   // Invert
    { auto [in, out] = run(0.2f); double maxerr = 0; for (size_t i = 0; i < in.size(); ++i) maxerr = std::max(maxerr, (double) std::fabs(out[i] + std::tanh(in[i] * 11.f))); CHECK(maxerr < 1e-3); }
    b.pedal(2)->set("p2", 0.f); b.pedal(2)->set("p3", 1.f);   // HARD
    { auto [in, out] = run(0.2f); double maxerr = 0; for (size_t i = 0; i < in.size(); ++i) maxerr = std::max(maxerr, (double) std::fabs(out[i] - std::clamp(in[i] * 11.f, -1.f, 1.f))); CHECK(maxerr < 1e-3); }
    b.pedal(2)->bypass = true; { for (int k = 0; k < 3; ++k) run(0.2f); auto [in, out] = run(0.2f); CHECK(in == out); }
    // estado: parametros + preset interno do plugin (blob) + posicao no slot, em outra cadeia
    b.pedal(2)->bypass = false; b.pedal(2)->set("p0", 80.f); b.pedal(2)->set("p3", 2.f);
    const auto xml = saveState(b)->toString(); CHECK(xml.contains("blob=")); 
    Board c; c.prepare(FS, 256); auto parsed = juce::parseXML(xml); CHECK(parsed && loadState(c, *parsed)); CHECK(c.count() == 1 && c.pedal(2) != nullptr);
    if (c.pedal(2)) { CHECK(std::fabs(c.pedal(2)->get("p0") - 80.f) < 0.5f); CHECK(c.pedal(2)->get("p3") == 2.f); CHECK(std::string(c.pedal(2)->id()) == id); }
    // persistencia do catalogo: apaga da memoria e recarrega do arquivo
    Registry::get().clearExternals(); CHECK(findEffect(juce::String(id)) == nullptr); ExternalEffects ext2(store); ext2.loadAll(); CHECK(findEffect(juce::String(id)) != nullptr);
    CHECK(findEffect(juce::String(id)) && findEffect(juce::String(id))->category == Category::Distortion);
    CHECK(ext2.remove(id)); CHECK(findEffect(juce::String(id)) == nullptr); ExternalEffects ext3(store); ext3.loadAll(); CHECK(findEffect(juce::String(id)) == nullptr);
    // estado com efeito externo que sumiu do catalogo: o slot e ignorado, o resto carrega
    Board d; d.prepare(FS, 256); CHECK(loadState(d, *parsed)); CHECK(d.count() == 0);
    // produtos ED AUDIO instalados (.pkg da loja): descoberta pelo nome do pacote, com a categoria da tabela
    { int n = 0; edAudioTable(n); CHECK(n == 95); CHECK(edAudioCategory("ED AUDIO Mini 1") == (int) Category::Amplifiers); CHECK(edAudioCategory("ED AUDIO 2x12 Professional") == (int) Category::Cabinets);
      CHECK(edAudioCategory("ED AUDIO Dynamic 57 Reference Mic Monitor") == (int) Category::Cabinets); CHECK(edAudioCategory("ED AUDIO Nao Existe") == -1);
      auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pb_edaudio_scan"); dir.deleteRecursively(); dir.createDirectory();
      const auto fake = dir.getChildFile("ED AUDIO Mini 1.vst3"); plugin.copyDirectoryTo(fake);
      for (auto& so : fake.findChildFiles(juce::File::findFiles, true, "*.so")) so.moveFileTo(so.getSiblingFile("ED AUDIO Mini 1.so"));
      dir.getChildFile("ED AUDIO Outro Plugin.vst3").createDirectory();   // nome fora da tabela: ignorado
      ExternalEffects e2(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pb_test_effects2.xml"));
      auto got = e2.discoverEdAudio({ dir }, {}, {}); std::printf("descobertos: %d\n", got.size()); CHECK(got.size() == 1); if (got.size() == 1) CHECK(got[0].cat == Category::Amplifiers);
      juce::StringArray reg; reg.add(fake.getFullPathName()); CHECK(e2.discoverEdAudio({ dir }, reg, {}).isEmpty());   // ja registrado: nao repete
      CHECK(e2.discoverEdAudio({ juce::File("/nao/existe") }, {}, {}).isEmpty()); dir.deleteRecursively(); }
    std::printf(fails ? "%d falha(s)\n" : "host: todos os testes passaram\n", fails);
    return fails != 0;
}
