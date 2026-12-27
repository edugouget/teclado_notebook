// Ligacao e mapa salvo, comuns ao mapeador e ao teclado.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "matriz.h"
#include "teclas.h"

// Via do FPC (1..24) -> GPIO. Indice 0 = via 1.
constexpr uint8_t GPIO_DA_VIA[NVIAS] = {
    4, 5, 6, 7, 15, 16, 17, 18, 8, 9, 10, 11, 12, 13, 14,  // lado esquerdo
    1, 2, 42, 41, 40, 39, 38, 47, 21};                     // lado direito

struct MapaSalvo {
  uint8_t atual = 0;       // proxima tecla a mapear; NTECLAS = completo
  Par fixo = {0, 0};       // contato preso ignorado; {0,0} = nenhum
  Par par[NTECLAS] = {};
};

inline bool lerMapa(MapaSalvo &m) {
  Preferences p;
  if (!p.begin("teclado", true)) return false;
  const bool ok = p.getBytesLength("mapa") == sizeof(m) && p.getBytes("mapa", &m, sizeof(m)) == sizeof(m);
  p.end();
  bool valido = ok && m.atual <= NTECLAS;
  for (const Par &x : m.par) valido = valido && x.a <= NVIAS && x.b <= NVIAS;
  valido = valido && m.fixo.a <= NVIAS && m.fixo.b <= NVIAS;
  if (!valido) m = MapaSalvo();
  return valido;
}

inline bool salvarMapa(const MapaSalvo &m) {
  Preferences p;
  if (!p.begin("teclado", false)) return false;
  const bool ok = p.putBytes("mapa", &m, sizeof(m)) == sizeof(m);
  p.end();
  return ok;
}
