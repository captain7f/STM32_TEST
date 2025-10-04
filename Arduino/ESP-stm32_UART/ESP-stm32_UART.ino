// ESP8266 UART Communication with FIFO Buffer
// Hardware: ESP8266 NodeMCU or similar
// Connection: TX->GPIO15 (D8), RX->GPIO13 (D7) using Software Serial
// Connect ESP8266 TX to STM32 RX, ESP8266 RX to STM32 TX, and GND to GND
// Note: GPIO1/3 (TX/RX) are used by Serial for USB, so we use SoftwareSerial

#include <SoftwareSerial.h>

#define RX_PIN 13  // D7 on NodeMCU
#define TX_PIN 15  // D8 on NodeMCU
#define BAUD_RATE 115200  // Lower baud rate for software serial stability

#define FIFO_SIZE 256

// Software Serial for STM32 communication
SoftwareSerial stm32Serial(RX_PIN, TX_PIN); // RX, TX

// FIFO Structure
typedef struct {
  uint8_t buffer[FIFO_SIZE];
  volatile uint16_t head;
  volatile uint16_t tail;
  volatile uint16_t count;
} FIFO_t;

FIFO_t rxFifo = {0};
FIFO_t txFifo = {0};

// FIFO Functions
bool fifo_push(FIFO_t *fifo, uint8_t data) {
  if (fifo->count >= FIFO_SIZE) return false;
  
  fifo->buffer[fifo->head] = data;
  fifo->head = (fifo->head + 1) % FIFO_SIZE;
  fifo->count++;
  return true;
}

bool fifo_pop(FIFO_t *fifo, uint8_t *data) {
  if (fifo->count == 0) return false;
  
  *data = fifo->buffer[fifo->tail];
  fifo->tail = (fifo->tail + 1) % FIFO_SIZE;
  fifo->count--;
  return true;
}

uint16_t fifo_available(FIFO_t *fifo) {
  return fifo->count;
}

void setup() {
  Serial.begin(115200);  // USB Serial for debugging
  stm32Serial.begin(BAUD_RATE);  // Software Serial for STM32
  
  delay(100);
  
  Serial.println("\n\nESP8266 UART FIFO Ready");
  Serial.println("Type commands in Serial Monitor to send to STM32");
  Serial.println("Commands: LED_ON, LED_OFF, STATUS, or any text");
  Serial.println("----------------------------------------");
}

void loop() {
  // Read from Serial Monitor and send to STM32
  if (Serial.available()) {
    uint8_t serialData = Serial.read();
    if (fifo_push(&txFifo, serialData)) {
      Serial.printf("Serial->STM32: 0x%02X ('%c')\n", serialData, 
                    (serialData >= 32 && serialData < 127) ? serialData : '.');
    } else {
      Serial.println("TX FIFO Full!");
    }
  }
  
  // Read from STM32 UART and push to RX FIFO
  while (stm32Serial.available()) {
    uint8_t data = stm32Serial.read();
    if (fifo_push(&rxFifo, data)) {
      Serial.printf("STM32->ESP8266: 0x%02X ('%c')\n", data, 
                    (data >= 32 && data < 127) ? data : '.');
    } else {
      Serial.println("RX FIFO Full!");
    }
  }
  
  // Send data from TX FIFO to STM32
  uint8_t txData;
  if (fifo_pop(&txFifo, &txData)) {
    stm32Serial.write(txData);
  }
  /*
  // Send test message every 5 seconds
  static unsigned long lastSend = 0;
  if (millis() - lastSend > 5000) {
    lastSend = millis();
    String msg = "PING\n";
    for (int i = 0; i < msg.length(); i++) {
      fifo_push(&txFifo, msg[i]);
    }
    Serial.println("Auto-sent: PING");
  }
  */
  // Status info every 10 seconds
  static unsigned long lastStatus = 0;
  if (millis() - lastStatus > 10000) {
    lastStatus = millis();
    Serial.printf("FIFO Status - RX: %d, TX: %d\n", 
                  fifo_available(&rxFifo), fifo_available(&txFifo));
  }
  
  yield(); // Allow ESP8266 background tasks
}