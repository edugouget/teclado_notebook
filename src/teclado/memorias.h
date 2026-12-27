// Tres memorias de aparelhos Bluetooth, cada uma com seus pareamentos.
#pragma once
#include <stdint.h>

constexpr uint8_t NMEMORIAS = 3;

// Poe em uso os pareamentos da memoria pedida (1..3) e devolve a que ficou em
// uso: se nao houver espaco para guardar a atual, continua nela.
// limpar = esquece os aparelhos da memoria. Chamar antes de iniciar o BLE.
uint8_t usarMemoria(uint8_t pedida, bool limpar);
