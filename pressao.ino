/*
 * ============================================================
 *  MEDIÇÃO DE PRESSÃO COM MPX5700AP + LCD 16x2 + LEDs
 * ============================================================
 *  Disciplina : Instrumentação Industrial
 *  Componente : Arduino Uno + Sensor MPX5700AP
 *  Data       : 2026
 *
 *  PINAGEM:
 *    A0  ← Saída analógica do MPX5700AP
 *    D10 → LED Verde  (Normal – OK)
 *    D11 → LED Amarelo (Alarme PSH  – High Pressure Switch)
 *    D12 → LED Vermelho (Intertravamento PSHH)
 *    D2,D3,D4,D5  → LCD RS,EN,D4,D5
 *    D6,D7        → LCD D6,D7
 *
 *  CONVERSÃO MPX5700AP (datasheet Freescale):
 *    Vout = VS × (0.0012858 × P + 0.04) ± Tolerância
 *    Simplificada (VS=5V, faixa 0–700 kPa):
 *      Vout = 0.5 + (P × 4.2 / 700)
 *    Inversamente:
 *      P = (Vout - 0.5) × (700 / 4.2)
 *
 *  LIMIARES DE ALARME:
 *    P < 500 kPa  → Normal (LED Verde)
 *    P ≥ 500 kPa  → PSH – Alta Pressão (LED Amarelo)
 *    P ≥ 600 kPa  → PSHH – Intertravamento (LED Vermelho + buzzer opcional)
 * ============================================================
 */

#include <LiquidCrystal.h>

// ── Pinos ────────────────────────────────────────────────────
const int PIN_SENSOR  = A0;   // Saída analógica MPX5700AP
const int LED_VERDE   = 10;   // D10 – Normal
const int LED_AMARELO = 11;   // D11 – PSH (Alarme Alta Pressão)
const int LED_VERMELHO = 12;  // D12 – PSHH (Intertravamento)

// Inicializa LCD no modo 4 bits: (RS, EN, D4, D5, D6, D7)
LiquidCrystal lcd(2, 3, 4, 5, 6, 7);

// ── Limiares de Processo ─────────────────────────────────────
const float PSH_LIMIAR  = 500.0;   // kPa – Alarme
const float PSHH_LIMIAR = 600.0;   // kPa – Intertravamento

// ── Constantes de Conversão ───────────────────────────────────
const float VREF   = 5.0;     // Tensão de referência do ADC (V)
const float ADC_MAX = 1023.0; // Resolução 10 bits
const float V_MIN  = 0.5;     // Tensão mínima sensor (0 kPa)
const float V_MAX  = 4.7;     // Tensão máxima sensor (700 kPa)
const float P_MAX  = 700.0;   // Pressão máxima (kPa)

// ── Variáveis Globais ─────────────────────────────────────────
float pressao_kPa  = 0.0;
float tensao_V     = 0.0;
int   leitura_adc  = 0;

// ─────────────────────────────────────────────────────────────
void setup() {
  // Configura pinos dos LEDs como saída
  pinMode(LED_VERDE,    OUTPUT);
  pinMode(LED_AMARELO,  OUTPUT);
  pinMode(LED_VERMELHO, OUTPUT);

  // Inicializa comunicação serial (monitor serial, 9600 bps)
  Serial.begin(9600);

  // Inicializa LCD 16 colunas × 2 linhas
  lcd.begin(16, 2);
  lcd.print("Pressao Indust.");
  lcd.setCursor(0, 1);
  lcd.print("Inicializando..");
  delay(2000);
  lcd.clear();
}

// ─────────────────────────────────────────────────────────────
void loop() {

  // ── 1. Leitura do ADC ──────────────────────────────────────
  // Faz 5 amostras e calcula a média para reduzir ruído
  long soma = 0;
  for (int i = 0; i < 5; i++) {
    soma += analogRead(PIN_SENSOR);
    delay(2);
  }
  leitura_adc = soma / 5;

  // ── 2. Conversão ADC → Tensão (V) ─────────────────────────
  // ADC retorna 0–1023 para 0–5 V (resolução: 5/1023 ≈ 4.89 mV/passo)
  tensao_V = leitura_adc * (VREF / ADC_MAX);

  // ── 3. Conversão Tensão → Pressão (kPa) ───────────────────
  // Fórmula inversa do datasheet MPX5700AP:
  //   P = (Vout - V_MIN) × (P_MAX / (V_MAX - V_MIN))
  pressao_kPa = (tensao_V - V_MIN) * (P_MAX / (V_MAX - V_MIN));

  // Limita valor mínimo em 0 (sensor offset pode gerar negativo)
  if (pressao_kPa < 0.0) pressao_kPa = 0.0;
  if (pressao_kPa > P_MAX) pressao_kPa = P_MAX;

  // ── 4. Atualizar LCD ───────────────────────────────────────
  lcd.setCursor(0, 0);
  lcd.print("Press:");
  lcd.print(pressao_kPa, 1);   // 1 casa decimal
  lcd.print(" kPa   ");         // espaços para limpar resíduos

  lcd.setCursor(0, 1);
  lcd.print("Status: ");

  // ── 5. Lógica de alarme e LEDs ─────────────────────────────
  if (pressao_kPa >= PSHH_LIMIAR) {
    // PSHH – Intertravamento crítico
    digitalWrite(LED_VERDE,    LOW);
    digitalWrite(LED_AMARELO,  LOW);
    digitalWrite(LED_VERMELHO, HIGH);
    lcd.print("PSHH !!!"); // Pressão Muito Alta
  }
  else if (pressao_kPa >= PSH_LIMIAR) {
    // PSH – Alarme de alta pressão
    digitalWrite(LED_VERDE,    LOW);
    digitalWrite(LED_AMARELO,  HIGH);
    digitalWrite(LED_VERMELHO, LOW);
    lcd.print("PSH !!  "); // Alarme
  }
  else {
    // Normal
    digitalWrite(LED_VERDE,    HIGH);
    digitalWrite(LED_AMARELO,  LOW);
    digitalWrite(LED_VERMELHO, LOW);
    lcd.print("OK      "); // Pressão Normal
  }

  // ── 6. Log no Monitor Serial ───────────────────────────────
  // Útil para depuração e exportação de dados para planilha
  Serial.print("ADC=");
  Serial.print(leitura_adc);
  Serial.print(" | Vout=");
  Serial.print(tensao_V, 3);
  Serial.print(" V | P=");
  Serial.print(pressao_kPa, 1);
  Serial.println(" kPa");

  // ── 7. Aguarda antes da próxima leitura ───────────────────
  // Tempo de ciclo: 500 ms (2 leituras/segundo)
  delay(500);
}
