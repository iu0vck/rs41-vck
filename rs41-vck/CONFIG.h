/*
 * ============================================================
 *  RS41-VCK -  FIRMWARE CONFIGURATION FILE
 *
 *  Original license: https://github.com/Nevvman18/rs41-nfw | Lorenzo IU0VCK (iu0vck@gmail.com)
 *
 * ============================================================
 */

#ifndef NFW_CONFIG_H
#define NFW_CONFIG_H


/* ============================================================
   SECTION 1 - BOARD REVISION
   Uncomment exactly ONE line below to match your PCB.
   The PCB revision is printed at the bottom of the board.
   ============================================================ */

// #define RSM4x4   // RSM4x4 or RSM4x5  (STM32L412RBT6,  LQFP64) - newer boards
// #define RSM4x2   // RSM4x2 or RSM4x1  (STM32F100C8T6B, LQFP48) - older boards


/* ============================================================
   SECTION 2 - TX TIMING (minutes, set by the web UI)

   Each enabled mode transmits on a GPS-clock-synced schedule.
   Interval < 5 s selects the simple fast-TX loop (no GPS-clock
   sync, transmit back-to-back as fast as possible).
   To DISABLE a mode use its Enable switch.
   ============================================================ */

// APRS:
constexpr uint16_t aprsTimeSyncSeconds        = 300;

// RTTY:
constexpr uint16_t rttyTimeSyncSeconds        = 15;

// Morse:
constexpr uint16_t morseTimeSyncSeconds       = 15;


/* ============================================================
   SECTION 3 - RADIO GENERAL
   ============================================================ */

bool radioEnablePA = true;   // Must be on for if you want any power at all. Disable the PA only for bench-testing decoding the sonde.

// TX power setting (used by every mode below):
//   0=-1 dBm (~0.8 mW)  1=2 dBm (~1.6 mW)  2=5 dBm (~3 mW)   3=8 dBm (~6 mW)
//   4=11 dBm (~12 mW)   5=14 dBm (25 mW)   6=17 dBm (50 mW)  7=20 dBm (100 mW)


/* ============================================================
   SECTION 4 - APRS WX BEACON
   The sonde transmits an APRS weather (WX) report: position, temperature,
   humidity, pressure and battery voltage.
   ============================================================ */

constexpr bool aprsEnable = true;   // Enable APRS TX

constexpr float aprsFreqTable[] = {432.5};
// You can have multiple frequencies here. The sonde will transmit on each frequency in turn,
// one at a time. Each frequency must be entered in MHz eg. {432.5, 434.6, 435.7}

char aprsCall[]   = "N0CALL";       // Your amateur radio callsign - USE UPPERCASE LETTERS ONLY
String aprsComment = " VCKv1";     // Tail text of every APRS packet. Non-WX icons: /A= T= U= + tail; WX icon ('_'): U= + tail only

constexpr char aprsSsid          = 11;       // Callsign SSID
constexpr char aprsDigi[]        = "WIDE1";  // Digipeater callsign
constexpr char aprsDigiSsid      = 2;        // Digipeater SSID  (path WIDE2-1)

constexpr int8_t aprsRadioPower    = 7;   // TX power (see section 3!)

constexpr char aprsSymbolCode    = 'O';   // Map icon: '_' = WX station, 'O' = balloon, '>' = car, '-' = house, '[' = person
                                          // NOTE: only '_' is decoded as weather by aprs.fi; with any other icon
                                          // the temperature/humidity values still travel in the packet text.


/* ============================================================
   SECTION 5 - RTTY MODE
   UKHAS-compliant RTTY.
   ============================================================ */

#define CALLSIGN "N0CALL"   // Callsign for RTTY and Morse

constexpr bool rttyEnable        = false;  // Enable RTTY TX
constexpr float  rttyFrequencyMhz  = 432.6; // TX frequency (MHz)
constexpr uint16_t rttyBitDelay   = 22000;  // Bit period (µs): 22000≈45 Bd, 13333≈75 Bd, 10000≈100 Bd
constexpr uint8_t  rttyBits       = 7;      // Character bit width (7 or 8)
constexpr float    rttyStopBits   = 2;      // Stop bits (1, 1.5, or 2)
constexpr int8_t   rttyRadioPower = 5;      // TX power (see Section 3 for the key)


/* ============================================================
   SECTION 6 - MORSE MODE
   ============================================================ */

constexpr bool morseEnable        = false;  // Enable Morse TX
constexpr float  morseFrequencyMhz = 432.45; // TX frequency (MHz)
constexpr uint16_t morseUnitTime  = 60;     // Unit time (ms); dot = 1 unit, dash = 3 units (60 ms = 20 WPM)
constexpr int8_t   morseRadioPower = 7;     // TX power (see Section 3 for the key)

// CW is a fixed-text BEACON only (no telemetry mode).
// Special character in the text: every "-" = 3 seconds of continuous carrier (unmodulated).
//   "-"  = 3 s,  "--" = 6 s,  "---" = 9 s ...   (consecutive dashes are merged into one carrier)
// Example: "--- V V V N0CALL ---" = 9 s carrier, the call in Morse, 9 s carrier.
String         morseBeaconText    = "N0CALL BEACON"; // Text sent each TX window


/* ============================================================
   SECTION 7 - STATUS LEDs

   ledMode selects how much the LEDs do (power-on and shutdown flashes
   are the same in every mode):

      0 - MINIMAL  Green 1 s at power-on, ONE green blink when the GPS fix is acquired, ONE short red
                   blink when a TX starts (APRS / RTTY), 3 red blinks at shutdown. Nothing else.
      1 - NORMAL   Power-on flash, solid red + green while searching for a GPS fix, 4 green blinks
                   when the fix is acquired, solid red during TX.
      2 - FULL     NORMAL + one short green blink every 10 s to show the sonde is on.
                   Costs battery: keep it for bench / short flights.
   ============================================================ */

uint8_t        ledMode              = 1;      // 0 = MINIMAL, 1 = NORMAL, 2 = FULL (see above)


/* ============================================================
   SECTION 8 - XDATA PORT

   Mode 0 - disabled
   Mode 1 - debug: human-readable [info]/[warn]/[err] log lines on
            the programming UART, plus CMD: commands from a GCS.
   ============================================================ */

constexpr uint8_t  xdataPortMode     = 0;    // XDATA port mode (0 or 1, see above)


/* ============================================================
   SECTION 9 - POWER MANAGEMENT
   ============================================================ */

// Below this voltage the sonde goes to deep sleep and re-checks every 10 minutes.
float batteryCutOffVoltage = 0;
float batteryVoltageOffset = 0;   // V added to the reading: real voltage - transmitted voltage


/* ============================================================
   SECTION 10 - GNSS CONFIGURATION
   ============================================================ */

/* GNSS operation mode:
     0 - GNSS OFF: the beacon uses the fixed coordinates below (no GPS time sync)
     1 - Always ON (highest power, fastest updates) - tracker mode
     2 - Intelligent power management (default, recommended)
     */
uint8_t gpsOperationMode = 2;

/* Fixed coordinates - used when gpsOperationMode = 0, overwritten once the GPS has a fix. */
float gpsLat  = 0;   // Latitude  (decimal degrees)
float gpsLong = 0;   // Longitude (decimal degrees)
float gpsAlt  = 0;   // Altitude  (m) - also sent in APRS (/A= in feet; meters in the WX tail) and used for the pressure estimate when GNSS is off


/* ============================================================
   SECTION 11 - SENSOR BOOM
   ============================================================ */

bool sensorBoomEnable      = false;   // Enable sensor boom measurements and diagnostics

/* --- Factory (Vaisala) calibration coefficients (filled per-serial from SondeHub) ---
   Reference resistors (Ohm) / capacitors (pF): */
float factoryRefResistorLow   = 750;    // refResistorLow  (low ref, getSensorBoomFreq(1))
float factoryRefResistorHigh  = 1100;   // refResistorHigh (high ref, getSensorBoomFreq(2))
float factoryRefCapLow        = 0;      // refCapLow  (0 pF, getSensorBoomFreq(7))
float factoryRefCapHigh       = 47;     // refCapHigh (47 pF, getSensorBoomFreq(6))
// Main temperature polynomial: taylorT[0..2], calT, polyT[0..1]
float factoryTaylorT0 = 0;
float factoryTaylorT1 = 0;
float factoryTaylorT2 = 0;
float factoryCalT     = 0;
float factoryPolyT0   = 0;
float factoryPolyT1   = 0;
// Heater / RH-sensor temperature polynomial: taylorTU[0..2], calTU, polyTrh[0..1]
float factoryTaylorTU0 = 0;
float factoryTaylorTU1 = 0;
float factoryTaylorTU2 = 0;
float factoryCalTU     = 0;
float factoryPolyTrh0  = 0;
float factoryPolyTrh1  = 0;
// Humidity calibration: calibU[0..1] (capacitance normalisation)
float factoryCalibU0 = 0;
float factoryCalibU1 = 0;
// Humidity calibration matrix matrixU (7 rows x 6 cols, row-major). Filled per-boom serial.
const float factoryMatrixU[42] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

#if defined(RSM4x4) || defined(RSM4x2)
uint8_t sensorCalibrationMode = 1;   // 1 = NFW, 2 = factory (Vaisala). RSM4x4/4x5: selectable. RSM4x2/4x1: factory only.
#endif

/* internalTempOffsetC
       Offset (°C, positive or negative) added to the INTERNAL (board) temperature, i.e. the value that is
       transmitted when the sensor boom is not used. Lets you centre the old internal sensor on the real
       temperature: offset = realTemp - sondeReading. Set from the "Internal" sensor option of the web page. */
float internalTempOffsetC                     = 0;

/* MCU internal temperature sensor (both RSM4x2 and RSM4x4).
   cpuTempSensorVoltageAt25degC is a fixed internal constant in rs41-vck.ino. */


/* ============================================================
   SECTION 12 - BUTTON

   buttonMode:
     0 - Button disabled
     1 - Hold 3 s = power off    (recommended for most use cases)

   NOTE: When flying on solar or 1×AA supply, consider disabling
         the button (mode 0) and shorting its pads to keep it
         always in the pressed state.
         Mode 1 needs the button held continuously for 3 s; shorter presses are ignored.
   ============================================================ */

constexpr int8_t buttonMode = 1;


/* You do not edit this.
/* Helper used across the sketch: true when the factory (Vaisala) chain is active.
   In factory mode the NFW startup calibrations (temperature offset / zero-humidity)
   are skipped, because the factory polynomials are absolute - applying an NFW
   offset on top of them would corrupt the readings.*/
#if defined(RSM4x4)
// RSM4x4 / RSM4x5: the mode is user-selectable (1 = NFW, 2 = factory).
#define FACTORY_CAL_ACTIVE (sensorCalibrationMode == 2)
#elif defined(RSM4x2)
// RSM4x2 / RSM4x1: factory (Vaisala) calibration only - the NFW calibration chain is
// no longer built here, so the factory path is always active.
#define FACTORY_CAL_ACTIVE (1)
#else
#define FACTORY_CAL_ACTIVE (0)
#endif


#endif  // NFW_CONFIG_H
