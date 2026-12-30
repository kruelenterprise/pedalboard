#pragma once
// PEDAL BOARD <-> loja ED AUDIO: regras puras (sem rede, testaveis). A rede fica em StoreClient.h.
// Decisao do dono (14/12/2026, opcao A): os efeitos vem embutidos e travados; a compra (da CONTA, nao da copia do app)
// destrava. A loja manda um resumo ASSINADO (Ed25519) do que o cliente tem; o app confere offline (30 dias).
// Protocolo: edaudiostore/docs/LOJA_NO_APP.md.
#include <juce_core/juce_core.h>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "EdLicense/EdLicense.hpp"
extern "C" {
#include "EdLicense/third_party/ed25519/ed25519.h"
}

namespace pbstore {

// Efeito embutido no app -> produto (slug) na loja. Efeito sem entrada aqui nao e travado (ex.: plugin externo do usuario).
inline std::string storeSlug(const std::string& effectId) {
    static const std::map<std::string, std::string> m = {
        { "sustain", "sustain" }, { "valoria", "valoria" }, { "equalizer", "morph-eq" }, { "gate", "precision-gate" },
        { "valve", "valve-architect" }, { "bass", "valve-architect-bass" }, { "vocal", "valve-architect-vocal" },
        { "prism", "chorus" }, { "aether", "aether" }, { "chronos", "chronos" }, { "vsd", "valve-solo-distortion" }, { "aurelio", "aurelio-louzada-distortion" } };
    if (effectId.rfind("store:", 0) == 0) return effectId.substr(6);   // cartao da loja (produto ainda nao instalado)
    const auto it = m.find(effectId); return it == m.end() ? std::string() : it->second;
}

// Mesma ordem do enum pb::Category (Effects.h). -1 = categoria desconhecida.
inline int categoryIndex(const juce::String& s) {
    static const char* n[] = { "dynamics", "distortion", "equalizers", "preamps", "cabinets", "delay", "reverb", "modulation", "pitch", "filters", "routing", "utilities", "amplifiers", "speakers" };
    for (int i = 0; i < 14; ++i) if (s == n[i]) return i;
    return -1;
}

enum class Status { Owned, Free, ForSale, ComingSoon, Unavailable };
struct Item { std::string slug, name, price, pageUrl; int category = -1; Status status = Status::Unavailable; };
struct Catalog { std::vector<Item> items; juce::String email, latestVersion, appPageUrl, grant; bool ok = false, signedOut = false; };

inline Status statusFrom(const juce::String& s) {
    if (s == "owned") return Status::Owned; if (s == "free") return Status::Free; if (s == "for_sale") return Status::ForSale;
    if (s == "coming_soon") return Status::ComingSoon; return Status::Unavailable;
}
inline Catalog parseCatalog(const juce::String& json) {
    Catalog c; const auto v = juce::JSON::parse(json); if (!v.isObject()) return c;
    if (v["code"].toString() == "signed_out") { c.signedOut = true; return c; }
    if (!(bool) v["ok"]) return c;
    if (auto* arr = v["effects"].getArray()) for (auto& e : *arr) {
        Item it; it.slug = e["slug"].toString().toStdString(); it.name = e["name"].toString().toStdString(); it.price = e["price"].toString().toStdString();
        it.pageUrl = e["pageUrl"].toString().toStdString(); it.category = categoryIndex(e["category"].toString()); it.status = statusFrom(e["status"].toString());
        if (!it.slug.empty()) c.items.push_back(std::move(it)); }
    c.email = v["account"].isObject() ? v["account"]["email"].toString() : juce::String();
    c.latestVersion = v["app"]["latestVersion"].toString(); c.appPageUrl = v["app"]["pageUrl"].toString(); c.grant = v["grant"].toString(); c.ok = true;
    return c;
}

// Resumo assinado: {v:1, kind:"app", cus, dev, own:[slugs], iat, exp}. Devolve os slugs liberados, ou vazio se nao confere.
struct Grant { bool ok = false; std::set<std::string> own; long long exp = 0; std::string why; };
inline Grant verifyGrant(const std::string& publicKeyHex, const std::string& grant, const std::string& device, long long nowSec) {
    Grant g; const auto dot = grant.find('.'); if (dot == std::string::npos || dot == 0) { g.why = "formato"; return g; }
    const std::string body = grant.substr(0, dot); std::string sig, pub, payload;
    if (!edlic::base64UrlDecode(grant.substr(dot + 1), sig) || sig.size() != 64 || !edlic::hexDecode(publicKeyHex, pub) || pub.size() != 32) { g.why = "formato"; return g; }
    if (!ed25519_verify(reinterpret_cast<const unsigned char*>(sig.data()), reinterpret_cast<const unsigned char*>(body.data()), body.size(), reinterpret_cast<const unsigned char*>(pub.data()))) { g.why = "assinatura"; return g; }
    if (!edlic::base64UrlDecode(body, payload)) { g.why = "formato"; return g; }
    const auto v = juce::JSON::parse(juce::String(payload));
    if (v["kind"].toString() != "app" || (int) v["v"] != 1) { g.why = "tipo"; return g; }
    if (v["dev"].toString().toLowerCase().toStdString() != juce::String(device).toLowerCase().toStdString()) { g.why = "aparelho"; return g; }
    g.exp = (long long) (juce::int64) v["exp"]; if (g.exp < nowSec) { g.why = "expirado"; return g; }
    if (auto* arr = v["own"].getArray()) for (auto& s : *arr) g.own.insert(s.toString().toStdString());
    g.ok = true; return g;
}

// Compara versoes "0.4.10" > "0.4.9" (numero a numero).
inline int cmpVersion(const juce::String& a, const juce::String& b) {
    auto pa = juce::StringArray::fromTokens(a, ".-+", ""), pb = juce::StringArray::fromTokens(b, ".-+", "");
    for (int i = 0; i < std::max(pa.size(), pb.size()); ++i) { const int x = pa[i].getIntValue(), y = pb[i].getIntValue(); if (x != y) return x < y ? -1 : 1; }
    return 0;
}

// Novidades da consulta diaria: "V:<versao>" (app novo ainda nao avisado) e "E:<nomes>" (efeitos que a loja passou a ter desde a ultima consulta), separados por "|".
// notifiedVersion e knownSlugs sao a memoria (salva em disco); na 1a consulta (knownSlugs vazio) so memoriza os efeitos, sem avisar deles.
inline juce::String newsFor(const Catalog& c, const juce::String& appVersion, juce::String& notifiedVersion, juce::String& knownSlugs) {
    juce::StringArray fresh, known = juce::StringArray::fromTokens(knownSlugs, ",", ""); const bool first = knownSlugs.isEmpty();
    for (auto& it : c.items) { const juce::String sl(it.slug); if (!known.contains(sl)) { known.add(sl); if (!first && it.status != Status::Unavailable) fresh.add(juce::String(it.name)); } }
    knownSlugs = known.joinIntoString(",");
    juce::String n;
    if (c.latestVersion.isNotEmpty() && cmpVersion(c.latestVersion, appVersion) > 0 && c.latestVersion != notifiedVersion) { notifiedVersion = c.latestVersion; n = "V:" + c.latestVersion; }
    if (fresh.size() > 0) n += (n.isEmpty() ? "" : "|") + juce::String("E:") + fresh.joinIntoString(", ");
    return n;
}

// Badges de cada categoria da biblioteca: quantos o cliente tem, quantos existem no app e quantos sao NOVOS na loja
// (estao na loja mas esta versao do app ainda nao traz: aparecem para o cliente atualizar).
struct Badge { int installed = 0, owned = 0, locked = 0, fresh = 0; };
inline std::vector<Badge> badges(const std::vector<std::pair<std::string, int>>& installedEffects,   // (id do efeito no app, categoria)
                                 const Catalog& cat, const std::set<std::string>& own, int nCategories) {
    std::vector<Badge> b((size_t) nCategories + 1);   // indice 0 = todas; categoria c em c + 1
    std::set<std::string> inApp;
    for (auto& [id, c] : installedEffects) {
        const auto slug = storeSlug(id); if (!slug.empty()) inApp.insert(slug);
        const bool locked = !slug.empty() && !own.count(slug);
        for (int k : { 0, c + 1 }) { if (k < 0 || k > nCategories) continue; auto& x = b[(size_t) k]; ++x.installed; if (locked) ++x.locked; else ++x.owned; } }
    for (auto& it : cat.items) {
        if (inApp.count(it.slug) || it.category < 0 || it.status == Status::Unavailable) continue;
        ++b[0].fresh; ++b[(size_t) it.category + 1].fresh; }
    return b;
}

}  // namespace pbstore
