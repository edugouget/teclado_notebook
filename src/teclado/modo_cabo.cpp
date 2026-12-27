#include "modos.h"

#include <Arduino.h>
#include <USB.h>
#include <USBHID.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>
#include <tusb.h>

namespace {
// Teclado de "boot": funciona tambem em BIOS e menus de inicializacao. Este
// objeto tem que ser o primeiro da USB HID: e ele que define o protocolo.
USBHID hid(HID_ITF_PROTOCOL_KEYBOARD);
USBHIDKeyboard teclado;            // registram os descritores; o envio e feito
USBHIDConsumerControl midia;       // pelo hid.SendReport, que avisa se falhou

constexpr uint32_t FORA_MS = 600;        // tempo "desplugado" para o PC notar
constexpr uint32_t ESPERA_MS = 5000;     // sem ser reconhecido: tenta de novo

// Ao ligar, o ESP32-S3 aparece primeiro como USB de gravacao e so depois vira
// teclado. Sem uma saida clara no meio, a primeira leitura falha (erro -71 no
// Linux) e alguns computadores desistem. Aqui a USB "sai" e "entra" de novo.
void reconectar() {
  tud_disconnect();
  delay(FORA_MS);
  tud_connect();
}

void insistir() {
  static uint32_t desde = millis();
  static unsigned tentativas = 0;
  if (tud_mounted()) {                   // reconhecido, mesmo que suspenso
    desde = millis();
    tentativas = 0;
    return;
  }
  if (millis() - desde < ESPERA_MS) return;
  Serial.printf("USB: nao reconhecido (%s). Tentativa %u.\n",
                tud_connected() ? "o PC respondeu, mas nao terminou" : "nenhum PC respondeu", ++tentativas);
  reconectar();
  desde = millis();
}
}

void Cabo::iniciar() {
  USB.productName("Teclado Notebook ABNT2");
  teclado.begin();
  midia.begin();
  USB.begin();
  reconectar();
}

// So esquece o estado antigo quando o PC aceitou o novo: se um envio falha,
// tenta de novo, e nenhuma tecla fica presa.
void Cabo::enviar(const Saida &s) {
  static uint8_t ultTeclado[8] = {};
  static uint16_t ultMidia = 0;
  static bool estavaPronto = false, eraBoot = false;

  const bool usb = tud_ready();      // enumerado e nao suspenso
  if (usb != estavaPronto) {
    estavaPronto = usb;
    Serial.println(usb ? "USB: PC conectado" : "USB: sem PC");
  }
  insistir();
  if (!usb) return;

  // A BIOS pede o protocolo de boot: so as 8 posicoes do teclado, sem o numero
  // do relatorio (o USBHID ja o tira). Midia nesse modo viraria tecla errada.
  const bool boot = tud_hid_n_get_protocol(0) == HID_PROTOCOL_BOOT;
  if (boot != eraBoot) {
    eraBoot = boot;
    ultMidia = 0;
    Serial.println(boot ? "USB: modo BIOS (boot)" : "USB: modo normal");
  }

  uint8_t r[8];
  s.relatorio(r);
  if (memcmp(r, ultTeclado, 8) && hid.SendReport(HID_REPORT_ID_KEYBOARD, r, 8)) memcpy(ultTeclado, r, 8);
  if (!boot && s.midia != ultMidia && hid.SendReport(HID_REPORT_ID_CONSUMER_CONTROL, &s.midia, 2)) ultMidia = s.midia;
}
