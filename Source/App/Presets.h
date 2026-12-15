#pragma once
#include "I18n.h"
// PEDAL BOARD - PRESETS: a cadeia inteira (efeitos, ordem, todos os ajustes, liga/desliga e ganhos) salva com um nome, sem limite
// de quantidade, em arquivos da pasta de dados do app (nunca no repositorio). Usa o mesmo estado da cadeia dos snapshots (pb::saveState).
// Diferente dos snapshots (6 atalhos rapidos para o palco), os presets ficam guardados com nome e voce escolhe numa lista.
#include <juce_gui_basics/juce_gui_basics.h>
#include "BrandLook.h"
#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

namespace pbui {

struct PresetInfo { juce::String name; juce::File file; juce::Time when; int effects = 0; };

class PresetStore {
public:
    explicit PresetStore(juce::File dir) : dir_(std::move(dir)) { dir_.createDirectory(); }

    // Nome como o usuario escreveu, sem espacos nas pontas, sem caracteres de controle e com no maximo 60 letras.
    static juce::String cleanName(const juce::String& n) {
        juce::String o; for (auto c : n.trim()) { if (c >= 32 && c != 127) o << juce::String::charToString(c); }
        return o.trim().substring(0, 60);
    }
    // Nome do arquivo: so letras, numeros, espaco e - _ . ( ); o resto vira "_" (nunca sai da pasta de presets).
    juce::File fileFor(const juce::String& name) const {
        juce::String safe; for (auto c : cleanName(name)) safe << juce::String::charToString((juce::juce_wchar) (juce::CharacterFunctions::isLetterOrDigit(c) || c == ' ' || c == '-' || c == '_' || c == '.' || c == '(' || c == ')' ? c : '_'));
        safe = safe.trimCharactersAtStart(". ").trimEnd(); if (safe.isEmpty()) safe = "preset";
        return dir_.getChildFile(safe + ".pbpreset");
    }
    bool exists(const juce::String& name) const { return fileFor(name).existsAsFile(); }

    bool save(const juce::String& name, const juce::XmlElement& state) const {
        juce::XmlElement w("PBPRESET"); w.setAttribute("nome", cleanName(name)); w.setAttribute("criado", juce::Time::getCurrentTime().toISO8601(true));
        w.addChildElement(new juce::XmlElement(state));
        const auto f = fileFor(name); const auto tmp = f.withFileExtension("tmp");
        if (!w.writeTo(tmp)) return false;                       // grava num arquivo temporario e so entao troca (nunca deixa um preset pela metade)
        return tmp.moveFileTo(f);
    }
    std::vector<PresetInfo> list() const {
        std::vector<PresetInfo> v;
        for (const auto& f : dir_.findChildFiles(juce::File::findFiles, false, "*.pbpreset")) {
            auto x = juce::parseXML(f); if (!x || !x->hasTagName("PBPRESET")) continue;
            PresetInfo p; p.file = f; p.name = x->getStringAttribute("nome", f.getFileNameWithoutExtension()); p.when = f.getLastModificationTime();
            if (auto* st = x->getFirstChildElement()) for (auto* e : st->getChildWithTagNameIterator("PEDAL")) { (void) e; ++p.effects; }
            v.push_back(std::move(p));
        }
        std::sort(v.begin(), v.end(), [](const PresetInfo& a, const PresetInfo& b) { return a.when > b.when; });
        return v;
    }
    std::unique_ptr<juce::XmlElement> load(const juce::File& f) const {
        auto x = juce::parseXML(f); if (!x || !x->hasTagName("PBPRESET")) return nullptr;
        auto* st = x->getFirstChildElement(); return st ? std::make_unique<juce::XmlElement>(*st) : nullptr;
    }
    bool remove(const juce::File& f) const { return f.getParentDirectory() == dir_ && f.hasFileExtension("pbpreset") && f.deleteFile(); }

private:
    juce::File dir_;
};

class PresetsPanel : public juce::Component, private juce::ListBoxModel {
public:
    struct Hooks {
        std::function<std::unique_ptr<juce::XmlElement>()> current;   // estado da cadeia agora
        std::function<bool(const juce::XmlElement&)> apply;           // substitui a cadeia por este estado
        std::function<void(const juce::String&, int)> flash;
        std::function<void()> close;                                  // fecha o painel (adiado: nunca destroi o painel dentro dele mesmo)
        std::function<juce::Component*()> dialogParent;
        std::function<void(const juce::String&, const juce::String&, int)> backup;   // copia o preset salvo para a conta (nome, estado XML, n. de efeitos); vazio na build local
        std::function<void(std::function<bool(const juce::String&)>, std::function<bool(const juce::String&, const juce::String&)>, std::function<void(bool, int)>)> restore;   // baixa da conta os presets que faltam
        std::function<bool()> signedIn;
    };
    static juce::String U(const char* s) { return juce::String::fromUTF8(s); }
    static juce::String U(const juce::String& s) { return s; }

    PresetsPanel(PresetStore& s, Hooks h) : store(s), hk(std::move(h)) {
        auto btn = [this](juce::TextButton& b, const juce::String& t, const juce::String& tip, std::function<void()> f) { b.setButtonText(t); b.setTooltip(tip); b.onClick = std::move(f); addAndMakeVisible(b); };
        btn(saveBtn, U(TR("SALVAR A CADEIA ATUAL...")), U(TR("Guarda a cadeia que est\xc3\xa1 na tela (efeitos, ordem, ajustes e liga/desliga) com um nome.")), [this] { askName(); });
        btn(loadBtn, TR("CARREGAR"), U(TR("Troca a cadeia atual pelo preset selecionado. Dois cliques na linha tamb\xc3\xa9m carregam.")), [this] { loadSelected(); });
        btn(delBtn, TR("APAGAR"), U(TR("Apaga o preset selecionado (pede confirma\xc3\xa7\xc3\xa3o).")), [this] { deleteSelected(); });
        if (hk.restore) btn(restoreBtn, U(TR("RESTAURAR DA CONTA")), U(TR("Baixa da sua conta ED AUDIO os presets que n\xc3\xa3o est\xc3\xa3o neste computador. Todo preset que voc\xc3\xaa salva \xc3\xa9 copiado para a conta automaticamente.")), [this] { restoreNow(); });
        btn(closeBtn, TR("FECHAR"), "", [this] { if (hk.close) hk.close(); });
        list.setModel(this); list.setRowHeight(48); list.setColour(juce::ListBox::backgroundColourId, BrandLook::bg2.darker(0.4f)); addAndMakeVisible(list);
        refresh();
    }
    void paint(juce::Graphics& g) override {
        auto b = getLocalBounds().toFloat(); g.setColour(BrandLook::bg); g.fillRoundedRectangle(b, 14.f); g.setColour(BrandLook::brand); g.drawRoundedRectangle(b.reduced(1.f), 14.f, 2.f);
        g.setColour(BrandLook::brand); g.setFont(juce::FontOptions(17.f).withKerningFactor(0.14f)); g.drawText("PRESETS", 24, 14, 300, 32, juce::Justification::centredLeft);
        g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(14.f));
        g.drawFittedText(U(TR("Um preset guarda a cadeia inteira: os efeitos, a ordem, todos os ajustes e o liga/desliga de cada um. Carregar um preset troca a cadeia atual. Os snapshots (1 a 6) continuam sendo os atalhos r\xc3\xa1pidos para tocar ao vivo.")),
                         juce::Rectangle<int>(24, 46, getWidth() - 48, 40), juce::Justification::topLeft, 2, 1.f);
        if (rows.empty()) { g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(17.f)); g.drawFittedText(U(TR("Nenhum preset ainda.\nMonte uma cadeia e clique em SALVAR A CADEIA ATUAL.")), list.getBounds().reduced(20), juce::Justification::centred, 3, 1.f); }
    }
    void resized() override {
        auto r = getLocalBounds().reduced(24); r.removeFromTop(30 + 62); auto foot = r.removeFromBottom(40); closeBtn.setBounds(foot.removeFromRight(120)); foot.removeFromRight(10);
        if (hk.restore) { restoreBtn.setBounds(foot.removeFromLeft(220)); }
        delBtn.setBounds(foot.removeFromRight(130)); foot.removeFromRight(10); loadBtn.setBounds(foot.removeFromRight(150)); r.removeFromBottom(10);
        saveBtn.setBounds(r.removeFromTop(36).removeFromLeft(320)); r.removeFromTop(10); list.setBounds(r);
    }

private:
    void refresh() { rows = store.list(); list.updateContent(); if (selected >= (int) rows.size()) selected = -1; list.selectRow(selected); list.repaint(); repaint(); updateButtons(); }
    void updateButtons() { loadBtn.setEnabled(selected >= 0); delBtn.setEnabled(selected >= 0); }
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool sel) override {
        if (row < 0 || row >= (int) rows.size()) return; const auto& p = rows[(size_t) row];
        if (sel) { g.setColour(BrandLook::brand.withAlpha(0.18f)); g.fillRoundedRectangle(2.f, 1.f, (float) w - 4.f, (float) h - 2.f, 8.f); g.setColour(BrandLook::brand); g.drawRoundedRectangle(2.5f, 1.5f, (float) w - 5.f, (float) h - 3.f, 8.f, 1.4f); }
        else if (row & 1) { g.setColour(juce::Colour(0x0cffffff)); g.fillRect(0, 0, w, h); }
        g.setColour(BrandLook::txt); g.setFont(juce::FontOptions(19.f)); g.drawFittedText(p.name, 18, 0, w - 18 - 300, h, juce::Justification::centredLeft, 1, 0.8f);
        g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(15.f));
        g.drawText(juce::String(p.effects) + (p.effects == 1 ? TR(" efeito") : TR(" efeitos")), w - 290, 0, 100, h, juce::Justification::centredLeft);
        g.drawText(p.when.formatted("%d/%m/%Y %H:%M"), w - 180, 0, 170, h, juce::Justification::centredRight);
    }
    void selectedRowsChanged(int row) override { selected = row; updateButtons(); }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override { selected = row; updateButtons(); }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { selected = row; loadSelected(); }

    void loadSelected() {
        if (selected < 0 || selected >= (int) rows.size()) return; const auto p = rows[(size_t) selected];
        auto st = store.load(p.file); if (!st || !hk.apply || !hk.apply(*st)) { if (hk.flash) hk.flash(U(TR("N\xc3\x83O FOI POSS\xc3\x8d" "VEL CARREGAR O PRESET")), 4000); return; }
        if (hk.flash) hk.flash(U(TR("PRESET \"")) + p.name.toUpperCase() + U(TR("\" CARREGADO")), 3000);
        if (hk.close) hk.close();
    }
    void restoreNow() {
        if (!hk.signedIn || !hk.signedIn()) { if (hk.flash) hk.flash(U(TR("ENTRE NA SUA CONTA ED AUDIO EM SETUP PARA RESTAURAR")), 5000); return; }
        if (hk.flash) hk.flash(U(TR("BUSCANDO SEUS PRESETS NA CONTA...")), 3000);
        juce::Component::SafePointer<PresetsPanel> me(this); auto* st = &store; auto fl = hk.flash;
        hk.restore([st](const juce::String& n) { return st->exists(n); },
                   [st](const juce::String& n, const juce::String& xml) { auto x = juce::parseXML(xml); return x && st->save(n, *x); },
                   [me, fl](bool ok, int added) { if (fl) fl(ok ? (added ? juce::String(added) + PresetsPanel::U(TR(" PRESET(S) RESTAURADO(S) DA CONTA")) : PresetsPanel::U(TR("TUDO J\xc3\x81 EST\xc3\x81 NESTE COMPUTADOR"))) : PresetsPanel::U(TR("N\xc3\x83O FOI POSS\xc3\x8d" "VEL FALAR COM A CONTA")), 4000); if (me != nullptr) me->refresh(); });
    }
    void deleteSelected() {
        if (selected < 0 || selected >= (int) rows.size()) return; const auto p = rows[(size_t) selected];
        auto* aw = new juce::AlertWindow(U(TR("Apagar preset?")), U(TR("O preset \"")) + p.name + U(TR("\" ser\xc3\xa1 apagado. Isso n\xc3\xa3o pode ser desfeito.")), juce::MessageBoxIconType::WarningIcon, hk.dialogParent ? hk.dialogParent() : nullptr);
        aw->addButton("Apagar", 1); aw->addButton("Cancelar", 0);
        juce::Component::SafePointer<PresetsPanel> me(this);
        aw->enterModalState(true, juce::ModalCallbackFunction::create([me, aw, p](int r) { if (r == 1 && me != nullptr) { me->store.remove(p.file); me->selected = -1; me->refresh(); if (me->hk.flash) me->hk.flash(U(TR("PRESET APAGADO")), 2500); } delete aw; }), false);
    }
    void askName() {
        auto st = hk.current ? hk.current() : nullptr; int n = 0; if (st) for (auto* e : st->getChildWithTagNameIterator("PEDAL")) { (void) e; ++n; }
        if (n == 0) { if (hk.flash) hk.flash(U(TR("A CADEIA EST\xc3\x81 VAZIA: NADA PARA SALVAR")), 4000); return; }
        auto* aw = new juce::AlertWindow(U(TR("Salvar preset")), U(TR("D\xc3\xaa um nome para esta cadeia (efeitos, ordem, ajustes e liga/desliga).")), juce::MessageBoxIconType::QuestionIcon, hk.dialogParent ? hk.dialogParent() : nullptr);
        aw->addTextEditor("nome", TR("Preset ") + juce::String((int) rows.size() + 1), "Nome"); aw->addButton("Salvar", 1); aw->addButton("Cancelar", 0);
        juce::Component::SafePointer<PresetsPanel> me(this);
        aw->enterModalState(true, juce::ModalCallbackFunction::create([me, aw](int r) { const auto nome = PresetStore::cleanName(aw->getTextEditorContents("nome")); delete aw; if (r == 1 && me != nullptr) me->saveAs(nome); }), false);
    }
    void saveAs(const juce::String& nome) {
        if (nome.isEmpty()) { if (hk.flash) hk.flash(U(TR("D\xc3\x8a UM NOME AO PRESET")), 3000); return; }
        auto go = [this](juce::String name) {
            auto st = hk.current ? hk.current() : nullptr; if (st && hk.backup && store.save(name, *st)) { int n = 0; for (auto* e : st->getChildWithTagNameIterator("PEDAL")) { (void) e; ++n; } hk.backup(name, st->toString(), n); }
            else if (!st || !store.save(name, *st)) { if (hk.flash) hk.flash(U(TR("N\xc3\x83O FOI POSS\xc3\x8d" "VEL SALVAR O PRESET")), 4000); return; }
            refresh(); for (int i = 0; i < (int) rows.size(); ++i) if (rows[(size_t) i].file == store.fileFor(name)) { selected = i; list.selectRow(i); }
            updateButtons(); if (hk.flash) hk.flash(U(TR("PRESET \"")) + name.toUpperCase() + U(TR("\" SALVO")), 3000); };
        if (!store.exists(nome)) { go(nome); return; }
        auto* aw = new juce::AlertWindow(U(TR("Substituir preset?")), U(TR("J\xc3\xa1 existe um preset com o nome \"")) + nome + U(TR("\". Substituir pela cadeia atual?")), juce::MessageBoxIconType::WarningIcon, hk.dialogParent ? hk.dialogParent() : nullptr);
        aw->addButton("Substituir", 1); aw->addButton("Cancelar", 0);
        juce::Component::SafePointer<PresetsPanel> me(this);
        aw->enterModalState(true, juce::ModalCallbackFunction::create([me, aw, nome, go](int r) { delete aw; if (r == 1 && me != nullptr) go(nome); }), false);
    }

    PresetStore& store; Hooks hk; std::vector<PresetInfo> rows; int selected = -1;
    juce::ListBox list; juce::TextButton saveBtn, loadBtn, delBtn, closeBtn, restoreBtn;
};

} // namespace pbui
