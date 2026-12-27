#include "modos.h"

#include <Arduino.h>
#include <USB.h>
#include <USBHID.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>
#include <tusb.h>

namespace {
USBHID hid;
USBHIDKeyboard teclado;            // registram os descritores; o envio e feito
USBHIDConsumerControl midia;       // pelo hid.SendReport, que avisa se falhou
}

void Cabo::iniciar() {
  USB.productName("Teclado Notebook ABNT2");
  teclado.begin();
  midia.begin();
  USB.begin();
}

// So esquece o estado antigo quando o PC aceitou o novo: se um envio falha,
// tenta de novo, e nenhuma tecla fica presa.
void Cabo::enviar(const Saida &s) {
  static uint8_t ultTeclado[8] = {};
  static uint16_t ultMidia = 0;
  static bool estavaPronto = false;

  const bool usb = tud_ready();      // enumerado e nao suspenso
  if (usb != estavaPronto) {
    estavaPronto = usb;
    Serial.println(usb ? "USB: PC conectado" : "USB: sem PC");
  }
  if (!usb) return;

  uint8_t r[8];
  s.relatorio(r);
  if (memcmp(r, ultTeclado, 8) && hid.SendReport(HID_REPORT_ID_KEYBOARD, r, 8)) memcpy(ultTeclado, r, 8);
  if (s.midia != ultMidia && hid.SendReport(HID_REPORT_ID_CONSUMER_CONTROL, &s.midia, 2)) ultMidia = s.midia;
}
