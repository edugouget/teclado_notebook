// Logica pura (sem hardware): separa as vias em dois grupos (linhas/colunas).
#pragma once
#include <stdint.h>

constexpr int NVIAS = 24;
struct Par { uint8_t a, b; };          // vias do FPC, 1..24; 0 = tecla pulada

// lado[v]: -1 sem uso, 0 ou 1 = grupo. grupo[v]: numero do bloco conectado.
// Retorna a quantidade de blocos, ou -1 se os pares nao formam uma matriz.
inline int separar(const Par *p, int n, int8_t *lado, int8_t *grupo) {
  for (int v = 0; v <= NVIAS; v++) lado[v] = grupo[v] = -1;
  int blocos = 0;
  for (int i = 0; i < n; i++) {
    if (!p[i].a || lado[p[i].a] >= 0) continue;
    lado[p[i].a] = 0;
    grupo[p[i].a] = blocos;
    for (bool mudou = true; mudou;) {
      mudou = false;
      for (int k = 0; k < n; k++) {
        int a = p[k].a, b = p[k].b;
        if (!a) continue;
        if (lado[a] < 0 && lado[b] < 0) continue;
        if (lado[a] >= 0 && lado[b] >= 0) {
          if (lado[a] == lado[b]) return -1;
          continue;
        }
        int de = lado[a] >= 0 ? a : b, para = de == a ? b : a;
        lado[para] = 1 - lado[de];
        grupo[para] = grupo[de];
        mudou = true;
      }
    }
    blocos++;
  }
  return blocos;
}

// Contato preso entre duas vias (uma linha e uma coluna): eletricamente viram
// uma via so, e o mapeador grava as duas como fixo.a. Aqui cada tecla volta para
// a via certa: quem liga fixo.a a uma linha esta na coluna, que passa a ser fixo.b.
// (Qual das duas e a linha nao da para saber, nem importa: sao lidas juntas.)
inline void resolverFixo(Par *p, int n, Par fixo) {
  if (!fixo.a) return;
  int8_t lado[NVIAS + 1], grupo[NVIAS + 1];
  int ladoLinha = -1;
  {
    Par resto[128];
    int k = 0;
    for (int i = 0; i < n && k < 128; i++)
      if (p[i].a && p[i].a != fixo.a && p[i].b != fixo.a) resto[k++] = p[i];
    if (separar(resto, k, lado, grupo) <= 0) return;
    int conta[2] = {0, 0};
    for (int v = 1; v <= NVIAS; v++)
      if (grupo[v] == 0) conta[lado[v]]++;
    ladoLinha = conta[0] <= conta[1] ? 0 : 1;
  }
  for (int i = 0; i < n; i++) {
    if (p[i].a != fixo.a && p[i].b != fixo.a) continue;
    const uint8_t outra = p[i].a == fixo.a ? p[i].b : p[i].a;
    if (grupo[outra] == 0 && lado[outra] == ladoLinha)
      p[i] = outra < fixo.b ? Par{outra, fixo.b} : Par{fixo.b, outra};
  }
}

// Contato preso consertado: devolve ao mapa a unica tecla pulada, no ponto fixo.
// trocadas = as teclas mostraram que fixo.a e a coluna e fixo.b e a linha.
// Retorna o indice da tecla recuperada, ou -1 se nao houver exatamente uma pulada.
inline int liberarFixo(Par *p, int n, Par fixo, bool trocadas) {
  int pulada = -1;
  for (int i = 0; i < n; i++) {
    if (p[i].a) continue;
    if (pulada >= 0) return -1;
    pulada = i;
  }
  if (pulada < 0) return -1;
  resolverFixo(p, n, fixo);
  if (trocadas)
    for (int i = 0; i < n; i++) {
      uint8_t v[2] = {p[i].a, p[i].b};
      for (uint8_t &x : v) x = x == fixo.a ? fixo.b : x == fixo.b ? fixo.a : x;
      p[i] = v[0] < v[1] ? Par{v[0], v[1]} : Par{v[1], v[0]};
    }
  p[pulada] = fixo;
  return pulada;
}

// Matriz montada a partir dos pares. Em cada bloco, o lado menor vira linha.
struct Matriz {
  uint8_t nLinhas, nColunas;
  uint8_t viaLinha[NVIAS], viaColuna[NVIAS];
  uint8_t linhaDaVia[NVIAS + 1], colunaDaVia[NVIAS + 1];   // 255 = nao e
  // posicao de cada par: via da linha primeiro
  uint8_t linha(Par p) const { return linhaDaVia[p.a] != 255 ? linhaDaVia[p.a] : linhaDaVia[p.b]; }
  uint8_t coluna(Par p) const { return colunaDaVia[p.a] != 255 ? colunaDaVia[p.a] : colunaDaVia[p.b]; }
};

inline bool montar(const Par *p, int n, Matriz &m, int *nBlocos = nullptr) {
  int8_t lado[NVIAS + 1], grupo[NVIAS + 1];
  const int blocos = separar(p, n, lado, grupo);
  if (nBlocos) *nBlocos = blocos;
  m.nLinhas = m.nColunas = 0;
  for (int v = 0; v <= NVIAS; v++) m.linhaDaVia[v] = m.colunaDaVia[v] = 255;
  if (blocos <= 0) return false;
  for (int g = 0; g < blocos; g++) {
    int conta[2] = {0, 0};
    for (int v = 1; v <= NVIAS; v++)
      if (grupo[v] == g) conta[lado[v]]++;
    const int ladoLinha = conta[0] <= conta[1] ? 0 : 1;
    for (int v = 1; v <= NVIAS; v++) {
      if (grupo[v] != g) continue;
      if (lado[v] == ladoLinha) {
        m.linhaDaVia[v] = m.nLinhas;
        m.viaLinha[m.nLinhas++] = v;
      } else {
        m.colunaDaVia[v] = m.nColunas;
        m.viaColuna[m.nColunas++] = v;
      }
    }
  }
  return true;
}
