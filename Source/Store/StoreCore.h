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

// SHA-256 do arquivo (hex minusculo), em fluxo: confere o instalador baixado contra o valor que a loja informa.
inline juce::String fileSha256Hex(const juce::File& f) {
    static const juce::uint32 K[64] = { 0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
    juce::uint32 h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    auto rotr = [](juce::uint32 x, int n) { return (x >> n) | (x << (32 - n)); };
    auto block = [&](const juce::uint8* p) {
        juce::uint32 w[64]; for (int i = 0; i < 16; ++i) w[i] = ((juce::uint32) p[i * 4] << 24) | ((juce::uint32) p[i * 4 + 1] << 16) | ((juce::uint32) p[i * 4 + 2] << 8) | (juce::uint32) p[i * 4 + 3];
        for (int i = 16; i < 64; ++i) { const auto s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10); w[i] = w[i - 16] + s0 + w[i - 7] + s1; }
        auto a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f2 = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) { const auto S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25), ch = (e & f2) ^ (~e & g), t1 = hh + S1 + ch + K[i] + w[i], S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22), mj = (a & b) ^ (a & c) ^ (b & c), t2 = S0 + mj; hh = g; g = f2; f2 = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2; }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f2; h[6] += g; h[7] += hh; };
    juce::FileInputStream in(f); if (!in.openedOk()) return {};
    std::vector<juce::uint8> buf(1 << 16), carry; juce::uint64 total = 0;
    for (;;) { const int n = in.read(buf.data(), (int) buf.size()); if (n <= 0) break; total += (juce::uint64) n; carry.insert(carry.end(), buf.begin(), buf.begin() + n);
        size_t off = 0; for (; off + 64 <= carry.size(); off += 64) block(carry.data() + off); carry.erase(carry.begin(), carry.begin() + (long) off); }
    carry.push_back(0x80); while (carry.size() % 64 != 56) carry.push_back(0);
    const juce::uint64 bits = total * 8; for (int i = 7; i >= 0; --i) carry.push_back((juce::uint8) (bits >> (i * 8)));
    for (size_t off = 0; off < carry.size(); off += 64) block(carry.data() + off);
    juce::String out; for (auto v : h) out << juce::String::toHexString((int) v).paddedLeft('0', 8).substring(juce::String::toHexString((int) v).paddedLeft('0', 8).length() - 8); return out.toLowerCase();
}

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
