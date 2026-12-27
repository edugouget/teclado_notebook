// g++ -std=c++17 -Wall -Iinclude testes/teste.cpp -o /tmp/t && /tmp/t
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "logica.h"

Par mapa[NTECLAS];
Matriz m;

int id(const char *curto) {
  for (int i = 0; i < NTECLAS; i++) if (!strcmp(TECLAS[i].curto, curto)) return i;
  assert(!"tecla"); return -1;
}
// Membrana sem diodos: a linha em 0 V puxa tudo que estiver ligado a ela
void membrana(std::initializer_list<const char *> ts, uint32_t *b) {
  for (int l = 0; l < m.nLinhas; l++) {
    bool v[NVIAS + 1] = {}; v[m.viaLinha[l]] = true;
    for (int k = 0; k < NVIAS; k++)
      for (auto t : ts) { Par p = mapa[id(t)]; if (v[p.a] || v[p.b]) v[p.a] = v[p.b] = true; }
    b[l] = 0;
    for (int c = 0; c < m.nColunas; c++) if (v[m.viaColuna[c]]) b[l] |= 1u << c;
  }
}
Saida passos(Logica &g, std::initializer_list<const char *> ts, int n = 6) {
  uint32_t b[NVIAS]; membrana(ts, b); Saida s;
  while (n--) s = g.passo(b);
  return s;
}
int main() {
  // 8 linhas (vias pares 2..16), 16 colunas; vias embaralhadas de proposito
  uint8_t L[8], C[16]; int nl = 0, nc = 0;
  for (int v = 1; v <= 24; v++) (v % 2 == 0 && v <= 16) ? L[nl++] = v : C[nc++] = v;
  for (int i = 0; i < NTECLAS; i++) {
    uint8_t a = L[i % 8], b = C[i / 8]; mapa[i] = a < b ? Par{a, b} : Par{b, a};
  }
  assert(montar(mapa, NTECLAS, m) && m.nLinhas == 8 && m.nColunas == 11);
  for (int i = 0; i < NTECLAS; i++) { assert(m.viaLinha[m.linha(mapa[i])] == L[i % 8]); assert(m.viaColuna[m.coluna(mapa[i])] == C[i / 8]); }
  // codigos HID sem repeticao e nomes curtos cabem na tabela
  for (int i = 0; i < NTECLAS; i++) { assert(strlen(TECLAS[i].curto) <= 6); for (int j = 0; j < i; j++) assert(TECLAS[i].normal != TECLAS[j].normal); }
  // incoerente e dois blocos
  Par r[] = {{1, 2}, {2, 3}, {1, 3}}; Matriz x; assert(!montar(r, 3, x));
  Par d[] = {{1, 2}, {1, 3}, {5, 6}}; int nb; assert(montar(d, 3, x, &nb) && nb == 2 && x.nLinhas == 2 && x.nColunas == 3);

  { Logica g; g.iniciar(mapa, m); passos(g, {}, 1);
    assert(passos(g, {"A"}, 4).teclas[0] == 0);               // debounce
    assert(passos(g, {"A"}, 1).teclas[0] == 0x04);
    Saida s = passos(g, {"A", "ShiftE"}); assert(s.mods == 2 && s.teclas[0] == 4 && !s.teclas[1]);
    s = passos(g, {}); assert(!s.mods && !s.teclas[0]); }
  { Logica g; g.iniciar(mapa, m); passos(g, {}, 1);                            // Fn solto antes da tecla
    passos(g, {"Fn"}); assert(passos(g, {"Fn", "Dir"}).midia == 0xE9);
    Saida s = passos(g, {"Dir"}); assert(s.midia == 0xE9 && !s.teclas[0]);
    s = passos(g, {}); assert(!s.midia); 
    passos(g, {}); passos(g, {"Fn"}); passos(g, {"Fn", "ShiftE"}); s = passos(g, {"Fn", "ShiftE", "Igual"}); assert(s.mods == 2 && s.teclas[0] == 0x2D && !s.teclas[1]);
    passos(g, {}); passos(g, {"Fn"}); assert(!passos(g, {"Fn", "F2"}).teclas[0]); }
  { Logica g; g.iniciar(mapa, m); passos(g, {}, 1);           // tudo que o Fn faz, e nada mais
    struct { const char *t; uint16_t midia; uint8_t tecla; } so[] = {
        {"F9", 0xCD, 0}, {"F10", 0xB7, 0}, {"F11", 0xB4, 0}, {"F12", 0xB3, 0}, {"Cima", 0x6F, 0}, {"Baixo", 0x70, 0},
        {"Esq", 0xEA, 0}, {"Dir", 0xE9, 0}, {"PgDn", 0, 0x49}, {"Igual", 0, 0x2D},
        {"F5", 0, 0}, {"1", 0, 0}, {"2", 0, 0}, {"3", 0, 0}};
    for (const Tecla &t : TECLAS) {
      if (t.normal == TECLA_FN || t.normal >= 0xE0) continue;
      const bool muda = t.normal == 0x29 || (t.normal >= 0x3A && t.normal <= 0x45);
      uint16_t midia = 0, tecla = muda ? 0 : t.normal;
      for (auto &x : so) if (!strcmp(x.t, t.curto)) { midia = x.midia; tecla = x.tecla; }
      passos(g, {}); passos(g, {"Fn"}); const Saida s = passos(g, {"Fn", t.curto});
      assert(s.midia == midia && s.teclas[0] == tecla && !s.teclas[1] && !s.mods);
    } }
  { Logica g; g.iniciar(mapa, m); passos(g, {}, 1);                            // fantasma: 3 cantos de um retangulo
    const int a = id("E"); const char *q = "E", *w = TECLAS[a + 1].curto, *e = TECLAS[a + 8].curto;
    assert((a % 8) != 7);
    const uint8_t falsa = TECLAS[a + 9].normal;
    uint32_t b[NVIAS]; membrana({q, w, e}, b);
    assert(b[m.linha(mapa[a + 9])] >> m.coluna(mapa[a + 9]) & 1);   // a membrana gera a falsa
    passos(g, {q, w}); Saida s = passos(g, {q, w, e});
    for (uint8_t t : s.teclas) assert(t != falsa && t != TECLAS[a + 8].normal);
    assert(s.teclas[0] && s.teclas[1]);
    s = passos(g, {q, e}); assert(memchr(s.teclas, TECLAS[a + 8].normal, 6) && !memchr(s.teclas, falsa, 6)); 
    s = passos(g, {}); assert(!s.teclas[0]); }
  { Logica g; g.iniciar(mapa, m);                             // Fn+F5 seguro desde a partida
    for (int k = 0; k < 9; k++) passos(g, {"Fn", "F5"});
    assert(!g.pediuTrocaModo);
    passos(g, {}); passos(g, {"Fn"}); Saida s = passos(g, {"Fn", "F5"}); assert(g.pediuTrocaModo && !s.teclas[0]); }
  { Logica g; g.iniciar(mapa, m); passos(g, {}, 1);           // Fn+1..3: memoria enquanto apertado
    assert(passos(g, {"2"}).teclas[0] == 0x1F && !g.memoria); passos(g, {}); passos(g, {"Fn"});
    Saida s = passos(g, {"Fn", "2"}); assert(g.memoria == 2 && !s.teclas[0] && !s.midia && !s.mods);
    passos(g, {"Fn"}); assert(!g.memoria); passos(g, {"Fn", "3"}); assert(g.memoria == 3); }
  { const uint8_t a[8] = {2, 0, 4, 5}, b[8] = {1, 0, 5, 6, 7, 8, 9, 10}; uint8_t r[8];
    unirTeclados(a, b, r); const uint8_t e[8] = {3, 0, 4, 5, 6, 7, 8, 9}; assert(!memcmp(r, e, 8)); }
  { // Contato preso 9-16, com as vias reais do teclado; a tecla dele e pulada
    const uint8_t LR[] = {1, 2, 3, 5, 6, 8, 9, 12}, CR[] = {4, 7, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24};
    const Par fixo = {9, 16};
    Par certo[NTECLAS]; int presa = -1;
    for (int i = 0; i < NTECLAS; i++) {
      const int k = (i * 37) % 128; const uint8_t l = LR[k % 8], c = CR[k / 8];
      certo[i] = l < c ? Par{l, c} : Par{c, l};
      if (l == 9 && c == 16) { presa = i; certo[i] = {0, 0}; }
      mapa[i] = certo[i];                                    // como o mapeador grava: 16 vira 9
      if (mapa[i].a == 16) mapa[i].a = 9;
      if (mapa[i].b == 16) mapa[i].b = 9;
      if (mapa[i].a > mapa[i].b) { uint8_t t = mapa[i].a; mapa[i].a = mapa[i].b; mapa[i].b = t; }
      for (int j = 0; j < i; j++) assert(!mapa[i].a || mapa[i].a != mapa[j].a || mapa[i].b != mapa[j].b);
    }
    { // conserto: a tecla pulada volta, com 9 na linha ou com 16 na linha
      Par cru[NTECLAS], x[NTECLAS]; memcpy(cru, mapa, sizeof(cru));
      int nulas = 0; for (Par p : cru) nulas += !p.a;
      if (!nulas) cru[40] = {0, 0};
      for (bool troca : {false, true}) {
        memcpy(x, cru, sizeof(x));
        const int v = liberarFixo(x, NTECLAS, fixo, troca);
        assert(v >= 0 && x[v].a == 9 && x[v].b == 16);
        Matriz y; assert(montar(x, NTECLAS, y) && y.nLinhas == 8 && y.nColunas == 16);
        assert((y.linhaDaVia[9] != 255) == !troca && (y.linhaDaVia[16] != 255) == troca);
      }
      cru[1] = cru[2] = {0, 0}; assert(liberarFixo(cru, NTECLAS, fixo, false) == -1);
    }
    resolverFixo(mapa, NTECLAS, fixo);
    for (int i = 0; i < NTECLAS; i++) assert(mapa[i].a == certo[i].a && mapa[i].b == certo[i].b);
    assert(montar(mapa, NTECLAS, m) && m.nLinhas == 8 && m.nColunas == 16);
    printf("presa no teste: %s\n", presa < 0 ? "nenhuma" : TECLAS[presa].nome);
    // toda tecla sozinha, e todo par de teclas, com o contato preso: nunca sai tecla nao apertada
    auto ler = [&](std::initializer_list<int> ts, uint32_t *b) {
      for (int l = 0; l < m.nLinhas; l++) {
        bool v[NVIAS + 1] = {}; v[m.viaLinha[l]] = true;
        for (int k = 0; k < NVIAS; k++) {
          if (v[9] || v[16]) v[9] = v[16] = true;
          for (int t : ts) if (mapa[t].a && (v[mapa[t].a] || v[mapa[t].b])) v[mapa[t].a] = v[mapa[t].b] = true;
        }
        b[l] = 0;
        for (int c = 0; c < m.nColunas; c++) if (v[m.viaColuna[c]]) b[l] |= 1u << c;
      }
    };
    static Logica g; int retidas = 0, pares = 0;
    for (int i = 0; i < NTECLAS; i++) for (int j = 0; j < NTECLAS; j++) {
      if (!mapa[i].a || !mapa[j].a) continue;
      auto comum = [](int t) { return TECLAS[t].normal < 0xE0; };
      if (!comum(i) || !comum(j)) continue;
      g = Logica(); g.iniciar(mapa, m, fixo);
      uint32_t b[NVIAS]; Saida s;
      ler({}, b); for (int k = 0; k < 6; k++) s = g.passo(b); assert(!s.teclas[0]);
      ler({i}, b); for (int k = 0; k < 6; k++) s = g.passo(b); assert(s.teclas[0] == TECLAS[i].normal && !s.teclas[1]);
      ler({i, j}, b); for (int k = 0; k < 6; k++) s = g.passo(b);
      for (uint8_t t : s.teclas) assert(!t || t == TECLAS[i].normal || t == TECLAS[j].normal);
      if (i != j) { pares++; retidas += !s.teclas[1]; }
      ler({j}, b); for (int k = 0; k < 6; k++) s = g.passo(b); assert(s.teclas[0] == TECLAS[j].normal && !s.teclas[1]);
    }
    printf("contato preso: %d de %d pares seguram a 2a tecla ate soltar a 1a\n", retidas, pares);
  }
  puts("todos os testes passaram");
}
