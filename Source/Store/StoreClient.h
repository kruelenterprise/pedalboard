#pragma once
// PEDAL BOARD <-> loja ED AUDIO: rede e estado salvo. Toda chamada HTTPS roda num thread proprio (nunca no de audio nem
// travando a interface); as respostas voltam no thread de mensagens pelo callback onChange.
// Fluxo do cliente (o mais simples): clicar num efeito travado -> "Comprar" -> (se preciso) entrar com a conta no navegador
// -> pagar no navegador -> o app libera sozinho. Compras sao da CONTA: valem em todas as versoes do app.
#include "StoreCore.h"
#include "EdLicense/JuceAdapter.h"
#include <juce_events/juce_events.h>
#include <functional>
#include <mutex>

#ifndef PB_STORE_URL
#define PB_STORE_URL "https://edaudio.kruelenterprise.com"
#endif
#ifndef PB_STORE_PUBKEY_HEX
#define PB_STORE_PUBKEY_HEX ""   // chave publica da loja (Ed25519, hex) gravada na compilacao; vazia = busca na 1a conexao e fixa
#endif

namespace pbstore {


class Client : private juce::Thread {
public:
    enum class Phase { Idle, Linking, WaitingPayment };
    struct View {   // copia do estado para a interface desenhar
        bool signedIn = false; juce::String email; Catalog catalog; std::set<std::string> own; Phase phase = Phase::Idle;
        juce::String linkCode, message, waitingSlug; bool updateAvailable = false; juce::String latestVersion, appPageUrl;
        juce::String news;   // novidades achadas na ultima consulta (versao nova / efeitos novos na loja); a interface mostra uma vez e chama takeNews()
    };
    std::function<void()> onChange;   // chamado no thread de mensagens

    explicit Client(juce::String appVersion) : juce::Thread("pbstore"), version(std::move(appVersion)) {
        file = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("EDAUDIO").getChildFile("pedal-board.store.json");
        device = edlic::deviceCode(edlic::machineIdRaw(), "pedal-board");
        load(); queue([this] { refreshNow(); });
    }
    ~Client() override { stopThread(4000); }

    View view() const { std::lock_guard<std::mutex> l(m); return v; }
    // Liberado? Efeito sem produto na loja (ex.: plugin externo do usuario) nunca e travado.
    bool unlocked(const std::string& effectId) const { const auto slug = storeSlug(effectId); if (slug.empty()) return true; std::lock_guard<std::mutex> l(m); return v.own.count(slug) > 0; }
    const Item* item(const std::string& slug, Item& out) const { std::lock_guard<std::mutex> l(m); for (auto& i : v.catalog.items) if (i.slug == slug) { out = i; return &out; } return nullptr; }

    void refresh() { queue([this] { refreshNow(); }); }
    // CONSULTA DIARIA A LOJA (gancho de vendas): o app consulta ao abrir e, se ficar aberto, de novo a cada 24 h. A interface chama isto de tempos em tempos.
    void checkIfDue() { if (now() - lastCheck.load() >= kCheckEverySec) refresh(); }
    static constexpr long long kCheckEverySec = 24 * 3600;
    // Texto das novidades (versao nova do app, efeitos novos na loja) que o cliente ainda nao viu; vazio = nada. Entrega uma vez so.
    juce::String takeNews() { std::lock_guard<std::mutex> l(m); auto n = v.news; v.news.clear(); return n; }
    // Entrar: pede um codigo, abre o navegador na pagina de confirmacao e espera o cliente confirmar (ate 10 min).
    void signIn(std::function<void()> then = {}) { queue([this, then] { signInNow(then); }); }
    // Comprar: abre a pagina do efeito no navegador (ja logado) e pergunta a loja a cada 3 s ate o efeito aparecer como comprado.
    void buy(const std::string& slug) {
        if (!view().signedIn) { signIn([this, slug] { buy(slug); }); return; }
        Item it; if (item(slug, it)) juce::URL(juce::String(it.pageUrl)).launchInDefaultBrowser();
        set([&](View& x) { x.phase = Phase::WaitingPayment; x.waitingSlug = slug; x.message = "Finish the payment in your browser. PEDAL BOARD unlocks the effect by itself."; });
        queue([this, slug] { waitPurchase(slug); });
    }
    // TIMBRES NA CONTA: cada preset salvo vai tambem para a conta (so se estiver conectado); "restaurar" baixa os que faltam neste computador.
    void uploadTone(const juce::String& name, const juce::String& state, int effects) {
        const auto t = token; if (t.isEmpty()) return;
        queue([this, name, state, effects, t] { auto* o = new juce::DynamicObject(); o->setProperty("name", name); o->setProperty("state", state); o->setProperty("effects", effects);
            http("PUT", "/api/app/tones", juce::JSON::toString(juce::var(o)), t); });
    }
    // done(ok, adicionados): chamado no thread de mensagens. exists(nome) e saveLocal(nome, xml) rodam no thread da rede.
    void restoreTones(std::function<bool(const juce::String&)> exists, std::function<bool(const juce::String&, const juce::String&)> saveLocal, std::function<void(bool, int)> done) {
        const auto t = token;
        queue([this, t, exists, saveLocal, done] {
            int added = 0; bool ok = false;
            if (t.isNotEmpty()) { const auto r = http("GET", "/api/app/tones", {}, t); const auto j = juce::JSON::parse(r.body);
                if (r.status == 200 && (bool) j["ok"]) { ok = true;
                    if (auto* arr = j["tones"].getArray()) for (auto& it : *arr) { const auto name = it["name"].toString(); if (name.isEmpty() || exists(name)) continue;
                        const auto d = juce::JSON::parse(http("GET", "/api/app/tones/" + juce::String((juce::int64) (juce::int64) it["id"]), {}, t).body);
                        if ((bool) d["ok"] && saveLocal(name, d["tone"]["state"].toString())) ++added; } } }
            juce::MessageManager::callAsync([done, ok, added] { if (done) done(ok, added); }); });
    }

    // Instalacao em 1 clique (so conta do DONO, para teste): baixa o instalador mais novo do produto e instala o .vst3 em ~/Library/Audio/Plug-Ins/VST3
    // (.zip com o bundle) ou abre o .pkg no Instalador. status() = andamento (thread de mensagens); done(ok, mensagem, codigo) no fim. Codigos: signed_out, owner_only, no_file, ...
    void installPlugin(const std::string& slug, std::function<void(const juce::String&)> status, std::function<void(bool, const juce::String&, const juce::String&)> done) {
        const auto t = token; queue([this, slug, status, done, t] { installNow(slug, status, done, t); });
    }
    bool signedIn() const { return view().signedIn; }
    void cancelWaiting() { cancel = true; set([](View& x) { x.phase = Phase::Idle; x.message.clear(); x.linkCode.clear(); }); }
    void signOut() { const auto t = token; queue([this, t] { http("POST", "/api/app/logout", "{}", t); }); token.clear(); set([](View& x) { x.signedIn = false; x.email.clear(); x.own.clear(); x.message = "Signed out on this computer."; }); save(); }

private:
    mutable std::mutex m; View v; juce::File file; juce::String version, token, grant, pubHex { PB_STORE_PUBKEY_HEX }, cachedCatalog, notifiedVersion, knownSlugs; std::string device; std::atomic<long long> lastCheck { 0 };
    std::atomic<bool> cancel { false }; juce::CriticalSection jobLock; std::vector<std::function<void()>> jobs;

    template <class F> void set(F f) { { std::lock_guard<std::mutex> l(m); f(v); } juce::MessageManager::callAsync([this] { if (onChange) onChange(); }); }
    static long long now() { return (long long) (juce::Time::currentTimeMillis() / 1000); }

    void load() {
        const auto j = juce::JSON::parse(file.existsAsFile() ? file.loadFileAsString() : juce::String());
        token = j["token"].toString(); grant = j["grant"].toString(); cachedCatalog = j["catalog"].toString(); if (pubHex.isEmpty()) pubHex = j["pub"].toString();
        lastCheck = (long long) (juce::int64) j["last"]; notifiedVersion = j["notifiedVersion"].toString(); knownSlugs = j["knownSlugs"].toString();
        apply(parseCatalog(cachedCatalog), false);
    }
    void save() {
        auto* o = new juce::DynamicObject(); o->setProperty("token", token); o->setProperty("grant", grant); o->setProperty("catalog", cachedCatalog); o->setProperty("pub", pubHex); o->setProperty("last", (juce::int64) lastCheck.load()); o->setProperty("notifiedVersion", notifiedVersion); o->setProperty("knownSlugs", knownSlugs);
        file.getParentDirectory().createDirectory(); file.replaceWithText(juce::JSON::toString(juce::var(o)));
    }
    // Aplica o catalogo e o resumo assinado (o resumo vale offline ate expirar; sem ele, nada liberado).
    void apply(const Catalog& c, bool fresh) {
        if (fresh && c.ok && c.grant.isNotEmpty()) grant = c.grant;
        const auto g = pubHex.isNotEmpty() && grant.isNotEmpty() ? verifyGrant(pubHex.toStdString(), grant.toStdString(), device, now()) : Grant{};
        set([&](View& x) {
            if (c.ok) x.catalog = c; x.own = g.ok ? g.own : std::set<std::string>{}; x.signedIn = token.isNotEmpty();
            if (c.ok && c.email.isNotEmpty()) x.email = c.email;
            if (c.ok && c.latestVersion.isNotEmpty()) { x.latestVersion = c.latestVersion; x.appPageUrl = c.appPageUrl; x.updateAvailable = cmpVersion(c.latestVersion, version) > 0; } });
    }
    void refreshNow() {
        if (pubHex.isEmpty()) { const auto r = http("GET", "/api/license/public-key", {}, {}); const auto k = juce::String(edlic::publicKeyHexFromPem(juce::JSON::parse(r.body)["publicKeyPem"].toString().toStdString())); if (k.length() == 64) pubHex = k; }
        const auto r = http("GET", "/api/app/catalog", {}, token);
        if (r.status == 0) { set([](View& x) { x.message = "Offline: using what was already unlocked on this computer."; }); return; }   // sem internet: fica o que estava
        const auto c = parseCatalog(r.body);
        if (c.signedOut) { token.clear(); grant.clear(); save(); set([](View& x) { x.signedIn = false; x.email.clear(); x.own.clear(); }); return; }
        if (c.ok) { cachedCatalog = r.body; apply(c, true); lastCheck = now(); collectNews(c); save(); }
    }
    // Novidades desde a ultima vez: versao nova do app e efeitos que a loja tem e o cliente ainda nao tinha visto. Na 1a vez so memoriza (sem avisar).
    void collectNews(const Catalog& c) { const auto n = newsFor(c, version, notifiedVersion, knownSlugs); if (n.isNotEmpty()) set([&](View& x) { x.news = n; }); }
    void signInNow(std::function<void()> then) {
        cancel = false;
        auto* o = new juce::DynamicObject(); o->setProperty("device", juce::String(device)); o->setProperty("label", juce::SystemStats::getComputerName());
        const auto r = http("POST", "/api/app/link/start", juce::JSON::toString(juce::var(o)), {}); const auto j = juce::JSON::parse(r.body);
        if (!(bool) j["ok"]) { set([](View& x) { x.message = "Could not reach the ED AUDIO store. Check the internet and try again."; x.phase = Phase::Idle; }); return; }
        const auto code = j["code"].toString(), poll = j["poll"].toString(); const juce::URL url(j["url"].toString());
        set([&](View& x) { x.phase = Phase::Linking; x.linkCode = code; x.message = "Confirm in your browser (sign in or create a free account)."; });
        juce::MessageManager::callAsync([url] { url.launchInDefaultBrowser(); });
        for (int i = 0; i < 300 && !cancel && !threadShouldExit(); ++i) {   // 10 min, a cada 2 s
            wait(2000); auto* b = new juce::DynamicObject(); b->setProperty("poll", poll);
            const auto p = juce::JSON::parse(http("POST", "/api/app/link/poll", juce::JSON::toString(juce::var(b)), {}).body);
            if ((bool) p["ok"] && !(bool) p["pending"]) { token = p["token"].toString(); save(); set([&](View& x) { x.phase = Phase::Idle; x.linkCode.clear(); x.signedIn = true; x.email = p["email"].toString(); x.message = "Connected: " + x.email; });
                refreshNow(); if (then) juce::MessageManager::callAsync(then); return; }
            if (!(bool) p["ok"] && p["code"].toString().isNotEmpty()) break;   // expirou ou ja usado
        }
        set([](View& x) { if (x.phase == Phase::Linking) { x.phase = Phase::Idle; x.linkCode.clear(); x.message = "Sign-in was not confirmed. Try again."; } });
    }
    void waitPurchase(const std::string& slug) {
        cancel = false;
        for (int i = 0; i < 300 && !cancel && !threadShouldExit(); ++i) {   // 15 min, a cada 3 s
            wait(3000); refreshNow();
            if (view().own.count(slug)) { set([](View& x) { x.phase = Phase::Idle; x.waitingSlug.clear(); x.message = "Unlocked. Enjoy!"; }); return; } }
        set([](View& x) { if (x.phase == Phase::WaitingPayment) { x.phase = Phase::Idle; x.message = "Payment not confirmed yet. If you paid, it unlocks the next time PEDAL BOARD opens."; } });
    }


    void installNow(const std::string& slug, std::function<void(const juce::String&)> status, std::function<void(bool, const juce::String&, const juce::String&)> done, const juce::String& t) {
        auto fin = [done](bool ok, const juce::String& msg, const juce::String& code) { juce::MessageManager::callAsync([done, ok, msg, code] { if (done) done(ok, msg, code); }); };
        auto say = [status](const juce::String& m) { juce::MessageManager::callAsync([status, m] { if (status) status(m); }); };
        if (t.isEmpty()) { fin(false, "Sign in to your ED AUDIO account first (SETUP).", "signed_out"); return; }
#if JUCE_MAC || defined(PB_COMPILE_INSTALL)   // PB_COMPILE_INSTALL: so para compilar este trecho no Linux (verificacao de sintaxe)
        say("Looking for the installer...");
        const auto r = http("GET", "/api/app/plugin?slug=" + juce::String(slug) + "&platform=macos", {}, t);
        const auto j = juce::JSON::parse(r.body);
        if (r.status == 0) { fin(false, "No connection to the store.", "offline"); return; }
        if (!(bool) j.getProperty("ok", false)) { const auto code = j.getProperty("code", "error").toString(); fin(false, code == "owner_only" ? "Only the owner account can install test builds." : code == "no_file" ? "No installer uploaded for macOS yet." : "The store could not provide the installer (" + code + ").", code); return; }
        const auto url = j.getProperty("url", "").toString(), name = j.getProperty("filename", "").toString().replaceCharacters("/\\:", "---"), sha = j.getProperty("sha256", "").toString().toLowerCase();
        const auto work = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pedalboard-install-" + juce::String(slug)); work.deleteRecursively(); work.createDirectory();
        const auto pack = work.getChildFile(name.isEmpty() ? juce::String("installer.zip") : name);
        {   // baixa em pedacos (mostra o andamento)
            auto in = juce::URL(url).createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs(30000).withNumRedirectsToFollow(5));
            if (!in) { fin(false, "Download failed (no connection to the file server).", "download"); return; }
            juce::FileOutputStream out(pack); if (!out.openedOk()) { fin(false, "Could not write the temporary file.", "disk"); return; }
            const auto total = in->getTotalLength(); juce::int64 got = 0; int lastPct = -1; std::vector<char> buf(1 << 16);
            for (;;) { const int n = in->read(buf.data(), (int) buf.size()); if (n <= 0) break; out.write(buf.data(), (size_t) n); got += n;
                if (total > 0) { const int pct = (int) (100 * got / total); if (pct / 10 != lastPct / 10) { lastPct = pct; say("Downloading " + name + ": " + juce::String(pct) + "%"); } } }
            out.flush();
            if (total > 0 && got < total) { fin(false, "Download incomplete. Try again.", "download"); return; }
        }
        if (sha.isNotEmpty() && fileSha256Hex(pack) != sha) { fin(false, "The downloaded file does not match the store checksum. Nothing was installed.", "checksum"); return; }
        if (name.endsWithIgnoreCase(".pkg")) {   // pacote do macOS: pede a senha do computador, entao so abre o Instalador
            juce::ChildProcess().start(juce::StringArray { "/usr/bin/open", pack.getFullPathName() });
            fin(true, "Installer opened. Finish the installation, then reopen the PEDAL BOARD.", "pkg"); return; }
        if (!name.endsWithIgnoreCase(".zip")) { fin(false, "Unsupported installer type (" + name + ").", "unsupported"); return; }
        say("Installing...");
        const auto unz = work.getChildFile("unpacked"); unz.createDirectory();
        { juce::ChildProcess p; if (!p.start(juce::StringArray { "/usr/bin/ditto", "-x", "-k", pack.getFullPathName(), unz.getFullPathName() }) || !p.waitForProcessToFinish(120000) || p.getExitCode() != 0) { fin(false, "Could not unpack the installer.", "unzip"); return; } }
        const auto dest = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Library/Audio/Plug-Ins/VST3"); dest.createDirectory();
        int n = 0; juce::StringArray names;
        for (auto& b : unz.findChildFiles(juce::File::findFilesAndDirectories, true, "*.vst3")) {
            if (b.getParentDirectory().getFullPathName().containsIgnoreCase(".vst3")) continue;   // so o bundle de cima
            const auto target = dest.getChildFile(b.getFileName()); target.deleteRecursively();
            juce::ChildProcess p; if (!p.start(juce::StringArray { "/usr/bin/ditto", b.getFullPathName(), target.getFullPathName() }) || !p.waitForProcessToFinish(120000) || p.getExitCode() != 0) { fin(false, "Could not copy " + b.getFileName() + " to the plug-ins folder.", "copy"); return; }
            ++n; names.add(b.getFileNameWithoutExtension()); }
        work.deleteRecursively();
        if (n == 0) { fin(false, "The installer has no .vst3 plugin inside.", "empty"); return; }
        fin(true, names.joinIntoString(", ") + " installed in ~/Library/Audio/Plug-Ins/VST3.", "vst3");
#else
        juce::ignoreUnused(slug, say); fin(false, "One-click install is available on macOS only for now.", "unsupported");
#endif
    }

    struct Resp { int status = 0; juce::String body; };
    Resp http(const juce::String& method, const juce::String& path, const juce::String& body, const juce::String& bearer) {
        int code = 0; juce::URL url(juce::String(PB_STORE_URL) + path); if (method == "POST" || method == "PUT") url = url.withPOSTData(body.isEmpty() ? juce::String("{}") : body);
        juce::String hdr = "Content-Type: application/json\r\nAccept: application/json\r\n"; if (bearer.isNotEmpty()) hdr << "Authorization: Bearer " << bearer << "\r\n";
        auto opts = juce::URL::InputStreamOptions(method == "POST" || method == "PUT" ? juce::URL::ParameterHandling::inPostData : juce::URL::ParameterHandling::inAddress)
                        .withExtraHeaders(hdr).withConnectionTimeoutMs(10000).withStatusCode(&code).withHttpRequestCmd(method);
        if (auto in = url.createInputStream(opts)) return { code, in->readEntireStreamAsString() };
        return {};
    }
    void queue(std::function<void()> job) { { const juce::ScopedLock l(jobLock); jobs.push_back(std::move(job)); } if (!isThreadRunning()) startThread(); notify(); }
    void run() override {
        while (!threadShouldExit()) { std::function<void()> j; { const juce::ScopedLock l(jobLock); if (!jobs.empty()) { j = std::move(jobs.front()); jobs.erase(jobs.begin()); } }
            if (j) j(); else { wait(500); const juce::ScopedLock l(jobLock); if (jobs.empty()) return; } }
    }
};

}  // namespace pbstore
