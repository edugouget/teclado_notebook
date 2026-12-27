// As duas saidas do teclado. So uma e iniciada por vez (o S3 tem um USB so).
#pragma once
#include "logica.h"

namespace Cabo {            // USB nativa ligada ao PC
void iniciar();
void enviar(const Saida &s);
}

namespace Bluetooth {       // USB nativa recebe mouse/teclado; saida por BLE
uint8_t iniciar(uint8_t memoria, bool limpar);   // devolve a memoria em uso
void enviar(const Saida &s);
bool conectado();
}
