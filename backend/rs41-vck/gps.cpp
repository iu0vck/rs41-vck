// ------------------------------------------------------------------------
// [RS41-NFW-SA] Source-Available Module - this ENTIRE file is NOT under GPL-3.0.
// Copyright (c) 2024-2026 Franek Łada (nevvman, SP5FRA) - RS41-VCK changes (c) Lorenzo IU0VCK.
// It is covered by the RS41-NFW Source-Available License. See LICENSING.md and
// LICENSE.source-available. (https://github.com/Nevvman18/rs41-nfw)
//
// RS41-NFW native u-blox UBX GNSS driver - parser implementation.
// See gps.h for the message set and the rationale.
// ------------------------------------------------------------------------

#include "gps.h"

static inline uint16_t rdU2(const uint8_t *p) {
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static inline uint32_t rdU4(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline int32_t rdI4(const uint8_t *p) { return (int32_t)rdU4(p); }

UbxGnss::UbxGnss() {
  payload[0] = 0;
}

bool UbxGnss::encode(uint8_t b) {
  switch (st) {
    case S_SYNC1:
      if (b == 0xB5) st = S_SYNC2;
      break;

    case S_SYNC2:
      st = (b == 0x62) ? S_CLASS : (b == 0xB5 ? S_SYNC2 : S_SYNC1);
      break;

    case S_CLASS:
      msgClass = b; ckA = b; ckB = b; st = S_ID;
      break;

    case S_ID:
      msgId = b; ckA += b; ckB += ckA; st = S_LEN1;
      break;

    case S_LEN1:
      payloadLen = b; ckA += b; ckB += ckA; st = S_LEN2;
      break;

    case S_LEN2: {
      payloadLen |= (uint16_t)b << 8; ckA += b; ckB += ckA;
      payloadIdx = 0;
      if (payloadLen > sizeof(payload)) { st = S_SYNC1; break; }
      st = (payloadLen == 0) ? S_CKA : S_PAYLOAD;
      break;
    }

    case S_PAYLOAD:
      ckA += b; ckB += ckA;
      if (payloadIdx < sizeof(payload))       payload[payloadIdx] = b;
      if (++payloadIdx >= payloadLen) st = S_CKA;
      break;

    case S_CKA:
      rxCkA = b; st = S_CKB;
      break;

    case S_CKB: {
      bool navPos = false;
      if (rxCkA == ckA && b == ckB) {
        if (payloadLen <= sizeof(payload)) {
          navPos = dispatch();
        }
      } else {
        if (frameErrors < 65535) frameErrors++;
      }
      st = S_SYNC1;
      return navPos;
    }
  }
  return false;
}

bool UbxGnss::dispatch() {
  const uint8_t *p = payload;

  if (msgClass == CLS_NAV) {
    switch (msgId) {

      case NAV_PVT: {
        if (payloadLen < 92) return false;
        uint8_t validFlags = p[11];
        uint8_t fixType   = p[20];
        gnssFixOK = (p[21] & 0x01);
        psmState  = (p[21] >> 2) & 0x07;
        satellites.set(p[23]);
        uint16_t pdop = rdU2(p + 76);
        hdop.setRaw(pdop);

        if ((validFlags & 0x02)) {
          time.set(p[8], p[9], p[10]);
          timeNano = rdI4(p + 16);
        }

        if (gnssFixOK && fixType >= 3) {
          location.set(rdI4(p + 28), rdI4(p + 24));
          altitude.setMillimeters(rdI4(p + 36));
          verticalVelocity = -rdI4(p + 56) / 1000.0f;
        }
        navUpdated = true;
        return true;
      }

      case NAV_POSLLH: {
        if (payloadLen < 28) return false;
        if (gnssFixOK) {
          location.set(rdI4(p + 8), rdI4(p + 4));
          altitude.setMillimeters(rdI4(p + 16));
          navUpdated = true;
          return true;
        }
        return false;
      }

      case NAV_VELNED: {
        if (payloadLen < 36) return false;
        if (gnssFixOK) {
          verticalVelocity = -rdI4(p + 12) / 100.0f;
        }
        return false;
      }

      case NAV_SOL: {
        if (payloadLen < 52) return false;
        gnssFixOK = (p[11] & 0x01);
        hdop.setRaw(rdU2(p + 44));
        satellites.set(p[47]);
        return false;
      }

      case NAV_TIMEUTC: {
        if (payloadLen < 20) return false;
        if (p[19] & 0x05) {
          time.set(p[16], p[17], p[18]);
          timeNano = rdI4(p + 8);
        }
        return false;
      }

      case NAV_STATUS: {
        if (payloadLen < 16) return false;
        spoofState = (p[7] >> 3) & 0x03;
        return false;
      }
    }
    return false;
  }

  if (msgClass == CLS_MON) {
    if (msgId == MON_GNSS) {
      if (payloadLen >= 4) { gnssSupported = p[1]; gnssEnabled = p[3]; monGnssSeen = true; }
      return false;
    }
  }

  return false;
}
