/**
 * @file BLEManager.h
 * @brief Manages Bluetooth Low Energy (BLE) HID keyboard, mouse and
 * multimedia key functionality.
 *
 * Uses the BLE library bundled with the Arduino-ESP32 core (NimBLE backend).
 *
 * Copiado do ESP32-S3 Writerdeck. Mudancas daqui: um so dispositivo BLE, sem bateria,
 * e o teclado aceita codigos ate 255 (no original, 101: a tecla / ? do ABNT2 e a 135).
 *
 * Portado de ESP32S3-USB-HID-To-BLE. Mudanças (ESP32-S3 Writerdeck):
 *  - recebe o relatório de LEDs do PC (Num/Caps/Scroll) e repassa ao teclado USB;
 *  - logs pelo debug.h;
 *  - ENVIO SEM PERDAS: a biblioteca descarta o relatório quando o Bluetooth está sem
 *    buffer (notify() só loga o erro). Agora os send*() só enfileiram e uma task
 *    ("ble_tx") envia com ble_gatts_notify_custom(), tentando de novo quando falta
 *    buffer. Teclado e multimídia: fila em ordem. Mouse: o movimento é SOMADO entre
 *    envios (o PC recebe o deslocamento total, sem saltos) e cada mudança de botão vai
 *    numa fila própria (clique rápido não se perde);
 *  - pede ao PC um intervalo de conexão de 7,5 a 15 ms (o padrão costuma ser 30-50 ms).
 */

#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include <Arduino.h>
#include <BLECharacteristic.h>
#include <BLEHIDDevice.h>
#include <BLEServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

class BLEManager : public BLEServerCallbacks {
public:
  BLEManager();

  /** @brief Inicia o BLE e comeca a anunciar com este nome. */
  void begin(const char *deviceName);

  /**
   * @brief Checks if a BLE host is currently connected.
   * @return true if connected.
   */
  bool isConnected();

  /** @brief LEDs que o PC mandou (bit0 Num, bit1 Caps, bit2 Scroll). */
  uint8_t leds() const { return _leds; }

  /** @brief true depois de begin(). */
  bool iniciado() const { return _hid != nullptr; }

  /** @brief Chamado pelo callback da característica de saída (LEDs). */
  void aoReceberLeds(uint8_t leds);

  /**
   * @brief Sends a raw HID keyboard report.
   * @param keys Array of 6 key codes.
   * @param modifiers Modifier byte.
   */
  void sendKeyboardReport(const uint8_t *keys, uint8_t modifiers);

  /**
   * @brief Sends a relative mouse report.
   * @param buttons Button bits (bit0 = left, bit1 = right, bit2 = middle,
   *                bit3/bit4 = back/forward, up to 8 buttons).
   * @param x Horizontal movement.
   * @param y Vertical movement.
   * @param wheel Vertical wheel (-127..127).
   * @param pan Horizontal wheel (-127..127).
   */
  void sendMouseReport(uint8_t buttons, int16_t x, int16_t y, int8_t wheel,
                       int8_t pan);

  /**
   * @brief Sends a consumer control (multimedia key) report.
   * @param usages Pressed consumer usages (0 = none); up to 2 are sent.
   * @param count Number of entries in @p usages.
   */
  void sendConsumerReport(const uint16_t *usages, size_t count);

  // BLEServerCallbacks
  void onConnect(BLEServer *pServer) override;
  void onDisconnect(BLEServer *pServer) override;
  void onConnect(BLEServer *pServer, ble_gap_conn_desc *desc) override;
  void onConnParamsUpdate(uint16_t conn_handle, uint16_t interval, uint16_t latency, uint16_t timeout,
                          uint8_t status) override;

  // Estatísticas do envio (para o log)
  struct Estatisticas {
    uint32_t enviados;     // notificações aceitas pelo Bluetooth
    uint32_t reenvios;     // tentativas extras por falta de buffer
    uint32_t perdidos;     // fila cheia ou erro definitivo
    uint16_t intervaloUs;  // intervalo de conexão atual (us)
  };
  Estatisticas estatisticas() const;

private:
  BLEHIDDevice *_hid;
  BLECharacteristic *_inputKeyboard;
  BLECharacteristic *_outputKeyboard;
  BLECharacteristic *_inputMouse;
  BLECharacteristic *_inputConsumer;
  volatile bool _connected;
  volatile bool _ativo = false;   // false: não reanuncia ao desconectar
  volatile uint8_t _leds = 0;
  volatile uint16_t _connHandle = 0xFFFF;

  // --- envio ---
  QueueHandle_t _filaTeclado = nullptr;   // KeyboardReport (8 bytes), em ordem
  QueueHandle_t _filaMidia = nullptr;     // ConsumerReport
  QueueHandle_t _filaCliques = nullptr;   // MouseReport com mudança de botão
  TaskHandle_t _tarefa = nullptr;
  portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
  int32_t _accX = 0, _accY = 0, _accRoda = 0, _accPan = 0;   // movimento ainda não enviado
  uint8_t _botoes = 0;
  uint32_t _enviados = 0, _reenvios = 0, _perdidos = 0;
  uint16_t _intervaloUs = 0;

  static void tarefaEnvio(void *arg);
  void lacoEnvio();
  int enviar(BLECharacteristic *c, const void *dados, size_t n);  // 0 = ok
  void limparFilas();
};

#endif // BLE_MANAGER_H
