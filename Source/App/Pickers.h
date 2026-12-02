#pragma once
// PEDAL BOARD - seletor de arquivos PROPRIO do app (no lugar da janela do sistema): painel grafite com contorno laranja, lugares
// (Musica, Mesa, Documentos, Downloads...), lista com icones, busca, nome do arquivo (salvar) e botoes em portugues. Abre sobre a interface.
#include <juce_gui_basics/juce_gui_basics.h>
#include "BrandLook.h"

namespace pbui {

class FilePicker : public juce::Component, private juce::ListBoxModel {
public:
    struct Options {
        juce::String title, primary = "ABRIR", patterns = "*"; juce::File start; bool save = false; juce::String defaultName; bool dirsAsFiles = false;   // dirsAsFiles: pacotes .vst3/.component sao "arquivos"
    };
    FilePicker(Options o, std::function<void(juce::File)> done) : opt(std::move(o)), onDone(std::move(done)), wildcard(opt.patterns, "*", "") {
        dir = opt.start.isDirectory() ? opt.start : juce::File::getSpecialLocation(juce::File::userHomeDirectory);
        auto place = [this](const juce::String& label, const juce::File& f) { if (!f.isDirectory()) return; auto b = std::make_unique<juce::TextButton>(label); b->onClick = [this, f] { enter(f); }; b->setTooltip(f.getFullPathName()); addAndMakeVisible(*b); places.push_back(std::move(b)); };
        place(juce::String::fromUTF8("M\xc3\xbasica"), juce::File::getSpecialLocation(juce::File::userMusicDirectory)); place("Mesa", juce::File::getSpecialLocation(juce::File::userDesktopDirectory));
        place("Documentos", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)); place("Downloads", juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Downloads"));
        place("Pasta pessoal", juce::File::getSpecialLocation(juce::File::userHomeDirectory)); place("Discos", juce::File("/Volumes"));
        list.setModel(this); list.setRowHeight(34); list.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff0b0c0d)); list.setColour(juce::ListBox::outlineColourId, BrandLook::edge); list.setOutlineThickness(1); addAndMakeVisible(list);
        filter.setTextToShowWhenEmpty(juce::String::fromUTF8("Buscar nesta pasta..."), BrandLook::dimTxt); filter.onTextChange = [this] { refresh(); }; filter.setFont(juce::FontOptions(16.f)); addAndMakeVisible(filter);
        nameField.setText(opt.defaultName, false); nameField.setReadOnly(!opt.save); nameField.setTextToShowWhenEmpty(opt.save ? "Nome do arquivo" : "Nenhum arquivo selecionado", BrandLook::dimTxt); nameField.setFont(juce::FontOptions(16.f)); nameField.onTextChange = [this] { updateOk(); }; nameField.onReturnKey = [this] { accept(); }; addAndMakeVisible(nameField);
        up.setButtonText(juce::String::fromUTF8("\xe2\x86\x91 SUBIR")); up.onClick = [this] { enter(dir.getParentDirectory()); }; up.setTooltip(juce::String::fromUTF8("Subir para a pasta de cima")); addAndMakeVisible(up);
        ok.setButtonText(opt.primary); ok.onClick = [this] { accept(); }; addAndMakeVisible(ok); cancel.setButtonText("CANCELAR"); cancel.onClick = [this] { finish(juce::File()); }; addAndMakeVisible(cancel);
        setWantsKeyboardFocus(true); refresh();
    }
    void paint(juce::Graphics& g) override {
        auto b = getLocalBounds().toFloat(); g.setColour(BrandLook::bg); g.fillRoundedRectangle(b, 14.f); g.setColour(BrandLook::brand); g.drawRoundedRectangle(b.reduced(1.f), 14.f, 2.f);
        g.setColour(BrandLook::brand); g.setFont(juce::FontOptions(22.f, juce::Font::bold).withKerningFactor(0.08f)); g.drawText(opt.title, 24, 14, getWidth() - 48, 32, juce::Justification::centredLeft);
        g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(14.f)); g.drawFittedText(dir.getFullPathName(), 24, 52, getWidth() - 48, 22, juce::Justification::centredLeft, 1, 0.8f);
        g.setColour(BrandLook::edge); g.drawLine(24.f, 48.f, (float) getWidth() - 24.f, 48.f, 1.f);
        if (shown.isEmpty()) { g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(16.f)); g.drawText(juce::String::fromUTF8("Nada para mostrar aqui (filtro: ") + opt.patterns + ")", list.getBounds(), juce::Justification::centred); }
    }
    void resized() override {
        auto r = getLocalBounds().reduced(24); r.removeFromTop(30 + 8 + 26);
        auto left = r.removeFromLeft(164); r.removeFromLeft(10); for (auto& p : places) { p->setBounds(left.removeFromTop(34)); left.removeFromTop(6); }
        auto head = r.removeFromTop(32); up.setBounds(head.removeFromLeft(110)); head.removeFromLeft(10); filter.setBounds(head.removeFromRight(260)); r.removeFromTop(8);
        auto foot = r.removeFromBottom(40); cancel.setBounds(foot.removeFromRight(130)); foot.removeFromRight(10); ok.setBounds(foot.removeFromRight(150)); foot.removeFromRight(14); nameField.setBounds(foot); r.removeFromBottom(10);
        list.setBounds(r);
    }
    bool keyPressed(const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { finish(juce::File()); return true; } return false; }

private:
    void enter(const juce::File& f) { if (!f.isDirectory()) return; dir = f; filter.clear(); if (!opt.save) nameField.setText("", false); picked = juce::File(); refresh(); }
    void refresh() {
        shown.clear(); const auto q = filter.getText().trim(); juce::Array<juce::File> all; dir.findChildFiles(all, juce::File::findFilesAndDirectories, false);
        juce::Array<juce::File> dirs, files;
        for (auto& f : all) { const auto n = f.getFileName(); if (n.startsWithChar('.') || f.isHidden()) continue; if (q.isNotEmpty() && !n.containsIgnoreCase(q)) continue;
            const bool bundle = opt.dirsAsFiles && f.isDirectory() && wildcard.isFileSuitable(f);
            if (f.isDirectory() && !bundle) dirs.add(f); else if (wildcard.isFileSuitable(f) || bundle) files.add(f); }
        juce::DefaultElementComparator<juce::String> cmp; (void) cmp;
        std::sort(dirs.begin(), dirs.end(), [](const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural(b.getFileName()) < 0; }); std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural(b.getFileName()) < 0; });
        shown.addArray(dirs); shown.addArray(files); list.updateContent(); list.deselectAllRows(); list.repaint(); repaint(); updateOk(); up.setEnabled(dir.getParentDirectory() != dir);
    }
    bool isEntered(const juce::File& f) const { return f.isDirectory() && !(opt.dirsAsFiles && wildcard.isFileSuitable(f)); }
    void updateOk() { ok.setEnabled(opt.save ? nameField.getText().trim().isNotEmpty() : picked != juce::File()); }
    void accept() {
        if (opt.save) { auto n = nameField.getText().trim(); if (n.isEmpty()) return; juce::File f = dir.getChildFile(juce::File::createLegalFileName(n)); const auto ext = opt.patterns.upToFirstOccurrenceOf(";", false, false).fromFirstOccurrenceOf("*", false, false);
            if (ext.isNotEmpty() && !f.hasFileExtension(ext.fromFirstOccurrenceOf(".", false, false))) f = f.withFileExtension(ext.fromFirstOccurrenceOf(".", false, false));
            if (f.exists()) { juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon).withTitle("Substituir?").withMessage(juce::String::fromUTF8("O arquivo \"") + f.getFileName() + juce::String::fromUTF8("\" j\xc3\xa1 existe. Substituir?")).withButton("Substituir").withButton("Cancelar").withAssociatedComponent(this), [this, f](int r) { if (r == 1) finish(f); }); return; }
            finish(f); return; }
        if (picked != juce::File()) finish(picked);
    }
    void finish(const juce::File& f) { auto cb = std::move(onDone); onDone = nullptr; if (cb) cb(f); }
    // ListBoxModel
    int getNumRows() override { return shown.size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool sel) override {
        if (row < 0 || row >= shown.size()) return; const auto f = shown[row]; const bool dirRow = isEntered(f);
        if (sel) { g.setColour(BrandLook::brand.withAlpha(0.22f)); g.fillRoundedRectangle(2.f, 1.f, (float) w - 4.f, (float) h - 2.f, 6.f); g.setColour(BrandLook::brand); g.drawRoundedRectangle(2.5f, 1.5f, (float) w - 5.f, (float) h - 3.f, 6.f, 1.4f); }
        else if (row & 1) { g.setColour(juce::Colour(0x0cffffff)); g.fillRect(0, 0, w, h); }
        const float cx = 22.f, cy = (float) h * 0.5f; g.setColour(BrandLook::brand);
        if (dirRow) { juce::Path p; p.addRoundedRectangle(cx - 10.f, cy - 6.f, 20.f, 14.f, 2.5f); p.addRoundedRectangle(cx - 10.f, cy - 9.f, 9.f, 5.f, 1.5f); g.fillPath(p); }
        else if (f.isDirectory()) { g.drawRoundedRectangle(cx - 9.f, cy - 9.f, 18.f, 18.f, 3.f, 1.8f); g.fillEllipse(cx - 3.f, cy - 3.f, 6.f, 6.f); }
        else { g.drawEllipse(cx - 9.f, cy + 1.f, 8.f, 6.f, 1.8f); g.drawLine(cx - 1.f, cy + 4.f, cx - 1.f, cy - 8.f, 1.8f); g.drawLine(cx - 1.f, cy - 8.f, cx + 7.f, cy - 5.f, 1.8f); }
        g.setColour(BrandLook::txt); g.setFont(juce::FontOptions(17.f)); g.drawFittedText(f.getFileName(), 44, 0, w - 44 - 150, h, juce::Justification::centredLeft, 1, 0.8f);
        g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(14.f)); g.drawText(dirRow ? juce::String("pasta") : (f.isDirectory() ? juce::String("pacote") : juce::File::descriptionOfSizeInBytes(f.getSize())), w - 140, 0, 130, h, juce::Justification::centredRight);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override { if (row < 0 || row >= shown.size()) return; const auto f = shown[row]; if (isEntered(f)) { picked = juce::File(); if (!opt.save) nameField.setText("", false); updateOk(); } else { picked = f; nameField.setText(f.getFileName(), false); updateOk(); } }
    void activate(int row) { if (row < 0 || row >= shown.size()) return; const auto f = shown[row]; if (isEntered(f)) enter(f); else { picked = f; if (opt.save) nameField.setText(f.getFileName(), false); accept(); } }
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { activate(row); }
    void returnKeyPressed(int row) override { activate(row); }

    Options opt; std::function<void(juce::File)> onDone; juce::WildcardFileFilter wildcard; juce::File dir, picked; juce::Array<juce::File> shown;
    std::vector<std::unique_ptr<juce::TextButton>> places; juce::ListBox list; juce::TextEditor filter, nameField; juce::TextButton up, ok, cancel;
};

} // namespace pbui
