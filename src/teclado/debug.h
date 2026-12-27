// Mensagens na Serial (CH343P). Versao minima do debug.h do Writerdeck.
// DBG_KEY fica desligado: as teclas digitadas nao aparecem no monitor.
#pragma once
#include <Arduino.h>

enum : uint8_t { DBG_SYS = 1, DBG_USB = 2, DBG_DESC = 4, DBG_RAW = 8, DBG_KEY = 16 };
constexpr uint8_t g_debugMask = DBG_SYS | DBG_USB;

#define DBG(cat, fmt, ...) \
  do { if (g_debugMask & (cat)) Serial.printf("[%lu] " fmt "\n", (unsigned long)millis(), ##__VA_ARGS__); } while (0)
#define DBG_HEX(cat, label, data, len) do { (void)(label); } while (0)
