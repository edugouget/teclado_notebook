#include "BLEManager.h"
#include "debug.h"
#include "usb_keyboard.h"
#include <BLEDevice.h>
#include <host/ble_hs.h>
#include <BLESecurity.h>

#define KEYBOARD_REPORT_ID 0x01
#define MOUSE_REPORT_ID 0x02
#define CONSUMER_REPORT_ID 0x03

// Report map with three top-level collections:
// - Keyboard (ID 1): 8 modifier bits, 1 reserved byte, 6 key slots, plus a
//   5-bit LED output report (Num/Caps/Scroll/Compose/Kana).
// - Mouse (ID 2): 8 buttons, relative X/Y (int16), vertical wheel and
//   horizontal wheel / AC Pan (int8 each).
// - Consumer Control (ID 3): two 16-bit usage slots (multimedia keys).
static const uint8_t kReportMap[] = {
    0x05, 0x01,               // Usage Page (Generic Desktop)
    0x09, 0x06,               // Usage (Keyboard)
    0xA1, 0x01,               // Collection (Application)
    0x85, KEYBOARD_REPORT_ID, //   Report ID (1)
    0x05, 0x07,               //   Usage Page (Keyboard/Keypad)
    0x19, 0xE0,               //   Usage Minimum (Left Control)
    0x29, 0xE7,               //   Usage Maximum (Right GUI)
    0x15, 0x00,               //   Logical Minimum (0)
    0x25, 0x01,               //   Logical Maximum (1)
    0x75, 0x01,               //   Report Size (1)
    0x95, 0x08,               //   Report Count (8)
    0x81, 0x02,               //   Input (Data, Var, Abs) ; modifiers
    0x95, 0x01,               //   Report Count (1)
    0x75, 0x08,               //   Report Size (8)
    0x81, 0x01,               //   Input (Const) ; reserved byte
    0x95, 0x05,               //   Report Count (5)
    0x75, 0x01,               //   Report Size (1)
    0x05, 0x08,               //   Usage Page (LEDs)
    0x19, 0x01,               //   Usage Minimum (Num Lock)
    0x29, 0x05,               //   Usage Maximum (Kana)
    0x91, 0x02,               //   Output (Data, Var, Abs) ; LEDs
    0x95, 0x01,               //   Report Count (1)
    0x75, 0x03,               //   Report Size (3)
    0x91, 0x01,               //   Output (Const) ; LED padding
    0x95, 0x06,               //   Report Count (6)
    0x75, 0x08,               //   Report Size (8)
    0x15, 0x00,               //   Logical Minimum (0)
    0x26, 0xFF, 0x00,         //   Logical Maximum (255) ; ABNT2: a tecla / ? e a 135
    0x05, 0x07,               //   Usage Page (Keyboard/Keypad)
    0x19, 0x00,               //   Usage Minimum (0)
    0x2A, 0xFF, 0x00,         //   Usage Maximum (255)
    0x81, 0x00,               //   Input (Data, Array, Abs) ; key slots
    0xC0,                     // End Collection

    0x05, 0x01,               // Usage Page (Generic Desktop)
    0x09, 0x02,               // Usage (Mouse)
    0xA1, 0x01,               // Collection (Application)
    0x85, MOUSE_REPORT_ID,    //   Report ID (2)
    0x09, 0x01,               //   Usage (Pointer)
    0xA1, 0x00,               //   Collection (Physical)
    0x05, 0x09,               //     Usage Page (Button)
    0x19, 0x01,               //     Usage Minimum (Button 1)
    0x29, 0x08,               //     Usage Maximum (Button 8)
    0x15, 0x00,               //     Logical Minimum (0)
    0x25, 0x01,               //     Logical Maximum (1)
    0x95, 0x08,               //     Report Count (8)
    0x75, 0x01,               //     Report Size (1)
    0x81, 0x02,               //     Input (Data, Var, Abs) ; buttons
    0x05, 0x01,               //     Usage Page (Generic Desktop)
    0x09, 0x30,               //     Usage (X)
    0x09, 0x31,               //     Usage (Y)
    0x16, 0x01, 0x80,         //     Logical Minimum (-32767)
    0x26, 0xFF, 0x7F,         //     Logical Maximum (32767)
    0x75, 0x10,               //     Report Size (16)
    0x95, 0x02,               //     Report Count (2)
    0x81, 0x06,               //     Input (Data, Var, Rel) ; X, Y
    0x09, 0x38,               //     Usage (Wheel)
    0x15, 0x81,               //     Logical Minimum (-127)
    0x25, 0x7F,               //     Logical Maximum (127)
    0x75, 0x08,               //     Report Size (8)
    0x95, 0x01,               //     Report Count (1)
    0x81, 0x06,               //     Input (Data, Var, Rel) ; wheel
    0x05, 0x0C,               //     Usage Page (Consumer)
    0x0A, 0x38, 0x02,         //     Usage (AC Pan)
    0x95, 0x01,               //     Report Count (1)
    0x81, 0x06,               //     Input (Data, Var, Rel) ; horizontal wheel
    0xC0,                     //   End Collection
    0xC0,                     // End Collection

    0x05, 0x0C,               // Usage Page (Consumer)
    0x09, 0x01,               // Usage (Consumer Control)
    0xA1, 0x01,               // Collection (Application)
    0x85, CONSUMER_REPORT_ID, //   Report ID (3)
    0x15, 0x00,               //   Logical Minimum (0)
    0x26, 0xFF, 0x03,         //   Logical Maximum (1023)
    0x19, 0x00,               //   Usage Minimum (0)
    0x2A, 0xFF, 0x03,         //   Usage Maximum (1023)
    0x75, 0x10,               //   Report Size (16)
    0x95, 0x02,               //   Report Count (2)
    0x81, 0x00,               //   Input (Data, Array, Abs) ; pressed usages
    0xC0                      // End Collection
};

struct __attribute__((packed)) KeyboardReport {
  uint8_t modifiers;
  uint8_t reserved;
  uint8_t keys[6];
};

struct __attribute__((packed)) MouseReport {
  uint8_t buttons;
  int16_t x;
  int16_t y;
  int8_t wheel;
  int8_t pan;
};

struct __attribute__((packed)) ConsumerReport {
  uint16_t usages[2];
};

// --- Workaround for the core's BLE library (NimBLE backend) ---
// BLEService::addCharacteristic() refuses to add a second characteristic with
// a UUID already in the service: it only logs a warning and drops it. All HID
// reports share UUID 0x2A4D, so only the first one (keyboard input) would be
// registered; the mouse input and keyboard output reports never reach the
// GATT table and their m_pService stays null, so notify() crashes.
// m_characteristicMap is private, so we reach it through the standard
// "explicit instantiation ignores access checks" rule and register them.
template <typename Tag, typename Tag::type M> struct PrivateMember {
  friend typename Tag::type get(Tag) { return M; }
};
struct ServiceCharMapTag {
  typedef BLECharacteristicMap BLEService::*type;
  friend type get(ServiceCharMapTag);
};
template struct PrivateMember<ServiceCharMapTag,
                              &BLEService::m_characteristicMap>;

static void registerCharacteristic(BLEService *service,
                                   BLECharacteristic *characteristic) {
  BLECharacteristicMap &map = service->*get(ServiceCharMapTag());
  for (BLECharacteristic *c = map.getFirst(); c != nullptr; c = map.getNext()) {
    if (c == characteristic)
      return; // already registered
  }
  map.setByUUID(characteristic, characteristic->getUUID());
}

// Envio
constexpr int FILA_TECLADO = 64;      // relatórios de teclado aguardando o Bluetooth
constexpr int FILA_MIDIA = 16;
constexpr int FILA_CLIQUES = 16;
constexpr uint32_t ESPERA_SEM_BUFFER_MS = 2;   // sem buffer: espera e tenta de novo
// Intervalo de conexão pedido ao PC (unidades de 1,25 ms) e timeout (unidades de 10 ms)
constexpr uint16_t INTERVALO_MIN = 6;    // 7,5 ms
constexpr uint16_t INTERVALO_MAX = 12;   // 15 ms
constexpr uint16_t TIMEOUT_SUPERVISAO = 400;   // 4 s

// Relatório de saída do teclado (LEDs) escrito pelo PC
class LedsCallback : public BLECharacteristicCallbacks {
 public:
  explicit LedsCallback(BLEManager *m) : _m(m) {}
  void onWrite(BLECharacteristic *c) override {
    if (c->getLength() >= 1) _m->aoReceberLeds(c->getData()[0]);
  }

 private:
  BLEManager *_m;
};

void BLEManager::aoReceberLeds(uint8_t leds) {
  _leds = leds;
  DBG(DBG_USB, "BLE: PC mandou LEDs Num=%u Caps=%u Scroll=%u", leds & 1, (leds >> 1) & 1, (leds >> 2) & 1);
  UsbKeyboard::definirLeds(leds);
}

BLEManager::BLEManager()
    : _hid(nullptr), _inputKeyboard(nullptr), _outputKeyboard(nullptr),
      _inputMouse(nullptr), _inputConsumer(nullptr), _connected(false) {}

void BLEManager::begin(const char *deviceName) {
  _filaTeclado = xQueueCreate(FILA_TECLADO, sizeof(KeyboardReport));
  _filaMidia = xQueueCreate(FILA_MIDIA, sizeof(ConsumerReport));
  _filaCliques = xQueueCreate(FILA_CLIQUES, sizeof(MouseReport));
  // Núcleo 1: o host NimBLE e o USB ficam no 0
  xTaskCreatePinnedToCore(tarefaEnvio, "ble_tx", 4096, this, 4, &_tarefa, 1);

  BLEDevice::init(deviceName);

  // "Just Works" pairing with bonding and Secure Connections, so hosts
  // reconnect automatically after a reboot.
  BLESecurity *security = new BLESecurity();
  security->setCapability(ESP_IO_CAP_NONE);
  security->setAuthenticationMode(true, false, true);

  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(this);

  _hid = new BLEHIDDevice(server);
  _inputKeyboard = _hid->inputReport(KEYBOARD_REPORT_ID);
  _outputKeyboard = _hid->outputReport(KEYBOARD_REPORT_ID);
  _inputMouse = _hid->inputReport(MOUSE_REPORT_ID);
  _inputConsumer = _hid->inputReport(CONSUMER_REPORT_ID);
  registerCharacteristic(_hid->hidService(), _outputKeyboard);
  registerCharacteristic(_hid->hidService(), _inputMouse);
  registerCharacteristic(_hid->hidService(), _inputConsumer);
  _outputKeyboard->setCallbacks(new LedsCallback(this));

  _hid->manufacturer()->setValue("Teclado Notebook");
  _hid->pnp(0x02, 0x05ac, 0x820a, 0x0210);
  _hid->hidInfo(0x00, 0x01);
  _hid->reportMap((uint8_t *)kReportMap, sizeof(kReportMap));
  _hid->setBatteryLevel(100);   // sem medicao de bateria: valor fixo
  _hid->startServices();

  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->setAppearance(HID_KEYBOARD);
  advertising->addServiceUUID(_hid->hidService()->getUUID());
  advertising->setScanResponse(true);
  _ativo = true;
  BLEDevice::startAdvertising();

  DBG(DBG_SYS, "BLE: anunciando como '%s', endereco %s", deviceName, BLEDevice::getAddress().toString().c_str());
}

bool BLEManager::isConnected() { return _connected; }

// ---------------------------------------------------------------------------
// Produtores (chamados da task do USB): só enfileiram e acordam a task de envio
// ---------------------------------------------------------------------------
void BLEManager::sendKeyboardReport(const uint8_t *keys, uint8_t modifiers) {
  if (!_connected || !_filaTeclado) return;
  KeyboardReport r;
  r.modifiers = modifiers;
  r.reserved = 0;
  memcpy(r.keys, keys, sizeof(r.keys));
  if (xQueueSend(_filaTeclado, &r, 0) != pdTRUE) _perdidos++;
  xTaskNotifyGive(_tarefa);
}

void BLEManager::sendMouseReport(uint8_t buttons, int16_t x, int16_t y, int8_t wheel, int8_t pan) {
  if (!_connected || !_filaCliques) return;
  portENTER_CRITICAL(&_mux);
  _accX += x;
  _accY += y;
  _accRoda += wheel;
  _accPan += pan;
  bool mudouBotao = buttons != _botoes;
  MouseReport clique = {};
  if (mudouBotao) {
    // O movimento até aqui vai junto com a mudança de botão, em ordem
    _botoes = buttons;
    clique.buttons = buttons;
    clique.x = (int16_t)constrain(_accX, -32767, 32767);
    clique.y = (int16_t)constrain(_accY, -32767, 32767);
    clique.wheel = (int8_t)constrain(_accRoda, -127, 127);
    clique.pan = (int8_t)constrain(_accPan, -127, 127);
    _accX -= clique.x;
    _accY -= clique.y;
    _accRoda -= clique.wheel;
    _accPan -= clique.pan;
  }
  portEXIT_CRITICAL(&_mux);
  if (mudouBotao && xQueueSend(_filaCliques, &clique, 0) != pdTRUE) _perdidos++;
  xTaskNotifyGive(_tarefa);
}

void BLEManager::sendConsumerReport(const uint16_t *usages, size_t count) {
  if (!_connected || !_filaMidia) return;
  ConsumerReport r = {};
  for (size_t i = 0; i < count && i < 2; i++) r.usages[i] = usages[i];
  if (xQueueSend(_filaMidia, &r, 0) != pdTRUE) _perdidos++;
  xTaskNotifyGive(_tarefa);
}

// ---------------------------------------------------------------------------
// Task de envio
// ---------------------------------------------------------------------------
int BLEManager::enviar(BLECharacteristic *c, const void *dados, size_t n) {
  const uint16_t conn = _connHandle;
  if (conn == 0xFFFF || !c) return BLE_HS_ENOTCONN;
  os_mbuf *om = ble_hs_mbuf_from_flat(dados, n);
  if (!om) return BLE_HS_ENOMEM;
  const int rc = ble_gatts_notify_custom(conn, c->getHandle(), om);   // consome o om
  if (rc == 0) _enviados++;
  return rc;
}

void BLEManager::limparFilas() {
  if (_filaTeclado) xQueueReset(_filaTeclado);
  if (_filaMidia) xQueueReset(_filaMidia);
  if (_filaCliques) xQueueReset(_filaCliques);
  portENTER_CRITICAL(&_mux);
  _accX = _accY = _accRoda = _accPan = 0;
  _botoes = 0;
  portEXIT_CRITICAL(&_mux);
}

void BLEManager::tarefaEnvio(void *arg) { static_cast<BLEManager *>(arg)->lacoEnvio(); }

void BLEManager::lacoEnvio() {
  // Envia um item de uma fila; false = parar por agora (sem buffer: tenta no próximo ciclo)
  auto enviarDaFila = [&](QueueHandle_t fila, BLECharacteristic *c, size_t tam) -> bool {
    uint8_t item[sizeof(MouseReport) > sizeof(KeyboardReport) ? sizeof(MouseReport) : sizeof(KeyboardReport)];
    while (xQueuePeek(fila, item, 0) == pdTRUE) {
      const int rc = enviar(c, item, tam);
      if (rc == BLE_HS_ENOMEM || rc == BLE_HS_EBUSY) {
        _reenvios++;
        return false;                 // fica na fila, tenta de novo
      }
      if (rc != 0) _perdidos++;       // erro definitivo (ex.: desconectou)
      xQueueReceive(fila, item, 0);
    }
    return true;
  };

  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(ESPERA_SEM_BUFFER_MS * 2));
    if (!_connected) {
      limparFilas();
      continue;
    }
    // Ordem: teclado, multimídia, cliques e por fim o movimento somado
    if (!enviarDaFila(_filaTeclado, _inputKeyboard, sizeof(KeyboardReport))) {
      vTaskDelay(pdMS_TO_TICKS(ESPERA_SEM_BUFFER_MS));
      continue;
    }
    if (!enviarDaFila(_filaMidia, _inputConsumer, sizeof(ConsumerReport))) {
      vTaskDelay(pdMS_TO_TICKS(ESPERA_SEM_BUFFER_MS));
      continue;
    }
    if (!enviarDaFila(_filaCliques, _inputMouse, sizeof(MouseReport))) {
      vTaskDelay(pdMS_TO_TICKS(ESPERA_SEM_BUFFER_MS));
      continue;
    }

    MouseReport m = {};
    portENTER_CRITICAL(&_mux);
    const bool temMovimento = _accX || _accY || _accRoda || _accPan;
    if (temMovimento) {
      m.buttons = _botoes;
      m.x = (int16_t)constrain(_accX, -32767, 32767);
      m.y = (int16_t)constrain(_accY, -32767, 32767);
      m.wheel = (int8_t)constrain(_accRoda, -127, 127);
      m.pan = (int8_t)constrain(_accPan, -127, 127);
    }
    portEXIT_CRITICAL(&_mux);
    if (temMovimento) {
      const int rc = enviar(_inputMouse, &m, sizeof(m));
      if (rc == 0) {
        // Desconta só o que foi; o que chegou nesse meio tempo fica para o próximo
        portENTER_CRITICAL(&_mux);
        _accX -= m.x;
        _accY -= m.y;
        _accRoda -= m.wheel;
        _accPan -= m.pan;
        portEXIT_CRITICAL(&_mux);
      } else if (rc == BLE_HS_ENOMEM || rc == BLE_HS_EBUSY) {
        _reenvios++;
        vTaskDelay(pdMS_TO_TICKS(ESPERA_SEM_BUFFER_MS));
      }
    }
  }
}

BLEManager::Estatisticas BLEManager::estatisticas() const {
  return {_enviados, _reenvios, _perdidos, _intervaloUs};
}

void BLEManager::onConnect(BLEServer *pServer) {
  _connected = true;
  DBG(DBG_SYS, "BLE: PC conectado");
}

void BLEManager::onConnect(BLEServer *pServer, ble_gap_conn_desc *desc) {
  _connHandle = desc->conn_handle;
  _intervaloUs = desc->conn_itvl * 1250;
  DBG(DBG_SYS, "BLE: conexao %u, intervalo %u.%02u ms, latencia %u - pedindo %u-%u ms", desc->conn_handle,
      _intervaloUs / 1000, (_intervaloUs % 1000) / 10, desc->conn_latency, INTERVALO_MIN * 125 / 100,
      INTERVALO_MAX * 125 / 100);
  if (!pServer->requestConnParams(desc->conn_handle, INTERVALO_MIN, INTERVALO_MAX, 0, TIMEOUT_SUPERVISAO))
    DBG(DBG_SYS, "BLE: pedido de intervalo curto recusado");
}

void BLEManager::onConnParamsUpdate(uint16_t conn_handle, uint16_t interval, uint16_t latency, uint16_t timeout,
                                    uint8_t status) {
  _intervaloUs = interval * 1250;
  DBG(DBG_SYS, "BLE: novo intervalo de conexao %u.%02u ms (latencia %u, status %u)", _intervaloUs / 1000,
      (_intervaloUs % 1000) / 10, latency, status);
}

void BLEManager::onDisconnect(BLEServer *pServer) {
  _connected = false;
  _connHandle = 0xFFFF;
  if (_ativo) {
    DBG(DBG_SYS, "BLE: PC desconectou, anunciando de novo");
    BLEDevice::startAdvertising();
  } else {
    DBG(DBG_SYS, "BLE: PC desconectado (app fechado)");
  }
}
