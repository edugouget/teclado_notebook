#include "modos.h"

#include "BLEManager.h"
#include "debug.h"
#include "memorias.h"
#include "usb_keyboard.h"

#include <esp_mac.h>
#include <host/ble_gap.h>

namespace {

// O anuncio BLE tem 31 bytes e o resto dele ocupa 11: um nome maior que 18 letras
// fica de fora, e o PC esconde aparelhos sem nome.
char nomeBle[] = "Teclado Notebook 1";   // o final e o numero da memoria
static_assert(sizeof(nomeBle) - 1 <= 18, "nome BLE longo demais para o anuncio");

BLEManager ble;
SemaphoreHandle_t trava;                     // matriz (loop) e USB (outra task)
uint8_t rMatriz[8] = {}, rUsb[8] = {}, rUltimo[8] = {};
uint16_t mMatriz = 0, mUsb[2] = {}, mUltima[2] = {};

// Junta o teclado do notebook com o da USB e envia se mudou. Chamar com a trava.
void enviarJunto() {
  if (!ble.isConnected()) {                  // ao reconectar, comeca do zero
    memset(rUltimo, 0, sizeof(rUltimo));
    memset(mUltima, 0, sizeof(mUltima));
    return;
  }
  uint8_t r[8];
  unirTeclados(rMatriz, rUsb, r);
  if (memcmp(r, rUltimo, 8)) {
    memcpy(rUltimo, r, 8);
    ble.sendKeyboardReport(r + 2, r[0]);
  }
  uint16_t m[2] = {};
  int n = 0;
  for (uint16_t u : {mMatriz, mUsb[0], mUsb[1]})
    if (u && n < 2 && u != m[0]) m[n++] = u;
  if (memcmp(m, mUltima, sizeof(m))) {
    memcpy(mUltima, m, sizeof(m));
    ble.sendConsumerReport(m, 2);
  }
}

// Callbacks do USB host (task do driver)
void doTeclado(const uint8_t *r) {
  if (r[2] == 0x01) return;                  // teclas demais: relatorio sem sentido
  xSemaphoreTake(trava, portMAX_DELAY);
  memcpy(rUsb, r, 8);
  enviarJunto();
  xSemaphoreGive(trava);
}

void doMouse(const MouseInput &m) { ble.sendMouseReport((uint8_t)m.buttons, m.x, m.y, m.wheel, m.pan); }

void daMidia(const uint16_t *usos, size_t n) {
  xSemaphoreTake(trava, portMAX_DELAY);
  mUsb[0] = n > 0 ? usos[0] : 0;
  mUsb[1] = n > 1 ? usos[1] : 0;
  enviarJunto();
  xSemaphoreGive(trava);
}

// Aparelho retirado com tecla ou botao apertado: solta no PC
void conferirRetirados() {
  static uint32_t ultima = 0;
  static int antes = 0;
  if (millis() - ultima < 100) return;
  ultima = millis();
  DispositivoUsb d[6];
  const int n = UsbKeyboard::dispositivos(d, 6);
  const bool saiu = n < antes;
  antes = n;
  if (!saiu) return;
  ble.sendMouseReport(0, 0, 0, 0, 0);
  xSemaphoreTake(trava, portMAX_DELAY);
  memset(mUsb, 0, sizeof(mUsb));
  if (!UsbKeyboard::status().connected) memset(rUsb, 0, sizeof(rUsb));
  enviarJunto();
  xSemaphoreGive(trava);
}

// Cada memoria usa um endereco: o aparelho pareado em uma nao acha as outras.
// A memoria 1 fica com o endereco de fabrica.
void definirEndereco(uint8_t memoria) {
  if (memoria == 1) return;
  uint8_t mac[6];
  esp_efuse_mac_get_default(mac);
  mac[0] |= 0x02;                            // endereco de uso local
  mac[5] += 2 * (memoria - 1);
  const esp_err_t e = esp_base_mac_addr_set(mac);
  if (e != ESP_OK) DBG(DBG_SYS, "Endereco da memoria %u recusado: %s", memoria, esp_err_to_name(e));
}

int aoEventoBle(ble_gap_event *e, void *) {
  if (e->type == BLE_GAP_EVENT_DISCONNECT) DBG(DBG_SYS, "BLE: motivo da queda 0x%03X", e->disconnect.reason);
  if (e->type == BLE_GAP_EVENT_ENC_CHANGE) DBG(DBG_SYS, "BLE: criptografia, status 0x%03X", e->enc_change.status);
  return 0;
}
ble_gap_event_listener ouvinteBle;

}  // namespace

uint8_t Bluetooth::iniciar(uint8_t memoria, bool limpar) {
  memoria = usarMemoria(memoria, limpar);
  definirEndereco(memoria);
  nomeBle[sizeof(nomeBle) - 2] = '0' + memoria;
  trava = xSemaphoreCreateMutex();
  ble.begin(nomeBle);
  ble_gap_event_listener_register(&ouvinteBle, aoEventoBle, nullptr);
  UsbKeyboard::modoPonte(doTeclado, doMouse, daMidia);
  if (!UsbKeyboard::begin()) DBG(DBG_SYS, "USB host nao iniciou: so o teclado do notebook vai funcionar");
  return memoria;
}

void Bluetooth::enviar(const Saida &s) {
  xSemaphoreTake(trava, portMAX_DELAY);
  s.relatorio(rMatriz);
  mMatriz = s.midia;
  enviarJunto();
  xSemaphoreGive(trava);
  conferirRetirados();
}

bool Bluetooth::conectado() { return ble.isConnected(); }
