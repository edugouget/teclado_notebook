// ETAPA 1: descobre quais vias do cabo cada tecla conecta, monta a tabela
// Linha x Coluna e depois deixa testar as teclas livremente.
// Todas as vias ficam em entrada com pull-up; uma por vez vai a 0 V.
// Nunca ha duas saidas ativas, entao nao precisa de diodo nem resistor.
#include "placa.h"

MapaSalvo mapa;
Matriz matriz;

constexpr int MAX_LISTA = 12;

// Retorna quantos pares estao em contato; guarda o primeiro em p e,
// se houver lista, os MAX_LISTA primeiros nela.
int varrer(Par &p, Par *lista = nullptr) {
  int achados = 0;
  const int fa = mapa.fixo.a - 1, fb = mapa.fixo.b - 1;   // vias presas: lidas como uma so
  for (int i = 0; i < NVIAS; i++) {
    if (i == fb) continue;
    pinMode(GPIO_DA_VIA[i], OUTPUT);
    digitalWrite(GPIO_DA_VIA[i], LOW);
    if (i == fa) {
      pinMode(GPIO_DA_VIA[fb], OUTPUT);
      digitalWrite(GPIO_DA_VIA[fb], LOW);
    }
    delayMicroseconds(50);
    for (int j = i + 1; j < NVIAS; j++) {
      if (j == fb) continue;
      if (digitalRead(GPIO_DA_VIA[j]) == LOW || (j == fa && digitalRead(GPIO_DA_VIA[fb]) == LOW)) {
        const Par x = {uint8_t(i + 1), uint8_t(j + 1)};
        if (achados == 0) p = x;
        if (lista && achados < MAX_LISTA) lista[achados] = x;
        achados++;
      }
    }
    pinMode(GPIO_DA_VIA[i], INPUT_PULLUP);
    if (i == fa) pinMode(GPIO_DA_VIA[fb], INPUT_PULLUP);
    delayMicroseconds(50);
  }
  return achados;
}

// O contato ignorado esta fechado agora?
bool fixoPreso() {
  if (!mapa.fixo.a) return false;
  const uint8_t ga = GPIO_DA_VIA[mapa.fixo.a - 1], gb = GPIO_DA_VIA[mapa.fixo.b - 1];
  pinMode(ga, OUTPUT);
  digitalWrite(ga, LOW);
  delayMicroseconds(50);
  const bool preso = digitalRead(gb) == LOW;
  pinMode(ga, INPUT_PULLUP);
  delayMicroseconds(50);
  return preso;
}

// Contatos ao vivo. Entra sozinho quando ha contato sem tecla (e sai quando
// tudo se solta) ou pelo comando c (e sai com c).
enum { FORA, AUTOMATICO, MANUAL } contatos = FORA;
bool redesenhar = false;
uint32_t livreDesde = 0;

void iniciarContatos(bool manual) {
  contatos = manual ? MANUAL : AUTOMATICO;
  redesenhar = true;
  livreDesde = millis();
  Serial.println(manual ? "\n=== CONTATOS AO VIVO === (c = sair)"
                        : "\n=== HA CONTATO SEM TECLA APERTADA === (continua sozinho quando soltar; i = ignorar)");
}

// Espera tudo solto por ~50 ms. Se em 3 s nao soltar, mostra o que esta preso.
void soltar() {
  Par p;
  const uint32_t inicio = millis();
  for (int livres = 0; livres < 10; delay(5)) {
    livres = varrer(p) ? 0 : livres + 1;
    if (millis() - inicio > 3000) { iniciarContatos(false); return; }
  }
}

void pedir() {
  Serial.printf("[%d/%d] Aperte: %s\n", mapa.atual + 1, NTECLAS, TECLAS[mapa.atual].nome);
}

void ajuda() {
  Serial.println("Comandos: p = pular, v = voltar uma, r = recomecar do zero, t = mostrar tabela, f = testar fios, c = contatos ao vivo,\n          i = ignorar contato preso");
}

void tabela() {
  static Par par[NTECLAS];
  memcpy(par, mapa.par, sizeof(par));
  resolverFixo(par, NTECLAS, mapa.fixo);
  int blocos;
  if (!montar(par, NTECLAS, matriz, &blocos)) {
    Serial.println(blocos < 0 ? "ERRO: as leituras nao formam uma matriz; alguma tecla foi lida errado."
                              : "Nada mapeado ainda.");
    return;
  }
  static int8_t celula[NVIAS][NVIAS];
  memset(celula, -1, sizeof(celula));
  int repetidas = 0, puladas = 0;
  for (int i = 0; i < NTECLAS; i++) {
    if (!par[i].a) { puladas += i < mapa.atual; continue; }
    int8_t &c = celula[matriz.linha(par[i])][matriz.coluna(par[i])];
    if (c >= 0) {
      repetidas++;
      Serial.printf("AVISO: %s e %s no mesmo ponto\n", TECLAS[c].nome, TECLAS[i].nome);
    }
    c = i;
  }

  Serial.printf("\n===== TABELA LINHA x COLUNA (%d linhas x %d colunas, %d bloco(s)) =====\n",
                matriz.nLinhas, matriz.nColunas, blocos);
  Serial.print("        ");
  for (int c = 0; c < matriz.nColunas; c++) Serial.printf("|C%-6d", c);
  Serial.print("\n     via");
  for (int c = 0; c < matriz.nColunas; c++) Serial.printf("|%-7d", matriz.viaColuna[c]);
  Serial.println();
  for (int l = 0; l < matriz.nLinhas; l++) {
    Serial.printf("L%-3d %-3d", l, matriz.viaLinha[l]);
    for (int c = 0; c < matriz.nColunas; c++)
      Serial.printf("|%-7s", celula[l][c] < 0 ? "" : TECLAS[celula[l][c]].curto);
    Serial.println();
  }

  Serial.println("\ntecla;linha;coluna;via_linha;via_coluna;gpio_linha;gpio_coluna");
  for (int i = 0; i < NTECLAS; i++) {
    if (!par[i].a) continue;
    const int l = matriz.linha(par[i]), c = matriz.coluna(par[i]);
    const int vl = matriz.viaLinha[l], vc = matriz.viaColuna[c];
    Serial.printf("%s;%d;%d;%d;%d;%d;%d\n", TECLAS[i].nome, l, c, vl, vc, GPIO_DA_VIA[vl - 1], GPIO_DA_VIA[vc - 1]);
  }
  Serial.print("Vias sem uso:");
  for (int v = 1; v <= NVIAS; v++)
    if (matriz.linhaDaVia[v] == 255 && matriz.colunaDaVia[v] == 255) Serial.printf(" %d", v);
  Serial.printf("\nPuladas: %d  Repetidas: %d\n", puladas, repetidas);
  for (int i = 0; i < mapa.atual; i++)
    if (!par[i].a) Serial.printf("  pulada: %s\n", TECLAS[i].nome);
  if (mapa.fixo.a) Serial.printf("Contato preso ignorado: %d-%d (deve ser uma das puladas)\n", mapa.fixo.a, mapa.fixo.b);
  Serial.println("===== FIM DA TABELA =====");
}

// Teste de fios: nada e acionado; encostar GND em um furo do adaptador puxa a
// via dele a 0 V. Mostra se cada furo chega ao GPIO certo, sem depender do teclado.
bool testandoFios = false;
uint32_t fiosVistos = 0;

void iniciarFios() {
  testandoFios = true;
  fiosVistos = 0;
  Serial.println("\n=== TESTE DE FIOS ===\nEncoste um fio ligado ao GND da placa em cada furo do adaptador, do 1 ao 24.");
  Serial.println("O numero mostrado deve ser o do furo. f = terminar e ver os que faltaram.");
}

void terminarFios() {
  testandoFios = false;
  Serial.print("Furos que NAO responderam:");
  for (int v = 1; v <= NVIAS; v++)
    if (!(fiosVistos >> v & 1)) Serial.printf(" %d (GPIO %d)", v, GPIO_DA_VIA[v - 1]);
  Serial.println(fiosVistos == 0x1FFFFFE ? " nenhum, todos os fios estao bons" : "");
}

void lerFios() {
  static uint32_t antes = 0;
  uint32_t agora = 0;
  for (int v = 1; v <= NVIAS; v++)
    if (digitalRead(GPIO_DA_VIA[v - 1]) == LOW) agora |= 1UL << v;
  delay(10);
  for (int v = 1; v <= NVIAS; v++)                       // confirma apos 10 ms
    if (digitalRead(GPIO_DA_VIA[v - 1]) != LOW) agora &= ~(1UL << v);
  const uint32_t novos = agora & ~antes;
  antes = agora;
  if (!novos) return;
  fiosVistos |= novos;
  Serial.print("  furo");
  for (int v = 1; v <= NVIAS; v++)
    if (novos >> v & 1) Serial.printf(" %d (GPIO %d)", v, GPIO_DA_VIA[v - 1]);
  if (novos & (novos - 1)) Serial.print("  <- mais de um junto: possivel curto entre eles");
  Serial.printf("   [%d/%d]\n", __builtin_popcount(fiosVistos), NVIAS);
}

void testeLivre() {
  Serial.println("\nTESTE LIVRE: aperte qualquer tecla e confira o nome.");
  ajuda();
}

void continuar() {
  if (mapa.atual < NTECLAS) pedir();
  else testeLivre();
}

void lerContatos() {
  static Par antes[MAX_LISTA];
  static int nAntes = 0;
  static bool presoAntes = false;
  Par p, lista[MAX_LISTA] = {}, conf[MAX_LISTA] = {};
  const int n = varrer(p, lista);
  delay(15);
  const bool preso = fixoPreso();
  if (varrer(p, conf) != n || memcmp(lista, conf, sizeof(lista))) return;   // ainda mudando
  if (n) livreDesde = millis();
  if (redesenhar || n != nAntes || preso != presoAntes || memcmp(lista, antes, sizeof(lista))) {
    redesenhar = false;
    nAntes = n;
    presoAntes = preso;
    memcpy(antes, lista, sizeof(lista));
    Serial.print(n ? "  em contato:" : "  tudo solto");
    for (int i = 0; i < n && i < MAX_LISTA; i++) Serial.printf("  %d-%d", lista[i].a, lista[i].b);
    if (mapa.fixo.a) Serial.printf("   [%d-%d: %s]", mapa.fixo.a, mapa.fixo.b, preso ? "PRESO" : "livre");
    Serial.println(n > MAX_LISTA ? "  ..." : "");
  }
  if (contatos == AUTOMATICO && !n && millis() - livreDesde > 1500) {
    contatos = FORA;
    continuar();
  }
}

void gravar() {
  if (!salvarMapa(mapa)) Serial.println("AVISO: nao consegui salvar o mapa na placa.");
}

void avancar() {
  mapa.atual++;
  gravar();
  if (mapa.atual < NTECLAS) { pedir(); return; }
  tabela();
  testeLivre();
}

void setup() {
  Serial.begin(115200);
  for (uint8_t g : GPIO_DA_VIA) pinMode(g, INPUT_PULLUP);
  delay(2000);
  Serial.println("\n=== Etapa 1: mapeador do teclado ===");
  const bool haMapa = lerMapa(mapa);
  if (mapa.fixo.a) Serial.printf("Ignorando o contato preso %d-%d.\n", mapa.fixo.a, mapa.fixo.b);
  if (haMapa && mapa.atual) Serial.printf("Mapa salvo encontrado: %d de %d teclas.\n", mapa.atual, NTECLAS);
  if (mapa.atual >= NTECLAS) {
    tabela();
    testeLivre();
  } else {
    ajuda();
    pedir();
  }
  Par p;
  if (varrer(p)) iniciarContatos(false);
}

// Liga/desliga a tolerancia ao contato preso presente agora
bool liberando = false;

// Depois do conserto: uma tecla ja mapeada nas vias presas mostra qual das duas
// e a linha; ai a tecla pulada entra no mapa sem refazer as outras.
int teclaDeProva() {
  for (int i = 0; i < NTECLAS; i++)
    if (mapa.par[i].a == mapa.fixo.a || mapa.par[i].b == mapa.fixo.a) return i;
  return -1;
}

void iniciarLiberacao() {
  int puladas = 0;
  for (const Par &x : mapa.par) puladas += !x.a;
  if (puladas != 1 || teclaDeProva() < 0) {
    Serial.println("Ha mais de uma tecla pulada: para incluir todas, use r e mapeie de novo.");
    return;
  }
  if (fixoPreso()) {
    Serial.printf("O contato %d-%d continua preso. Solte a tecla e tente de novo.\n", mapa.fixo.a, mapa.fixo.b);
    return;
  }
  contatos = FORA;
  liberando = true;
  Serial.printf("\nContato %d-%d livre. Para concluir, aperte: %s   (i = desistir)\n", mapa.fixo.a, mapa.fixo.b,
                TECLAS[teclaDeProva()].nome);
}

void lerLiberacao() {
  static Par anterior;
  static int iguais = 0;
  const Par f = mapa.fixo, prova = mapa.par[teclaDeProva()];
  const uint8_t outra = prova.a == f.a ? prova.b : prova.a;
  Par p = {0, 0};
  mapa.fixo = {0, 0};                                  // le as vias separadas
  const int n = varrer(p);
  mapa.fixo = f;
  delay(5);
  if (n != 1) { iguais = 0; return; }
  iguais = (iguais && p.a == anterior.a && p.b == anterior.b) ? iguais + 1 : 1;
  anterior = p;
  if (iguais < 5) return;
  iguais = 0;
  const uint8_t presa = p.a == outra ? p.b : p.b == outra ? p.a : 0;
  if (!presa || (presa != f.a && presa != f.b)) {
    Serial.printf("  Li %d-%d, que nao e essa tecla. Tente de novo.\n", p.a, p.b);
    soltar();
    contatos = FORA;
    return;
  }
  // Onde o mapa resolvido poe esta tecla? Se a leitura diz a outra via, troca.
  MapaSalvo novo = mapa;
  resolverFixo(novo.par, NTECLAS, f);
  const Par r = novo.par[teclaDeProva()];
  const bool trocadas = presa != (r.a == outra ? r.b : r.a);
  novo = mapa;
  const int volta = liberarFixo(novo.par, NTECLAS, f, trocadas);
  novo.fixo = {0, 0};
  liberando = false;
  soltar();
  if (volta < 0) return;
  mapa = novo;
  gravar();
  Serial.printf("  Tecla %s incluida no mapa.\n", TECLAS[volta].nome);
  tabela();
  if (contatos == FORA) testeLivre();
}

void ignorarFixo() {
  if (liberando) { liberando = false; Serial.println("Nada mudou."); testeLivre(); return; }
  if (mapa.fixo.a && mapa.atual >= NTECLAS) { iniciarLiberacao(); return; }
  if (mapa.atual) { Serial.println("Antes de usar i, apague o mapa com r."); return; }
  if (mapa.fixo.a) {
    mapa.fixo = {0, 0};
    Serial.println("Voltei a ler todas as vias separadas.");
  } else {
    Par p = {0, 0};
    const int n = varrer(p);
    if (n != 1) {
      Serial.printf("Preciso ver exatamente 1 contato, sem tecla apertada; vejo %d.\n", n);
      return;
    }
    mapa.fixo = p;
    Serial.printf("Ignorando o contato preso %d-%d. A tecla dele nao vai responder: pule com p.\n", p.a, p.b);
  }
  gravar();
  contatos = FORA;
  pedir();
}

void comando(int c) {
  if (c == 'f') {
    if (!testandoFios) { iniciarFios(); return; }
    terminarFios();
    if (mapa.atual < NTECLAS) pedir();
    return;
  }
  if (testandoFios) return;
  if (liberando && c != 'i') return;
  if (c == 'c') {
    if (contatos == MANUAL) { contatos = FORA; continuar(); }
    else iniciarContatos(true);
    return;
  }
  if (c == 'i') { ignorarFixo(); return; }
  if (c == 't') tabela();
  else if (c == 'r') { const Par f = mapa.fixo; mapa = MapaSalvo(); mapa.fixo = f; gravar(); Serial.println("Recomecando."); pedir(); }
  else if (c == 'v' && mapa.atual > 0) { mapa.par[--mapa.atual] = {0, 0}; gravar(); pedir(); }
  else if (c == 'p' && mapa.atual < NTECLAS) { mapa.par[mapa.atual] = {0, 0}; avancar(); }
}

void apertou(Par p) {
  int dona = -1;
  for (int i = 0; i < mapa.atual; i++)
    if (mapa.par[i].a == p.a && mapa.par[i].b == p.b) dona = i;

  if (mapa.atual >= NTECLAS) {                         // teste livre
    if (dona < 0) Serial.printf("  vias %d e %d: nenhuma tecla mapeada aqui\n", p.a, p.b);
    else Serial.printf("  %s (vias %d e %d)\n", TECLAS[dona].nome, p.a, p.b);
    soltar();
    return;
  }
  if (dona >= 0) {
    Serial.printf("  RECUSADO: vias %d e %d ja sao da tecla %s. Se ela foi lida errado, volte com v.\n",
                  p.a, p.b, TECLAS[dona].nome);
    soltar();
    if (contatos == FORA) pedir();
    return;
  }
  Serial.printf("  %s = vias %d e %d (GPIO %d e %d)\n", TECLAS[mapa.atual].nome, p.a, p.b,
                GPIO_DA_VIA[p.a - 1], GPIO_DA_VIA[p.b - 1]);
  mapa.par[mapa.atual] = p;
  soltar();
  avancar();
}

void loop() {
  const int c = Serial.read();
  if (c > 0) comando(c);
  if (testandoFios) { lerFios(); return; }
  if (liberando) { lerLiberacao(); return; }
  if (contatos != FORA) { lerContatos(); return; }

  static Par anterior;
  static int iguais = 0;
  Par p = {0, 0};
  const int n = varrer(p);
  if (n > 1) {
    Serial.println("  Mais de um contato: solte tudo e aperte uma tecla so.");
    soltar();
    iguais = 0;
  } else if (n == 0) {
    iguais = 0;
  } else {
    iguais = (iguais && p.a == anterior.a && p.b == anterior.b) ? iguais + 1 : 1;
    anterior = p;
    if (iguais >= 5) { iguais = 0; apertou(p); }
  }
  delay(5);
}
