#include "memorias.h"

#include <nvs.h>
#include <string>
#include <vector>
#include <Preferences.h>
#include "debug.h"

// O NimBLE so usa o namespace "nimble_bond". Os pareamentos da memoria ativa
// ficam nele; os das outras, em "memble1".."memble3".
namespace {

constexpr char NIMBLE[] = "nimble_bond";

struct Item { std::string chave; std::vector<uint8_t> dados; };

bool ler(const char *ns, std::vector<Item> &itens) {
  nvs_handle_t h;
  esp_err_t e = nvs_open(ns, NVS_READONLY, &h);
  if (e == ESP_ERR_NVS_NOT_FOUND) return true;          // vazio
  if (e != ESP_OK) return false;
  bool ok = true;
  nvs_iterator_t it = nullptr;
  for (e = nvs_entry_find("nvs", ns, NVS_TYPE_BLOB, &it); e == ESP_OK; e = nvs_entry_next(&it)) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    size_t n = 0;
    Item i{info.key, {}};
    ok = ok && nvs_get_blob(h, info.key, nullptr, &n) == ESP_OK;
    i.dados.resize(n);
    ok = ok && nvs_get_blob(h, info.key, i.dados.data(), &n) == ESP_OK;
    itens.push_back(i);
  }
  nvs_release_iterator(it);
  nvs_close(h);
  return ok && e == ESP_ERR_NVS_NOT_FOUND;              // chegou ao fim da lista
}

bool gravar(const char *ns, const std::vector<Item> &itens) {
  nvs_handle_t h;
  if (nvs_open(ns, NVS_READWRITE, &h) != ESP_OK) return false;
  bool ok = nvs_erase_all(h) == ESP_OK;
  for (const Item &i : itens) ok = ok && nvs_set_blob(h, i.chave.c_str(), i.dados.data(), i.dados.size()) == ESP_OK;
  ok = nvs_commit(h) == ESP_OK && ok;
  nvs_close(h);
  return ok;
}

bool copiar(const char *de, const char *para) {
  std::vector<Item> itens;
  const bool ok = ler(de, itens) && gravar(para, itens);
  DBG(DBG_SYS, "Memorias: %s -> %s, %u itens: %s", de, para, (unsigned)itens.size(), ok ? "OK" : "FALHOU");
  return ok;
}

std::string guardada(uint8_t n) { return "memble" + std::to_string(n); }

}  // namespace

uint8_t usarMemoria(uint8_t pedida, bool limpar) {
  Preferences p;
  if (!p.begin("teclado", false)) return 1;
  // 0 = troca interrompida (faltou energia): a anterior ja estava guardada
  const uint8_t ativa = p.getUChar("ativa", 1);
  if (ativa != pedida) {
    if (ativa && !copiar(NIMBLE, guardada(ativa).c_str())) {
      p.end();
      return ativa;
    }
    p.putUChar("ativa", 0);
    if (copiar(guardada(pedida).c_str(), NIMBLE)) p.putUChar("ativa", pedida);
  }
  if (limpar) {
    const bool ok = gravar(NIMBLE, {}) && gravar(guardada(pedida).c_str(), {});
    DBG(DBG_SYS, "Memoria %u: aparelhos %s", pedida, ok ? "esquecidos" : "NAO foram esquecidos");
  }
  p.end();
  nvs_stats_t st;
  if (nvs_get_stats(nullptr, &st) == ESP_OK)
    DBG(DBG_SYS, "NVS: %u de %u entradas livres", (unsigned)st.free_entries, (unsigned)st.total_entries);
  return pedida;
}
