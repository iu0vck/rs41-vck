#ifndef __UBXGNSS_H
#define __UBXGNSS_H

// ------------------------------------------------------------------------
// [RS41-NFW-SA] Source-Available Module - this ENTIRE file is NOT under GPL-3.0.
// Copyright (c) 2024-2026 Franek Łada (nevvman, SP5FRA) - RS41-VCK changes (c) Lorenzo IU0VCK.
// It is covered by the RS41-NFW Source-Available License. See LICENSING.md and
// LICENSE.source-available. (https://github.com/Nevvman18/rs41-nfw)
//
// RS41-NFW native u-blox UBX GNSS driver
//
// Replaces the former TinyGPS++ NMEA parser. The firmware talks to the GPS
// entirely in the binary UBX protocol now - no NMEA is parsed or emitted.
//
//   RSM4x4 / RSM4x5 (u-blox M10) : UBX-NAV-PVT  (one message = everything)
//   RSM4x2 / RSM4x1 (u-blox 6)   : UBX-NAV-POSLLH + NAV-VELNED + NAV-SOL
//                                  + NAV-TIMEUTC (M6 predates NAV-PVT)
//   integrity                   : UBX-NAV-STATUS spoofing flags, UBX-MON-GNSS masks (M10)
//
// The public accessor surface (gps.time.*, gps.location.lat()/lng(),
// gps.altitude.meters(), gps.satellites.value(), gps.hdop.hdop()) is kept
// identical to the old parser so the rest of the firmware is unchanged. This
// driver also provides a true GPS-computed vertical velocity (from velD),
// fix-validity flags and satellite count beyond the old NMEA cap of 12.
//
// NOTE: gps.hdop now carries pDOP (position DOP), not hDOP - NAV-PVT reports
// pDOP natively. See CONFIG.h / OPERATION_MANUAL.
// ------------------------------------------------------------------------

#include <inttypes.h>
#include "Arduino.h"
#include <limits.h>

#define _GPS_VERSION        "2.0.0-RS41-UBX"
#define _GPS_FEET_PER_METER 3.2808399

class UbxGnss;

struct GpsField {
  friend class UbxGnss;
public:
  bool     isValid()   const { return valid; }
  bool     isUpdated() const { return updated; }
  uint32_t age()       const { return valid ? millis() - lastCommitTime : (uint32_t)ULONG_MAX; }
protected:
  bool     valid = false, updated = false;
  uint32_t lastCommitTime = 0;
  void     touch() { lastCommitTime = millis(); valid = updated = true; }
};

struct GpsTime : GpsField {
  friend class UbxGnss;
public:
  uint32_t value()       { updated = false; return t; }
  uint8_t  hour()        { updated = false; return  t / 1000000UL; }
  uint8_t  minute()      { updated = false; return (t / 10000UL) % 100; }
  uint8_t  second()      { updated = false; return (t / 100UL) % 100; }
  uint8_t  centisecond() { updated = false; return  t % 100; }
private:
  uint32_t t = 0;
  void set(uint8_t h, uint8_t m, uint8_t s) {
    t = (uint32_t)h * 1000000UL + (uint32_t)m * 10000UL + (uint32_t)s * 100UL;
    touch();
  }
};

struct GpsLocation : GpsField {
  friend class UbxGnss;
public:
  double lat() { updated = false; return latDeg; }
  double lng() { updated = false; return lngDeg; }
private:
  double latDeg = 0, lngDeg = 0;
  void set(int32_t lat1e7, int32_t lng1e7) {
    latDeg = lat1e7 / 1.0e7;
    lngDeg = lng1e7 / 1.0e7;
    touch();
  }
};

struct GpsAltitude : GpsField {
  friend class UbxGnss;
public:
  double meters() { updated = false; return mm / 1000.0; }
  double feet()   { updated = false; return _GPS_FEET_PER_METER * mm / 1000.0; }
private:
  int32_t mm = 0;
  void setMillimeters(int32_t v) { mm = v; touch(); }
};

struct GpsSats : GpsField {
  friend class UbxGnss;
public:
  uint32_t value() { updated = false; return n; }
private:
  uint8_t n = 0;
  void set(uint8_t v) { n = v; touch(); }
};

struct GpsDop : GpsField {
  friend class UbxGnss;
public:
  double hdop() { updated = false; return raw / 100.0; }
private:
  uint16_t raw = 0;
  void setRaw(uint16_t v) { raw = v; touch(); }
};

class UbxGnss {
public:
  UbxGnss();

  bool encode(uint8_t b);

  void resetParse() { st = S_SYNC1; }

  GpsTime     time;
  GpsLocation location;
  GpsAltitude altitude;
  GpsSats     satellites;
  GpsDop      hdop;

  int32_t  timeNano         = 0;

  float    verticalVelocity = 0.0f;
  bool     gnssFixOK        = false;

  uint8_t  spoofState       = 0;

  uint8_t  psmState         = 0;

  bool     navUpdated       = false;

  uint8_t  gnssSupported    = 0;
  uint8_t  gnssEnabled      = 0;
  bool     monGnssSeen      = false;

  uint16_t frameErrors = 0;
  uint8_t  parseState() const { return st; }

  static const uint8_t CLS_NAV = 0x01, CLS_MON = 0x0A, CLS_CFG = 0x06;
  static const uint8_t NAV_POSLLH = 0x02, NAV_STATUS = 0x03, NAV_SOL = 0x06,
                       NAV_PVT = 0x07, NAV_VELNED = 0x12, NAV_TIMEUTC = 0x21;
  static const uint8_t MON_GNSS = 0x28;

private:
  enum { S_SYNC1, S_SYNC2, S_CLASS, S_ID, S_LEN1, S_LEN2, S_PAYLOAD, S_CKA, S_CKB };
  uint8_t  st = S_SYNC1;
  uint8_t  msgClass = 0, msgId = 0;
  uint16_t payloadLen = 0, payloadIdx = 0;
  uint8_t  payload[100];
  uint8_t  ckA = 0, ckB = 0, rxCkA = 0;
  bool     dispatch();
};

#endif
