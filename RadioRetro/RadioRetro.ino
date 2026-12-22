/*
  ==========================================================================
   RADIO RETRO FM  -  Arduino UNO/NANO + TEA5767 + OLED 1.3" SH1106 + Encoder
  ==========================================================================
   - Arriba : frecuencia en GRANDE con letra retro (Grenadier), centrada.
   - Abajo  : dial clásico (80 - 110) con graduación y aguja.
   - El dial TOPA en los extremos (87.5 y 108.0): no da la vuelta.
   - Una sola perilla (encoder): girar = sintonizar, pulsar = paso fino/rápido.
   - Recuerda la última emisora al apagar (EEPROM).
   - Silencia el audio mientras se gira la perilla (sin chillidos entre emisoras).

   CONEXIONES
     OLED SH1106 (I2C) : SDA -> A4 , SCL -> A5 , VCC -> 5V (o 3.3V), GND
     TEA5767   (I2C)   : SDA -> A4 , SCL -> A5 , VCC -> 5V , GND   (mismo bus)
     Encoder           : CLK -> D2 , DT -> D3 , SW -> D4 , + -> 5V , GND
     Salida de audio TEA5767 (L / R) -> entradas de los 2 módulos TDA2030A
     (volumen = potenciómetro doble de 10K entre la salida del TEA y los TDA)

   LIBRERÍAS (Administrador de bibliotecas):  U8g2   (de olikraus)
   Placa: Arduino UNO o NANO (ATmega328P)
  ==========================================================================
*/

#include <Wire.h>
#include <U8g2lib.h>
#include <EEPROM.h>
#include <avr/pgmspace.h>

// ---- Tipos de fuente "estilo Adafruit GFX" (para usar la letra retro) -----
typedef struct {
  uint16_t bitmapOffset;
  uint8_t  width, height, xAdvance;
  int8_t   xOffset, yOffset;
} GFXglyph;

typedef struct {
  uint8_t  *bitmap;
  GFXglyph *glyph;
  uint8_t   first, last, yAdvance;
} GFXfont;

#include "GrenadierNF18pt7b.h"   // letra retro (solo '.', '/', 0-9 ... )
#include "logo_cata.h"            // dibujo de la intro (128x64)

// =========================== AJUSTES ====================================
// Pantalla OLED 1.3" SH1106 (modo página: usa muy poca RAM)
U8G2_SH1106_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);

// Pines del encoder (D2 y D3 son pines de interrupción en UNO/NANO)
const uint8_t PIN_CLK = 2;
const uint8_t PIN_DT  = 3;
const uint8_t PIN_SW  = 4;

// Si tu encoder da varios "saltos" por cada clic: probá 2 en lugar de 4.
#define PASOS_POR_CLIC     4
// Si girando a la derecha baja la frecuencia, cambiá a true.
#define INVERTIR_GIRO      false
// Girar rápido = salta de a 0.5 MHz automáticamente.
#define ACELERACION        true
// Silenciar el audio mientras se mueve el dial.
#define SILENCIAR_AL_GIRAR true
// Mostrar "ST" arriba a la derecha cuando la emisora es estéreo.
#define MOSTRAR_ESTEREO    true
// Intro al encender (logo Radio CATA) y cuánto dura, en milisegundos.
#define MOSTRAR_INTRO      true
#define INTRO_MS           2500
// Desénfasis: false = 50 us (como el sketch base), true = 75 us.
#define DESENFASIS_75US    false

// Banda FM (en décimas de MHz, para no tener errores de decimales)
const int FREQ_MIN = 875;     // 87.5 MHz
const int FREQ_MAX = 1080;    // 108.0 MHz
const int FREQ_INI = 985;     // 98.5 MHz (si no hay nada guardado)

// Escala dibujada en el dial (como en la imagen de diseño: 80 ... 110)
const int DIAL_F0 = 80;       // MHz en el extremo izquierdo
const int DIAL_F1 = 110;      // MHz en el extremo derecho
const int DIAL_X0 = 12;       // píxel del extremo izquierdo
const int DIAL_X1 = 116;      // píxel del extremo derecho
const int Y_REGLA = 57;       // altura de la línea de la regla
const int Y_FREQ  = 30;       // línea base de los números grandes

// ========================== VARIABLES ===================================
int  frecuencia = FREQ_INI;   // en décimas de MHz (985 = 98.5)
int  paso = 1;                // 1 = 0.1 MHz (fino) | 5 = 0.5 MHz (rápido)
bool esEstereo = false;
bool redibujar = true;

// Encoder (se lee por interrupción)
volatile int8_t  encAcum  = 0;
volatile uint8_t encEstado = 0;

// Control de tiempos
unsigned long tUltimoClic   = 0;
unsigned long tUltimoGiro   = 0;
unsigned long tUltimoEstado = 0;
unsigned long tBoton        = 0;
bool pendienteGuardar = false;
bool silenciado = false;
bool botonAnterior = HIGH;

// Prototipos
void enviarTEA5767(int f10, bool mute);
void leerEstadoTEA5767();
void dibujarPantalla();
void mostrarIntro();

// ========================= ENCODER (ISR) ================================
void isrEncoder() {
  // Tabla de transiciones: cada cambio válido suma +1 o -1, el ruido suma 0
  static const int8_t tabla[16] = { 0,-1, 1, 0,  1, 0, 0,-1,
                                   -1, 0, 0, 1,  0, 1,-1, 0 };
  encEstado = ((encEstado << 2) | ((PIND >> 2) & 0x03)) & 0x0F;  // D2,D3
  encAcum += tabla[encEstado];
}

// ============================ SETUP =====================================
void setup() {
  Wire.begin();
  u8g2.begin();
  Wire.setClock(400000);

  pinMode(PIN_CLK, INPUT_PULLUP);
  pinMode(PIN_DT,  INPUT_PULLUP);
  pinMode(PIN_SW,  INPUT_PULLUP);

  encEstado = (PIND >> 2) & 0x03;
  attachInterrupt(digitalPinToInterrupt(PIN_CLK), isrEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_DT),  isrEncoder, CHANGE);

  // Recuperar la última emisora guardada
  int guardada;
  EEPROM.get(0, guardada);
  if (guardada >= FREQ_MIN && guardada <= FREQ_MAX) frecuencia = guardada;

  // Intro: la radio queda en silencio mientras se muestra el logo
  enviarTEA5767(frecuencia, true);
  if (MOSTRAR_INTRO) mostrarIntro();
  enviarTEA5767(frecuencia, false);
  delay(60);
  leerEstadoTEA5767();
  dibujarPantalla();
}

// ============================= LOOP =====================================
void loop() {
  unsigned long ahora = millis();

  // 1. Perilla de sintonía ---------------------------------------------
  noInterrupts();
  int8_t acum = encAcum;
  interrupts();

  int clics = 0;
  if (acum >=  PASOS_POR_CLIC) clics =  1;
  if (acum <= -PASOS_POR_CLIC) clics = -1;

  if (clics != 0) {
    noInterrupts();
    encAcum -= clics * PASOS_POR_CLIC;
    interrupts();

    if (INVERTIR_GIRO) clics = -clics;

    int p = paso;
    if (ACELERACION && (ahora - tUltimoClic) < 60) p = 5;   // giro rápido
    tUltimoClic = ahora;

    frecuencia += clics * p;

    // TOPE de dial: no da la vuelta en ningún extremo
    if (frecuencia > FREQ_MAX) frecuencia = FREQ_MAX;
    if (frecuencia < FREQ_MIN) frecuencia = FREQ_MIN;

    enviarTEA5767(frecuencia, SILENCIAR_AL_GIRAR);
    silenciado = SILENCIAR_AL_GIRAR;
    redibujar = true;
    pendienteGuardar = true;
    tUltimoGiro = ahora;
  }

  // 2. Pulsador: alterna paso fino (0.1) / rápido (0.5) -----------------
  bool boton = digitalRead(PIN_SW);
  if (boton == LOW && botonAnterior == HIGH && (ahora - tBoton) > 60) {
    paso = (paso == 1) ? 5 : 1;
    tBoton = ahora;
  }
  botonAnterior = boton;

  // 3. Si dejó de girar, volver a dar sonido y leer estéreo --------------
  if (silenciado && (ahora - tUltimoGiro) > 150) {
    enviarTEA5767(frecuencia, false);
    silenciado = false;
    delay(40);
    leerEstadoTEA5767();
    redibujar = true;
  }

  // 4. Revisar estéreo cada medio segundo -------------------------------
  if (!silenciado && (ahora - tUltimoEstado) > 500) {
    tUltimoEstado = ahora;
    bool antes = esEstereo;
    leerEstadoTEA5767();
    if (antes != esEstereo) redibujar = true;
  }

  // 5. Dibujar solo cuando hace falta -----------------------------------
  if (redibujar) {
    redibujar = false;
    dibujarPantalla();
  }

  // 6. Guardar la emisora 3 s después de dejar de girar -----------------
  if (pendienteGuardar && (ahora - tUltimoGiro) > 3000) {
    EEPROM.put(0, frecuencia);
    pendienteGuardar = false;
  }
}

// ============================ TEA5767 ===================================
void enviarTEA5767(int f10, bool mute) {
  // f10 en décimas de MHz. Inyección alta: PLL = 4*(f + 225kHz)/32768
  uint32_t fHz  = (uint32_t)f10 * 100000UL;
  uint16_t pll  = (uint16_t)((4UL * (fHz + 225000UL)) / 32768UL);

  Wire.beginTransmission(0x60);
  Wire.write((uint8_t)((pll >> 8) | (mute ? 0x80 : 0x00)));  // MUTE + PLL alto
  Wire.write((uint8_t)(pll & 0xFF));                         // PLL bajo
  Wire.write(0x10);                                          // inyección alta, estéreo
  Wire.write(0x1E);                                          // xtal 32.768k + soft mute + HCC + SNC
  Wire.write(DESENFASIS_75US ? 0x80 : 0x00);
  Wire.endTransmission();
}

void leerEstadoTEA5767() {
  Wire.requestFrom(0x60, 5);
  if (Wire.available() >= 5) {
    Wire.read();
    Wire.read();
    byte b3 = Wire.read();
    Wire.read();
    Wire.read();
    esEstereo = (b3 & 0x80);
  }
}

// ======================== LETRA RETRO (GFX font) ========================
// Ancho en píxeles de un texto con la fuente retro
int anchoTextoRetro(const GFXfont *fuente, const char *txt) {
  GFXfont f;
  memcpy_P(&f, fuente, sizeof(GFXfont));
  int ancho = 0;
  for (; *txt; txt++) {
    if (*txt < f.first || *txt > f.last) continue;
    GFXglyph g;
    memcpy_P(&g, &f.glyph[*txt - f.first], sizeof(GFXglyph));
    ancho += g.xAdvance;
  }
  return ancho;
}

// Dibuja un texto con la fuente retro; (x, y) = esquina izq. y línea base
void dibujarTextoRetro(const GFXfont *fuente, const char *txt, int x, int y) {
  GFXfont f;
  memcpy_P(&f, fuente, sizeof(GFXfont));

  for (; *txt; txt++) {
    if (*txt < f.first || *txt > f.last) continue;
    GFXglyph g;
    memcpy_P(&g, &f.glyph[*txt - f.first], sizeof(GFXglyph));

    uint16_t offs = g.bitmapOffset;
    uint8_t  bits = 0, bit = 0;
    for (uint8_t yy = 0; yy < g.height; yy++) {
      for (uint8_t xx = 0; xx < g.width; xx++) {
        if (!(bit++ & 7)) bits = pgm_read_byte(&f.bitmap[offs++]);
        else              bits <<= 1;
        if (bits & 0x80) u8g2.drawPixel(x + g.xOffset + xx, y + g.yOffset + yy);
      }
    }
    x += g.xAdvance;
  }
}

// ============================== DIAL ====================================
int xDeFrecuencia(int f10) {
  return DIAL_X0 + (long)(f10 - DIAL_F0 * 10) * (DIAL_X1 - DIAL_X0)
                   / ((DIAL_F1 - DIAL_F0) * 10);
}

void dibujarPantalla() {
  char texto[8];
  snprintf(texto, sizeof(texto), "%d.%d", frecuencia / 10, frecuencia % 10);

  int anchoNum = anchoTextoRetro(&GrenadierNF18pt7b, texto);
  int xNum = (128 - anchoNum) / 2;
  int agujaX = xDeFrecuencia(frecuencia);

  u8g2.firstPage();
  do {
    // ---- ARRIBA: frecuencia grande con letra retro -------------------
    dibujarTextoRetro(&GrenadierNF18pt7b, texto, xNum, Y_FREQ);

    if (MOSTRAR_ESTEREO && esEstereo) {
      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.drawStr(116, 7, "ST");
    }

    // ---- ABAJO: dial -------------------------------------------------
    u8g2.drawHLine(DIAL_X0 - 4, Y_REGLA, (DIAL_X1 - DIAL_X0) + 9);

    for (int f = DIAL_F0; f <= DIAL_F1; f++) {
      int x = xDeFrecuencia(f * 10);
      int alto = (f % 10 == 0) ? 8 : (f % 5 == 0) ? 5 : 3;
      u8g2.drawVLine(x, Y_REGLA - alto, alto);
    }

    u8g2.setFont(u8g2_font_5x7_tr);
    for (int f = DIAL_F0; f <= DIAL_F1; f += 10) {
      char n[5];
      snprintf(n, sizeof(n), "%d", f);
      int x = xDeFrecuencia(f * 10) - u8g2.getStrWidth(n) / 2;
      u8g2.drawStr(x, 45, n);
    }

    // Aguja
    u8g2.drawVLine(agujaX,     47, 17);
    u8g2.drawVLine(agujaX + 1, 47, 17);

  } while (u8g2.nextPage());
}

// ============================== INTRO ===================================
void mostrarIntro() {
  u8g2.firstPage();
  do {
    u8g2.drawXBMP(0, 0, 128, 64, LOGO_CATA);
  } while (u8g2.nextPage());
  delay(INTRO_MS);
}
