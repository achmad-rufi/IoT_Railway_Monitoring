#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <RTClib.h>
#include <esp_timer.h>
#include <math.h>

// =====================================================
// ESP32-S3 SENSOR CONTROLLER
// Sampling 100 ms, agregasi 50 sampel, UART tiap ~5 s
// =====================================================

#define SENSOR1_PIN 6
#define SENSOR2_PIN 7

#define RTC_SDA 4
#define RTC_SCL 5

#define SD_CS   10
#define SD_MOSI 11
#define SD_SCK  12
#define SD_MISO 9

#define UART_TX 16
#define UART_RX 17
#define UART_BAUD 115200

#define BUTTON_PIN 15

#define SIMULATION_MODE true

const uint32_t SAMPLE_INTERVAL_MS = 100;
const uint16_t SAMPLES_PER_PACKET = 50;
const uint32_t DEBOUNCE_MS = 30;

const float SG1_AMPLITUDE = 1000.0f;
const float SG2_AMPLITUDE = 700.0f;
const float SG1_FREQUENCY = 0.5f;
const float SG2_FREQUENCY = 0.5f;
const float SG1_PHASE = 0.0f;
const float SG2_PHASE = 1.5707963f;

RTC_DS3231 rtc;
HardwareSerial LoRaSerial(1);
File dataFile;

bool rtcReady = false;
bool sdReady = false;
bool measurementActive = false;

bool buttonStableState = HIGH;
bool buttonLastReading = HIGH;
uint32_t buttonLastChangeMs = 0;

uint32_t testID = 0;
uint32_t sampleSequence = 0;
uint32_t packetSequence = 0;
uint32_t lastFlushSequence = 0;

uint64_t sessionStartUs = 0;
uint64_t sessionStartEpochMs = 0;
uint64_t nextSampleUs = 0;

uint16_t aggregateCount = 0;
uint64_t aggregateFirstTimestamp = 0;
uint64_t aggregateLastTimestamp = 0;
float sumSG1 = 0.0f;
float sumSG2 = 0.0f;
float minSG1 = 0.0f;
float maxSG1 = 0.0f;
float minSG2 = 0.0f;
float maxSG2 = 0.0f;

char fileName[64];

uint64_t timestampForSample(uint64_t sampleUs) {
  return sessionStartEpochMs + (sampleUs - sessionStartUs) / 1000ULL;
}

float generateSG1(float t) {
  return SG1_AMPLITUDE * sinf(2.0f * PI * SG1_FREQUENCY * t + SG1_PHASE);
}

float generateSG2(float t) {
  return SG2_AMPLITUDE * sinf(2.0f * PI * SG2_FREQUENCY * t + SG2_PHASE);
}

void readSensors(float &sg1, float &sg2, float elapsedSeconds) {
  if (SIMULATION_MODE) {
    sg1 = generateSG1(elapsedSeconds);
    sg2 = generateSG2(elapsedSeconds);
  } else {
    sg1 = (float)analogRead(SENSOR1_PIN);
    sg2 = (float)analogRead(SENSOR2_PIN);
  }
}

void sendControlPacket(char type) {
  char packet[100];
  uint64_t ts = sessionStartEpochMs;
  if (measurementActive) {
    ts = sessionStartEpochMs +
         (esp_timer_get_time() - sessionStartUs) / 1000ULL;
  }
  snprintf(packet, sizeof(packet), "%c,%lu,%llu\n",
           type, (unsigned long)testID,
           (unsigned long long)ts);
  LoRaSerial.print(packet);
  Serial.print("UART CONTROL: ");
  Serial.print(packet);
}

void saveCSV(uint32_t seq, uint64_t ts, float sg1, float sg2) {
  if (!sdReady || !dataFile) return;

  dataFile.printf("%lu,%lu,%llu,%.2f,%.2f\n",
                  (unsigned long)testID,
                  (unsigned long)seq,
                  (unsigned long long)ts,
                  sg1, sg2);

  if (seq - lastFlushSequence >= 10) {
    dataFile.flush();
    lastFlushSequence = seq;
  }
}

void openCSVFile() {
  if (!sdReady) {
    Serial.println("MicroSD tidak tersedia; logging dilewati.");
    return;
  }

  snprintf(fileName, sizeof(fileName), "/test_%lu_%lu.csv",
           (unsigned long)testID, (unsigned long)millis());
  dataFile = SD.open(fileName, FILE_WRITE);
  if (!dataFile) {
    Serial.println("Gagal membuat file CSV.");
    return;
  }

  dataFile.println("TestID,SampleSequence,Timestamp_ms,SG1,SG2");
  dataFile.flush();
  Serial.print("CSV: ");
  Serial.println(fileName);
}

void resetAggregate() {
  aggregateCount = 0;
  sumSG1 = 0.0f;
  sumSG2 = 0.0f;
  minSG1 = 0.0f;
  maxSG1 = 0.0f;
  minSG2 = 0.0f;
  maxSG2 = 0.0f;
  aggregateFirstTimestamp = 0;
  aggregateLastTimestamp = 0;
}

void transmitAggregate() {
  if (aggregateCount == 0) return;

  const float avg1 = sumSG1 / aggregateCount;
  const float avg2 = sumSG2 / aggregateCount;

  char packet[240];
  snprintf(packet, sizeof(packet),
    "D,%lu,%lu,%u,%llu,%llu,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",
    (unsigned long)testID,
    (unsigned long)(++packetSequence),
    (unsigned int)aggregateCount,
    (unsigned long long)aggregateFirstTimestamp,
    (unsigned long long)aggregateLastTimestamp,
    avg1, minSG1, maxSG1,
    avg2, minSG2, maxSG2);

  LoRaSerial.print(packet);
  Serial.print("UART AGGREGATE: ");
  Serial.print(packet);

  resetAggregate();
}

void addSampleToAggregate(float sg1, float sg2, uint64_t ts) {
  if (aggregateCount == 0) {
    aggregateFirstTimestamp = ts;
    minSG1 = maxSG1 = sg1;
    minSG2 = maxSG2 = sg2;
  } else {
    if (sg1 < minSG1) minSG1 = sg1;
    if (sg1 > maxSG1) maxSG1 = sg1;
    if (sg2 < minSG2) minSG2 = sg2;
    if (sg2 > maxSG2) maxSG2 = sg2;
  }

  aggregateLastTimestamp = ts;
  sumSG1 += sg1;
  sumSG2 += sg2;
  aggregateCount++;

  if (aggregateCount >= SAMPLES_PER_PACKET) {
    transmitAggregate();
  }
}

void startMeasurement() {
  if (!rtcReady) {
    Serial.println("RTC belum siap. Pengukuran dibatalkan.");
    return;
  }

  DateTime now = rtc.now();
  sessionStartEpochMs = (uint64_t)now.unixtime() * 1000ULL;
  sessionStartUs = esp_timer_get_time();
  nextSampleUs = sessionStartUs;

  testID = now.unixtime();
  sampleSequence = 0;
  packetSequence = 0;
  lastFlushSequence = 0;
  resetAggregate();
  measurementActive = true;

  openCSVFile();
  Serial.println("MEASUREMENT START");
  Serial.printf("TestID: %lu | Sampling: 100 ms | Aggregate: %u samples\n",
                (unsigned long)testID, SAMPLES_PER_PACKET);
  sendControlPacket('S');
}

void stopMeasurement() {
  if (!measurementActive) return;

  // Kirim sisa sampel sebagai paket parsial jika belum mencapai 50.
  transmitAggregate();
  sendControlPacket('E');
  measurementActive = false;

  if (dataFile) {
    dataFile.flush();
    dataFile.close();
    Serial.println("File CSV ditutup.");
  }

  Serial.printf("MEASUREMENT STOP | Total sampel: %lu | Paket data: %lu\n",
                (unsigned long)sampleSequence,
                (unsigned long)packetSequence);
}

void processSampling() {
  if (!measurementActive) return;

  uint64_t nowUs = esp_timer_get_time();
  if (nowUs < nextSampleUs) return;

  // Satu sampel per pemanggilan loop. Jika proses SD terlambat,
  // jadwal berikutnya digeser agar tidak membuat burst sampel palsu.
  const uint64_t sampleUs = nowUs;
  const float elapsedSeconds =
      (sampleUs - sessionStartUs) / 1000000.0f;

  float sg1, sg2;
  readSensors(sg1, sg2, elapsedSeconds);

  const uint64_t ts = timestampForSample(sampleUs);
  sampleSequence++;

  saveCSV(sampleSequence, ts, sg1, sg2);
  addSampleToAggregate(sg1, sg2, ts);

  Serial.printf("SAMPLE %lu | SG1 %.2f | SG2 %.2f | AGG %u/50\n",
                (unsigned long)sampleSequence, sg1, sg2, aggregateCount);

  nextSampleUs = sampleUs + (uint64_t)SAMPLE_INTERVAL_MS * 1000ULL;
}

void processButton() {
  bool reading = digitalRead(BUTTON_PIN);
  if (reading != buttonLastReading) {
    buttonLastChangeMs = millis();
    buttonLastReading = reading;
  }

  if (millis() - buttonLastChangeMs >= DEBOUNCE_MS &&
      reading != buttonStableState) {
    buttonStableState = reading;
    if (buttonStableState == LOW) {
      if (!measurementActive) startMeasurement();
    } else {
      if (measurementActive) stopMeasurement();
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nESP32-S3 SENSOR CONTROLLER - AGGREGATION TEST");

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  buttonStableState = digitalRead(BUTTON_PIN);
  buttonLastReading = buttonStableState;

  LoRaSerial.begin(UART_BAUD, SERIAL_8N1, UART_RX, UART_TX);
  analogReadResolution(12);

  Wire.begin(RTC_SDA, RTC_SCL);
  rtcReady = rtc.begin();
  if (rtcReady) {
    Serial.println("RTC DS3231 terdeteksi.");
    if (rtc.lostPower()) {
      Serial.println("RTC kehilangan daya; atur waktu berdasarkan waktu kompilasi.");
      rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    }
  } else {
    Serial.println("ERROR: RTC tidak ditemukan.");
  }

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  sdReady = SD.begin(SD_CS, SPI, 10000000);
  Serial.println(sdReady ? "MicroSD berhasil diinisialisasi." :
                           "WARNING: MicroSD gagal; UART tetap berjalan.");
  Serial.println("Tekan dan tahan tombol GPIO15 untuk mulai; lepaskan untuk berhenti.");
}

void loop() {
  processButton();
  processSampling();
}
