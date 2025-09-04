#include <Arduino.h>
#include <Wire.h>
#include <EasyButton.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include <ThreeWire.h>  
#include <RtcDS1302.h>

// --- Pinos para o RTC DS1302 ---
#define RTC_CLK_PIN 27
#define RTC_DAT_PIN 26
#define RTC_RST_PIN 25

// --- Pinos para os Botões ---
#define BTN_MODE_PIN 15
#define BTN_UP_PIN 4
#define BTN_DOWN_PIN 13

// --- Objetos dos Botões ---
// Instancia os botões.
// O segundo argumento (debounce) é o padrão.
// O terceiro argumento (pullup_enable) é definido como 'true' para usar o resistor de pull-up interno do ESP32.
// O quarto argumento (active_low) é 'true', significando que o botão é considerado pressionado quando o pino está em LOW.
EasyButton btnMode(BTN_MODE_PIN, 35, true, true);
EasyButton btnUp(BTN_UP_PIN, 35, true, true);
EasyButton btnDown(BTN_DOWN_PIN, 35, true, true);

// --- Objeto de comunicação para o RTC ---
ThreeWire myWire(RTC_DAT_PIN, RTC_CLK_PIN, RTC_RST_PIN); // DAT, CLK, RST

// --- Objeto do RTC ---
RtcDS1302<ThreeWire> Rtc(myWire);

// --- Configurações do Display ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// O pino de reset do OLED. -1 se não estiver sendo usado (compartilhando o pino de reset do MCU).
#define OLED_RESET -1

// Endereço I2C do display.
#define SCREEN_ADDRESS 0x3C

// Declaração do objeto do display
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// --- Função Auxiliar para Formatação ---
void printWithLeadingZero(uint8_t value) {
  if (value < 10) display.print('0');
  display.print(value);
}

// --- Máquina de Estados para Configuração ---
enum State {
  STATE_DISPLAY_TIME,
  STATE_SET_HOUR,
  STATE_SET_MINUTE,
  STATE_SET_DAY,
  STATE_SET_MONTH,
  STATE_SET_YEAR
};
State currentState = STATE_DISPLAY_TIME;

// Variável temporária para guardar a data/hora durante a edição
RtcDateTime tempDateTime;

// --- Protótipos de Funções (Forward Declarations) ---
void handleModeButton();
void handleUpButton();
void handleDownButton();



void setup() {
  // Inicia a comunicação serial para depuração
  Serial.begin(115200);

  // --- INICIALIZAÇÃO DO DISPLAY ---
  // Inicia o display SSD1306
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("Falha ao iniciar o display SSD1306"));
    // Trava a execução se o display não for encontrado
    for(;;);
  }
  Serial.println(F("Display OLED iniciado com sucesso!"));
  // Adiciona uma tela de "boot" para feedback visual imediato
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(15, 25);
  display.println(F("Iniciando..."));
  display.display();

  // --- INICIALIZAÇÃO DOS BOTÕES ---
  btnMode.begin();
  btnUp.begin();
  btnDown.begin();
  // Funções a serem chamadas quando os botões forem pressionados
  btnMode.onPressed(handleModeButton);
  btnUp.onPressed(handleUpButton);
  btnDown.onPressed(handleDownButton);

  // --- INICIALIZAÇÃO DO RTC ---
  Serial.println("Iniciando RTC...");
  Rtc.Begin();

  // Verificação de hardware: Se o RTC não estiver rodando, é um sinal
  // definitivo de falha de comunicação, bateria ou do próprio chip.
  if (!Rtc.GetIsRunning())
  {
    Serial.println("ERRO: RTC nao esta rodando. Verifique as conexoes e a bateria!");
    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("ERRO: RTC nao encontrado!");
    display.display();
    for(;;); // Trava a execução
  }

  // Se a comunicação está OK, mas a data/hora é inválida (ex: primeira vez),
  // então ajusta a hora automaticamente.
  if (!Rtc.IsDateTimeValid()) {    
    Serial.println("RTC nao configurado. Ajustando para data padrao...");
    // Define uma data/hora padrão para evitar erros
    Rtc.SetDateTime(RtcDateTime(2023, 1, 1, 0, 0, 0));
  }

  Serial.println("RTC iniciado e configurado.");
}

void handleModeButton() {
  switch (currentState) {
    case STATE_DISPLAY_TIME:
      currentState = STATE_SET_HOUR;
      tempDateTime = Rtc.GetDateTime(); // Carrega a hora atual para edição
      break;
    case STATE_SET_HOUR:   currentState = STATE_SET_MINUTE; break;
    case STATE_SET_MINUTE: currentState = STATE_SET_DAY;    break;
    case STATE_SET_DAY:    currentState = STATE_SET_MONTH;  break;
    case STATE_SET_MONTH:  currentState = STATE_SET_YEAR;   break;
    case STATE_SET_YEAR:
      // Último passo: salva a nova data/hora e volta ao normal
      Rtc.SetDateTime(tempDateTime);
      currentState = STATE_DISPLAY_TIME;
      break;
  }
}

void handleUpButton() {
  if (currentState == STATE_DISPLAY_TIME) return; // Não faz nada se não estiver no modo de ajuste
  
  uint16_t year = tempDateTime.Year();
  uint8_t month = tempDateTime.Month();
  uint8_t day = tempDateTime.Day();
  uint8_t hour = tempDateTime.Hour();
  uint8_t minute = tempDateTime.Minute();

  if (currentState == STATE_SET_HOUR)   hour = (hour + 1) % 24;
  if (currentState == STATE_SET_MINUTE) minute = (minute + 1) % 60;
  // Lógica para dias, meses e anos pode ser mais complexa (ex: anos bissextos)
  // Para simplificar, faremos um ajuste simples.
  if (currentState == STATE_SET_DAY)    day = (day % 31) + 1;
  if (currentState == STATE_SET_MONTH)  month = (month % 12) + 1;
  if (currentState == STATE_SET_YEAR)   year++;

  tempDateTime = RtcDateTime(year, month, day, hour, minute, tempDateTime.Second());
}

void handleDownButton() {
  if (currentState == STATE_DISPLAY_TIME) return; // Não faz nada se não estiver no modo de ajuste

  uint16_t year = tempDateTime.Year();
  uint8_t month = tempDateTime.Month();
  uint8_t day = tempDateTime.Day();
  uint8_t hour = tempDateTime.Hour();
  uint8_t minute = tempDateTime.Minute();

  if (currentState == STATE_SET_HOUR)   hour = (hour == 0) ? 23 : hour - 1;
  if (currentState == STATE_SET_MINUTE) minute = (minute == 0) ? 59 : minute - 1;
  if (currentState == STATE_SET_DAY)    day = (day == 1) ? 31 : day - 1;
  if (currentState == STATE_SET_MONTH)  month = (month == 1) ? 12 : month - 1;
  if (currentState == STATE_SET_YEAR)   year--;

  tempDateTime = RtcDateTime(year, month, day, hour, minute, tempDateTime.Second());
}

void drawTime(RtcDateTime now, bool isSetting) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Exibe a HORA
  display.setTextSize(2);
  display.setCursor(18, 10);
  printWithLeadingZero(now.Hour());
  display.print(':');
  printWithLeadingZero(now.Minute());
  display.print(':');
  printWithLeadingZero(now.Second());

  // Exibe a DATA
  display.setTextSize(1);
  display.setCursor(35, 40);
  printWithLeadingZero(now.Day());
  display.print('/');
  printWithLeadingZero(now.Month());
  display.print('/');
  display.print(now.Year());

  // Desenha um indicador de qual campo está sendo editado
  if (isSetting) {
    if (currentState == STATE_SET_HOUR)   display.drawFastHLine(18, 30, 24, SSD1306_WHITE);
    if (currentState == STATE_SET_MINUTE) display.drawFastHLine(54, 30, 24, SSD1306_WHITE);
    if (currentState == STATE_SET_DAY)    display.drawFastHLine(35, 52, 12, SSD1306_WHITE);
    if (currentState == STATE_SET_MONTH)  display.drawFastHLine(53, 52, 12, SSD1306_WHITE);
    if (currentState == STATE_SET_YEAR)   display.drawFastHLine(71, 52, 24, SSD1306_WHITE);
  }

  display.display();
}

void loop() {
  // Lê os botões a cada ciclo
  btnMode.read();
  btnUp.read();
  btnDown.read();

  if (currentState == STATE_DISPLAY_TIME) {
    // Modo normal: apenas exibe a hora
    drawTime(Rtc.GetDateTime(), false);
    delay(1000); // Atualiza a cada segundo
  } else {
    // Modo de configuração: os callbacks dos botões cuidam da lógica.
    // Apenas redesenhamos a tela para mostrar as mudanças.
    drawTime(tempDateTime, true);
    delay(100); // Resposta mais rápida no modo de ajuste
  }
}