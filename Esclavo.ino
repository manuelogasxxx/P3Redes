#include "BluetoothSerial.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>

#define ROW_NUM 4
#define COLUMN_NUM 4

BluetoothSerial SerialBT;
LiquidCrystal_I2C lcd(0x27, 16, 2);


char keys[ROW_NUM][COLUMN_NUM] = {
  { '1', '2', '3', '+' },
  { '4', '5', '6', '-' },
  { '7', '8', '9', '/' },
  { '*', '0', '|', '%' }
};

byte rowPins[ROW_NUM] = {13,12,14,27}; // Pins connected to R1, R2, R3, R4
byte colPins[COLUMN_NUM] = {26,25,33,32};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROW_NUM, COLUMN_NUM);



void setup() {
  Serial.begin(115200);

  // Bluetooth SLAVE
  SerialBT.begin("ESP32_SLAVE");
  Serial.println("SLAVE listo, esperando conexion...");

  // I2C para LCD
  Wire.begin(21, 22);  
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  //lcd.print("ESP32 SLAVE");
}

bool emisor=false;
uint8_t valor = 0;
uint8_t operacion = 0;  // 0=suma, 1=resta
int resultado = 0;

uint8_t valor_recibido = 0;
bool esperando_segundo_numero = false;



void loop() {

  char key = keypad.getKey();

  if (key) {
    if (!emisor && esperando_segundo_numero) {

      if (key >= '0' && key <= '9') {

        uint8_t segundo = key - '0';

        if (operacion == 0) {
          resultado = valor_recibido + segundo;
        } else {
          resultado = valor_recibido - segundo;
        }

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print(valor_recibido);
        lcd.print(operacion == 0 ? "+" : "-");
        lcd.print(segundo);

        lcd.setCursor(0, 1);
        lcd.print("=");
        lcd.print(resultado);

        esperando_segundo_numero = false;
      }

      return;
    }

    if (key == '*') {
      emisor = !emisor;
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print(emisor ? "SL EMISOR" : "SL RECEPTOR");
      delay(300);
      return;
    }
    

    if (key >= '0' && key <= '9') {
      valor = key - '0';
    }

    if (key == '+') operacion = 0;
    if (key == '-') operacion = 1;

    if (emisor && SerialBT.connected()) {
      
      uint8_t frame = 0;
      frame |= (valor & 0x0F);
      frame |= (operacion & 0x01) << 4;
      frame |= ((emisor ? 0 : 1) << 5);
      SerialBT.write(frame);

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("TX:");
      lcd.print(frame, BIN);
    }
  }

  if (!emisor && SerialBT.available()) {

    uint8_t rx = SerialBT.read();
    uint8_t rx_valor = rx & 0x0F;
    uint8_t rx_op = (rx >> 4) & 0x01;
    uint8_t rx_modo = (rx >> 5) & 0x01;

    emisor = (rx_modo == 1);


    valor_recibido = rx_valor;
    operacion = rx_op;
    esperando_segundo_numero = true;

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Esperando...");
    lcd.setCursor(0, 1);
    lcd.print(rx_valor);
    lcd.print(rx_op == 0 ? "+" : "-");
  }
}