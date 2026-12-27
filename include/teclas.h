// As 85 teclas do teclado, na ordem da foto (esquerda->direita, cima->baixo).
// ATENCAO: a ordem faz parte do mapa salvo na placa. Se mudar, mapeie de novo.
#pragma once
#include <stdint.h>

// O que uma tecla faz: 0x00xx = codigo HID de teclado; os demais, abaixo.
constexpr uint16_t MIDIA = 0x1000;       // | uso "Consumer" (volume, brilho...)
constexpr uint16_t TECLA_FN = 0x6000;
constexpr uint16_t TROCA_MODO = 0x7000;  // cabo <-> Bluetooth
constexpr uint16_t MEMORIA = 0x8000;     // | 1..3, aparelho Bluetooth

struct Tecla {
  const char *nome;    // usado no pedido "Aperte:"
  const char *curto;   // ate 6 letras, usado na tabela
  uint16_t normal;
  uint16_t fn;         // com Fn (0 = nada)
};

// Codigos HID sao POSICOES; o PC precisa estar em "Portugues (Brasil ABNT2)".
constexpr Tecla TECLAS[] = {
    {"Esc", "Esc", 0x29, 0},
    {"F1", "F1", 0x3A, 0},
    {"F2", "F2", 0x3B, 0},
    {"F3", "F3", 0x3C, 0},
    {"F4", "F4", 0x3D, 0},
    {"F5", "F5", 0x3E, TROCA_MODO},
    {"F6", "F6", 0x3F, 0},
    {"F7", "F7", 0x40, 0},
    {"F8", "F8", 0x41, 0},
    {"F9", "F9", 0x42, MIDIA | 0xCD},               // tocar/pausar
    {"F10", "F10", 0x43, MIDIA | 0xB7},             // parar
    {"F11", "F11", 0x44, MIDIA | 0xB4},             // retroceder
    {"F12", "F12", 0x45, MIDIA | 0xB3},             // avancar
    {"PrtSc", "PrtSc", 0x46, 0},
    {"Delete", "Del", 0x4C, 0},

    {"Aspas (ao lado do 1)", "Aspas", 0x35, 0},
    {"1", "1", 0x1E, MEMORIA | 1},
    {"2", "2", 0x1F, MEMORIA | 2},
    {"3", "3", 0x20, MEMORIA | 3},
    {"4", "4", 0x21, 0},
    {"5", "5", 0x22, 0},
    {"6", "6", 0x23, 0},
    {"7", "7", 0x24, 0},
    {"8", "8", 0x25, 0},
    {"9", "9", 0x26, 0},
    {"0", "0", 0x27, 0},
    {"Menos", "Menos", 0x2D, 0},
    {"Igual", "Igual", 0x2E, 0x2D},                 // Menos (a tecla dele esta com defeito)
    {"Backspace", "Backsp", 0x2A, 0},
    {"Home", "Home", 0x4A, 0},

    {"Tab", "Tab", 0x2B, 0},
    {"Q", "Q", 0x14, 0},
    {"W", "W", 0x1A, 0},
    {"E", "E", 0x08, 0},
    {"R", "R", 0x15, 0},
    {"T", "T", 0x17, 0},
    {"Y", "Y", 0x1C, 0},
    {"U", "U", 0x18, 0},
    {"I", "I", 0x0C, 0},
    {"O", "O", 0x12, 0},
    {"P", "P", 0x13, 0},
    {"Acento agudo", "Agudo", 0x2F, 0},
    {"Abre colchete [", "[", 0x30, 0},
    {"Enter", "Enter", 0x28, 0},
    {"End", "End", 0x4D, 0},

    {"CapsLock", "Caps", 0x39, 0},
    {"A", "A", 0x04, 0},
    {"S", "S", 0x16, 0},
    {"D", "D", 0x07, 0},
    {"F", "F", 0x09, 0},
    {"G", "G", 0x0A, 0},
    {"H", "H", 0x0B, 0},
    {"J", "J", 0x0D, 0},
    {"K", "K", 0x0E, 0},
    {"L", "L", 0x0F, 0},
    {"C cedilha", "Cedil", 0x33, 0},
    {"Til", "Til", 0x34, 0},
    {"Fecha colchete ]", "]", 0x31, 0},
    {"PgUp", "PgUp", 0x4B, 0},

    {"Shift esquerdo", "ShiftE", 0xE1, 0},
    {"Barra invertida", "\\", 0x64, 0},
    {"Z", "Z", 0x1D, 0},
    {"X", "X", 0x1B, 0},
    {"C", "C", 0x06, 0},
    {"V", "V", 0x19, 0},
    {"B", "B", 0x05, 0},
    {"N", "N", 0x11, 0},
    {"M", "M", 0x10, 0},
    {"Virgula", ",", 0x36, 0},
    {"Ponto", ".", 0x37, 0},
    {"Ponto e virgula", ";", 0x38, 0},
    {"Shift direito", "ShiftD", 0xE5, 0},
    {"Seta cima", "Cima", 0x52, MIDIA | 0x6F},      // brilho +
    {"PgDn", "PgDn", 0x4E, 0x49},                   // Insert

    {"Ctrl", "Ctrl", 0xE0, 0},
    {"Fn", "Fn", TECLA_FN, TECLA_FN},
    {"Windows", "Win", 0xE3, 0},
    {"Alt", "Alt", 0xE2, 0},
    {"Espaco", "Espaco", 0x2C, 0},
    {"AltGr", "AltGr", 0xE6, 0},
    {"Menu", "Menu", 0x65, 0},
    {"Barra / ?", "/", 0x87, 0},
    {"Seta esquerda", "Esq", 0x50, MIDIA | 0xEA},   // volume -
    {"Seta baixo", "Baixo", 0x51, MIDIA | 0x70},    // brilho -
    {"Seta direita", "Dir", 0x4F, MIDIA | 0xE9}};   // volume +

constexpr int NTECLAS = sizeof(TECLAS) / sizeof(TECLAS[0]);
static_assert(NTECLAS == 85, "o teclado da foto tem 85 teclas");
