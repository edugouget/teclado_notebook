# Teclado de notebook em USB e Bluetooth

![Teclado de notebook ABNT2 usado no projeto](docs/teclado.jpg)

- **Placa:** YD-ESP32-23 (ESP32-S3), https://github.com/rtek1000/YD-ESP32-23
- **Teclado:** ABNT2, 85 teclas, cabo flat de passo 1,0 mm (24 vias, estimado pela foto)
- **Adaptador:** FPC-30P 1.0MM, usando os furos 1 a 24

## Ligação

| Furo | GPIO | Furo | GPIO | Furo | GPIO |
|---|---|---|---|---|---|
| 1 | 4 | 9 | 8 | 17 | 2 |
| 2 | 5 | 10 | 9 | 18 | 42 |
| 3 | 6 | 11 | 10 | 19 | 41 |
| 4 | 7 | 12 | 11 | 20 | 40 |
| 5 | 15 | 13 | 12 | 21 | 39 |
| 6 | 16 | 14 | 13 | 22 | 38 |
| 7 | 17 | 15 | 14 | 23 | 47 |
| 8 | 18 | 16 | 1 | 24 | 21 |

Não usar: 19 e 20 (USB nativa), 35 a 37 (PSRAM no módulo N16R8),
0, 45 e 46 (boot), 43 e 44 (serial), 48 (LED RGB).
Livre: 3, com ADC (possível medição de bateria).

## Etapas

Os comandos usam a USB-C do conversor serial (CH343P).

### 1. Mapear (`src/mapeador`)

`pio run -e mapeador -t upload -t monitor`

Pede as 85 teclas, imprime a tabela Linha x Coluna, salva o mapa na placa e
entra em teste livre. O que aparece no monitor também fica em um arquivo `.log`.

Se nenhuma tecla responder, digite `f`: o teste de fios confere cada furo do
adaptador encostando nele um fio ligado ao GND. Com `c`, ele mostra ao vivo os
pares de vias em contato, para achar curto ou tecla presa.
Se o contato preso não soltar, `i` faz os dois programas ignorá-lo.

O mapa medido em 26/12/2026 está em `mapa.csv`: 8 linhas x 16 colunas. A tecla
Menos está com defeito, presa no ponto 9-16, e é ignorada. Se for consertada, digite `i` e aperte a tecla pedida: ela entra no mapa sem
refazer as outras.

#### Mapa Linha x Coluna

Cada tecla liga uma linha (L) a uma coluna (C). Os números são via do cabo / GPIO
do ESP32-S3; `·` é uma posição sem tecla.

| Coluna (via / GPIO) | L0 | L1 | L2 | L3 | L4 | L5 | L6 | L7 |
|---|---|---|---|---|---|---|---|---|
| **Via / GPIO** | **1 / 4** | **2 / 5** | **3 / 6** | **5 / 15** | **6 / 16** | **8 / 18** | **9 / 8** | **12 / 11** |
| **C0** (4 / 7) | Shift esq. | · | Shift dir. | · | · | · | · | · |
| **C1** (7 / 17) | Tab | · | Z | A | 1 | Q | ' " | Esc |
| **C2** (10 / 9) | Y | N | M | J | 7 | U | 6 | H |
| **C3** (11 / 10) | F3 | · | C | D | 3 | E | F2 | F4 |
| **C4** (13 / 12) | CapsLock | · | X | S | 2 | W | F1 | Barra invertida |
| **C5** (14 / 13) | T | B | V | F | 4 | R | 5 | G |
| **C6** (15 / 14) | F7 | · | . > | L | 9 | O | F8 | · |
| **C7** (16 / 1) | Acento agudo | ; : | ] } | Ç | 0 | P | *Menos* | Til |
| **C8** (17 / 2) | [ { | · | , < | K | 8 | I | = + | F6 |
| **C9** (18 / 42) | · | · | / ? | · | · | · | Ctrl | · |
| **C10** (19 / 41) | · | AltGr | · | · | PrtSc | · | · | Alt |
| **C11** (20 / 40) | · | → | · | · | F12 | · | · | · |
| **C12** (21 / 39) | · | ← | Delete | Fn | PgDn | · | Home | ↑ |
| **C13** (22 / 38) | · | ↓ | · | · | F11 | · | · | · |
| **C14** (23 / 47) | Backspace | Espaço | Enter | · | F10 | · | F9 | F5 |
| **C15** (24 / 21) | · | · | · | Menu | PgUp | Windows | End | · |

A tecla *Menos* não está no `mapa.csv`: a posição dela (L6 x C7) foi deduzida pelo
contato preso.

### 2 e 3. Teclado com dois modos (`src/teclado`)

`pio run -e teclado -t upload -t monitor`

**Fn + F5** (ou `m` no monitor) troca de modo; a placa reinicia e lembra a escolha.

| Modo | USB nativa | Saída | LED RGB |
|---|---|---|---|
| Cabo | ligada ao PC | USB | verde |
| Bluetooth | mouse, teclado ou hub | BLE, "Teclado Notebook 1", 2 ou 3 | azul, roxo ou ciano (pisca sem conexão) |

**Memórias Bluetooth:** **Fn + 1, 2 ou 3** escolhe o aparelho (ou `1`, `2`, `3` no
monitor) e funciona também a partir do modo cabo. Cada memória tem nome, endereço
e pareamento próprios. Para usar uma memória com outro aparelho, segure por 3 s o
Fn + número dela, já em uso: ela esquece os pareamentos.

Usa o mapa salvo na etapa 1. O PC deve estar no layout "Português (Brasil ABNT2)".
O ESP32-S3 tem um só controlador USB OTG, por isso não faz os dois ao mesmo tempo.

No modo Bluetooth, a placa é alimentada pela USB do CH343P, e o aparelho na USB
nativa precisa de 5 V: hub com fonte própria ou jumper USB-OTG fechado (nesse caso,
nunca ligar as duas USB-C a computadores ao mesmo tempo).

Testado em 26/12/2026: digitação por USB e por Bluetooth, e receptor sem fio 2.4G
(teclado e mouse) em um hub na USB da placa.

No modo cabo, o teclado aceita o protocolo de boot, usado por BIOS e menus de
inicialização; as teclas de mídia não funcionam nele. Enquanto não for reconhecido
pela USB, ele tenta de novo a cada 5 s e avisa no monitor. Testado em um Raspberry
Pi 3B+ em 27/12/2026.

Se o PC não enxergar o teclado no Bluetooth:

- a placa atende um aparelho por vez: veja se o celular não reconectou sozinho;
- religue o Bluetooth do PC: `bluetoothctl power off && sleep 3 && bluetoothctl power on`;
- o nome BLE deve ter no máximo 18 letras; maior que isso, aparece sem nome na busca.

Se a conexão com o PC cair e voltar a cada 6 a 30 s (erro 0x3D no monitor), feche a
janela Configurações > Bluetooth do GNOME. Ela mantém o PC em busca contínua, e o
adaptador Intel derruba a conexão. Medido em 26/12/2026: com a janela aberta, caía
sempre; fechada, não caiu. `bluetoothctl show | grep Discovering` deve dar "no".

O USB host e o BLE foram adaptados do projeto ESP32-S3 Writerdeck, do mesmo autor.

| Fn + | Ação |
|---|---|
| F9 / F10 | Play (tocar/pausar) / Stop |
| F11 / F12 | Rewind / Forward (retroceder / avançar) |
| Seta cima / baixo | Brilho da tela + / - |
| Seta esquerda / direita | Volume - / + |
| PgDn | Insert |
| F5 | Troca cabo / Bluetooth |
| 1, 2, 3 | Memória Bluetooth; segurar 3 s a que está em uso esquece os aparelhos |
| Igual | Menos `-`; com Shift, `_` (a tecla Menos está com defeito) |

Sem ação: Fn + Esc e as outras teclas F. Fn + qualquer outra tecla digita a própria tecla.

## Testes da lógica (no PC)

`g++ -std=c++17 -Wall -Iinclude testes/teste.cpp -o /tmp/t && /tmp/t`

## Créditos

- `lib/ESP32_USB_Host_HID`: cópia alterada de
  [esp32beans/ESP32_USB_Host_HID](https://github.com/esp32beans/ESP32_USB_Host_HID),
  Apache-2.0 (ver `LICENSE` e `PATCHES.md` na pasta).
- `BLEManager`: descende de
  [KoStard/ESP32S3-USB-Keyboard-To-BLE](https://github.com/KoStard/ESP32S3-USB-Keyboard-To-BLE),
  quase todo reescrito.

## Licença

[MIT](LICENSE), exceto `lib/ESP32_USB_Host_HID`, que é Apache-2.0. O projeto do
KoStard, de onde o `BLEManager` descende, não declara licença.
