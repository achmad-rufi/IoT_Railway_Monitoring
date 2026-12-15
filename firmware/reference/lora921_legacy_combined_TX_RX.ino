#include <RadioLib.h>
#include <TinyGPSPlus.h>
#include <math.h>


// =====================================================
// PILIH MODE BOARD
// =====================================================

// Board TX:
// const bool IS_TX = true;

// Board RX:
const bool IS_TX = false;


// =====================================================
// PIN HELTEC WIRELESS TRACKER V1.2
// =====================================================

// SX1262
#define LORA_NSS    8
#define LORA_DIO1   14
#define LORA_RST    12
#define LORA_BUSY   13

// SPI SX1262
#define LORA_SCK    9
#define LORA_MISO   11
#define LORA_MOSI   10

// Power peripheral/radio
#define VEXT_CTRL   3

// GPS UC6580
#define GPS_RX_PIN  33
#define GPS_TX_PIN  34
#define GPS_BAUD    115200


// =====================================================
// KONFIGURASI LORA JANGKAUAN JAUH
// TX DAN RX HARUS SAMA
// =====================================================

// 923.2 MHz
#define LORA_FREQUENCY 923200000UL

// 125 kHz
#define LORA_BANDWIDTH 125000UL

// Prioritas jangkauan
#define LORA_SPREADING_FACTOR 12
#define LORA_CODING_RATE      8       // CR 4/8
#define LORA_SYNC_WORD        0x12
#define LORA_POWER            20      // dBm
#define LORA_PREAMBLE         12

// Interval pengiriman TX
#define TX_INTERVAL_MS        10000UL


// =====================================================
// OBJECT RADIO DAN GPS
// =====================================================

SPIClass radioSPI(FSPI);

SX1262 radio = new Module(
  LORA_NSS,
  LORA_DIO1,
  LORA_RST,
  LORA_BUSY,
  radioSPI
);

HardwareSerial gpsSerial(1);
TinyGPSPlus gps;


// =====================================================
// VARIABEL PROGRAM
// =====================================================

uint32_t txCounter = 0;
unsigned long lastTx = 0;

// Statistik RX
uint32_t receivedPackets = 0;
unsigned long lastPacketTime = 0;

// Nilai link terakhir
float lastRSSI = 0.0;
float lastSNR = 0.0;


// =====================================================
// MEMBACA GPS
// =====================================================

void updateGPS() {
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }
}


// =====================================================
// HITUNG JARAK RX-TX
// =====================================================

double calculateDistanceMeters(
  double lat1,
  double lon1,
  double lat2,
  double lon2
) {
  const double earthRadius = 6371000.0;
  const double degreeToRadian =
    0.017453292519943295;

  double dLat = (lat2 - lat1) * degreeToRadian;
  double dLon = (lon2 - lon1) * degreeToRadian;

  double a =
    sin(dLat / 2.0) *
    sin(dLat / 2.0) +

    cos(lat1 * degreeToRadian) *
    cos(lat2 * degreeToRadian) *

    sin(dLon / 2.0) *
    sin(dLon / 2.0);

  double c = 2.0 * atan2(
    sqrt(a),
    sqrt(1.0 - a)
  );

  return earthRadius * c;
}


// =====================================================
// PARSE PAYLOAD GPS DARI TX
//
// Format:
// GPS,sequence,latitude,longitude,altitude,satellites
//
// Contoh:
// GPS,12,-6.200123,106.816456,32.4,9
// =====================================================

bool parseGPSMessage(
  const String& message,
  uint32_t& sequence,
  double& latitude,
  double& longitude,
  double& altitude,
  uint32_t& satellites
) {
  int p1 = message.indexOf(',');
  int p2 = message.indexOf(',', p1 + 1);
  int p3 = message.indexOf(',', p2 + 1);
  int p4 = message.indexOf(',', p3 + 1);
  int p5 = message.indexOf(',', p4 + 1);

  if (
    p1 < 0 ||
    p2 < 0 ||
    p3 < 0 ||
    p4 < 0 ||
    p5 < 0
  ) {
    return false;
  }

  String packetType = message.substring(0, p1);

  if (packetType != "GPS") {
    return false;
  }

  String sequenceText = message.substring(
    p1 + 1,
    p2
  );

String latitudeText = message.substring(
    p2 + 1,
    p3
  );

  String longitudeText = message.substring(
    p3 + 1,
    p4
  );

  String altitudeText = message.substring(
    p4 + 1,
    p5
  );

  String satelliteText = message.substring(
    p5 + 1
  );

  if (
    latitudeText == "NOFIX" ||
    longitudeText == "NOFIX" ||
    altitudeText == "NOFIX"
  ) {
    return false;
  }

  sequence = sequenceText.toInt();
  latitude = latitudeText.toDouble();
  longitude = longitudeText.toDouble();
  altitude = altitudeText.toDouble();
  satellites = satelliteText.toInt();

  return true;
}


// =====================================================
// SETUP
// =====================================================

void setup() {
  Serial.begin(115200);
  delay(2000);

  // Aktifkan VEXT
  pinMode(VEXT_CTRL, OUTPUT);
  digitalWrite(VEXT_CTRL, HIGH);
  delay(200);

  // GPS
  gpsSerial.begin(
    GPS_BAUD,
    SERIAL_8N1,
    GPS_RX_PIN,
    GPS_TX_PIN
  );

  // SPI radio
  radioSPI.begin(
    LORA_SCK,
    LORA_MISO,
    LORA_MOSI,
    LORA_NSS
  );

  // TCXO SX1262
  radio.tcxoVoltage =
    RadioLibTCXOVoltage_t::Voltage3V3;

  // Gunakan regulator LDO
  radio.useRegulatorLDO = false;

  // RadioLib 8
  ConfigLoRa_t config = {};

  config.frequency = LORA_FREQUENCY;
  config.bandwidth = LORA_BANDWIDTH;
  config.spreadingFactor = LORA_SPREADING_FACTOR;
  config.codingRate = LORA_CODING_RATE;
  config.syncWord = LORA_SYNC_WORD;
  config.power = LORA_POWER;
  config.preambleLength = LORA_PREAMBLE;

  int state = radio.begin(config);

  // TX tidak menampilkan status normal.
  // Hanya error radio yang ditampilkan.
  if (state != RADIOLIB_ERR_NONE) {
    Serial.print("Radio init gagal: ");
    Serial.println(state);

    while (true) {
      delay(1000);
    }
  }

  // Seluruh informasi utama hanya ditampilkan pada RX
  if (!IS_TX) {
    Serial.println();
    Serial.println("======================================");
    Serial.println("HTIT Tracker v1.2 - LoRa GPS P2P");
    Serial.println("======================================");
    Serial.println("Mode: RX");
    Serial.println();

    Serial.print("Frequency : ");
    Serial.print(LORA_FREQUENCY / 1000000.0, 3);
    Serial.println(" MHz");

    Serial.print("Bandwidth : ");
    Serial.print(LORA_BANDWIDTH / 1000.0, 1);
    Serial.println(" kHz");

    Serial.print("SF        : ");
    Serial.println(LORA_SPREADING_FACTOR);

    Serial.print("CR        : 4/");
    Serial.println(LORA_CODING_RATE);

    Serial.print("TX power  : ");
    Serial.print(LORA_POWER);
    Serial.println(" dBm");

    Serial.print("Preamble  : ");
    Serial.println(LORA_PREAMBLE);

    Serial.println();
    Serial.println("Menunggu GPS RX dan paket TX...");
  }
}


// =====================================================
// LOOP
// =====================================================

void loop() {
  // GPS tetap diproses sebelum aktivitas radio
  updateGPS();


  // ===================================================
  // MODE TX
  // TX HANYA MENGIRIM PAYLOAD
  // ===================================================

  if (IS_TX) {
    if (millis() - lastTx < TX_INTERVAL_MS) {
      delay(10);
      return;
    }

    lastTx = millis();

    String message;

    if (gps.location.isValid()) {
      message =
        "GPS," +
        String(txCounter++) + "," +
        String(gps.location.lat(), 6) + "," +
        String(gps.location.lng(), 6) + "," +
        String(gps.altitude.meters(), 1) + "," +
        String(gps.satellites.value());
    } else {
      message =
        "GPS," +
        String(txCounter++) +
        ",NOFIX,NOFIX,NOFIX,0";
    }

    int state = radio.transmit(message);

    // TX hanya menampilkan error jika gagal
    if (state != RADIOLIB_ERR_NONE) {
      Serial.print("TX gagal: ");
      Serial.println(state);
    }
  }


  // ===================================================
  // MODE RX
  // SEMUA INFORMASI DITAMPILKAN DI SINI
  // ===================================================

  else {
    String receivedMessage;

int state = radio.receive(receivedMessage);

    // Proses GPS RX setelah radio selesai menerima
    updateGPS();

    if (state == RADIOLIB_ERR_NONE) {
      receivedPackets++;
      lastPacketTime = millis();

      // RSSI dan SNR paket yang baru diterima
      lastRSSI = radio.getRSSI();
      lastSNR = radio.getSNR();

      Serial.println();
      Serial.println();
      Serial.println("======================================");
      Serial.println("           DATA LINK PADA RX");
      Serial.println("======================================");

      Serial.print("Payload diterima: ");
      Serial.println(receivedMessage);

      Serial.println();
      Serial.println("STATUS RADIO:");

      Serial.print("RSSI          : ");
      Serial.print(lastRSSI, 2);
      Serial.println(" dBm");

      Serial.print("SNR           : ");
      Serial.print(lastSNR, 2);
      Serial.println(" dB");

      Serial.print("Packet count  : ");
      Serial.println(receivedPackets);

      uint32_t sequence = 0;
      double txLatitude = 0.0;
      double txLongitude = 0.0;
      double txAltitude = 0.0;
      uint32_t txSatellites = 0;

      bool validGPS = parseGPSMessage(
        receivedMessage,
        sequence,
        txLatitude,
        txLongitude,
        txAltitude,
        txSatellites
      );

      if (validGPS) {
        Serial.println();
        Serial.println("GPS TX:");

        Serial.print("Sequence      : ");
        Serial.println(sequence);

        Serial.print("Latitude TX   : ");
        Serial.println(txLatitude, 6);

        Serial.print("Longitude TX  : ");
        Serial.println(txLongitude, 6);

        Serial.print("Altitude TX   : ");
        Serial.print(txAltitude, 1);
        Serial.println(" m");

        Serial.print("Satellites TX : ");
        Serial.println(txSatellites);

        if (gps.location.isValid()) {
          double rxLatitude = gps.location.lat();
          double rxLongitude = gps.location.lng();

          double distanceMeters =
            calculateDistanceMeters(
              rxLatitude,
              rxLongitude,
              txLatitude,
              txLongitude
            );

          Serial.println();
          Serial.println("GPS RX:");

          Serial.print("Latitude RX   : ");
          Serial.println(rxLatitude, 6);

          Serial.print("Longitude RX  : ");
          Serial.println(rxLongitude, 6);

          Serial.print("Altitude RX   : ");
          Serial.print(gps.altitude.meters(), 1);
          Serial.println(" m");

          Serial.print("Satellites RX : ");
          Serial.println(gps.satellites.value());

          Serial.println();
          Serial.println("HASIL PENGUKURAN JARAK:");

          Serial.print("Jarak RX-TX   : ");

          if (distanceMeters < 1000.0) {
            Serial.print(distanceMeters, 1);
            Serial.println(" meter");
          } else {
            Serial.print(distanceMeters / 1000.0, 3);
            Serial.println(" km");
          }
        } else {
          Serial.println();
          Serial.println("GPS RX belum mendapatkan fix.");
          Serial.println("Jarak RX-TX belum dapat dihitung.");
        }
      } else {
        Serial.println();
        Serial.println("Payload GPS TX tidak valid");
        Serial.println("Jarak RX-TX belum dapat dihitung.");
      }

      Serial.println();
      Serial.println("======================================");
    }

    else if (state == RADIOLIB_ERR_RX_TIMEOUT) {
      Serial.println();
      Serial.println("RX timeout - belum ada paket baru");

      if (receivedPackets > 0) {
        Serial.print("RSSI terakhir : ");
        Serial.print(lastRSSI, 2);
        Serial.println(" dBm");

        Serial.print("SNR terakhir  : ");
        Serial.print(lastSNR, 2);
        Serial.println(" dB");

        Serial.print("Paket terakhir ");
        Serial.print(
          (millis() - lastPacketTime) / 1000
        );
        Serial.println(" detik lalu");
      }
    }

    else {
      Serial.print("RX gagal, kode: ");
      Serial.println(state);
}
  }
}
