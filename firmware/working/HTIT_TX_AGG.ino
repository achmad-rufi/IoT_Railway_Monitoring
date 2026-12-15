#include <RadioLib.h>
#include <TinyGPSPlus.h>

// =====================================================
// HTIT-TRAKER V1.2 - TRANSMITTER
// Terima agregasi UART dari Sensor Controller, tambahkan GPS,
// lalu teruskan melalui LoRa.
// =====================================================

#define LORA_NSS    8
#define LORA_DIO1   14
#define LORA_RST    12
#define LORA_BUSY   13
#define LORA_SCK    9
#define LORA_MISO   11
#define LORA_MOSI   10
#define VEXT_CTRL   3

#define GPS_RX_PIN  33
#define GPS_TX_PIN  34
#define GPS_BAUD    115200

#define CONTROLLER_RX 18
#define CONTROLLER_TX 17
#define CONTROLLER_BAUD 115200

#define LORA_FREQUENCY          923200000UL
#define LORA_BANDWIDTH          125000UL
#define LORA_SPREADING_FACTOR   7
#define LORA_CODING_RATE        8
#define LORA_SYNC_WORD          0x12
#define LORA_POWER              20
#define LORA_PREAMBLE           12

SPIClass radioSPI(FSPI);
SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY, radioSPI);
HardwareSerial gpsSerial(1);
HardwareSerial ControllerSerial(2);
TinyGPSPlus gps;

char uartBuffer[256];
size_t uartIndex = 0;
uint32_t loraTxCount = 0;

void updateGPS() {
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }
}

void forwardControllerLine(const char *line) {
  if (line == nullptr || line[0] == '\0') return;

  // S/E control packets are forwarded unchanged.
  // D packets receive GPS fields appended to the payload.
  char loraPayload[240];
  if (line[0] == 'D' && line[1] == ',') {
    char gpsFields[80];
    if (gps.location.isValid()) {
      snprintf(gpsFields, sizeof(gpsFields), ",1,%.6f,%.6f,%.1f,%u",
        gps.location.lat(), gps.location.lng(),
        gps.altitude.isValid() ? gps.altitude.meters() : 0.0,
        gps.satellites.isValid() ? gps.satellites.value() : 0);
    } else {
      snprintf(gpsFields, sizeof(gpsFields), ",0,0,0,0,0");
    }

    snprintf(loraPayload, sizeof(loraPayload), "%s%s", line, gpsFields);
  } else {
    snprintf(loraPayload, sizeof(loraPayload), "%s", line);
  }

  const int state = radio.transmit(loraPayload);
  if (state == RADIOLIB_ERR_NONE) {
    loraTxCount++;
    Serial.printf("LORA TX OK #%lu | %s\n",
                  (unsigned long)loraTxCount, loraPayload);
  } else {
    Serial.printf("LORA TX ERROR: %d | %s\n", state, loraPayload);
  }
}

void readControllerUART() {
  while (ControllerSerial.available()) {
    const char c = (char)ControllerSerial.read();
    if (c == '\r') continue;

    if (c == '\n') {
      uartBuffer[uartIndex] = '\0';
      if (uartIndex > 0) {
        Serial.printf("UART RX: %s\n", uartBuffer);
        forwardControllerLine(uartBuffer);
      }
      uartIndex = 0;
    } else if (uartIndex < sizeof(uartBuffer) - 1) {
      uartBuffer[uartIndex++] = c;
    } else {
      // Overflow: discard malformed line.
      uartIndex = 0;
      Serial.println("UART ERROR: line buffer overflow");
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\nHTIT-TRAKER TX - UART TO LORA SF7");

  pinMode(VEXT_CTRL, OUTPUT);
  digitalWrite(VEXT_CTRL, HIGH);
  delay(200);

  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  ControllerSerial.begin(CONTROLLER_BAUD, SERIAL_8N1,
                         CONTROLLER_RX, CONTROLLER_TX);

  radioSPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  radio.tcxoVoltage = RadioLibTCXOVoltage_t::Voltage3V3;
  radio.useRegulatorLDO = false;

  ConfigLoRa_t config = {};
  config.frequency = LORA_FREQUENCY;
  config.bandwidth = LORA_BANDWIDTH;
  config.spreadingFactor = LORA_SPREADING_FACTOR;
  config.codingRate = LORA_CODING_RATE;
  config.syncWord = LORA_SYNC_WORD;
  config.power = LORA_POWER;
  config.preambleLength = LORA_PREAMBLE;

  const int state = radio.begin(config);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("Radio init gagal: %d\n", state);
    while (true) delay(1000);
  }

  Serial.println("Radio siap.");
  Serial.println("Frequency: 923.2 MHz | BW: 125 kHz | SF: 7 | CR: 4/8");
  Serial.println("Menunggu paket dari Sensor Controller...");
}

void loop() {
  updateGPS();
  readControllerUART();
}
