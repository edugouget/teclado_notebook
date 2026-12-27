// Logica do teclado sem hardware: fantasmas, debounce, Fn e relatorios HID.
#pragma once
#include <string.h>
#include <initializer_list>
#include "matriz.h"
#include "teclas.h"

struct Saida {
  uint8_t mods = 0, teclas[6] = {};
  uint16_t midia = 0;
  void relatorio(uint8_t *r) const {     // formato padrao de 8 bytes
    r[0] = mods;
    r[1] = 0;
    memcpy(r + 2, teclas, 6);
  }
};

// Dois teclados em um relatorio: soma os modificadores e ate 6 teclas
inline void unirTeclados(const uint8_t *a, const uint8_t *b, uint8_t *r) {
  memset(r, 0, 8);
  r[0] = a[0] | b[0];
  int n = 2;
  for (const uint8_t *t : {a, b})
    for (int i = 2; i < 8; i++)
      if (t[i] && n < 8 && !memchr(r + 2, t[i], n - 2)) r[n++] = t[i];
}

class Logica {
 public:
  bool pediuTrocaModo = false;   // Fn+F5 foi apertado
  uint8_t memoria = 0;           // Fn+1..3 enquanto apertado; 0 = nenhum

  void iniciar(const Par *mapa, const Matriz &m, Par fixo = {0, 0}) {
    nLinhas_ = m.nLinhas;
    memset(existe_, 0, sizeof(existe_));
    for (int i = 0; i < NTECLAS; i++) {
      lin_[i] = 255;
      if (!mapa[i].a) continue;
      lin_[i] = m.linha(mapa[i]);
      col_[i] = m.coluna(mapa[i]);
      existe_[lin_[i]] |= 1UL << col_[i];
    }
    // O contato preso nao e tecla, mas gera fantasmas como se estivesse apertado
    if (fixo.a && m.linha(fixo) != 255 && m.coluna(fixo) != 255)
      existe_[m.linha(fixo)] |= 1UL << m.coluna(fixo);
  }

  // bruta[linha] = bits das colunas em contato. Chamar a cada ~1 ms.
  Saida passo(const uint32_t *bruta) {
    // Sem diodos, 3 teclas nos cantos de um retangulo fazem a 4a aparecer.
    // Se os 4 cantos sao teclas de verdade nao da para saber qual e falsa:
    // essas linhas ficam como estavam ate a duvida acabar.
    bool duvida[NVIAS] = {};
    for (int a = 0; a < nLinhas_; a++)
      for (int b = a + 1; b < nLinhas_; b++) {
        const uint32_t c = bruta[a] & bruta[b] & existe_[a] & existe_[b];
        if (c & (c - 1)) duvida[a] = duvida[b] = true;
      }

    bool mudou[NTECLAS] = {};
    for (int i = 0; i < NTECLAS; i++) {
      if (lin_[i] == 255) continue;
      const bool agora = (bruta[lin_[i]] >> col_[i]) & 1;
      // Ja apertada ao ligar (ex.: o Fn+F5 que reiniciou a placa): so vale depois de solta
      if (primeira_) ignorar_[i] = agora;
      if (ignorar_[i]) { ignorar_[i] = agora; continue; }
      if (duvida[lin_[i]] || agora == apertada_[i]) { cont_[i] = 0; continue; }
      if (++cont_[i] < DEBOUNCE) continue;
      cont_[i] = 0;
      apertada_[i] = agora;
      mudou[i] = true;
      if (TECLAS[i].normal == TECLA_FN) fn_ = agora;
    }
    primeira_ = false;
    // A acao e escolhida ao apertar e vale ate soltar, mesmo soltando o Fn antes
    for (int i = 0; i < NTECLAS; i++) {
      if (!mudou[i]) continue;
      acao_[i] = apertada_[i] ? escolher(TECLAS[i]) : 0;
      if (acao_[i] == TROCA_MODO) pediuTrocaModo = true;
    }
    memoria = 0;
    for (uint16_t a : acao_) if ((a & 0xF000) == MEMORIA) memoria = a & 0xFF;
    return montarSaida();
  }

 private:
  static constexpr uint8_t DEBOUNCE = 5;
  uint8_t nLinhas_ = 0, lin_[NTECLAS] = {}, col_[NTECLAS] = {}, cont_[NTECLAS] = {};
  uint32_t existe_[NVIAS] = {};
  bool apertada_[NTECLAS] = {}, ignorar_[NTECLAS] = {}, fn_ = false, primeira_ = true;
  uint16_t acao_[NTECLAS] = {};

  uint16_t escolher(const Tecla &t) const {
    if (!fn_) return t.normal;
    if (t.fn) return t.fn;
    // Fn + tecla sem funcao: F2, F4... ficam mudas; o resto age normalmente
    const bool linhaF = t.normal == 0x29 || (t.normal >= 0x3A && t.normal <= 0x45);
    return linhaF ? 0 : t.normal;
  }

  Saida montarSaida() const {
    Saida s;
    int n = 0;
    for (uint16_t a : acao_) {
      const uint16_t tipo = a & 0xF000;
      uint8_t tecla = 0;
      if (tipo == MIDIA) s.midia = a & 0x0FFF;
      else if (tipo == 0) tecla = a & 0xFF;
      if (tecla >= 0xE0 && tecla <= 0xE7) s.mods |= 1 << (tecla - 0xE0);
      else if (tecla && n < 6 && !memchr(s.teclas, tecla, n)) s.teclas[n++] = tecla;
    }
    return s;
  }
};
