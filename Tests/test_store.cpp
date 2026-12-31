// Testes da loja dentro do app: resumo assinado (Ed25519), catalogo, badges e versoes. Assinaturas geradas com a mesma
// funcao do servidor (node:crypto ed25519); a chave e de teste, nao a da loja.
#include "Store/StoreCore.h"
#include <cstdio>
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FALHOU: %s (linha %d)\n", #c, __LINE__); ++fails; } } while (0)
int main() {
    const std::string pub = "cb9fa7ad9c6aaaee3d123abd225d8e1a68a8d7631b19520142309fa4cae0bbb6", dev = "abababababababababababababababababababababababababababababababab";
    const std::string good = "eyJ2IjoxLCJraW5kIjoiYXBwIiwiY3VzIjo3LCJkZXYiOiJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiIiwib3duIjpbImNob3J1cyIsInZhbG9yaWEiXSwiaWF0IjoxMDAwLCJleHAiOjQwMDAwMDAwMDB9.cmzr4BuBBl5-Xocc_CiyJAZI041HKSc0rcED2BgwMDhO7mInT8W0AgxYAyCN_8h1B8NOiTW9--0qZn1kdEoJCQ", old = "eyJ2IjoxLCJraW5kIjoiYXBwIiwiY3VzIjo3LCJkZXYiOiJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiIiwib3duIjpbInZhbG9yaWEiXSwiaWF0IjoxLCJleHAiOjJ9.qvqu1XNJisZybLfJ5nslROfNRm5vdS5S28lgjdJ1EEH9OBl-A85P5DPLJ2JlpZf-FF3Ctk4LTb1D_dE1DfRvDg", lic = "eyJ2IjoxLCJsaWMiOjEsInByb2QiOiJjaG9ydXMiLCJkZXYiOiJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiYWJhYmFiIiwiaWF0IjoxLCJleHAiOjQwMDAwMDAwMDB9.lDmFI2O9Opli8QvE658TP04Kd50LDqswUj2KPHuC5NCGVr-JffdG-Za5CKQ9lYKNBDzZd-rr2L9uJRVeAM2GAg";
    auto g = pbstore::verifyGrant(pub, good, dev, 2000);
    CHECK(g.ok); CHECK(g.own.count("chorus") == 1); CHECK(g.own.count("valoria") == 1); CHECK(g.own.count("aether") == 0);
    CHECK(pbstore::verifyGrant(pub, good, std::string(64, 'c'), 2000).why == "aparelho");
    CHECK(pbstore::verifyGrant(pub, old, dev, 2000).why == "expirado");
    CHECK(pbstore::verifyGrant(pub, lic, dev, 2000).why == "tipo");          // licenca de plugin nao vale como resumo do app
    std::string bad = good; bad[5] = bad[5] == 'A' ? 'B' : 'A';
    CHECK(pbstore::verifyGrant(pub, bad, dev, 2000).why == "assinatura");    // corpo alterado (ex.: acrescentar um efeito) nao passa
    CHECK(!pbstore::verifyGrant(std::string(64, '0'), good, dev, 2000).ok);
    CHECK(!pbstore::verifyGrant(pub, "lixo", dev, 2000).ok);

    {   // SHA-256 do instalador (conferencia do download): vetores conhecidos (FIPS 180-2) + arquivo maior que um bloco e maior que o buffer de leitura
        const auto d = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pb_sha_test"); d.deleteRecursively(); d.createDirectory();
        auto w = [&](const char* n, const juce::String& txt) { auto f = d.getChildFile(n); f.replaceWithText(txt, false, false, ""); return f; };
        CHECK(pbstore::fileSha256Hex(w("e", "")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        CHECK(pbstore::fileSha256Hex(w("abc", "abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        CHECK(pbstore::fileSha256Hex(w("l", "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
        auto big = d.getChildFile("big"); { juce::FileOutputStream o(big); for (int i = 0; i < 1000000; ++i) o.writeByte('a'); }   // 1.000.000 x 'a'
        CHECK(pbstore::fileSha256Hex(big) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
        CHECK(pbstore::fileSha256Hex(d.getChildFile("nao-existe")).isEmpty()); d.deleteRecursively();
    }
    const auto c = pbstore::parseCatalog(R"({"ok":true,"account":{"email":"eu@x.com"},"app":{"latestVersion":"0.5.0","pageUrl":"https://s/p/pedal-board"},"grant":"G",
      "effects":[{"slug":"chorus","name":"PRISM","category":"modulation","status":"owned","price":null,"pageUrl":"u1"},
                 {"slug":"valoria","name":"VALORIA","category":"distortion","status":"for_sale","price":"US$ 10.00","pageUrl":"u2"},
                 {"slug":"novo-fuzz","name":"FUZZ","category":"distortion","status":"for_sale","price":"US$ 9.00","pageUrl":"u3"},
                 {"slug":"breve","name":"BREVE","category":"reverb","status":"coming_soon","price":null,"pageUrl":"u4"}]})");
    CHECK(c.ok); CHECK(c.email == "eu@x.com"); CHECK(c.items.size() == 4); CHECK(c.items[1].price == "US$ 10.00"); CHECK(c.items[1].category == 1); CHECK(c.latestVersion == "0.5.0");
    CHECK(pbstore::parseCatalog(R"({"ok":false,"code":"signed_out"})").signedOut);
    const auto b = pbstore::badges({ { "prism", 7 }, { "valoria", 1 }, { "sustain", 0 }, { "meu-plugin-externo", 1 } }, c, { "chorus" }, 13);
    CHECK(b[0].installed == 4); CHECK(b[0].owned == 2); CHECK(b[0].locked == 2);   // PRISM comprado + plugin externo (nunca travado); VALORIA e SUSTAIN travados
    CHECK(b[2].installed == 2 && b[2].locked == 1 && b[2].fresh == 1);             // DISTORTION: VALORIA travado + FUZZ novo na loja
    CHECK(b[7].fresh == 1); CHECK(b[0].fresh == 2);                                 // REVERB: "em breve" conta como novo
    CHECK(pbstore::cmpVersion("0.4.10", "0.4.9") > 0); CHECK(pbstore::cmpVersion("0.4.1", "0.4.1") == 0); CHECK(pbstore::cmpVersion("0.4", "0.4.1") < 0);
    // consulta diaria: 1a vez memoriza sem avisar de efeitos; depois avisa versao nova (uma vez) e efeito novo (nao "indisponivel")
    { juce::String notified, known; auto n = pbstore::newsFor(c, "0.4.0", notified, known); CHECK(n == "V:0.5.0"); CHECK(known.contains("novo-fuzz"));   // 1a vez: so a versao
      CHECK(pbstore::newsFor(c, "0.4.0", notified, known).isEmpty());                                                                                       // mesma versao e nada novo: silencio
      auto c2 = c; pbstore::Item it; it.slug = "vsd"; it.name = "VALVE SOLO"; it.status = pbstore::Status::ForSale; c2.items.push_back(it); it.slug = "x"; it.name = "X"; it.status = pbstore::Status::Unavailable; c2.items.push_back(it);
      CHECK(pbstore::newsFor(c2, "0.4.0", notified, known) == "E:VALVE SOLO");                                                                             // efeito novo a venda aparece; indisponivel nao
      CHECK(pbstore::newsFor(c2, "0.5.0", notified, known).isEmpty()); }                                                                                    // app ja atualizado: sem aviso de versao
    CHECK(pbstore::storeSlug("prism") == "chorus"); CHECK(pbstore::storeSlug("xyz").empty());
    CHECK(pbstore::storeSlug("store:ed-audio-003-mini-5") == "ed-audio-003-mini-5");   // cartao da loja (produto ainda nao instalado)
    std::printf(fails ? "FALHAS: %d\n" : "loja: OK\n", fails); return fails ? 1 : 0;
}
