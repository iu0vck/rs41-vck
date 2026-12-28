/*
RS41-VCK - Oversimplified version of RS41-NFW firmware, to be used mainly for beacon projects and full-on APRS weather stations.
Also, lower battery consumption (for beacon use) and longer life time. This is a fork of RS41-NFW, with the original license(s) kept.

Version v.1 - 28/12/26

All code and dependencies used or modified here that don't origin from me are described in code comments and repo details.
https://github.com/Nevvman18/rs41-nfw

-------------------------------------------------------------------------------
 LICENSING (see LICENSING.md for the full text and the authoritative file list)

 The firmware is licensed GNU GPL-3.0, WITH one addition by the author:
 a linking / combination exception (GPL-3.0 sec. 7) that permits combining the
 GPL code with the Source-Available Modules described below and distributing the
 resulting firmware binary.

 Source-Available Modules - NOT licensed under the GPL. These cover the sensor
 boom acquisition/calibration, the sensor-boom / humidity-module heating control,
 and the GPS readout / NFW intelligent-GPS code. They are marked in-source with an
 "[RS41-NFW-SA]" banner directly above each function, and are released under the
 RS41-NFW Source-Available License (LICENSE.source-available): you may read, build
 and use them for personal/non-commercial purposes, but not sell them or
 redistribute modified closed versions.

 RS41-NFW is inspired by the RS41ng project but does not reuse code originating
 from it; the hardware sequences are implemented from the manufacturer datasheets.
 gps.h/gps.cpp is a native u-blox UBX driver written for RS41-NFW (it replaced
 the former TinyGPS++ NMEA parser). Bundled third-party code keeps its own
 license.

 Copyright: RS41-NFW code and Source-Available Modules (c) Franek Łada
 (nevvman, SP5FRA); RS41-VCK modifications (c) Lorenzo IU0VCK.
-------------------------------------------------------------------------------
*/

#define NFW_VERSION "RS41-VCK v.1def"

#include <SPI.h>
#include "gps.h"
#include "clock_sync.h"

UbxGnss gps;

#include <HardwareTimer.h>

#include "CONFIG.h"

constexpr uint16_t ledBootGreenMs    = 1000;
constexpr uint16_t ledFixFlashStepMs = 100;
constexpr uint16_t ledMinimalFlashMs = 150;
constexpr uint16_t ledAliveBlinkMs   = 40;
constexpr uint16_t ledAliveIntervalMs= 10000;

#define THERMISTOR_R25 10000
#define THERMISTOR_B   3900

constexpr float cpuTempSensorVoltageAt25degC = 1.424;

#define RTTY_RADIO_MARK_OFFSET  0x03
#define RTTY_RADIO_SPACE_OFFSET 0x01

float pressureKalmanError    = 3;
float pressureKalmanQ        = 2;
float pressureKalmanEst      = 1013.25;
float pressureKalmanErrorEst = 3;
float humidityKalmanError    = 2;
float humidityKalmanQ        = 5;
float humidityKalmanEst      = 5;
float humidityKalmanErrorEst = 2;

float mainTemperatureCorrectionC      = 0;
float extHeaterTemperatureCorrectionC = 0;
float zeroHumidityCapacitance         = 0;
float maxHumidityCapacitance          = 0;
float humidityCapacitanceRangeDelta   = 6;
bool  humidityCalibrationDebug        = false;

constexpr bool humidityModuleEnable          = true;
constexpr bool zeroHumidityCalibration       = true;
constexpr bool factoryTemperatureCheck       = true;
constexpr bool factoryHumidityCheck          = true;
constexpr bool autoTemperatureCalibration    = true;
constexpr uint8_t autoTemperatureCalibrationMethod = 1;
constexpr float  environmentStartupAirTemperature   = 24;
constexpr bool autoHumidityModuleTemperatureCorrection = true;
constexpr bool reconditioningEnabled                = true;

constexpr uint8_t pressureMode = 1;
constexpr float   seaLevelPressure = 1013.25f;

constexpr uint8_t  gpsUpdateRateHz    = 2;
constexpr bool     ubloxGpsAirborneMode = true;
constexpr uint8_t  gpsDynamicModel    = 6;
constexpr uint8_t  gpsSecondaryGnss   = 0;
constexpr bool     gpsSbasEnable      = true;
constexpr bool     gpsQzssEnable      = false;
constexpr bool     gpsAssistNowAutonomous    = true;
constexpr bool     gpsSpoofingDetection       = true;
constexpr uint8_t  gpsTrackingProfile         = 0;
constexpr bool     simultaneousGnssSetup      = true;
constexpr bool     m10ConstellationOptimization = false;
constexpr bool     m10AggressiveOpt             = false;
constexpr bool     m10CyclicTracking            = false;
constexpr uint8_t  m10CyclicPeriodSec           = 10;
constexpr bool     m10SuperS                    = true;
constexpr unsigned long gpsTimeoutWatchdog = 900000;
constexpr unsigned long radioSilenceDuration = 120000;
constexpr uint8_t  gpsSatsWarnValue   = 4;
constexpr bool     improvedGpsPerformance = true;
constexpr unsigned long improvedGpsHoldAfterFix = 20000;
constexpr unsigned long gpsPowerSaveDebounce    = 60000;

#define SYSTEM_RESET_PERIOD (7UL * 24UL * 60UL * 60UL * 1000UL)

constexpr char aprsDest[] = "APRVCK";
constexpr char aprsSymbolTable = '/';

static void sch_tickTime();
static unsigned long sch_nextSlot(unsigned long nowMs, uint16_t periodSec);
static void sch_syncGps(bool smallOnly);
static void beaconIdleStep();
static uint8_t rpm411Transfer(uint8_t value);
static bool rpm411Request(uint8_t command, uint16_t parameter, void *data, uint8_t n);
static void rpm411SetError(bool error);
static float rpm411Polynomial(const uint8_t *groups, float ratio, float t);

#ifdef RSM4x4
bool rsm4x2 = false;
bool rsm4x4 = true;
#define RED_LED_PIN PC8
#define GREEN_LED_PIN PC7

#define PSU_SHUTDOWN_PIN PA9
#define VBAT_PIN PA5
#define VBTN_PIN PA6

#define MOSI_RADIO_SPI PB15
#define MISO_RADIO_SPI PB14
#define SCK_RADIO_SPI PB13
#define CS_RADIO_SPI PC13
#define HEAT_REF PC6
bool heaterPinControlAvail = true;
#define REF_THERM PB1
#define PULLUP_TM PB12
#define PULLUP_HYG PA2
#define SPST1 PB3
#define SPST2 PA3
#define SPST3 PC14
#define SPST4 PC15
#define SPDT1 PC10
#define SPDT2 PC11
#define SPDT3 PC12
#define MEAS_OUT PA1
#define HEAT_HUM1 PA7
#define HEAT_HUM2 PB8
#define GPS_RESET_PIN PB9
#define CS_SPI PB2

#define SI4032_CLOCK 26.0

#define aprsSpaceTime 201
#define aprsMarkTime 400

SPIClass SPI_2(PB15, PB14, PB13);
HardwareSerial gpsSerial(PB7, PB6);
int gpsBaudRate = 38400;

#elif defined(RSM4x2)
bool rsm4x2 = true;
bool rsm4x4 = false;
#define RED_LED_PIN PB8
#define GREEN_LED_PIN PB7

#define PSU_SHUTDOWN_PIN PA12
#define VBAT_PIN PA5
#define VBTN_PIN PA6

#define MOSI_RADIO_SPI PB15
#define MISO_RADIO_SPI PB14
#define SCK_RADIO_SPI PB13
#define CS_RADIO_SPI PC13
#define HEAT_REF 0
bool heaterPinControlAvail = false;
#define REF_THERM PB1
#define PULLUP_TM PB12
#define PULLUP_HYG PA2
#define SPST1 PB6
#define SPST2 PA3
#define SPST3 PC14
#define SPST4 PC15
#define SPDT1 PB3
#define SPDT2 PB4
#define SPDT3 PB5
#define MEAS_OUT PA1
#define HEAT_HUM1 PA7
#define HEAT_HUM2 PB9
#define GPS_RESET_PIN PA15
#define CS_SPI PB2

#define SI4032_CLOCK 26.0

#define aprsSpaceTime 190
#define aprsMarkTime 394

SPIClass SPI_2(PB15, PB14, PB13);
HardwareSerial gpsSerial(PA10, PA9);
int gpsBaudRate = 9600;

#else
#error "Please define the PCB model!"
#endif

HardwareSerial xdataSerial(PB11, PB10);


uint8_t btnCounter = 0;
uint8_t bufPacketLength = 64;
float batVFactor = 1.0;
String rttyMsg;
String morseMsg;
uint8_t gpsHours;
uint8_t gpsMinutes;
uint8_t gpsSeconds;
uint8_t gpsSats;
float gpsHdop;
bool err = false;
bool ok = true;
bool gpsFixWarn = false;
float lastGpsAlt;
unsigned long lastGpsAltMillisTime = 1;
float vVCalc;
bool gpsAltFresh = false;
bool gpsTimeoutCounterActive = false;
unsigned long gpsTimerBegin = 0;
int currentGPSPowerMode = 0;
unsigned long lastPowerSaveChange = 0;
bool gpsPowerModeInitialized = false;
unsigned int rttyFrameCounter = 0;
unsigned int gpsResetCounter = 0;
uint16_t gpsCfgNakCount = 0;
bool cancelGpsImprovement = false;
int8_t currentM10IntelligentMode = 1;

float mainTemperatureFrequency;
float mainTemperaturePeriod;
float mainTemperatureResistance;
float mainTemperatureValue;
float extHeaterTemperatureFrequency;
float extHeaterTemperatureResistance;
float extHeaterTemperatureValue;
float humidityFrequency;
float zeroHumidityFrequency;
float maxHumidityFrequency;
uint16_t humidityRangeDelta = 850;
float refCapHighFrequency;
float refCapLowFrequency;
float humidityCapacitance;
uint16_t humidityValue;
float pressureValue = 1013.25f;
bool  pressureSensorPresent = true;
float tempSensorBoomCalibrationFactor = 0;
bool sensorBoomMainTempError = false;
bool sensorBoomHumidityModuleError = false;
bool sensorBoomFault = false;
bool _hrdStopRequested = false;
bool calibrationError = false;
int referenceHeaterStatus = 0;


bool aprsTone = 0;
char aprsWxMsg[160];
char aprsBitStuffingCounter = 0;
unsigned short aprsCrc = 0xffff;
bool          aprsPrepared = false;
unsigned long aprsPreparedAtMs = 0;

unsigned long sch_sysMs    = 0;
unsigned long sch_lastMillis = 0;
bool          sch_gpsSynced  = false;
bool          sch_everSeeded = false;

unsigned long sch_nextAprsMs    = 0;
unsigned long sch_nextRttyMs    = 0;
unsigned long sch_nextMorseMs   = 0;

unsigned long sch_lastTxHw[3] = {0, 0, 0};

unsigned long sch_lastSensorBoom = 0;
unsigned long sch_lastPressure   = 0;
unsigned long sch_lastInterface  = 0;
unsigned long sch_lastGps        = 0;

#define FAST_TX_MIN_SYNC_SECONDS 5
bool          fastTxMode    = false;

bool sch_idleSleeping = false;
unsigned long fastTxDelayMs = 0;

#ifdef RSM4x4
uint8_t ubxCfgValSet_enableSuperS[] = {
  0xB5, 0x62, 0x06, 0x8A, 0x09, 0x00, 0x00, 0x01, 0x00, 0x00, 0xD6, 0x00, 0x11, 0x20, 0xFF, 0xA0, 0xD1
};
#endif

uint8_t ubxCfgNav5_dynmodel6[] = {
  0xB5, 0x62, 0x06, 0x24, 0x24, 0x00, 0xFF, 0xFF,
  0x06, 0x03, 0x00, 0x00, 0x00, 0x00, 0x10, 0x27,
  0x00, 0x00, 0x05, 0x00, 0xFA, 0x00, 0xFA, 0x00,
  0x64, 0x00, 0x2C, 0x01, 0x00, 0x00, 0x00, 0x00,
  0x10, 0x27, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x4D, 0xDB
};

uint8_t ubxCfgNav5_maxPerformance[] = {
  0xB5, 0x62, 0x06, 0x11, 0x02, 0x00,
  0x08, 0x00,
  0x21, 0x91
};

uint8_t ubxCfgNav5_powerSave[] = {
  0xB5, 0x62, 0x06, 0x11, 0x02, 0x00,
  0x08, 0x01,
  0x22, 0x92
};

const char* MorseTable[37] = {
  ".-",
  "-...",
  "-.-.",
  "-..",
  ".",
  "..-.",
  "--.",
  "....",
  "..",
  ".---",
  "-.-",
  ".-..",
  "--",
  "-.",
  "---",
  ".--.",
  "--.-",
  ".-.",
  "...",
  "-",
  "..-",
  "...-",
  ".--",
  "-..-",
  "-.--",
  "--..",
  "-----",
  ".----",
  "..---",
  "...--",
  "....-",
  ".....",
  "-....",
  "--...",
  "---..",
  "----.",
  " "
};



static float   rpm411Coefficients[18];
static uint8_t rpm411CoefficientCount = 0;
static uint8_t rpm411Attempts = 0;

static const uint8_t rpm411Groups[4] = {6, 6, 4, 1}, rpm411ModuleGroups[4] = {6, 4, 4, 3};

bool rpm411Error = false;
bool rpm411FrameValid = false;
bool rpm411ExternalClock = false;
float rpm411Pressure = 0.0;
float rpm411InternalTemperature = 0.0;

void initSi4032(void) {
  writeRegister(0x06, 0x00);
  writeRegister(0x07, 0x01);
  writeRegister(0x09, 0x7F);
  writeRegister(0x0A, 0x05);
  writeRegister(0x0B, 0xF4);
  writeRegister(0x0C, 0xEF);
  writeRegister(0x0D, 0x00);
  writeRegister(0x0E, 0x00);
  writeRegister(0x0F, 0x80);
  writeRegister(0x10, 0x00);
  writeRegister(0x12, 0x20);
  writeRegister(0x13, 0x00);
  writeRegister(0x70, 0x20);
  writeRegister(0x1C, 0x1D);
  writeRegister(0x1D, 0x40);
  writeRegister(0x20, 0xA1);
  writeRegister(0x21, 0x20);
  writeRegister(0x22, 0x4E);
  writeRegister(0x23, 0xA5);
  writeRegister(0x24, 0x00);
  writeRegister(0x25, 0x0A);
  writeRegister(0x2C, 0x00);
  writeRegister(0x2D, 0x00);
  writeRegister(0x2E, 0x00);
  writeRegister(0x6E, 0x27);
  writeRegister(0x6F, 0x52);
  writeRegister(0x30, 0x8C);
  writeRegister(0x32, 0xFF);
  writeRegister(0x33, 0x42);
  writeRegister(0x34, 64);
  writeRegister(0x35, 0x20);
  writeRegister(0x36, 0x2D);
  writeRegister(0x37, 0xD4);
  writeRegister(0x3A, 's');
  writeRegister(0x3B, 'o');
  writeRegister(0x3C, 'n');
  writeRegister(0x3D, 'g');
  writeRegister(0x3E, bufPacketLength);
  writeRegister(0x3F, 's');
  writeRegister(0x40, 'o');
  writeRegister(0x41, 'n');
  writeRegister(0x42, 'g');
  writeRegister(0x43, 0xFF);
  writeRegister(0x44, 0xFF);
  writeRegister(0x45, 0xFF);
  writeRegister(0x46, 0xFF);
  writeRegister(0x56, 0x01);
  writeRegister(0x6D, 0x07);
  writeRegister(0x79, 0x00);
  writeRegister(0x7A, 0x00);
  writeRegister(0x72, 0x08);
  writeRegister(0x73, 0x00);
  writeRegister(0x74, 0x00);
  writeRegister(0x75, 0x21);
  writeRegister(0x76, 0x18);
  writeRegister(0x77, 0x0A);
  writeRegister(0x5A, 0x7F);
  writeRegister(0x59, 0x40);
  writeRegister(0x58, 0x80);
  writeRegister(0x6A, 0x0B);
  writeRegister(0x68, 0x04);
  writeRegister(0x1F, 0x03);
}

volatile bool radioTxActive = false;
volatile bool ledPinsReady = false;
volatile bool ledFixFlashActive = false;
volatile uint32_t ledFixFlashStartMs = 0;
enum : uint8_t { LED_MODE_MINIMAL = 0, LED_MODE_NORMAL = 1, LED_MODE_FULL = 2 };
volatile bool ledTxFlashActive = false;
volatile uint32_t ledTxFlashStartMs = 0;
volatile bool ledAliveActive = false;
volatile bool ledTxOn = false;
volatile bool ledSearchingGps = false;
volatile bool txIsMorse = false;
void updateStatusLeds();
void redLed();
void greenLed();
void orangeLed();
void bothLedOff();
int readAvgIntTemp();
float internalTemperatureCalibrated();
void interfaceHandler();
void pressureHandler();
void xdataCmdDrain();
void initRPM411(uint8_t attempts);
void readRPM411();
float kalmanFilter(float measurement, float &est, float &err_est, float err_meas, float q);
void sensorBoomHandler();
void powerHandler();
void autoResetHandler();
void hardwarePowerShutdown();
void buttonHandler();
uint16_t rttyCrc16Checksum(unsigned char* string, unsigned int len);

void radioEnableTx() {
  const bool wasActive = radioTxActive;
  radioTxActive = true;
  writeRegister(0x07, 0x4B);
  if (ledMode == LED_MODE_MINIMAL) {
    if (!wasActive && !txIsMorse) {
      redLed();
      ledTxFlashStartMs = millis();
      ledTxFlashActive = true;
    }
  } else {
    ledTxOn = true;
    if (!ledAliveActive) redLed();
  }
}

void radioInhibitTx() {
  writeRegister(0x07, 0x43);
  ledTxOn = false;
  if (ledMode != LED_MODE_MINIMAL) bothLedOff();
}

void radioDisableTx() {
  radioTxActive = false;
  writeRegister(0x07, 0x00);
  ledTxOn = false;
  if (ledMode != LED_MODE_MINIMAL) bothLedOff();
}

void writeRegister(uint8_t address, uint8_t data) {
  digitalWrite(CS_RADIO_SPI, LOW);
  SPI_2.transfer(address | 0x80);
  SPI_2.transfer(data);
  digitalWrite(CS_RADIO_SPI, HIGH);
}

uint8_t readRegister(uint8_t address) {
  uint8_t result;
  digitalWrite(CS_RADIO_SPI, LOW);
  SPI_2.transfer(address & 0x7F);
  result = SPI_2.transfer(0x00);
  digitalWrite(CS_RADIO_SPI, HIGH);
  return result;
}

void setRadioFrequency(const float frequency_mhz) {
  uint8_t hbsel = (uint8_t)((frequency_mhz * (30.0f / SI4032_CLOCK)) >= 480.0f ? 1 : 0);

  uint8_t fb = (uint8_t)((((uint8_t)((frequency_mhz * (30.0f / SI4032_CLOCK)) / 10) - 24) - (24 * hbsel)) / (1 + hbsel));
  uint8_t gen_div = 3;
  uint16_t fc = (uint16_t)(((frequency_mhz / ((SI4032_CLOCK / gen_div) * (hbsel + 1))) - fb - 24) * 64000);
  writeRegister(0x75, (uint8_t)(0b01000000 | (fb & 0b11111) | ((hbsel & 0b1) << 5)));
  writeRegister(0x76, (uint8_t)(((uint16_t)fc >> 8U) & 0xffU));
  writeRegister(0x77, (uint8_t)((uint16_t)fc & 0xff));
}

void setRadioPower(uint8_t power) {
  writeRegister(0x6D, power & 0x7U);
}

void setRadioSmallOffset(uint8_t offset) {
  writeRegister(0x73, offset);
}

void setRadioModulation(int modulationNumber) {




  if (modulationNumber == 0) {
    writeRegister(0x71, 0x00);
  } else if (modulationNumber == 1) {
    writeRegister(0x71, 0b00010001);
  } else if (modulationNumber == 2) {
    writeRegister(0x71, 0b00010010);
  } else if (modulationNumber == 3) {
    writeRegister(0x71, 0x22);
  } else {
    writeRegister(0x71, 0x00);
  }
}

void sendRTTYPacket(const char* message) {
  rttySendBit(1);
  delay(100);
  while (*message) {
    rttySendCharacter(*message++);
  }
}

void rttySendBit(bool bitValue) {
  if (bitValue) {
    setRadioSmallOffset(RTTY_RADIO_MARK_OFFSET);
  } else {
    setRadioSmallOffset(RTTY_RADIO_SPACE_OFFSET);
  }
  delayMicroseconds(rttyBitDelay);
}

void rttySendStopBits() {
  setRadioSmallOffset(RTTY_RADIO_MARK_OFFSET);
  delayMicroseconds(int(rttyStopBits * rttyBitDelay));
}

void rttySendCharacter(char character) {
  rttySendBit(0);

  uint8_t encoding = (uint8_t)character;
  for (int i = 0; i < rttyBits; i++) {
    rttySendBit((encoding >> i) & 0x01);
  }

  rttySendStopBits();
}

void transmitMorseChar(const char* morseChar, int unitTime) {
  while (*morseChar) {
    if (*morseChar == '.') {
      radioEnableTx();
      delay(unitTime);
      radioInhibitTx();
    } else if (*morseChar == '-') {
      radioEnableTx();
      delay(3 * unitTime);
      radioInhibitTx();
    }
    delay(unitTime);

    morseChar++;

    buttonHandler();
  }
}

void morseCarrier(uint32_t ms) {
  radioEnableTx();
  while (ms > 0) {
    uint32_t step = ms > 100 ? 100 : ms;
    delay(step);
    ms -= step;
    buttonHandler();
  }
  radioInhibitTx();
}

void transmitMorseString(const char* str, int unitTime) {
  while (*str) {
    char c = *str++;
    if (c >= 'a' && c <= 'z') c -= 32;

    if (c >= 'A' && c <= 'Z') {
      transmitMorseChar(MorseTable[c - 'A'], unitTime);
    } else if (c >= '0' && c <= '9') {
      transmitMorseChar(MorseTable[c - '0' + 26], unitTime);
    } else if (c == '-') {
      uint32_t dashes = 1;
      while (*str == '-') { dashes++; str++; }
      morseCarrier(dashes * 3000UL);
    } else if (c == '.') {
      transmitMorseChar(".-.-.-", unitTime);
    } else if (c == '/') {
      transmitMorseChar("-..-.", unitTime);
    } else if (c == ' ') {
      delay(7 * unitTime);
      continue;
    } else {
      continue;
    }
    delay(3 * unitTime);
  }
}

static char rttyPayloadBuffer[160];

String createRttyMorsePayload() {
  rttyFrameCounter++;

  char formattedTime[12];
  snprintf(formattedTime, sizeof(formattedTime), "%02d:%02d:%02d", gpsHours, gpsMinutes, gpsSeconds);

  int rttyTemperature;
  if (sensorBoomFault || !sensorBoomEnable) {
    rttyTemperature = static_cast<int>(lroundf(internalTemperatureCalibrated()));
  } else {
    rttyTemperature = static_cast<int>(mainTemperatureValue);
  }

  int32_t intAlt = (int32_t)gpsAlt;
  float batV = readBatteryVoltage();

  char body[128];
  snprintf(body, sizeof(body), "%s,%lu,%s,%.5f,%.5f,%ld,%u,%.2f,%d",
           CALLSIGN,
           (unsigned long)rttyFrameCounter,
           formattedTime,
           gpsLat,
           gpsLong,
           (long)intAlt,
           (unsigned int)gpsSats,
           batV,
           rttyTemperature);

  for (char *p = body; *p; p++) {
    if (*p >= 'a' && *p <= 'z') *p -= 32;
  }

  uint16_t crcValue = rttyCrc16Checksum((unsigned char*)body, strlen(body));

  snprintf(rttyPayloadBuffer, sizeof(rttyPayloadBuffer), "$$$$%s*%04X\n", body, crcValue);

  return String(rttyPayloadBuffer);
}

uint16_t rttyCrc16Checksum(unsigned char* string, unsigned int len) {
  uint16_t crc = 0xffff;
  char i;
  unsigned int j = 0;
  while (j < len) {
    crc = crc ^ (*(string++) << 8);
    for (i = 0; i < 8; i++) {
      if (crc & 0x8000)
        crc = (uint16_t)((crc << 1) ^ 0x1021);
      else
        crc <<= 1;
    }
    j += 1;
  }
  return crc;
}

void hardwarePowerShutdown() {
  radioDisableTx();

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: SHUTDOWN - powering off");
  }

  for (int i = 0; i < 3; i++) {
    redLed();
    delay(200);
    bothLedOff();
    delay(200);
  }
  digitalWrite(PSU_SHUTDOWN_PIN, HIGH);
  delay(1000);
  while (1) {
    #if defined(__arm__)
    __WFI();
    #endif
  }
}

void buttonHandlerSimplified() {
  if (analogRead(VBTN_PIN) + 50 > analogRead(VBAT_PIN) && analogRead(VBAT_PIN) > 80) {
    if (buttonMode > 0) {
      hardwarePowerShutdown();
    }
  }
}

void buttonHandler() {
  static uint32_t lastBtnPoll = 0;
  if (millis() - lastBtnPoll < 50UL) return;
  lastBtnPoll = millis();

  if (analogRead(VBTN_PIN) + 50 > analogRead(VBAT_PIN) && analogRead(VBAT_PIN) > 80) {
    if (buttonMode == 0) {

    } else if (buttonMode == 1) {
      uint32_t pressStart = millis();
      bool held = true;
      while (millis() - pressStart < 3000) {
        if (analogRead(VBTN_PIN) + 50 <= analogRead(VBAT_PIN)) {
          held = false;
          break;
        }
        delay(50);
      }
      if (held) {
        hardwarePowerShutdown();
      }
    } else if (buttonMode == 2) {
      while (btnCounter < 3 && analogRead(VBTN_PIN) + 50 > analogRead(VBAT_PIN)) {
        greenLed();
        delay(400);
        redLed();
        delay(400);
        bothLedOff();
        if (xdataPortMode == 1) {
          xdataSerial.print("*");
        }
        btnCounter++;
      }

      if (btnCounter == 1) {

        if (improvedGpsPerformance && gpsSats < 4 && gpsOperationMode != 0 && !cancelGpsImprovement) {
          cancelGpsImprovement = true;
          redLed();
          delay(200);
          bothLedOff();
        }

      } else if (btnCounter == 2) {
        if (radioEnablePA == true) {
          radioEnablePA = false;

          for (int i = 0; i < btnCounter; i++) {
            redLed();
            delay(50);
            bothLedOff();
            delay(50);
          }

          if (xdataPortMode == 1) {
            xdataSerial.println("Radio PA disabled");
          }

        } else {
          radioEnablePA = true;

          for (int i = 0; i < btnCounter; i++) {
            greenLed();
            delay(50);
            bothLedOff();
            delay(50);
          }

          if (xdataPortMode == 1) {
            xdataSerial.println("Radio PA enabled");
          }
        }

      } else if (btnCounter == 3) {
        hardwarePowerShutdown();
      }

      btnCounter = 0;
    }
  }
}

void deviceStatusHandler() {
  gpsFixWarn = false;

  err = false;
  ok = true;

  if (gpsSats < gpsSatsWarnValue) {
    if (gpsOperationMode == 0) {
      gpsFixWarn = false;

    } else {
      gpsFixWarn = true;

      setStage("50");
    }
  } else {
    if (xdataPortMode == 1) {
      setStage("59");
    }
  }

  if (sensorBoomFault || calibrationError || rpm411Error) {
    err = true;
    ok = false;
  } else {
    err = false;
    ok = true;
  }

  updateStatusLeds();
}

void serialStatusHandler() {
  if (xdataPortMode != 1) return;

  if (sensorBoomFault)  xdataSerial.println(F("[err]: sensorBoom - sensor boom fault"));
  if (calibrationError) xdataSerial.println(F("[err]: calibration - calibration error"));
  if (rpm411Error)      xdataSerial.println(F("[err]: rpm411 - RPM411 connection error"));
  if (gpsFixWarn)       xdataSerial.println(F("[warn]: gpsFix - no GPS fix, waiting..."));
  if (ok)               xdataSerial.println(F("[ok]: all systems nominal"));
}

float readBatteryVoltage() {
  float batV;

  if (rsm4x4) {
    batV = ((float)analogRead(VBAT_PIN) / 4095) * 3 * 2 * batVFactor;
  } else {
    batV = ((float)analogRead(VBAT_PIN) / 1024) * 3 * 2 * batVFactor;
  }

  return batV + batteryVoltageOffset;
}

float readThermistorTemp() {
  int adcValue = analogRead(REF_THERM);

  float voltage;

  if (rsm4x4) {
    voltage = adcValue * (3.0 / 4095);
  } else {
    voltage = adcValue * (3.0 / 1023);
  }

  if (voltage <= 0.05f || voltage >= 2.95f) return -999.0f;

  float resistance = (3.0 / voltage - 1) * THERMISTOR_R25;
  if (resistance <= 0.0f) return -999.0f;

  float temperatureK = 1.0f / (1.0f / (25.0f + 273.15f) + (1.0f / THERMISTOR_B) * logf(THERMISTOR_R25 / resistance));
  float temperatureC = temperatureK - 273.15f;

  return temperatureC;
}

float readRadioTemp() {
  writeRegister(0x0F, 0b00000000);
  writeRegister(0x12, 0b00100000);

  writeRegister(0x0F, 0b10000000);

  delayMicroseconds(400);

  uint8_t raw_value = readRegister(0x11);

  float temperature = -64.0f + (raw_value * 0.5f);

  return temperature;
}

int8_t ackWaitFor(uint8_t ackCls, uint8_t ackId, uint16_t timeoutMs)
{
  uint8_t buf[10];
  uint8_t idx = 0;
  unsigned long start = millis();

  while (millis() - start < timeoutMs) {
    while (gpsSerial.available()) {
      uint8_t b = gpsSerial.read();

      if (idx == 0 && b != 0xB5) continue;
      if (idx == 1 && b != 0x62) { idx = 0; continue; }

      buf[idx++] = b;

      if (idx == 10) {
        if (buf[2] == 0x05 && (buf[3] == 0x00 || buf[3] == 0x01)) {
          bool matches = (ackCls == 0) || (buf[6] == ackCls && buf[7] == ackId);
          if (matches) return (buf[3] == 0x01) ? 1 : 0;
        }
        idx = 0;
      }
    }
  }
  return -1;
}

void gpsCfgWarn(uint8_t cls, uint8_t id, uint32_t key) {
  gpsCfgNakCount++;
  if (xdataPortMode == 1) {
    xdataSerial.print(F("[warn]: GPS config not ACKed - cls=0x"));
    xdataSerial.print(cls, HEX); xdataSerial.print(F(" id=0x")); xdataSerial.print(id, HEX);
    if (key) { xdataSerial.print(F(" key=0x")); xdataSerial.print(key, HEX); }
    xdataSerial.println();
  }
}

uint32_t ubxValsetKey(uint8_t cls, uint8_t id, const uint8_t* payload, uint16_t len) {
  if (cls == 0x06 && id == 0x8A && len >= 8)
    return (uint32_t)payload[4] | ((uint32_t)payload[5] << 8) |
           ((uint32_t)payload[6] << 16) | ((uint32_t)payload[7] << 24);
  return 0;
}

void sendUblox(int Size, uint8_t* Buffer) {
  uint8_t cls = Buffer[2], id = Buffer[3];
  uint32_t key = (Size >= 8) ? ubxValsetKey(cls, id, Buffer + 6, Size - 8) : 0;
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    gpsSerial.write(Buffer, Size);
    int8_t r = ackWaitFor(cls, id, 120);
    if (r == 1) return;
    if (attempt == 2) { gpsCfgWarn(cls, id, key); return; }
    delay(20);
  }
}

void writeUbxFrame(uint8_t cls, uint8_t id, const uint8_t* payload, uint16_t len) {
  uint8_t ckA = 0, ckB = 0;
  #define _UBX_CK(b) do { ckA += (uint8_t)(b); ckB += ckA; } while (0)
  _UBX_CK(cls); _UBX_CK(id); _UBX_CK(len & 0xFF); _UBX_CK(len >> 8);
  for (uint16_t i = 0; i < len; i++) _UBX_CK(payload[i]);
  #undef _UBX_CK

  gpsSerial.write((uint8_t)0xB5); gpsSerial.write((uint8_t)0x62);
  gpsSerial.write(cls); gpsSerial.write(id);
  gpsSerial.write((uint8_t)(len & 0xFF)); gpsSerial.write((uint8_t)(len >> 8));
  for (uint16_t i = 0; i < len; i++) gpsSerial.write(payload[i]);
  gpsSerial.write(ckA); gpsSerial.write(ckB);
}

void sendUbx(uint8_t cls, uint8_t id, const uint8_t* payload, uint16_t len, bool expectAck) {
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    writeUbxFrame(cls, id, payload, len);
    if (!expectAck) return;
    int8_t r = ackWaitFor(cls, id, 120);
    if (r == 1) return;
    if (attempt == 2) { gpsCfgWarn(cls, id, ubxValsetKey(cls, id, payload, len)); return; }
    delay(20);
  }
}

void sendUbxPoll(uint8_t cls, uint8_t id) {
  sendUbx(cls, id, nullptr, 0, false);
}

#ifdef RSM4x4
void m10ValSet(uint32_t key, const uint8_t* val, uint8_t valLen) {
  uint8_t p[16];
  p[0] = 0x00; p[1] = 0x01; p[2] = 0x00; p[3] = 0x00;
  p[4] = key & 0xFF; p[5] = (key >> 8) & 0xFF; p[6] = (key >> 16) & 0xFF; p[7] = (key >> 24) & 0xFF;
  for (uint8_t i = 0; i < valLen && i < 8; i++) p[8 + i] = val[i];
  sendUbx(0x06, 0x8A, p, 8 + valLen, true);
}
void m10ValSetU1(uint32_t key, uint8_t v)  { m10ValSet(key, &v, 1); }
void m10ValSetI1(uint32_t key, int8_t v)   { uint8_t b = (uint8_t)v; m10ValSet(key, &b, 1); }
void m10ValSetU2(uint32_t key, uint16_t v) { uint8_t b[2] = { (uint8_t)(v & 0xFF), (uint8_t)(v >> 8) }; m10ValSet(key, b, 2); }

static inline bool gpsUseBeidou()  { return gpsSecondaryGnss != 2; }
static inline bool gpsUseGlonass() { return gpsSecondaryGnss != 1; }
static inline bool gpsBeidouB1c()  { return gpsSecondaryGnss == 0; }

static int s_conSig = -1;
void m10ResetConstellationCache() { s_conSig = -1; }

void m10SetConstellations(bool gps, bool glo, bool gal, bool bds, bool qzss, bool sbas, bool bdsB1c) {
  int sig = gps | (glo << 1) | (gal << 2) | (bds << 3) | (qzss << 4) | (sbas << 5) | (bdsB1c << 6);
  if (sig == s_conSig) return;

  uint8_t p[64];
  uint8_t n = 0;
  p[n++] = 0x00; p[n++] = 0x01; p[n++] = 0x00; p[n++] = 0x00;
  auto addKey = [&](uint32_t key, uint8_t val) {
    p[n++] = key & 0xFF; p[n++] = (key >> 8) & 0xFF; p[n++] = (key >> 16) & 0xFF; p[n++] = (key >> 24) & 0xFF;
    p[n++] = val;
  };
  addKey(0x1031001FUL, gps  ? 1 : 0);
  addKey(0x10310021UL, gal  ? 1 : 0);
  addKey(0x10310022UL, bds  ? 1 : 0);
  addKey(0x1031000fUL, (bds &&  bdsB1c) ? 1 : 0);
  addKey(0x1031000dUL, (bds && !bdsB1c) ? 1 : 0);
  addKey(0x10310025UL, glo  ? 1 : 0);
  addKey(0x10310024UL, qzss ? 1 : 0);
  addKey(0x10310020UL, sbas ? 1 : 0);

  sendUbx(0x06, 0x8A, p, n, true);
  delay(500);
  s_conSig = sig;
}

int8_t s_pmMode = -1;
void m10ResetPmCache() { s_pmMode = -1; }

static inline bool m10CyclicTrackingUsable() {
  return m10CyclicTracking && !gpsBeidouB1c() && !gpsSbasEnable;
}

void m10SetContinuous() {
  if (s_pmMode == 0) return;
  m10ValSetU1(0x20D00001UL, 0);
  s_pmMode = 0;
}

void m10SetPsmct(uint16_t onTimeSec) {
  if (s_pmMode == 2) return;
  if (onTimeSec < 1) onTimeSec = 1;
  m10ValSetU2(0x30D00005UL, onTimeSec);
  m10ValSetU1(0x20D00001UL, 2);
  s_pmMode = 2;
}
#endif

void m6CfgMsgRate(uint8_t cls, uint8_t id, uint8_t rate) {
  uint8_t p[3] = { cls, id, rate };
  sendUbx(0x06, 0x01, p, 3, true);
}

void gpsTrackingProfileValues(int8_t &minElevDeg, uint8_t &minCno) {
  switch (gpsTrackingProfile) {
    case 0:  minElevDeg = 0;  minCno = 6;  break;
    case 2:  minElevDeg = 8;  minCno = 30; break;
    case 1:
    default: minElevDeg = 4;  minCno = 20; break;
  }
}

void gpsConfigureUbx() {
  const uint16_t measMs = 1000 / (gpsUpdateRateHz == 0 ? 1 : gpsUpdateRateHz);
  int8_t  minElevDeg; uint8_t minCno;
  gpsTrackingProfileValues(minElevDeg, minCno);

  if (rsm4x4) {
#ifdef RSM4x4
    if (ubloxGpsAirborneMode) m10ValSetU1(0x20110021UL, gpsDynamicModel);

    m10ValSetU1(0x10740001UL, 1);
    m10ValSetU1(0x10740002UL, 0);

    m10ValSetU1(0x20910007UL, 1);

    m10ValSetU2(0x30210001UL, measMs);
    m10ValSetU2(0x30210002UL, 1);

    m10ValSetI1(0x201100A4UL, minElevDeg);
    m10ValSetU1(0x201100A3UL, minCno);

    if (gpsAssistNowAutonomous)
      m10ValSetU1(0x10230001UL, 1);

#endif
  }
  else if (rsm4x2) {

    m6CfgMsgRate(0xF0, 0x00, 0);
    m6CfgMsgRate(0xF0, 0x01, 0);
    m6CfgMsgRate(0xF0, 0x02, 0);
    m6CfgMsgRate(0xF0, 0x03, 0);
    m6CfgMsgRate(0xF0, 0x04, 0);
    m6CfgMsgRate(0xF0, 0x05, 0);

    m6CfgMsgRate(0x01, 0x02, 1);
    m6CfgMsgRate(0x01, 0x12, 1);
    m6CfgMsgRate(0x01, 0x06, 1);
    m6CfgMsgRate(0x01, 0x21, 1);

    uint8_t rate[6] = { (uint8_t)(measMs & 0xFF), (uint8_t)(measMs >> 8), 0x01, 0x00, 0x01, 0x00 };
    sendUbx(0x06, 0x08, rate, 6, true);

    uint8_t nav5[36] = {0};
    uint16_t nav5mask = 0x0002;
    nav5[12] = (uint8_t)minElevDeg;
    if (ubloxGpsAirborneMode) {
      nav5mask |= 0x0001;
      nav5[2]   = gpsDynamicModel;
    }
    nav5[0] = nav5mask & 0xFF; nav5[1] = nav5mask >> 8;
    sendUbx(0x06, 0x24, nav5, 36, true);

    if (gpsSbasEnable) {
      uint8_t sbas[8] = { 0x01, 0x03, 0x03, 0x00, 0, 0, 0, 0 };
      sendUbx(0x06, 0x16, sbas, 8, true);
    }
  }
}

bool gpsPowerChangeDue() {
  if (!gpsPowerModeInitialized) return true;
  return (millis() - lastPowerSaveChange) >= gpsPowerSaveDebounce;
}
void gpsPowerModeApplied() {
  lastPowerSaveChange = millis();
  gpsPowerModeInitialized = true;
}

#ifdef RSM4x4
uint8_t m10DesiredTier() {
  uint8_t cur = currentM10IntelligentMode;
  const uint8_t H = 1;
  uint8_t nominal = (gpsSats <= 10) ? 1 : (gpsSats <= 15 ? 2 : 3);
  if (cur < 1 || cur > 3) return nominal;
  if (nominal < cur) return nominal;
  if (cur == 1 && gpsSats >= 11 + H) return (gpsSats >= 16 + H) ? 3 : 2;
  if (cur == 2 && gpsSats >= 16 + H) return 3;
  return cur;
}

void applyM10Tier(uint8_t tier) {
  bool secOn = true, galOn = true;
  if (m10ConstellationOptimization) {
    if (m10AggressiveOpt) {
      secOn = (tier < 2);
      galOn = (tier < 2);
    } else {
      galOn = (tier < 3);
    }
  }
  bool bdsOn = gpsUseBeidou()  && secOn;
  bool gloOn = gpsUseGlonass() && secOn;
  m10SetConstellations(true, gloOn, galOn, bdsOn, gpsQzssEnable, gpsSbasEnable, gpsBeidouB1c());

  bool wantPsmct = m10CyclicTrackingUsable() &&
                   (tier >= 3 || (tier == 2 && m10AggressiveOpt));
  if (wantPsmct) m10SetPsmct(m10CyclicPeriodSec);
  else           m10SetContinuous();
  currentM10IntelligentMode = tier;
}
#endif

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void GPSManagement() {
  if(gpsOperationMode == 0) {
    shutdownGPS();
  }
  else if(gpsOperationMode == 1) {
    startGPS();

    if (currentGPSPowerMode != 1) {
      if(rsm4x4) {
#ifdef RSM4x4
        m10SetContinuous();
        m10SetConstellations(true, gpsUseGlonass(), true, gpsUseBeidou(), gpsQzssEnable, gpsSbasEnable, gpsBeidouB1c());
#endif
      }
      else if(rsm4x2) {
        sendUblox(sizeof(ubxCfgNav5_maxPerformance), ubxCfgNav5_maxPerformance);
      }
      currentGPSPowerMode = 1;
    }
  }
  else if (gpsOperationMode == 2) {
    startGPS();

    if (rsm4x4) {
#ifdef RSM4x4
      uint8_t desired = m10DesiredTier();
      if (desired != currentM10IntelligentMode) {
        bool downgrade = desired < currentM10IntelligentMode;
        if (downgrade || gpsPowerChangeDue()) {
          applyM10Tier(desired);
          gpsPowerModeApplied();
        }
      }
#endif
    }
    else if (rsm4x2) {
      const uint8_t H = 2, THR = 9;
      uint8_t desired = currentGPSPowerMode;
      if (currentGPSPowerMode == 0)        desired = (gpsSats < THR) ? 1 : 2;
      else if (gpsSats <= THR - H)         desired = 1;
      else if (gpsSats >= THR + H)         desired = 2;

      if (desired != currentGPSPowerMode && gpsPowerChangeDue()) {
        if (desired == 1) sendUblox(sizeof(ubxCfgNav5_maxPerformance), ubxCfgNav5_maxPerformance);
        else              sendUblox(sizeof(ubxCfgNav5_powerSave),      ubxCfgNav5_powerSave);
        currentGPSPowerMode = desired;
        gpsPowerModeApplied();
      }
    }
  }
  else {
    gpsOperationMode = 1;
  }
}


// Publish the parser's current values into the gps* globals that telemetry, the
// interface and flight computing read. Split out of gpsHandler() so the scheduler's
// lightweight pre-TX drain path can publish too: during a dense TX schedule the full
// gpsHandler() can be skipped for a long stretch (every moment within 2.5 s of a slot),
// and when only the drain ran, the fresh decoded fix never reached these globals -
// every reading the user sees froze even though the receiver and parser were fine.
// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void gpsCommitReadings() {
  gpsHours = gps.time.hour();
  gpsMinutes = gps.time.minute();
  gpsSeconds = gps.time.second();
  gpsLat = gps.location.lat();
  gpsLong = gps.location.lng();
  gpsAltFresh = gps.navUpdated;
  gps.navUpdated = false;
  gpsAlt = gps.altitude.meters();
  gpsSats = gps.satellites.value();
  gpsHdop = gps.hdop.hdop();

  verticalVelocityCalculationHandler();
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void gpsHandler() {

  GPSManagement();

  const uint16_t gpsReadBudgetMs = 800;

  if (gpsOperationMode != 0) {
    static unsigned long _lastIntegrity = 0;
    bool pollIntegrity = (millis() - _lastIntegrity > 2000UL);
    if (pollIntegrity) _lastIntegrity = millis();

    if (rsm4x4) {
      if (pollIntegrity && gpsSpoofingDetection)
        sendUbxPoll(UbxGnss::CLS_NAV, UbxGnss::NAV_STATUS);
    } else {
      sendUbxPoll(UbxGnss::CLS_NAV, UbxGnss::NAV_TIMEUTC);
    }
    unsigned long start = millis();
    bool gotFix = false, polled = false;
    uint16_t rxThisCycle = 0;

    while (millis() - start < gpsReadBudgetMs) {
      updateStatusLeds();
      while (gpsSerial.available()) {
        rxThisCycle++;
        if (gps.encode((uint8_t)gpsSerial.read())) gotFix = true;
      }
      if (gotFix) break;

      if (!polled && (millis() - start) > (gpsReadBudgetMs / 2)) {
        if (rsm4x4) sendUbxPoll(UbxGnss::CLS_NAV, UbxGnss::NAV_PVT);
        else        sendUbxPoll(UbxGnss::CLS_NAV, UbxGnss::NAV_POSLLH);
        polled = true;
      }
    }

    gpsCommitReadings();

    if (xdataPortMode == 1) {
      static unsigned long _lastGpsLog = 0;
      if (millis() - _lastGpsLog >= 30000UL) {
        _lastGpsLog = millis();
        xdataSerial.print(F("[gps]: "));
        xdataSerial.print(gpsLat, 6); xdataSerial.print(F(","));
        xdataSerial.print(gpsLong, 6);
        xdataSerial.print(F(" alt=")); xdataSerial.print((int)gpsAlt);
        xdataSerial.print(F("m sats=")); xdataSerial.print(gpsSats);
        xdataSerial.print(F(" hdop=")); xdataSerial.print(gpsHdop, 1);
        xdataSerial.print(F(" vv=")); xdataSerial.print(vVCalc, 1); xdataSerial.print(F("m/s"));
        xdataSerial.print(F(" rx="));   xdataSerial.print(rxThisCycle);
        xdataSerial.print(F(" err="));  xdataSerial.print(gps.frameErrors);
        xdataSerial.print(F(" nak="));  xdataSerial.print(gpsCfgNakCount);
        xdataSerial.print(F(" fixAge=")); xdataSerial.print(gps.location.age() / 1000);
        xdataSerial.print(F(" pst="));  xdataSerial.print(gps.parseState());
#ifdef RSM4x4
        xdataSerial.print(F(" tier=")); xdataSerial.print(currentM10IntelligentMode);
        xdataSerial.print(F(" psm="));  xdataSerial.print(gps.psmState);
#endif
        xdataSerial.println();
      }
    }

    if (xdataPortMode == 1 && gps.time.isValid() && gps.time.age() > 15000UL) {
      static unsigned long _lastStaleWarn = 0;
      if (millis() - _lastStaleWarn > 10000UL) {
        _lastStaleWarn = millis();
        xdataSerial.print(F("[warn]: GPS STALE "));
        xdataSerial.print(gps.time.age() / 1000);
        xdataSerial.print(F("s rx="));  xdataSerial.print(rxThisCycle);
        xdataSerial.print(F(" err=")); xdataSerial.print(gps.frameErrors);
        xdataSerial.print(F(" pst=")); xdataSerial.print(gps.parseState());
        xdataSerial.print(F(" nak=")); xdataSerial.println(gpsCfgNakCount);
      }
    }

    if (gpsTimeoutWatchdog > 0) {
      bool gpsDataStale = gps.location.isValid() && gps.location.age() > 60000UL;
      bool gpsUnhealthy = (gpsSats < 3) || gpsDataStale;

      if (!gpsTimeoutCounterActive && gpsUnhealthy) {
        gpsTimerBegin = millis();
        gpsTimeoutCounterActive = true;
      }

      if (gpsTimeoutCounterActive && !gpsUnhealthy) {
        gpsTimeoutCounterActive = false;
        gpsTimerBegin = 0;
      }

      if (gpsTimeoutCounterActive && millis() - gpsTimerBegin > gpsTimeoutWatchdog) {
        gpsTimeoutCounterActive = false;
        gpsTimerBegin = 0;
        restartGPS();
        delay(1000);
        initGPS();
      }
    }

    bool ubxSpoof     = (gps.spoofState  >= 2);
    if (ubxSpoof && xdataPortMode == 1) {
      xdataSerial.println("[warn]: GPS SPOOFING detected!");
    }
  }
}

bool gpsPoweredOn = false;

const uint8_t ubxSleepFrame[16] = {
  0xB5, 0x62,
  0x02, 0x41,
  0x08, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x02, 0x00, 0x00, 0x00,
  0x4D, 0x3B
};

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
static void gpsEnterBackup() {
#if defined(RSM4x4)
  static const uint8_t pmreq[16] = {0,0,0,0, 0,0,0,0, 0x06,0,0,0, 0x08,0,0,0};
  writeUbxFrame(0x02, 0x41, pmreq, sizeof(pmreq));
#else
  gpsSerial.write(ubxSleepFrame, sizeof(ubxSleepFrame));
#endif
  gpsSerial.flush();
  gpsPoweredOn = false;
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void shutdownGPS() {
  if (gpsOperationMode == 0 || !gpsPoweredOn) return;
  gpsEnterBackup();
  if (xdataPortMode == 1) {
    xdataSerial.println(F("[info]: GPS backup sleep"));
  }
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
// Fixed position / low battery: release reset, let the receiver boot, then put it in backup.
static void gpsPark() {
  digitalWrite(GPS_RESET_PIN, HIGH);
  delay(1000);
  gpsEnterBackup();
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void startGPS() {
  digitalWrite(GPS_RESET_PIN, HIGH);
  delay(15);
  gpsSerial.write((uint8_t)0xFF);
  delay(10);
  gpsPoweredOn = true;
  if (xdataPortMode == 1) {
    xdataSerial.println(F("[info]: GPS is ON (wake)"));
  }
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void restartGPS() {
  digitalWrite(GPS_RESET_PIN, LOW);
  delay(3000);
  digitalWrite(GPS_RESET_PIN, HIGH);
  gpsPoweredOn = true;

  gpsResetCounter++;

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: GPS restart has been issued");
  }
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void initGPS() {
  if (xdataPortMode == 1) {
    xdataSerial.println(F("[info]: GPS settings are being initialized..."));
  }

  if (ubloxGpsAirborneMode) {
    if (xdataPortMode == 1) {
      xdataSerial.println(F("[info]: setting GPS dynamic model..."));
    }
    if (rsm4x2) {
      sendUblox(sizeof(ubxCfgNav5_dynmodel6), ubxCfgNav5_dynmodel6);
      delay(500);
    }
  }

  gpsConfigureUbx();

#ifdef RSM4x4
  m10ResetConstellationCache();
  m10ResetPmCache();
  m10SetConstellations(true, gpsUseGlonass(), true, gpsUseBeidou(), gpsQzssEnable, gpsSbasEnable, gpsBeidouB1c());

  if(rsm4x4 && m10SuperS) {
    delay(100);
    sendUblox(sizeof(ubxCfgValSet_enableSuperS), ubxCfgValSet_enableSuperS);
  }

  if (xdataPortMode == 1) {
    gps.monGnssSeen = false;
    sendUbxPoll(UbxGnss::CLS_MON, UbxGnss::MON_GNSS);
    unsigned long t = millis();
    while (millis() - t < 300 && !gps.monGnssSeen) {
      while (gpsSerial.available()) gps.encode((uint8_t)gpsSerial.read());
    }
    if (gps.monGnssSeen) {
      xdataSerial.print(F("[info]: GNSS supported:"));
      if (gps.gnssSupported & 0x01) xdataSerial.print(F(" GPS"));
      if (gps.gnssSupported & 0x08) xdataSerial.print(F(" GAL"));
      if (gps.gnssSupported & 0x04) xdataSerial.print(F(" BDS"));
      if (gps.gnssSupported & 0x02) xdataSerial.print(F(" GLO"));
      xdataSerial.print(F(" | enabled:"));
      if (gps.gnssEnabled & 0x01) xdataSerial.print(F(" GPS"));
      if (gps.gnssEnabled & 0x08) xdataSerial.print(F(" GAL"));
      if (gps.gnssEnabled & 0x04) xdataSerial.print(F(" BDS"));
      if (gps.gnssEnabled & 0x02) xdataSerial.print(F(" GLO"));
      xdataSerial.println();
    } else {
      xdataSerial.println(F("[info]: GNSS status poll (MON-GNSS) not answered"));
    }
  }
#endif

  if (xdataPortMode == 1) {
    xdataSerial.println(F("[info]: GPS settings done"));
  }
}

// Function to select heater and change its state (on/off)
// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
// RS41-VCK: Heaters permanently removed to save energy and protect battery
void selectReferencesHeater(int heatingMode) {
  referenceHeaterStatus = 0;
  digitalWrite(PULLUP_TM, HIGH);
  digitalWrite(PULLUP_HYG, HIGH);
  if (rsm4x4) {
    digitalWrite(HEAT_REF, LOW);
  } else if (rsm4x2) {
    writeRegister(0x0C, 0x01);
  }
}

void selectSensorBoom(int sensorNum, int state);

static void batterySleep() {
  radioDisableTx();
  selectSensorBoom(0, 0);
  selectReferencesHeater(0);
  humidityModuleHeaterPowerControl(0);
  gpsPark();
  ledMode = LED_MODE_MINIMAL;
  ledSearchingGps = ledFixFlashActive = ledTxFlashActive = ledAliveActive = ledTxOn = false;
  bothLedOff();
  unsigned long t = millis();
  while (true) {
    if (buttonMode != 0) buttonHandler();
    if (millis() - t >= 600000UL) {
      t = millis();
      if (readBatteryVoltage() >= batteryCutOffVoltage + 0.1f) NVIC_SystemReset();
    }
    __WFI();
  }
}

void powerHandler() {
  static uint8_t lowCount = 0;
  static unsigned long lastCheck = 0;
  if (batteryCutOffVoltage == 0 || millis() - lastCheck < 1000UL) return;
  lastCheck = millis();
  if (readBatteryVoltage() >= batteryCutOffVoltage) { lowCount = 0; return; }
  if (++lowCount < 3) return;
  if (xdataPortMode == 1) xdataSerial.println(F("[err]: battery low - deep sleep"));
  batterySleep();
}

// Function to select reading of a sensor and set its state (on/off)
// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void selectSensorBoom(int sensorNum, int state) {
  if (state != 0 && state != 1) {
    return;
  }

  int powerState = (state == 1) ? HIGH : LOW;

  switch (sensorNum) {
    case 0:
      digitalWrite(SPST1, powerState);
      digitalWrite(SPST2, powerState);
      digitalWrite(SPST3, powerState);
      digitalWrite(SPST4, powerState);
      digitalWrite(SPDT1, powerState);
      digitalWrite(SPDT2, powerState);
      digitalWrite(SPDT3, powerState);
      digitalWrite(PULLUP_TM, powerState);
      digitalWrite(PULLUP_HYG, powerState);
      break;

    case 1:
      digitalWrite(SPST1, powerState);
      digitalWrite(PULLUP_TM, powerState);
      digitalWrite(PULLUP_HYG, !powerState);
      break;

    case 2:
      digitalWrite(SPST2, powerState);
      digitalWrite(PULLUP_TM, powerState);
      digitalWrite(PULLUP_HYG, !powerState);
      break;

    case 3:
      digitalWrite(SPST3, powerState);
      digitalWrite(PULLUP_TM, powerState);
      digitalWrite(PULLUP_HYG, !powerState);
      break;

    case 4:
      digitalWrite(SPST4, powerState);
      digitalWrite(PULLUP_TM, powerState);
      digitalWrite(PULLUP_HYG, !powerState);
      break;

    case 5:
      digitalWrite(SPDT1, powerState);
      digitalWrite(PULLUP_TM, !powerState);
      digitalWrite(PULLUP_HYG, powerState);
      break;

    case 6:
      digitalWrite(SPDT2, powerState);
      digitalWrite(PULLUP_TM, !powerState);
      digitalWrite(PULLUP_HYG, powerState);
      break;

    case 7:
      digitalWrite(SPDT3, powerState);
      digitalWrite(PULLUP_TM, !powerState);
      digitalWrite(PULLUP_HYG, powerState);
      break;

    default:
      break;
  }
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
float getSensorBoomFreq(int sensorNum) {
  static uint32_t firstEdge, lastEdge, prevCapture, currentCapture;
  static uint64_t totalTicks;
  static uint32_t timFreq, timeoutCounter;
  static float freq;
  
  static uint32_t original_gpio_cfg;
  static uint32_t original_uart_cr1;

  const uint32_t targetSamples = 2400;
  const uint32_t CYCLE_TIMEOUT = 1000000; 
  
  totalTicks = 0;
  freq = 0.0f;

  selectSensorBoom(sensorNum, 1);
  delay(18); 

#if defined(RSM4x4)
  RCC->AHB2ENR  |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN;
  RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;
  GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODE1) | GPIO_MODER_MODE1_1; 
  GPIOA->AFR[0] = (GPIOA->AFR[0] & ~(0xF << 4)) | (0x1 << 4);
#elif defined(RSM4x2)
  RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;
  RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
  GPIOA->CRL = (GPIOA->CRL & ~(0xF << 4)) | (0x4 << 4);
#endif

  TIM2->CR1 = 0;
  TIM2->PSC = 0; 
  TIM2->ARR = 0xFFFFFFFF;
  TIM2->CCMR1 = TIM_CCMR1_CC2S_0 | (0x4 << 12); 
  TIM2->CCER = TIM_CCER_CC2E; 
  TIM2->SR = 0;                
  TIM2->EGR = TIM_EGR_UG;      
  TIM2->CR1 |= TIM_CR1_CEN;    

#if defined(RSM4x2)
  original_gpio_cfg = GPIOB->CRH;
  GPIOB->CRH &= ~(0xF << 12);
  original_uart_cr1 = USART3->CR1;
  USART3->CR1 &= ~USART_CR1_UE; 
#endif

  __disable_irq();

  TIM2->SR = ~TIM_SR_CC2IF;
  timeoutCounter = 0;
  while (!(TIM2->SR & TIM_SR_CC2IF)) {
    if (++timeoutCounter > CYCLE_TIMEOUT) goto capture_error;
  }
  firstEdge = TIM2->CCR2;
  prevCapture = firstEdge;
  TIM2->SR = ~TIM_SR_CC2IF;

  for (uint32_t i = 0; i < targetSamples; i++) {
    timeoutCounter = 0;
    while (!(TIM2->SR & TIM_SR_CC2IF)) {
      if (++timeoutCounter > CYCLE_TIMEOUT) goto capture_error;
    }
    
    currentCapture = TIM2->CCR2;
    TIM2->SR = ~TIM_SR_CC2IF; 
    
#if defined(RSM4x2)
    totalTicks += (uint16_t)(currentCapture - prevCapture);
#else
    totalTicks += (uint32_t)(currentCapture - prevCapture); 
#endif
    prevCapture = currentCapture;
  }
  lastEdge = currentCapture;

  __enable_irq();
  goto cleanup;

capture_error: 
  __enable_irq();
  totalTicks = 0; 

cleanup:
#if defined(RSM4x2)
  USART3->CR1 = original_uart_cr1;
  GPIOB->CRH = original_gpio_cfg; 
#endif

  TIM2->CR1 &= ~TIM_CR1_CEN;
  selectSensorBoom(sensorNum, 0);

  if (totalTicks > 0) {
    timFreq = HAL_RCC_GetPCLK1Freq();
    if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1) timFreq *= 2;
    
    freq = (float)((double)timFreq * (double)targetSamples / (double)totalTicks);
    
  } else {
    freq = 0.0f;
  }

  return freq;
}

float lastRefFreq750  = 0;
float lastRefFreq1100 = 0;

#if defined(RSM4x4) || defined(RSM4x2)








static inline float measFromFreq(float fr) { return (fr > 0.0f) ? (1.0f / fr) : 0.0f; }

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
float getFactoryTc(float fr, float fr1, float fr2) {
  if (fr <= 0.0f || fr1 <= 0.0f || fr2 <= 0.0f) return -273.15f;
  float f  = measFromFreq(fr), f1 = measFromFreq(fr1), f2 = measFromFreq(fr2);
  float g  = (f2 - f1) / (factoryRefResistorHigh - factoryRefResistorLow);
  float Rb = (f1 * factoryRefResistorHigh - f2 * factoryRefResistorLow) / (f2 - f1);
  float Rc = f / g - Rb;
  float R  = Rc * factoryCalT;
  return (factoryTaylorT0 + factoryTaylorT1 * R + factoryTaylorT2 * R * R + factoryPolyT0) * (1.0f + factoryPolyT1);
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
float getFactoryTH(float fr, float fr1, float fr2) {
  if (fr <= 0.0f || fr1 <= 0.0f || fr2 <= 0.0f) return -273.15f;
  float f  = measFromFreq(fr), f1 = measFromFreq(fr1), f2 = measFromFreq(fr2);
  float g  = (f2 - f1) / (factoryRefResistorHigh - factoryRefResistorLow);
  float Rb = (f1 * factoryRefResistorHigh - f2 * factoryRefResistorLow) / (f2 - f1);
  float Rc = f / g - Rb;
  float R  = Rc * factoryCalTU;
  return (factoryTaylorTU0 + factoryTaylorTU1 * R + factoryTaylorTU2 * R * R + factoryPolyTrh0) * (1.0f + factoryPolyTrh1);
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
// Saturation water-vapour pressure [Pa] (Hyland & Wexler), used to convert RH
// referenced to the sensor temperature into RH referenced to the air temperature.
float factoryVaporSatP(float Tc) {
  float T = Tc + 273.15f;
  return expf(-5800.2206f / T
             + 1.3914993f
             + 6.5459673f * logf(T)
             - 4.8640239e-2f * T
             + 4.1764768e-5f * T * T
             - 1.4452093e-8f * T * T * T);
}

// Full Vaisala factory relative-humidity calculation Reproduces the matrixU 7x6 calibration surface in (capacitance, sensor temp).
//   f, f1, f2 = humidity / 0pF-ref / 47pF-ref measurement frequencies
//   Tair      = main air temperature (getFactoryTc)
//   Tsensor   = RH-sensor (heater) temperature (getFactoryTH)
// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
float getFactoryRH(float fr, float fr1, float fr2, float Tair, float Tsensor) {
  if (factoryCalibU0 == 0.0f) return -1.0f;
  if (fr <= 0.0f || fr1 <= 0.0f || fr2 <= 0.0f) return -1.0f;
  float f  = measFromFreq(fr), f1 = measFromFreq(fr1), f2 = measFromFreq(fr2);
  float cfh = (f - f1) / (f2 - f1);
  float cap = factoryRefCapLow + (factoryRefCapHigh - factoryRefCapLow) * cfh;
  float Cp = ((float)cap / factoryCalibU0 - 1.0f) * factoryCalibU1;

  float Trh = ((float)Tsensor - 20.0f) / 180.0f;
  float b[6];
  float bk = 1.0f;
  for (int k = 0; k < 6; k++) { b[k] = bk; bk *= Trh; }

  float rh = 0.0f;
  float aj = 1.0f;
  for (int j = 0; j < 7; j++) {
    for (int k = 0; k < 6; k++) {
      rh += aj * b[k] * factoryMatrixU[6 * j + k];
    }
    aj *= Cp;
  }

  if (Tair < -40.0f) rh += (Tair - (-40.0f)) / 12.0f;
  rh *= factoryVaporSatP(Tsensor) / factoryVaporSatP(Tair);

  if (rh < 0.0f)   rh = 0.0f;
  if (rh > 100.0f) rh = 100.0f;
  return rh;
}
#endif

// Function to calibrate the sensor using the two calibration resistors
// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
float calibrateTempSensorBoom() {
  float freq750 = getSensorBoomFreq(1);
  selectSensorBoom(0, 0);
  float freq1100 = getSensorBoomFreq(2);
  selectSensorBoom(0, 0);

  lastRefFreq750  = freq750;
  lastRefFreq1100 = freq1100;

  float k = (750.0 * freq750 + 1100.0 * freq1100) / 2.0;

  return k;
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
float calculateSensorBoomResistance(float freq, float k) {
  return k / freq;
}

float convertPt1000ResToTemp(float resistance) {
  const float R0 = 1000.0;
  const float alpha = 0.00385;

  float temperature = (resistance * 0.945 - R0) / (R0 * alpha);

  return temperature;
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void sensorBoomHandler() {
  double tempCorrectionFactor = 1.0;

  if (sensorBoomEnable) {

    int lastReferenceHeaterStatus = referenceHeaterStatus;
    selectReferencesHeater(0);

    tempSensorBoomCalibrationFactor = calibrateTempSensorBoom();

#if defined(RSM4x4) || defined(RSM4x2)
    if (FACTORY_CAL_ACTIVE) {
      mainTemperatureFrequency = getSensorBoomFreq(4);
      if (mainTemperatureFrequency <= 0) {
        sensorBoomMainTempError = true;
      } else {
        sensorBoomMainTempError = false;
        mainTemperatureValue = getFactoryTc(mainTemperatureFrequency, lastRefFreq750, lastRefFreq1100);
      }
      selectSensorBoom(0, 0);

      extHeaterTemperatureFrequency = getSensorBoomFreq(3);
      if (extHeaterTemperatureFrequency <= 0) {
        sensorBoomHumidityModuleError = true;
      } else {
        sensorBoomHumidityModuleError = false;
        extHeaterTemperatureValue = getFactoryTH(extHeaterTemperatureFrequency, lastRefFreq750, lastRefFreq1100);
      }
      selectSensorBoom(0, 0);

      humidityFrequency   = getSensorBoomFreq(5);
      refCapHighFrequency = getSensorBoomFreq(6);
      refCapLowFrequency  = getSensorBoomFreq(7);
      humidityCapacitance = 47.0 * (float)(refCapLowFrequency - humidityFrequency) / (refCapLowFrequency - refCapHighFrequency);
      humidityValue = getFactoryRH(humidityFrequency, refCapLowFrequency, refCapHighFrequency, mainTemperatureValue, extHeaterTemperatureValue);
    }
#if defined(RSM4x4)
    else {
    mainTemperatureFrequency = getSensorBoomFreq(4);
    if (mainTemperatureFrequency <= 0) {
      sensorBoomMainTempError = true;

      if (xdataPortMode == 1) {
        xdataSerial.println("[warn]: Main temp sensor boom error (freq invalid)");
      }

    } else {
      sensorBoomMainTempError = false;
      mainTemperatureResistance = calculateSensorBoomResistance(mainTemperatureFrequency, tempSensorBoomCalibrationFactor);
      mainTemperatureValue = convertPt1000ResToTemp(mainTemperatureResistance) + mainTemperatureCorrectionC;

    }

    selectSensorBoom(0, 0);

    extHeaterTemperatureFrequency = getSensorBoomFreq(3);
    if (extHeaterTemperatureFrequency <= 0) {
      sensorBoomHumidityModuleError = true;

      if (xdataPortMode == 1) {
        xdataSerial.println("[warn]: ExtHeater temp sensor boom error (freq invalid)");
      }

    } else {
      sensorBoomHumidityModuleError = false;
      extHeaterTemperatureResistance = calculateSensorBoomResistance(extHeaterTemperatureFrequency, tempSensorBoomCalibrationFactor);
      extHeaterTemperatureValue = convertPt1000ResToTemp(extHeaterTemperatureResistance) + extHeaterTemperatureCorrectionC;
    }

    selectSensorBoom(0, 0);

  humidityFrequency = getSensorBoomFreq(5);
  refCapHighFrequency = getSensorBoomFreq(6);
  refCapLowFrequency = getSensorBoomFreq(7);

  humidityCapacitance = 47.0 * (float)(refCapLowFrequency - humidityFrequency) / (refCapLowFrequency - refCapHighFrequency);

  humidityValue = ((humidityCapacitance - zeroHumidityCapacitance) / (maxHumidityCapacitance - zeroHumidityCapacitance)) * 100.0;

  if (humidityValue > 115.0) humidityValue = 115.0; 
  if (humidityValue < 0) humidityValue = 0;

  humidityValue += (100 - humidityValue) * humidityValue * 75 / 10000;

  humidityValue += (0 - extHeaterTemperatureValue) / 11.1;

  if (extHeaterTemperatureValue < -20) {
      humidityValue = humidityValue * (100 + (-20 - extHeaterTemperatureValue)) / 140;
  }
  if (extHeaterTemperatureValue < -40) {
      humidityValue = humidityValue * (150 + (-40 - extHeaterTemperatureValue)) / 280;
  }

  humidityValue = kalmanFilter(humidityValue, humidityKalmanEst, humidityKalmanErrorEst, humidityKalmanError, humidityKalmanQ); 

  if (humidityValue < 0.0) {
    humidityValue = 0.0;
  }
  else if (humidityValue > 100.0 && humidityValue <= 105.0) {
    humidityValue = 100.0;
  }
  else if (humidityValue > 105.0 && humidityValue <= 110) {
    humidityValue -= 5.0;
  }
  else if(humidityValue > 110.0) {
    humidityValue = 110;
  }
    }
#endif
#endif

    sensorBoomFault = sensorBoomMainTempError || sensorBoomHumidityModuleError;

    if (sensorBoomMainTempError && sensorBoomHumidityModuleError) {
      if (xdataPortMode == 1) {
        xdataSerial.println("[err]: The sensor boom seems disconnected!");
      }
    }

    selectSensorBoom(0, 0);
    selectReferencesHeater(lastReferenceHeaterStatus);
  }
  else {
    selectSensorBoom(0, 0);
  }
}

void verticalVelocityCalculationHandler() {
  if (gpsSats <= 3 || !gps.gnssFixOK) {
    vVCalc = 0;
    return;
  }

  vVCalc = gps.verticalVelocity;

  if (gpsAltFresh) {
    lastGpsAltMillisTime = millis();
    lastGpsAlt = gpsAlt;
  }
}

#ifndef aprsToneOffset
#define aprsToneOffset 0x16
#endif
#define aprsFreqShiftMHz (0.002f + ((aprsToneOffset) * 0.5f - 8.5f) * 0.00027083f)

#define APRS_DDS_INC_MARK  390451572UL
#define APRS_DDS_INC_SPACE 715827883UL
#define APRS_SAMPLES_PER_BIT 11

static const uint8_t aprsSineTab[64] = {
  128, 140, 152, 165, 176, 188, 198, 208, 218, 226, 234, 240, 245, 250, 253, 254,
  255, 254, 253, 250, 245, 240, 234, 226, 218, 208, 198, 188, 176, 165, 152, 140,
  128, 115, 103,  90,  79,  67,  57,  47,  37,  29,  21,  15,  10,   5,   2,   1,
    0,   1,   2,   5,  10,  15,  21,  29,  37,  47,  57,  67,  79,  90, 103, 115
};

static uint32_t aprsDdsPhase = 0;
static uint32_t aprsNextSampleUs = 0;
static uint32_t aprsSampleFrac = 0;

static void aprsSendBitTone(uint32_t inc) {
  for (uint8_t n = 0; n < APRS_SAMPLES_PER_BIT; n++) {
    int32_t late = (int32_t)(micros() - aprsNextSampleUs);
    if (late > 300) {
      aprsNextSampleUs = micros();
    } else {
      while ((int32_t)(micros() - aprsNextSampleUs) < 0) {}
    }

    aprsDdsPhase += inc;
    uint8_t s = aprsSineTab[aprsDdsPhase >> 26];
    writeRegister(0x73, (uint8_t)(((uint16_t)s * aprsToneOffset + 127) / 255));

    aprsSampleFrac += 757576UL;
    if (aprsSampleFrac >= 1000000UL) {
      aprsSampleFrac -= 1000000UL;
      aprsNextSampleUs += 76;
    } else {
      aprsNextSampleUs += 75;
    }
  }
}

void aprsSendSpace() {
  aprsSendBitTone(APRS_DDS_INC_SPACE);
}

void aprsSendMark() {
  aprsSendBitTone(APRS_DDS_INC_MARK);
}

void aprsSetTone(bool currentTone) {
  if (currentTone)
    aprsSendMark();
  else
    aprsSendSpace();
}

void calcAprsCrc(bool in_bit) {
  unsigned short xor_in;

  xor_in = aprsCrc ^ in_bit;
  aprsCrc >>= 1;

  if (xor_in & 0x01)
    aprsCrc ^= 0x8408;
}

void sendAprsCrc(void) {
  unsigned char crc_lo = aprsCrc ^ 0xff;
  unsigned char crc_hi = (aprsCrc >> 8) ^ 0xff;

  sendAprsChar_NRZI(crc_lo, HIGH);
  sendAprsChar_NRZI(crc_hi, HIGH);
}

void sendAprsHeader(void) {
  char temp;

  temp = strlen(aprsDest);
  for (int j = 0; j < temp; j++)
    sendAprsChar_NRZI(aprsDest[j] << 1, HIGH);
  if (temp < 6) {
    for (int j = 0; j < (6 - temp); j++)
      sendAprsChar_NRZI(' ' << 1, HIGH);
  }
  sendAprsChar_NRZI('0' << 1, HIGH);

  temp = strlen(aprsCall);
  for (int j = 0; j < temp; j++)
    sendAprsChar_NRZI(aprsCall[j] << 1, HIGH);
  if (temp < 6) {
    for (int j = 0; j < (6 - temp); j++)
      sendAprsChar_NRZI(' ' << 1, HIGH);
  }
  bool hasDigi = (strlen(aprsDigi) > 0 && strcmp(aprsDigi, "DIRECT") != 0 && strcmp(aprsDigi, "NONE") != 0 && aprsDigi[0] != ' ');
  sendAprsChar_NRZI(((aprsSsid + '0') << 1) | (hasDigi ? 0 : 1), HIGH);

  if (hasDigi) {
    temp = strlen(aprsDigi);
    for (int j = 0; j < temp; j++)
      sendAprsChar_NRZI(aprsDigi[j] << 1, HIGH);
    if (temp < 6) {
      for (int j = 0; j < (6 - temp); j++)
        sendAprsChar_NRZI(' ' << 1, HIGH);
    }
    sendAprsChar_NRZI(((aprsDigiSsid + '0') << 1) + 1, HIGH);
  }

  sendAprsChar_NRZI(0x03, HIGH);
  sendAprsChar_NRZI(0xf0, HIGH);
}

void sendAprsPayload() {
  sendAprsStringLen(aprsWxMsg, strlen(aprsWxMsg));
}

void sendAprsChar_NRZI(unsigned char in_byte, bool enaprsBitStuffingCounter) {
  bool bits;

  for (int i = 0; i < 8; i++) {
    bits = in_byte & 0x01;

    calcAprsCrc(bits);

    if (bits) {
      aprsSetTone(aprsTone);
      aprsBitStuffingCounter++;

      if ((enaprsBitStuffingCounter) && (aprsBitStuffingCounter == 5)) {
        aprsTone ^= 1;
        aprsSetTone(aprsTone);

        aprsBitStuffingCounter = 0;
      }
    } else {
      aprsTone ^= 1;
      aprsSetTone(aprsTone);

      aprsBitStuffingCounter = 0;
    }

    in_byte >>= 1;
  }
}

void sendAprsStringLen(const char* in_string, int len) {
  for (int j = 0; j < len; j++)
    sendAprsChar_NRZI(in_string[j], HIGH);
}

void sendAprsFlag(unsigned char flag_len) {
  for (int j = 0; j < flag_len; j++)
    sendAprsChar_NRZI(0x7e, LOW);
}

void sendAprsPacket() {












  writeRegister(0x72, 0x00);

  aprsTone = 0;
  sendAprsFlag(100);
  aprsCrc = 0xffff;
  aprsBitStuffingCounter = 0;
  sendAprsHeader();
  sendAprsPayload();
  sendAprsCrc();
  sendAprsFlag(3);
}

void convert_degrees_to_dmh(long x, int16_t* degrees, uint8_t* minutes, uint8_t* h_minutes) {
  uint8_t sign = (uint8_t)(x > 0 ? 1 : 0);
  if (!sign) {
    x = -(x);
  }
  *degrees = (int16_t)(x / 1000000);
  x = x - (*degrees * 1000000);
  x = (x)*60 / 10000;
  *minutes = (uint8_t)(x / 100);
  *h_minutes = (uint8_t)(x - (*minutes * 100));
  if (!sign) {
    *degrees = (int16_t) - *degrees;
  }
}

void aprsWxFormat(float latitude, float longitude, char* aprsMessage, size_t aprsMessageSize) {
  char latBuffer[10];
  char lonBuffer[11];

  int16_t latDegrees;
  uint8_t latMinutes, latHMinutes;
  convert_degrees_to_dmh((long)(latitude * 1000000), &latDegrees, &latMinutes, &latHMinutes);
  char latHemisphere = (latitude >= 0) ? 'N' : 'S';
  snprintf(latBuffer, sizeof(latBuffer), "%02d%02d.%02d%c", abs(latDegrees), latMinutes, latHMinutes, latHemisphere);

  int16_t lonDegrees;
  uint8_t lonMinutes, lonHMinutes;
  convert_degrees_to_dmh((long)(longitude * 1000000), &lonDegrees, &lonMinutes, &lonHMinutes);
  char lonHemisphere = (longitude >= 0) ? 'E' : 'W';
  snprintf(lonBuffer, sizeof(lonBuffer), "%03d%02d.%02d%c", abs(lonDegrees), lonMinutes, lonHMinutes, lonHemisphere);

  long altM = lroundf(gpsAlt);
  if (altM < 0) altM = 0;
  long altFeet = lroundf(gpsAlt * 3.28084f);
  if (altFeet < 0) altFeet = 0;

  float tempC;
  if (sensorBoomEnable && !sensorBoomFault) {
    tempC = mainTemperatureValue;
  } else {
    tempC = internalTemperatureCalibrated();
  }
  int tailTempC = static_cast<int>(round(tempC));

  int vBatMv = static_cast<int>(readBatteryVoltage() * 1000);

  const char* customComment = aprsComment.c_str();
  while (*customComment == ' ' || *customComment == '\t') customComment++;

  if (aprsSymbolCode != '_') {
    if (*customComment != '\0') {
      snprintf(aprsMessage, aprsMessageSize, "!%s%c%s%c/A=%06ld T=%dC U=%dmV %s",
               latBuffer, aprsSymbolTable, lonBuffer, aprsSymbolCode,
               altFeet, tailTempC, vBatMv, customComment);
    } else {
      snprintf(aprsMessage, aprsMessageSize, "!%s%c%s%c/A=%06ld T=%dC U=%dmV",
               latBuffer, aprsSymbolTable, lonBuffer, aprsSymbolCode,
               altFeet, tailTempC, vBatMv);
    }
    return;
  }

  int wxTemperatureF = static_cast<int>(round(tempC * 9.0f / 5.0f + 32.0f));

  int wxHumidity = 0;
  if (humidityValue >= 100) {
    wxHumidity = 0;
  } else if (humidityValue <= 0) {
    wxHumidity = 1;
  } else {
    wxHumidity = (int)humidityValue;
  }

  int wxPressure = (int)(pressureValue * 10.0f);

  char wxTempStr[8];
  if (wxTemperatureF < 0) {
    snprintf(wxTempStr, sizeof(wxTempStr), "t-%02d", abs(wxTemperatureF));
  } else {
    snprintf(wxTempStr, sizeof(wxTempStr), "t%03d", wxTemperatureF);
  }

  char wxBody[48];
  if (pressureMode == 1 && pressureValue > 0.0f) {
    snprintf(wxBody, sizeof(wxBody), ".../...g...%sh%02db%05d", wxTempStr, wxHumidity, wxPressure);
  } else {
    snprintf(wxBody, sizeof(wxBody), ".../...g...%sh%02d", wxTempStr, wxHumidity);
  }

  if (*customComment != '\0') {
    snprintf(aprsMessage, aprsMessageSize, "!%s%c%s%c%s U=%dmV A=%ldm %s",
             latBuffer, aprsSymbolTable, lonBuffer, aprsSymbolCode,
             wxBody, vBatMv, altM, customComment);
  } else {
    snprintf(aprsMessage, aprsMessageSize, "!%s%c%s%c%s U=%dmV A=%ldm",
             latBuffer, aprsSymbolTable, lonBuffer, aprsSymbolCode,
             wxBody, vBatMv, altM);
  }
}

void redLed() {
  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, HIGH);
}

void greenLed() {
  digitalWrite(RED_LED_PIN, HIGH);
  digitalWrite(GREEN_LED_PIN, LOW);
}

void orangeLed() {
  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);
}

void bothLedOff() {
  digitalWrite(RED_LED_PIN, HIGH);
  digitalWrite(GREEN_LED_PIN, HIGH);
}

static void ledAliveTick(uint32_t now) {
  if (ledMode != LED_MODE_FULL) return;
  static uint32_t nextAliveMs = 0;
  static uint32_t aliveStartMs = 0;
  if (nextAliveMs == 0) nextAliveMs = now + ledAliveIntervalMs;
  if (ledAliveActive) {
    if ((uint32_t)(now - aliveStartMs) >= ledAliveBlinkMs) {
      ledAliveActive = false;
      if (radioTxActive) {
        if (ledTxOn) redLed(); else bothLedOff();
      } else if (ledSearchingGps) {
        digitalWrite(RED_LED_PIN, LOW);
        digitalWrite(GREEN_LED_PIN, LOW);
      } else {
        bothLedOff();
      }
    }
  } else if ((int32_t)(now - nextAliveMs) >= 0) {
    nextAliveMs = now + ledAliveIntervalMs;
    aliveStartMs = now;
    ledAliveActive = true;
    greenLed();
  }
}

extern "C" void HAL_SYSTICK_Callback(void) {
  if (!ledPinsReady) return;
  uint32_t now = millis();

  static int8_t lastFlash = -1;

  if (ledTxFlashActive) {
    if ((uint32_t)(now - ledTxFlashStartMs) >= ledMinimalFlashMs) {
      ledTxFlashActive = false;
      bothLedOff();
    }
    return;
  }

  if (radioTxActive) {
    ledFixFlashActive = false;
    lastFlash = -1;
    ledAliveTick(now);
    return;
  }

  if (ledFixFlashActive) {
    uint32_t t = now - ledFixFlashStartMs;
    const uint32_t fixHalfSteps = (ledMode == LED_MODE_MINIMAL) ? 2UL : 8UL;
    if (t < fixHalfSteps * ledFixFlashStepMs) {
      int8_t on = (((t / ledFixFlashStepMs) & 1U) == 0U) ? 1 : 0;
      if (on != lastFlash) {
        lastFlash = on;
        digitalWrite(GREEN_LED_PIN, on ? LOW : HIGH);
      }
      return;
    }
    ledFixFlashActive = false;
    lastFlash = -1;
    bothLedOff();
    return;
  }

  ledAliveTick(now);
}

void updateStatusLeds() {
  static bool prevSearching = false;

  if (radioTxActive) {
    ledFixFlashActive = false;
    if (ledMode != LED_MODE_MINIMAL && !ledAliveActive) redLed();
    return;
  }

  if (ledFixFlashActive) return;

  bool searchingGps = (gpsOperationMode != 0 && (gpsSats < 4 || !gps.location.isValid()));
  ledSearchingGps = searchingGps && ledMode != LED_MODE_MINIMAL;

  if (searchingGps) {
    if (ledMode != LED_MODE_MINIMAL) {
      if (!ledAliveActive) {
        digitalWrite(RED_LED_PIN, LOW);
        digitalWrite(GREEN_LED_PIN, LOW);
      }
    } else if (!ledTxFlashActive) {
      bothLedOff();
    }
  } else {
    if (!ledAliveActive && !ledTxFlashActive) bothLedOff();
    if (prevSearching) {
      ledFixFlashStartMs = millis();
      ledFixFlashActive = true;
    }
  }
  prevSearching = searchingGps;
}

void autoResetHandler() {
  if (millis() >= SYSTEM_RESET_PERIOD) {
    NVIC_SystemReset();
  }
}

void morseTx() {
  aprsPrepared = false;
  if (morseEnable) {
    if (xdataPortMode == 1) {
      xdataSerial.println("[info]: Morse mode enabled");
    }

    if (radioEnablePA) {
      morseMsg = morseBeaconText;
      const char* morseMsgCstr = morseMsg.c_str();
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: Morse payload created: ");
        xdataSerial.println(morseMsg);
        xdataSerial.println();
      }

      txIsMorse = true;
      float morseFreq = morseFrequencyMhz;
      setRadioPower(morseRadioPower);
      setRadioModulation(0);
      setRadioFrequency(morseFreq);

      if (xdataPortMode == 1) {
        xdataSerial.print("[info]: Morse transmitting on (MHz): ");
        xdataSerial.println(morseFreq);
      }

      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: Transmitting morse...");
      }

      transmitMorseString(morseMsgCstr, morseUnitTime);
      radioDisableTx();
      txIsMorse = false;

      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: Morse TX done");
      }

    } else {
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: radioEnablePA false, won't transmit");
      }
    }
  }
}

void rttyTx() {
  aprsPrepared = false;
  if (rttyEnable) {
    if (gpsOperationMode != 0 && gpsSats < 4) {
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: RTTY TX skipped - no GPS lock");
      }
      return;
    }

    if (xdataPortMode == 1) {
      xdataSerial.println("[info]: RTTY mode enabled");
    }

    if (radioEnablePA) {
      rttyMsg = createRttyMorsePayload();

      const char* rttyMsgCstr = rttyMsg.c_str();
      if (xdataPortMode == 1) {
        xdataSerial.print("[info]: RTTY payload created: ");
        xdataSerial.println(rttyMsg);
        xdataSerial.println("");
      }

      float rttyFreq = rttyFrequencyMhz;
      setRadioPower(rttyRadioPower);
      setRadioModulation(2);
      setRadioFrequency(rttyFreq);
      if (xdataPortMode == 1) {
        xdataSerial.print("[info]: RTTY frequency set to (MHz): ");
        xdataSerial.println(rttyFreq);
      }

      radioEnableTx();

      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: Transmitting RTTY");
      }

      sendRTTYPacket(rttyMsgCstr);
      radioDisableTx();

      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: RTTY TX done");
      }

    } else {
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: radioEnablePA false, won' transmit");
      }
    }
  }
}

void aprsPrepare() {
  if (!aprsEnable || !radioEnablePA) return;
  setRadioPower(aprsRadioPower);
  setRadioModulation(2);
  setRadioFrequency(aprsFreqTable[0] - aprsFreqShiftMHz);
  aprsWxFormat(gpsLat, gpsLong, aprsWxMsg, sizeof(aprsWxMsg));
  aprsPrepared = true;
  aprsPreparedAtMs = millis();
}

void aprsTx() {
  if (aprsEnable) {
    if (gpsOperationMode != 0 && gpsSats < 4) {
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: APRS TX skipped - no GPS lock");
      }
      return;
    }

    int tableSize = sizeof(aprsFreqTable) / sizeof(aprsFreqTable[0]);

    const bool preReady = aprsPrepared && (millis() - aprsPreparedAtMs) < 2000UL;
    if (xdataPortMode == 1 && !preReady) {
      xdataSerial.println("[info]: APRS mode enabled");
    }

    if (radioEnablePA) {
      for (int f = 0; f < tableSize; f++) {
        float currentFreq = aprsFreqTable[f];
        float adjustedFreq = currentFreq - aprsFreqShiftMHz;

        const bool preDone = (f == 0) && preReady;
        if (!preDone) {
          setRadioPower(aprsRadioPower);
          setRadioModulation(2);
          setRadioFrequency(adjustedFreq);

          if (xdataPortMode == 1) {
            xdataSerial.print("[info]: APRS frequency set to (MHz): ");
            xdataSerial.println(adjustedFreq, 3);
            xdataSerial.println("[info]: Transmitting APRS");
          }

          aprsWxFormat(gpsLat, gpsLong, aprsWxMsg, sizeof(aprsWxMsg));
        }

        radioEnableTx();
        for (int i = 0; i < 128; i++) {
          aprsSendMark();
        }
        sendAprsPacket();
        writeRegister(0x73, 0x00);
        radioDisableTx();
        aprsPrepared = false;

        if (xdataPortMode == 1) {
          xdataSerial.print("[info]: APRS TX done on index: ");
          xdataSerial.println(f);
        }

        if (f < (tableSize - 1)) delay(200);
      }
    } else {
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: radioEnablePA false, won't transmit");
      }
    }
  }
}

void setStage(const char* code) {
  if (xdataPortMode == 1) {
    xdataSerial.print(F("[stage]: "));
    xdataSerial.println(code);
  }
}

void temperatureCalibration() {
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Temp cal - reading sensors...");
  }

  if (autoTemperatureCalibration) {

    if (autoTemperatureCalibrationMethod == 1) {
      setStage("11");
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: temp cal: method 1 (const env T)");
      }
    } else if (autoTemperatureCalibrationMethod == 2) {
      setStage("12");
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: temp cal: method 2 (PCB poly)");
      }
    }

    mainTemperatureCorrectionC = 0;
    sensorBoomHandler();

    if (autoTemperatureCalibrationMethod == 1) {
      mainTemperatureCorrectionC = environmentStartupAirTemperature - mainTemperatureValue;

      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: temp cal: env constant applied");
      }
    } else if (autoTemperatureCalibrationMethod == 2) {
      float internalTemperature = readAvgIntTemp();
      float it2 = internalTemperature * internalTemperature;
      float it3 = it2 * internalTemperature;
      float selfHeatingCorrectedInternalTemperature = -8.5f + 1.307f * internalTemperature - 0.001461f * it2 - 0.000082f * it3;
      mainTemperatureCorrectionC = selfHeatingCorrectedInternalTemperature - mainTemperatureValue;

      if (xdataPortMode == 1) {
        xdataSerial.print("[info]: PCB=");
        xdataSerial.print(internalTemperature);
        xdataSerial.print("C est_air=");
        xdataSerial.print(selfHeatingCorrectedInternalTemperature);
        xdataSerial.println("C");
      }
    }

    if (xdataPortMode == 1) {
      xdataSerial.print("mainTemperatureCorrectionC = ");
      xdataSerial.print(mainTemperatureCorrectionC);
      xdataSerial.println("*C");
    }
  }
  if (autoHumidityModuleTemperatureCorrection) {
    setStage("15");

    extHeaterTemperatureCorrectionC = 0;
    sensorBoomHandler();
    extHeaterTemperatureCorrectionC = mainTemperatureValue - extHeaterTemperatureValue;

    if (xdataPortMode == 1) {
      xdataSerial.print("[info]: extHeater cal offset = ");
      xdataSerial.print(extHeaterTemperatureCorrectionC);
      xdataSerial.println("*C");
    }
  }

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Temp cal complete");
  }
}

void reconditioningPhase() {
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Reconditioning skipped (heaters removed)");
  }
  setStage("20");
}

void zeroHumidityCheck() {
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Zero-humidity cal skipped (heaters removed)");
  }
  setStage("21");
}


bool temperatureCheckError = false;
bool humidityCheckError    = false;

#if defined(RSM4x4) || defined(RSM4x2)

void temperatureCheck() {
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Factory temperature CHECK...");
  }
  setStage("13");

  for (int attempt = 1; attempt <= 3; attempt++) {
    sensorBoomHandler();
    buttonHandlerSimplified();
    interfaceHandler();

    if (sensorBoomMainTempError || sensorBoomHumidityModuleError) {
      temperatureCheckError = true; calibrationError = true;
      if (xdataPortMode == 1) {
        xdataSerial.println("[err]: temperature CHECK - sensor boom error");
      }
      return;
    }

    float diff = mainTemperatureValue - extHeaterTemperatureValue;
    if (diff < 0) diff = -diff;

    if (diff <= 3.0f) {
      temperatureCheckError = false;
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: temperature CHECK passed");
      }
      return;
    }

    if (xdataPortMode == 1) {
      xdataSerial.print("[warn]: temperature CHECK attempt "); xdataSerial.print(attempt);
      xdataSerial.print("/3 - sensors differ by "); xdataSerial.print(diff); xdataSerial.println(" C (>3)");
    }
    if (attempt < 3) delay(800);
  }

  temperatureCheckError = true; calibrationError = true;
  if (xdataPortMode == 1) {
    xdataSerial.println("[err]: temperature CHECK FAILED after 3 attempts (>3 C)");
  }
}

void humidityCheck() {
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Factory humidity CHECK skipped (heaters removed)");
  }
  setStage("22");
  humidityCheckError = false;
}
#endif

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
// RS41-VCK: Heaters completely removed from flight logic - ensure off
void flightHeatingHandler() {
  selectReferencesHeater(0);
}

float readMcuTemperature() {
#if defined(ATEMP)
  float tsRaw = (float)analogRead(ATEMP);
  #if defined(RSM4x4) && defined(TEMPSENSOR_CAL1_ADDR) && defined(TEMPSENSOR_CAL2_ADDR)
    const uint16_t c1 = *TEMPSENSOR_CAL1_ADDR;
    const uint16_t c2 = *TEMPSENSOR_CAL2_ADDR;
    if (c2 == c1) return (float)readAvgIntTemp();
    #if defined(AVREF) && defined(VREFINT_CAL_ADDR)
      uint32_t vrefRaw = analogRead(AVREF);
      if (vrefRaw > 0) tsRaw = tsRaw * (float)(*VREFINT_CAL_ADDR) / (float)vrefRaw;
    #endif
    return (float)(TEMPSENSOR_CAL2_TEMP - TEMPSENSOR_CAL1_TEMP) * (tsRaw - (float)c1) / (float)(c2 - c1) + (float)TEMPSENSOR_CAL1_TEMP;
  #else
    float vSense = (tsRaw / 1024.0f) * 3.0f;
    return (cpuTempSensorVoltageAt25degC - vSense) / 0.0043f + 25.0f;
  #endif
#else
  return (float)readAvgIntTemp();
#endif
}

int readAvgIntTemp() {
  int radioTemp = static_cast<int>(readRadioTemp());
  int thermistorTemp = static_cast<int>(readThermistorTemp());

  if (abs(radioTemp) > 120) {
    radioTemp = thermistorTemp;
  } else if (abs(thermistorTemp) > 150) {
    thermistorTemp = radioTemp;
  }

  long sum = (long)radioTemp + thermistorTemp;
  int count = 2;

  if (pressureMode == 1 && pressureSensorPresent) {
    sum += static_cast<int>(rpm411InternalTemperature);
    count++;
  }

#if defined(ATEMP)
  int mcuTemp = static_cast<int>(readMcuTemperature());
  if (abs(mcuTemp) < 150) { sum += mcuTemp; count++; }
#endif

  return static_cast<int>(sum / count);
}

float internalTemperatureCalibrated() {
  return (float)readAvgIntTemp() + internalTempOffsetC;
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
// RS41-VCK: Heaters permanently removed - pins always held LOW
void humidityModuleHeaterPowerControl(unsigned int heaterPower) {
  (void)heaterPower;
  analogWrite(HEAT_HUM1, 0);
  analogWrite(HEAT_HUM2, 0);
  digitalWrite(HEAT_HUM1, LOW);
  digitalWrite(HEAT_HUM2, LOW);
}

// [RS41-NFW-SA] Source-Available Module - NOT under GPL-3.0. See LICENSING.md and LICENSE.source-available.
void gpsQuietMode() {
    if (xdataPortMode == 1) xdataSerial.println(F("[info]: Entering GPS Quiet Mode"));

    setStage("31");

    unsigned long startQuietMillis = millis();
    unsigned long lastUpdate = startQuietMillis;
    unsigned long fixHeldSince = 0;

    while ((millis() - startQuietMillis < radioSilenceDuration) && !cancelGpsImprovement) {

        if (gpsSats >= 4) {
            if (fixHeldSince == 0) {
                fixHeldSince = millis();
                if (improvedGpsHoldAfterFix > 0 && xdataPortMode == 1) {
                    xdataSerial.print(F("[info]: fix acquired, holding quiet "));
                    xdataSerial.print(improvedGpsHoldAfterFix / 1000);
                    xdataSerial.println(F("s more"));
                }
            }
            if (millis() - fixHeldSince >= improvedGpsHoldAfterFix) break;
        } else {
            fixHeldSince = 0;
        }

        unsigned long now = millis();
        unsigned long elapsed = now - lastUpdate;

        if (elapsed > 0) {
            sch_sysMs += elapsed;
            lastUpdate = now;
        }

        updateStatusLeds();

        gpsHandler();
        buttonHandler();
        interfaceHandler();
        sensorBoomHandler();
        pressureHandler();
    }

    if (gpsSats >= 4) setStage("32");

    if (xdataPortMode == 1) xdataSerial.println(F("[info]: Exiting GPS Quiet Mode"));

    sch_lastMillis = millis();
}

static void sch_tickTime() {
  unsigned long now = millis();
  sch_sysMs += (now >= sch_lastMillis) ? (now - sch_lastMillis) : now;
  sch_lastMillis = now;
}

static unsigned long sch_nextSlot(unsigned long nowMs, uint16_t periodSec) {
  if (periodSec == 0) return 0xFFFFFFFFUL;
  const unsigned long pMs = (unsigned long)periodSec * 1000UL;
  unsigned long next = (nowMs / pMs) * pMs;
  if (next <= nowMs) next += pMs;
  return next;
}

static void sch_syncGps(bool smallOnly) {
  if (!gps.time.isValid() || gps.time.age() > 6000) {
    if (sch_gpsSynced && xdataPortMode == 1)
      xdataSerial.println(F("[sch]: GPS sync lost"));
    sch_gpsSynced = false;
    return;
  }

  long gpsTodMs =
      (long)gps.time.hour()   * 3600000L +
      (long)gps.time.minute() * 60000L   +
      (long)gps.time.second() * 1000L    +
      gps.timeNano / 1000000L +
      (long)gps.time.age();

  while (gpsTodMs < 0)          gpsTodMs += 86400000L;
  while (gpsTodMs >= 86400000L) gpsTodMs -= 86400000L;

  if (smallOnly && !sch_everSeeded) return;
  if (!sch_everSeeded) {
    sch_sysMs = gpsTodMs;
    sch_lastMillis = millis();
    sch_nextAprsMs = sch_nextRttyMs = sch_nextMorseMs = 0;
    sch_everSeeded = true;
    sch_gpsSynced  = true;
    if (xdataPortMode == 1) {
      xdataSerial.print(F("[sch]: GPS synced UTC "));
      if (gps.time.hour()   < 10) xdataSerial.print('0'); xdataSerial.print(gps.time.hour());   xdataSerial.print(':');
      if (gps.time.minute() < 10) xdataSerial.print('0'); xdataSerial.print(gps.time.minute()); xdataSerial.print(':');
      if (gps.time.second() < 10) xdataSerial.print('0'); xdataSerial.println(gps.time.second());
    }
    return;
  }

  long diffMs = (long)gpsTodMs - (long)(sch_sysMs % 86400000UL);
  if (diffMs >  43200000L) diffMs -= 86400000L;
  if (diffMs < -43200000L) diffMs += 86400000L;

  if (smallOnly && labs(diffMs) >= 2000) return;
  if (labs(diffMs) >= 2000) {
    sch_sysMs = (unsigned long)((long)sch_sysMs + diffMs);
    sch_lastMillis = millis();
    sch_nextAprsMs = sch_nextRttyMs = sch_nextMorseMs = 0;
    if (xdataPortMode == 1) {
      xdataSerial.print(F("[sch]: GPS large adj ")); xdataSerial.print(diffMs);
      xdataSerial.println(F("ms -> rescheduled"));
    }
  } else if (labs(diffMs) >= 30) {
    sch_sysMs = (unsigned long)((long)sch_sysMs + diffMs);
    sch_lastMillis = millis();
  }

  if (!sch_gpsSynced) {
    sch_gpsSynced = true;
    if (xdataPortMode == 1) {
      xdataSerial.print(F("[sch]: GPS resynced UTC "));
      if (gps.time.hour()   < 10) xdataSerial.print('0'); xdataSerial.print(gps.time.hour());   xdataSerial.print(':');
      if (gps.time.minute() < 10) xdataSerial.print('0'); xdataSerial.print(gps.time.minute()); xdataSerial.print(':');
      if (gps.time.second() < 10) xdataSerial.print('0'); xdataSerial.println(gps.time.second());
    }
  }
}

void schedulerInit() {
  sch_lastMillis = millis();
  sch_sysMs      = 0;
  sch_gpsSynced  = false;
  sch_everSeeded = (gpsOperationMode == 0);
  sch_nextAprsMs = sch_nextRttyMs = sch_nextMorseMs = 0;
  sch_lastSensorBoom = sch_lastPressure = sch_lastInterface = 0;
  sch_lastGps = 0;

  uint16_t fastIv = 0xFFFF;
  if (aprsEnable    && aprsTimeSyncSeconds    < FAST_TX_MIN_SYNC_SECONDS && aprsTimeSyncSeconds    < fastIv) fastIv = aprsTimeSyncSeconds;
  if (rttyEnable    && rttyTimeSyncSeconds    < FAST_TX_MIN_SYNC_SECONDS && rttyTimeSyncSeconds    < fastIv) fastIv = rttyTimeSyncSeconds;
  if (morseEnable   && morseTimeSyncSeconds   < FAST_TX_MIN_SYNC_SECONDS && morseTimeSyncSeconds   < fastIv) fastIv = morseTimeSyncSeconds;
  fastTxMode    = (fastIv != 0xFFFF);
  fastTxDelayMs = fastTxMode ? ((unsigned long)fastIv * 1000UL) : 0;

  if (xdataPortMode == 1 && fastTxMode) {
    xdataSerial.print(F("[sch]: simple fast-TX mode - delay "));
    xdataSerial.print(fastTxDelayMs);
    xdataSerial.println(F(" ms between cycles, no GPS-clock sync"));
  }
}

static void beaconIdleStep() {
  const unsigned long now = millis();

  static unsigned long tFast = 0, tSlow = 0;
  if ((now - tFast) >= 20UL) {
    tFast = now;
    xdataCmdDrain();
    if (buttonMode != 0) buttonHandler();
  }
  if ((now - tSlow) >= 1000UL) {
    tSlow = now;
    powerHandler();
    autoResetHandler();
  }

  if (sensorBoomEnable && (now - sch_lastSensorBoom) >= 10000UL) {
    sensorBoomHandler();
    sch_lastSensorBoom = millis();
  }

  if (gpsOperationMode != 0 && gpsPoweredOn) {
    while (gpsSerial.available()) {
      gps.encode((uint8_t)gpsSerial.read());
    }
  }

  if ((now - sch_lastInterface) >= 10000UL) {
    interfaceHandler();
    sch_lastInterface = millis();
  }

  static unsigned long tStatus = 0;
  if ((now - tStatus) >= 50UL) {
    updateStatusLeds();
    tStatus = now;
  }

  __WFI();
}

void schedulerLoop() {

  if (xdataPortMode == 1) {
    static unsigned long _hbMs = 0;
    if (millis() - _hbMs >= 60000UL) {
      _hbMs = millis();
      xdataSerial.print(F("[info]: up="));
      xdataSerial.print(millis() / 60000UL);
      xdataSerial.print(F("m sats="));
      xdataSerial.print(gpsSats);
      xdataSerial.print(F(" gpsRd="));
      xdataSerial.print((millis() - sch_lastGps) / 1000UL);
      xdataSerial.print(F(" tAge="));
      xdataSerial.print(gps.time.isValid() ? (gps.time.age() / 1000UL) : 9999UL);
      xdataSerial.print(F(" bat="));
      xdataSerial.print(readBatteryVoltage(), 2);
      xdataSerial.print(F("V T="));
      xdataSerial.print(mainTemperatureValue, 1);
      xdataSerial.print(F("C H="));
      xdataSerial.print(humidityValue);
      if (err) {
        xdataSerial.print(F("% ERR"));
        if (sensorBoomFault)  xdataSerial.print(F(" sensorBoom"));
        if (calibrationError) xdataSerial.print(F(" calibration"));
        if (rpm411Error)      xdataSerial.print(F(" rpm411"));
        xdataSerial.println();
      } else {
        xdataSerial.println(F("% OK"));
      }
      serialStatusHandler();
    }
  }

  sch_tickTime();
  if (!sch_idleSleeping) sch_syncGps(false);

  static unsigned long _lowSatsSince = 0;
  if (gpsSats < 4) { if (_lowSatsSince == 0) _lowSatsSince = millis(); }
  else _lowSatsSince = 0;
  bool sustainedLowSats = (_lowSatsSince != 0 && (millis() - _lowSatsSince) > 3000UL);

  if (improvedGpsPerformance && gpsOperationMode != 0 && !cancelGpsImprovement && sustainedLowSats) {
    gpsQuietMode();
    sch_tickTime();
  }

  if (fastTxMode) {
    gpsHandler();        sch_lastGps = millis();

    if (sensorBoomEnable) {
      sensorBoomHandler(); sch_lastSensorBoom = millis();
    }
    pressureHandler();   sch_lastPressure = millis();
    interfaceHandler();  sch_lastInterface = millis();

    if (aprsEnable)    { aprsTx();    }
    if (rttyEnable)    { rttyTx();    }
    if (morseEnable)   { morseTx();   }

    xdataCmdDrain();
    deviceStatusHandler();
    buttonHandler();
    powerHandler();
    flightHeatingHandler();
    autoResetHandler();

    unsigned long waitMs = (fastTxDelayMs < 1000) ? 1000UL : fastTxDelayMs;
    unsigned long waitStart = millis();
    bothLedOff();
    while (millis() - waitStart < waitMs) {
      buttonHandler();
      #if defined(__arm__)
      __WFI();
      #endif
    }
    return;
  }

  unsigned long nowMs = sch_sysMs;
  if (aprsEnable    && sch_nextAprsMs    == 0) sch_nextAprsMs    = sch_nextSlot(nowMs, aprsTimeSyncSeconds);
  if (rttyEnable    && sch_nextRttyMs    == 0) sch_nextRttyMs    = sch_nextSlot(nowMs, rttyTimeSyncSeconds);
  if (morseEnable   && sch_nextMorseMs   == 0) sch_nextMorseMs   = sch_nextSlot(nowMs, morseTimeSyncSeconds);

  unsigned long minToTxMs = 0xFFFFFFFFUL;
  {
    auto track = [&](bool en, unsigned long nxt) {
      if (!en || nxt == 0 || nxt == 0xFFFFFFFFUL) return;
      unsigned long d = (nxt > nowMs) ? (nxt - nowMs) : 0UL;
      if (d < minToTxMs) minToTxMs = d;
    };
    track(aprsEnable,    sch_nextAprsMs);
    track(rttyEnable,    sch_nextRttyMs);
    track(morseEnable,   sch_nextMorseMs);
  }

  const bool energySaverActive = (minToTxMs != 0xFFFFFFFFUL && minToTxMs > 3500UL);
  if (energySaverActive) {
    const unsigned long prepMs = (gpsOperationMode != 0) ? 30000UL : 3500UL;
    if (sch_everSeeded && minToTxMs > prepMs) {
      sch_idleSleeping = true;
      beaconIdleStep();
      return;
    }
    sch_idleSleeping = false;
  }

  {
    unsigned long hw       = millis();
    unsigned long boomAge  = hw - sch_lastSensorBoom;
    unsigned long pressAge = hw - sch_lastPressure;
    unsigned long ifaceAge = hw - sch_lastInterface;

    const bool txImminent = (minToTxMs < 2000UL);
    const bool boomStale  = (boomAge  > 10000UL);
    const bool pressStale = (pressAge > 10000UL);
    const bool ifaceStale = (ifaceAge > 10000UL);

    const bool boomDue  = (hw - sch_lastSensorBoom) > 2000UL;
    const bool pressDue = (hw - sch_lastPressure)   > 2000UL;
    if ((!txImminent && boomDue) || boomStale) {
      sensorBoomHandler();
      sch_lastSensorBoom = millis();
    }

    if ((!txImminent && pressDue) || pressStale) {
      pressureHandler();
      sch_lastPressure = millis();
    }

    if ((!txImminent && ifaceAge > 3000UL) || ifaceStale) {
      interfaceHandler();
      sch_lastInterface = millis();
    }
  }

  {
    const bool txImminent = (minToTxMs < 2500UL);
    const unsigned long hw2    = millis();
    const unsigned long gpsAge = hw2 - sch_lastGps;

    if (!txImminent) {
      gpsHandler();
      sch_lastGps = millis();
    } else if (gpsOperationMode != 0 && gpsAge > 2000UL) {
      while (gpsSerial.available()) gps.encode((uint8_t)gpsSerial.read());
      gpsCommitReadings();
    }
  }
  xdataCmdDrain();
  deviceStatusHandler();
  buttonHandler();
  powerHandler();
  autoResetHandler();


  {
    sch_tickTime();
    nowMs = sch_sysMs;

    unsigned long nearestMs = 0xFFFFFFFFUL;
    auto findNearest = [&](bool en, unsigned long nxt) {
      if (!en || nxt == 0 || nxt == 0xFFFFFFFFUL) return;
      if (nxt < nearestMs) nearestMs = nxt;
    };
    findNearest(aprsEnable,    sch_nextAprsMs);
    findNearest(rttyEnable,    sch_nextRttyMs);
    findNearest(morseEnable,   sch_nextMorseMs);

    const unsigned long fireMs = nearestMs;
    if (nearestMs != 0xFFFFFFFFUL && fireMs > nowMs) {
      unsigned long toWait = fireMs - nowMs;
      if (toWait < 2500UL) {
        if (xdataPortMode == 1) {
          xdataSerial.print(F("[sch]: pre-TX wait ")); xdataSerial.print(toWait); xdataSerial.println(F("ms"));
        }
        unsigned long bailAt = millis() + toWait + 1500UL;
        while (sch_sysMs < fireMs) {
          sch_tickTime();
          if (millis() > bailAt) break;
          if (gpsOperationMode != 0) {
            while (gpsSerial.available()) gps.encode((uint8_t)gpsSerial.read());
            sch_syncGps(true);
          }
          if (aprsEnable && !aprsPrepared && sch_nextAprsMs == nearestMs &&
              fireMs > sch_sysMs + 5UL && (fireMs - sch_sysMs) < 400UL) {
            aprsPrepare();
            sch_tickTime();
          }
          if (nearestMs > sch_sysMs + 1000UL && (millis() - sch_lastSensorBoom) > 2000UL) {
            sensorBoomHandler(); sch_lastSensorBoom = millis();
            pressureHandler();   sch_lastPressure   = millis();
            sch_tickTime();
          }
          if (!aprsPrepared && nearestMs > sch_sysMs + 450UL && (millis() - sch_lastInterface) > 400UL) {
            interfaceHandler(); sch_lastInterface = millis(); sch_tickTime();
          }
          buttonHandler();
          delayMicroseconds(200);
        }
      }
    }
  }

  {
    bool anyDone;
    bool burstRefreshed = false;
    do {
      anyDone = false;
      sch_tickTime();
      nowMs = sch_sysMs;

      unsigned long pickMs  = 0xFFFFFFFFUL;
      int           pickIdx = -1;

      auto checkMode = [&](bool en, unsigned long &nxt, uint16_t per, int idx) {
        if (!en || nxt == 0 || nxt == 0xFFFFFFFFUL) return;
        if (nowMs < nxt) return;
        if (sch_lastTxHw[idx] != 0 && (millis() - sch_lastTxHw[idx]) < ((unsigned long)per * 500UL)) {
          return;
        }
        long overdue  = (long)(nowMs - nxt);
        long periodMs = (long)per * 1000L;
        if (overdue >= periodMs) {
          if (xdataPortMode == 1) {
            xdataSerial.print(F("[sch]: skip (late ")); xdataSerial.print(overdue / 1000); xdataSerial.println(F("s)"));
          }
          nxt = sch_nextSlot(nowMs, per);
          anyDone = true;
        } else if (nxt < pickMs) {
          pickMs  = nxt;
          pickIdx = idx;
        }
      };

      checkMode(aprsEnable,    sch_nextAprsMs,    aprsTimeSyncSeconds,    0);
      checkMode(rttyEnable,    sch_nextRttyMs,    rttyTimeSyncSeconds,    1);
      checkMode(morseEnable,   sch_nextMorseMs,   morseTimeSyncSeconds,   2);

      if (pickIdx >= 0) {
        if (!burstRefreshed) {
          if ((millis() - sch_lastSensorBoom) > 2000UL) {
            sensorBoomHandler(); sch_lastSensorBoom = millis();
          }
          if ((millis() - sch_lastPressure) > 2000UL) {
            pressureHandler(); sch_lastPressure = millis();
          }
          burstRefreshed = true;
        }

        if (xdataPortMode == 1) {
          const char* modeNames[] = {"APRS","RTTY","Morse"};
          xdataSerial.print(F("[sch]: TX ")); xdataSerial.println(modeNames[pickIdx]);
        }

        sch_lastTxHw[pickIdx] = millis();

        switch (pickIdx) {
          case 0: aprsTx();    sch_tickTime(); sch_nextAprsMs    = sch_nextSlot(sch_sysMs, aprsTimeSyncSeconds);    break;
          case 1: rttyTx();    sch_tickTime(); sch_nextRttyMs    = sch_nextSlot(sch_sysMs, rttyTimeSyncSeconds);    break;
          case 2: morseTx();   sch_tickTime(); sch_nextMorseMs   = sch_nextSlot(sch_sysMs, morseTimeSyncSeconds);   break;
        }
        bothLedOff();
        if (gpsOperationMode != 0) {
          while (gpsSerial.available()) gpsSerial.read();
          gps.resetParse();
        }

        if (xdataPortMode == 1) {
          const char* modeNames[] = {"APRS","RTTY","Morse"};
          xdataSerial.print(F("[sch]: done ")); xdataSerial.println(modeNames[pickIdx]);
        }
        anyDone = true;
      }

    } while (anyDone);
  }

}

bool runXdataCommand(const char* line) {
  const char* cmd = strstr(line, "CMD:");
  if (cmd == NULL) return false;

  if (strncmp(cmd, "CMD:REBOOT", 10) == 0) {
    xdataSerial.println(F("[info]: Rebooting on command..."));
    delay(100);
    NVIC_SystemReset();
  } else if (strncmp(cmd, "CMD:SHUTDOWN", 12) == 0) {
    hardwarePowerShutdown();
  } else if (strncmp(cmd, "CMD:RECONDITION", 15) == 0 && sensorBoomEnable) {
    xdataSerial.println(F("[info]: Starting reconditioning..."));
    reconditioningPhase();
#if defined(RSM4x4)
  } else if (strncmp(cmd, "CMD:ZEROHUM", 11) == 0 && sensorBoomEnable && humidityModuleEnable) {
    xdataSerial.println(F("[info]: Starting zero-humidity calibration..."));
    zeroHumidityCheck();
    maxHumidityCapacitance = zeroHumidityCapacitance + humidityCapacitanceRangeDelta;
  } else if (strncmp(cmd, "CMD:TEMPCAL", 11) == 0 && sensorBoomEnable) {
    xdataSerial.println(F("[info]: Starting temperature calibration..."));
    temperatureCalibration();
  } else if (strncmp(cmd, "CMD:HUMDEBUG", 12) == 0 && sensorBoomEnable) {
    xdataSerial.println(F("[info]: Starting humidity range debug..."));
    humidityCalibrationDebug = true;
    humidityDeltaCalibrationDebug();
    humidityCalibrationDebug = false;
#endif
  } else if (strncmp(cmd, "CMD:HUMCHECK", 12) == 0 && sensorBoomEnable && humidityModuleEnable) {
    xdataSerial.println(F("[info]: Starting humidity CHECK..."));
    humidityCheck();
  } else if (strncmp(cmd, "CMD:STOP", 8) == 0) {
    _hrdStopRequested = true;
    xdataSerial.println(F("[info]: Stop requested."));
  } else {
    return false;
  }
  return true;
}

void xdataCmdDrain() {
  if (xdataPortMode != 1) return;
  static char _cmdBuf[40];
  static uint8_t _cmdLen = 0;
  while (xdataSerial.available()) {
    char c = (char)xdataSerial.read();
    if (c == '\n' || c == '\r') {
      if (_cmdLen > 0) {
        _cmdBuf[_cmdLen] = '\0';
        runXdataCommand(_cmdBuf);
        _cmdLen = 0;
      }
    } else if (_cmdLen < sizeof(_cmdBuf) - 1) {
      _cmdBuf[_cmdLen++] = c;
    } else {
      _cmdLen = 0;
    }
  }
}

void interfaceHandler() {
  xdataCmdDrain();
}

void humidityDeltaCalibrationDebug() {
  if (humidityCalibrationDebug) {
    setStage("25");
    if (xdataPortMode == 1) {
      xdataSerial.println("[info]: entering humidity delta calibration debug mode");
    }

    while (extHeaterTemperatureValue > 40) {
      if (xdataPortMode == 1) {
        xdataSerial.print("[info]: Cooldown (<40C) T=");
        xdataSerial.print(extHeaterTemperatureValue);
        xdataSerial.println(" *C");
      }

      orangeLed();
      delay(50);
      bothLedOff();

      sensorBoomHandler();
    }

    humidityCapacitanceRangeDelta = 0;

    setStage("26");
    if (xdataPortMode == 1) {
      xdataSerial.println("[info]: place at 100%RH, watch humidityCapacitanceRangeDelta");
    }

    float _capDeltaMax = 0.0f;
    for (;;) {
      greenLed();
      delay(50);
      bothLedOff();

      sensorBoomHandler();

      float _liveDelta = (humidityCapacitance - zeroHumidityCapacitance) * 1.08f;
      if (_liveDelta > _capDeltaMax) _capDeltaMax = _liveDelta;
      humidityCapacitanceRangeDelta = _capDeltaMax;

      if (xdataPortMode == 1) {
        xdataSerial.print("humidityCapacitance = ");
        xdataSerial.print(humidityCapacitance);
        xdataSerial.print(" uF,  live delta = ");
        xdataSerial.print(_liveDelta);
        xdataSerial.print(",  peak (record this) = ");
        xdataSerial.println(_capDeltaMax);
      }

      interfaceHandler();
      xdataCmdDrain();

      if (_hrdStopRequested) {
        _hrdStopRequested = false;
        if (xdataPortMode == 1) {
          xdataSerial.println("[info]: Humidity range debug stopped by command.");
        }
        break;
      }

      if (analogRead(VBTN_PIN) + 50 > analogRead(VBAT_PIN) && analogRead(VBAT_PIN) > 100) {
        setStage("27");
        if (xdataPortMode == 1) {
          xdataSerial.println("[info]: power off - set humidityCapacitanceRangeDelta, disable debug");
        }

        hardwarePowerShutdown();
      }
    }
  }
}

static uint8_t rpm411Transfer(uint8_t value) {
  digitalWrite(CS_SPI, LOW);
  delayMicroseconds(100);
  value = SPI_2.transfer(value);
  digitalWrite(CS_SPI, HIGH);
  delayMicroseconds(100);
  return value;
}

static bool rpm411Request(uint8_t command, uint16_t parameter, void *data, uint8_t n) {
  uint8_t b[28] = {command, 0, (uint8_t)parameter, (uint8_t)(parameter >> 8)};
  uint8_t len = 2;
  if (parameter) {
    b[1] = 2;
    len = 4;
  }
  uint16_t crc = (uint16_t)rttyCrc16Checksum(b, len);
  b[len++] = crc;
  b[len++] = crc >> 8;
  b[len++] = 0;
  for (uint8_t i = 0; i < len; i++) rpm411Transfer(b[i]);
  if (n == 0) return true;

  delayMicroseconds(rpm411ExternalClock ? 450 : 1500);
  for (uint8_t i = 0; i < sizeof(b); i++) b[i] = rpm411Transfer(0);
  crc = (uint16_t)rttyCrc16Checksum(b, n + 1);
  if (b[0] != n || b[n + 1] != (crc & 0xFF) || b[n + 2] != (crc >> 8)) return false;
  memcpy(data, b + 1, n);
  return true;
}

static void rpm411SetError(bool error) {
  if (error != rpm411Error && xdataPortMode == 1) {
    xdataSerial.println(error ? F("[err]: RPM411 connection error") : F("[info]: RPM411 OK"));
  }
  rpm411Error = error;
}

void initRPM411(uint8_t attempts) {
  uint8_t serial[8];
  bool found = false;
  while (attempts-- && !(found = rpm411Request(3, 40, serial, sizeof(serial)))) delay(60);
  rpm411SetError(!found);
}

static float rpm411Polynomial(const uint8_t *groups, float ratio, float t) {
  const float *c = rpm411Coefficients;
  float pressure = 0, power = 1;
  for (uint8_t i = 0; i < 4; i++) {
    float sum = 0;
    for (uint8_t k = groups[i]; k > 0; k--) sum = sum * ratio + c[k - 1];
    pressure += power * sum;
    power *= t;
    c += groups[i] + (i == 0);
  }
  return pressure;
}

void readRPM411() {
  static uint8_t failures = 0;
  uint8_t data[22];

  for (uint8_t damaged = 0; rpm411CoefficientCount < 18 && damaged < 3;) {
    delay(60);
    if (rpm411Request(3, 100 + 10 * rpm411CoefficientCount, &rpm411Coefficients[rpm411CoefficientCount], 4)) rpm411CoefficientCount++;
    else damaged++;
  }

  delay(10);
  rpm411Request(1, 0, nullptr, 0);
  delay(rpm411ExternalClock ? 200 : 550);
  rpm411FrameValid = rpm411Request(2, 0, data, sizeof(data));

  if (rpm411FrameValid) {
    uint32_t n[3];
    float t, p;
    memcpy(n, data, 12);
    memcpy(&t, data + 14, 4);
    memcpy(&p, data + 18, 4);
    rpm411FrameValid = t > -100.0f && t < 100.0f && p > 0.1f && p < 1200.0f;
    if (rpm411FrameValid) {
      if (rpm411CoefficientCount == 18) {
        const float ratio = rpm411Coefficients[6] * (float)(n[1] - n[0]) / (float)(n[2] - n[0]);
        if (fabsf(rpm411Polynomial(rpm411ModuleGroups, ratio, t) - p) < 0.1f) {
          p = rpm411Polynomial(rpm411Groups, ratio, t);
          if (rpm411Attempts < 4 && xdataPortMode == 1) xdataSerial.println(F("[info]: RPM411 coefficients OK"));
          rpm411Attempts = 4;
        } else if (rpm411Attempts < 3) {
          rpm411CoefficientCount = 0;
          if (++rpm411Attempts == 3 && xdataPortMode == 1) xdataSerial.println(F("[warn]: RPM411 coefficients do not fit, using its own pressure"));
        } else if (rpm411Attempts == 4) {
          rpm411CoefficientCount = rpm411Attempts = 0;
          rpm411SetError(true);
        }
      }
      rpm411InternalTemperature = t;
      rpm411Pressure = p;
      failures = 0;
      return;
    }
  }
  if (++failures >= 3) {
    failures = 0;
    rpm411SetError(true);
  }
}

void pressureHandler() {
  static unsigned long lastPressTxn = 0;
  static uint8_t initFails = 0;
  static bool pressureDead = false;
  if (pressureDead) return;
  if (millis() - lastPressTxn < 1000UL) return;
  lastPressTxn = millis();

  {
    if (rpm411Error) {
      if (++initFails > 5) {
        pressureDead = true;
        rpm411Error  = false;
        pressureSensorPresent = false;
        if (xdataPortMode == 1) xdataSerial.println(F("[warn]: RPM411 absent - pressure disabled"));
        return;
      }
      initRPM411(1);

      if(!rpm411Error) {
        initFails = 0;
        readRPM411();
      }

    }
    else {
      initFails = 0;
      readRPM411();

      if(rpm411FrameValid && rpm411Pressure < 1200 && rpm411Pressure > 0) {
        pressureValue = kalmanFilter(rpm411Pressure, pressureKalmanEst, pressureKalmanErrorEst, pressureKalmanError, pressureKalmanQ);
      }

    }

  }

  if (!pressureSensorPresent || pressureValue <= 0.0f) {
    const float gMR = 0.0341632f;
    const float P0  = seaLevelPressure;
    const float P11 = P0  * 0.22336105f;
    const float P20 = P11 * 0.24190845f;
    const float P32 = P20 * 0.15854540f;

    float Pb, Tb, Lb, hb;
    if (gpsAlt < 11000.0f)      { Pb = P0;  Tb = 288.15f; Lb = -0.0065f; hb = 0.0f;     }
    else if (gpsAlt < 20000.0f) { Pb = P11; Tb = 216.65f; Lb = 0.0f;     hb = 11000.0f; }
    else if (gpsAlt < 32000.0f) { Pb = P20; Tb = 216.65f; Lb = 0.0010f;  hb = 20000.0f; }
    else                        { Pb = P32; Tb = 228.65f; Lb = 0.0028f;  hb = 32000.0f; }

    if (Lb == 0.0f) {
      pressureValue = Pb * expf(-gMR * (gpsAlt - hb) / Tb);
    } else {
      float term = 1.0f + Lb * (gpsAlt - hb) / Tb;
      pressureValue = (term > 0.0f) ? Pb * powf(term, -gMR / Lb) : 0.0f;
    }
  }

  if (xdataPortMode == 1) {
    static unsigned long _lastPresLog = 0;
    if (millis() - _lastPresLog >= 15000UL) {
      _lastPresLog = millis();
      xdataSerial.print(F("[pres]: "));
      xdataSerial.print(pressureValue, 1);
      xdataSerial.println(F(" hPa"));
    }
  }

}

float kalmanFilter(float measurement, float &est, float &err_est, float err_meas, float q) {
  err_est = err_est + q;

  float kalman_gain = err_est / (err_est + err_meas);

  est = est + kalman_gain * (measurement - est);
  err_est = (1.0 - kalman_gain) * err_est;

  return est;
}

extern "C" void HardFault_Handler(void) {
  NVIC_SystemReset();
  while (1) {}
}

void setup() {
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  digitalWrite(RED_LED_PIN, HIGH);
  digitalWrite(GREEN_LED_PIN, LOW);
  delay(ledBootGreenMs);
  digitalWrite(GREEN_LED_PIN, HIGH);
  bothLedOff();
  ledPinsReady = true;
  pinMode(PSU_SHUTDOWN_PIN, OUTPUT);
  pinMode(CS_RADIO_SPI, OUTPUT);
  pinMode(CS_SPI, OUTPUT);
  if (heaterPinControlAvail) {
    pinMode(HEAT_REF, OUTPUT);
    digitalWrite(HEAT_REF, LOW);
  }
  pinMode(PULLUP_TM, OUTPUT);
  pinMode(PULLUP_HYG, OUTPUT);
  pinMode(SPST1, OUTPUT);
  pinMode(SPST2, OUTPUT);
  pinMode(SPST3, OUTPUT);
  pinMode(SPST4, OUTPUT);
  pinMode(SPDT1, OUTPUT);
  pinMode(SPDT2, OUTPUT);
  pinMode(SPDT3, OUTPUT);

  pinMode(HEAT_HUM1, OUTPUT);
  pinMode(HEAT_HUM2, OUTPUT);
  digitalWrite(HEAT_HUM1, LOW);
  digitalWrite(HEAT_HUM2, LOW);

  pinMode(GPS_RESET_PIN, OUTPUT);

  digitalWrite(PULLUP_TM, LOW);
  digitalWrite(PULLUP_HYG, LOW);
  digitalWrite(SPST1, LOW);
  digitalWrite(SPST2, LOW);
  digitalWrite(SPST3, LOW);
  digitalWrite(SPST4, LOW);
  digitalWrite(CS_SPI, HIGH);
  digitalWrite(CS_RADIO_SPI, HIGH);

  bothLedOff();


  if (xdataPortMode == 1) {
    xdataSerial.begin(115200);
  }

  setStage("01");
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: stage 01 - HW init");
  }

  if (rsm4x4) {
    gpsSerial.begin(gpsBaudRate);
  } else if (rsm4x2) {
    gpsSerial.begin(gpsBaudRate);
  }

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Serial init ok");
  }

  if (rsm4x4) {
    analogReadResolution(12);
    if (xdataPortMode == 1) {
      xdataSerial.println("[info]: ADC 12bit ok");
    }
  }

  analogWriteResolution(8);
  analogWriteFrequency(1000);
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: PWM 8bit 1kHz ok");
  }

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: MCO init...");
  }

  rpm411ExternalClock = __HAL_RCC_GET_FLAG(RCC_FLAG_HSERDY);
  HAL_RCC_MCOConfig(RCC_MCO1, rpm411ExternalClock ? RCC_MCO1SOURCE_HSE : RCC_MCO1SOURCE_HSI, RCC_MCODIV_1);
#ifdef RSM4x4
  if (rpm411ExternalClock) __HAL_RCC_HSI_DISABLE();
#endif

  SPI_2.begin();
  digitalWrite(CS_RADIO_SPI, HIGH);
  digitalWrite(CS_SPI, HIGH);

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: SPI2 ok");
  }


  setStage("02");
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: stage 02 - GPS/radio init");
  }

  bool gpsStartEarly = (gpsOperationMode != 0) && simultaneousGnssSetup;
  if (gpsOperationMode == 0) gpsPark();
  else digitalWrite(GPS_RESET_PIN, LOW);

  digitalWrite(CS_RADIO_SPI, LOW);
  initSi4032();
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Si4032 regs ok");
  }

  setRadioPower(6);
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Si4032 PA=6 (50mW)");
  }

  writeRegister(0x72, 0x05);

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Si4032 dev=0x07");
  }

  selectReferencesHeater(0);
  humidityModuleHeaterPowerControl(0);


  if (gpsStartEarly) {
    startGPS();
    delay(1000);
    initGPS();
  }


  setStage("03");
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: stage 03 - boom/RPM411 init");
  }

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Boom/RPM411 init...");
  }

  selectSensorBoom(0, 0);

  if(pressureMode == 1) {
    initRPM411(3);
    readRPM411();
    if (rpm411FrameValid) { pressureKalmanEst = rpm411Pressure; pressureValue = rpm411Pressure; }

  }
  pressureHandler();


  bothLedOff();

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: HW init done");
  }

  if (sensorBoomEnable && FACTORY_CAL_ACTIVE) {
    if (factoryTemperatureCheck) {
      temperatureCheck();
    }
    if (factoryHumidityCheck && humidityModuleEnable) {
      humidityCheck();
    }
  }
#if defined(RSM4x4)
  else if (sensorBoomEnable) {
    temperatureCalibration();

    if (reconditioningEnabled) {
      reconditioningPhase();
    }

    if (humidityModuleEnable && zeroHumidityCalibration) {
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: Humidity cal start");
      }
      zeroHumidityCheck();
      if (xdataPortMode == 1) {
        xdataSerial.println("[info]: Humidity cal done");
      }
    }
  }
#endif

  maxHumidityFrequency = zeroHumidityFrequency - humidityRangeDelta;
  maxHumidityCapacitance = zeroHumidityCapacitance + humidityCapacitanceRangeDelta;

  if (xdataPortMode == 1) {
    xdataSerial.print("0RH_cap | 100RH_cap => ");
    xdataSerial.print(zeroHumidityCapacitance);
    xdataSerial.print(" | ");
    xdataSerial.println(maxHumidityCapacitance);
  }

  humidityDeltaCalibrationDebug();


  if (!gpsStartEarly && gpsOperationMode != 0) {
    startGPS();
    delay(1000);
    initGPS();
  }

  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: Setup done, entering main loop");
  }

  bothLedOff();

  gpsHandler();


  setStage("04");
  if (xdataPortMode == 1) {
    xdataSerial.println("[info]: stage 04 - main loop start");
  }

  interfaceHandler();
  schedulerInit();

  sensorBoomHandler();
  humidityKalmanEst = humidityValue;


  updateStatusLeds();
}

void loop() {
  schedulerLoop();
}
