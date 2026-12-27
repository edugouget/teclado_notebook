// Teclado do notebook com duas saidas. Fn+F5 troca de modo, Fn+1..3 escolhe o
// aparelho Bluetooth; as duas reiniciam a placa.
//   Cabo:      USB nativa (GPIO 19/20) ligada ao PC.
//   Bluetooth: USB nativa recebe mouse, teclado ou hub; tudo vai ao PC por BLE.
// A USB do CH343P serve para gravacao, mensagens e alimentacao nos dois modos.
// Usa o mapa que o mapeador salvou na placa.
#include "memorias.h"
#include "modos.h"
#include "placa.h"

constexpr uint8_t PINO_LED = 48;   // RGB da YD-ESP32-23

MapaSalvo mapa;
Matriz matriz;
Logica logica;
bool pronto = false, modoBle = false;
uint8_t memoria = 1;               // aparelho Bluetooth em uso (1..3)

// Com contato preso, as duas vias dele sao sempre acionadas e lidas juntas:
// assim tanto faz se ele esta em contato ou solto naquele momento.
void lerMatriz(uint32_t *bruta) {
  const uint8_t fa = mapa.fixo.a, fb = mapa.fixo.b;
  const uint8_t gfa = fa ? GPIO_DA_VIA[fa - 1] : 0, gfb = fa ? GPIO_DA_VIA[fb - 1] : 0;
  for (int l = 0; l < matriz.nLinhas; l++) {
    const uint8_t via = matriz.viaLinha[l], g = GPIO_DA_VIA[via - 1];
    const bool presa = fa && (via == fa || via == fb);
    const uint8_t par = via == fa ? gfb : gfa;
    pinMode(g, OUTPUT);
    digitalWrite(g, LOW);
    if (presa) { pinMode(par, OUTPUT); digitalWrite(par, LOW); }
    delayMicroseconds(10);
    uint32_t v = 0;
    for (int c = 0; c < matriz.nColunas; c++) {
      const uint8_t vc = matriz.viaColuna[c];
      bool baixo = digitalRead(GPIO_DA_VIA[vc - 1]) == LOW;
      if (fa && (vc == fa || vc == fb)) baixo = digitalRead(gfa) == LOW || digitalRead(gfb) == LOW;
      if (baixo) v |= 1UL << c;
    }
    bruta[l] = v;
    pinMode(g, INPUT_PULLUP);
    if (presa) pinMode(par, INPUT_PULLUP);
    delayMicroseconds(20);         // tempo para as colunas voltarem a 3,3 V
  }
}

struct Config {
  bool ble = false, limpar = false;
  uint8_t memoria = 1;
};

Config lerConfig() {
  Config c;
  Preferences p;
  if (!p.begin("teclado", false)) return c;
  c.ble = p.getBool("ble", false);
  c.memoria = p.getUChar("memoria", 1);
  if (c.memoria < 1 || c.memoria > NMEMORIAS) c.memoria = 1;
  c.limpar = p.getBool("limpar", false);
  if (c.limpar) p.putBool("limpar", false);      // vale uma vez so
  p.end();
  return c;
}

// Salva o novo modo e reinicia. So volta se nao conseguiu salvar.
void reiniciarCom(const Config &c) {
  Preferences p;
  const bool ok = p.begin("teclado", false) && p.putUChar("memoria", c.memoria) && p.putBool("ble", c.ble) &&
                  p.putBool("limpar", c.limpar);
  p.end();
  if (!ok) { Serial.println("Nao consegui salvar o modo."); return; }
  if (c.ble) Serial.printf("Bluetooth, memoria %u%s.\n", c.memoria, c.limpar ? ": esquecendo os aparelhos" : "");
  else Serial.println("Modo cabo.");
  const Saida nada;                // nenhuma tecla fica apertada no PC
  for (int i = 0; i < 20; i++) {
    modoBle ? Bluetooth::enviar(nada) : Cabo::enviar(nada);
    delay(10);
  }
  ESP.restart();
}

// Fn+1..3: vai para a memoria. Segurar 3 s a que ja esta em uso: esquece os aparelhos dela.
void tratarMemoria(uint8_t apertada) {
  static uint8_t antes = 0;
  static uint32_t desde = 0;
  if (apertada != antes) {
    antes = apertada;
    desde = millis();
    if (apertada && (!modoBle || apertada != memoria)) reiniciarCom({true, false, apertada});
  } else if (apertada && modoBle && apertada == memoria && millis() - desde >= 3000) {
    desde = millis();
    reiniciarCom({true, true, apertada});
  }
}

void lerSerial() {
  const int c = Serial.read();
  if (c == 'm') reiniciarCom({!modoBle, false, memoria});
  if (c >= '1' && c <= '0' + NMEMORIAS && (!modoBle || c - '0' != memoria))
    reiniciarCom({true, false, (uint8_t)(c - '0')});
}

// Verde: cabo. Azul, roxo, ciano: memorias 1, 2 e 3; pisca sem conexao.
void atualizarLed() {
  static constexpr uint8_t CORES[][3] = {{0, 6, 0}, {0, 0, 10}, {8, 0, 8}, {0, 7, 7}, {0, 0, 0}};
  static int antes = -1;
  const bool apagado = modoBle && !Bluetooth::conectado() && (millis() / 500) % 2 == 0;
  const int cor = apagado ? 4 : modoBle ? memoria : 0;
  if (cor == antes) return;
  antes = cor;
  rgbLedWrite(PINO_LED, CORES[cor][0], CORES[cor][1], CORES[cor][2]);
}

void setup() {
  Serial.begin(115200);
  for (uint8_t g : GPIO_DA_VIA) pinMode(g, INPUT_PULLUP);
  Serial.println("\n=== Teclado do notebook ===");
  pronto = lerMapa(mapa) && mapa.atual == NTECLAS;
  resolverFixo(mapa.par, NTECLAS, mapa.fixo);
  pronto = pronto && montar(mapa.par, NTECLAS, matriz);
  if (!pronto) return;
  logica.iniciar(mapa.par, matriz, mapa.fixo);
  const Config c = lerConfig();
  modoBle = c.ble;
  memoria = c.memoria;
  Serial.printf("Matriz %d x %d. Modo %s, memoria %u. Aqui: m troca o modo; 1, 2, 3 a memoria.\n", matriz.nLinhas, matriz.nColunas,
                modoBle ? "BLUETOOTH" : "CABO", memoria);
  if (modoBle) memoria = Bluetooth::iniciar(memoria, c.limpar);
  else Cabo::iniciar();
}

void loop() {
  if (!pronto) {
    Serial.println("Sem mapa completo na placa. Rode antes a etapa 1 (mapeador).");
    delay(3000);
    return;
  }
  uint32_t bruta[NVIAS];
  lerMatriz(bruta);
  const Saida s = logica.passo(bruta);
  modoBle ? Bluetooth::enviar(s) : Cabo::enviar(s);
  if (logica.pediuTrocaModo) {
    logica.pediuTrocaModo = false;
    reiniciarCom({!modoBle, false, memoria});
  }
  tratarMemoria(logica.memoria);
  lerSerial();
  atualizarLed();
  delay(1);
}
