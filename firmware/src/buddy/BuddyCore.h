// Buddy OSD protocol v2 - shared by the ShutterBridge build and the Arduino sketch.
// Plain C++ (no Arduino calls), so it can also be tested on a PC.
//
// v2 vs. v1: 250 kHz bandwidth, 3 packets/s, speed + course in the packet and
// dead reckoning on both ends. Not compatible with v1 modules - update all modules.
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace buddy {

// ======================= Radio (identical on all modules) =======================
static const uint16_t GROUP_ID       = 0x4D38;
static const uint32_t LORA_FREQ_HZ   = 433775000UL;  // inside 433.05-434.79 MHz
static const uint32_t LORA_BW_HZ     = 250000UL;     // v2: 250 kHz (v1: 125 kHz)
static const uint8_t  LORA_SF        = 7;
static const uint8_t  LORA_CR        = 5;     // coding rate 4/5
static const uint8_t  LORA_SYNC_WORD = 0x12;  // private LoRa network (not LoRaWAN)
static const int8_t   LORA_POWER_DBM = 10;    // EU: 10 mW e.r.p., duty cycle <= 10 %

// ======================= Timing =======================
static const uint32_t TX_INTERVAL_MS   = 333;   // 3 packets per second (airtime ~26 ms -> 7.7 %)
static const uint32_t TX_JITTER_MS     = 30;    // +/- random jitter
static const float    MAX_DUTY_CYCLE   = 0.09f; // guard: interval never below airtime / 9 %
static const uint32_t BUDDY_TIMEOUT_MS = 3000;  // no packet for this long -> "BUDDY LOST"
static const uint32_t FC_TIMEOUT_MS    = 3000;  // no GPS reply for this long -> "NO FC"

// ======================= Prediction (dead reckoning) =======================
static const bool     PREDICT_ENABLED   = true;
static const uint32_t PREDICT_LEAD_MS   = 100;   // GPS + MSP latency compensation
static const uint32_t PREDICT_MAX_MS    = 1000;  // never extrapolate further than this
static const uint16_t PREDICT_MIN_CMS   = 200;   // below 2 m/s the course is noise

// ======================= Display =======================
static const uint16_t MIN_SPEED_CMS   = 100;   // below 1 m/s no direction -> "?"
static const bool     DIRECTION_ARROW = true;  // arrow glyph (needs Custom Msg, not craft name)
static const int      ANGLE_STEP_DEG  = 5;     // degrees mode ("90R"): rounded to this step

// Betaflight font: 16 direction arrows 0x60..0x6F (same glyphs as the home arrow).
// Index 0 = down, 4 = right, 8 = up, 12 = left. Betaflight upper-cases the craft name,
// which turns 0x61..0x6F into letters - arrows only work in the Custom Msg elements.
static const uint8_t SYM_ARROW_SOUTH = 0x60;

// Relative angle (degrees, clockwise, 0 = ahead) -> arrow glyph, like osdGetDirectionSymbolFromHeading()
inline char arrowGlyph(int relDeg) {
    relDeg %= 360;
    if (relDeg < 0)
        relDeg += 360;
    const int k = ((relDeg * 16 + 180) / 360) % 16;  // 22.5 deg sectors, 0 = up, 4 = right
    return (char)(SYM_ARROW_SOUTH + (24 - k) % 16);
}

// ======================= Packet =======================
static const uint8_t FLAG_FIX      = 0x01;
static const uint8_t FLAG_DUMMY    = 0x02;
static const uint8_t FLAG_VELOCITY = 0x04;

struct __attribute__((packed)) Packet {
    uint16_t group;   // GROUP_ID
    uint16_t sender;  // node ID (from MAC)
    uint8_t  seq;     // sequence counter
    uint8_t  flags;   // FLAG_*
    int32_t  lat;     // degrees * 1e7, predicted to the start of transmission
    int32_t  lon;     // degrees * 1e7
    int16_t  alt;     // metres above sea level
    uint8_t  speed;   // ground speed, 0.5 m/s steps (max 127.5 m/s = 459 km/h)
    uint8_t  course;  // course over ground, 360/256 deg steps
};
static_assert(sizeof(Packet) == 18, "Packet v2 must be 18 bytes");
// 18 bytes needs the same number of LoRa symbols as the 16-byte v1 packet

static const double DEG2RAD = M_PI / 180.0;

inline uint8_t encodeSpeed(uint16_t cms) {
    const uint32_t v = (cms + 25) / 50;
    return v > 255 ? 255 : (uint8_t)v;
}
inline uint16_t decodeSpeed(uint8_t v) {
    return (uint16_t)v * 50;
}
inline uint8_t encodeCourse(uint16_t courseDd) {
    return (uint8_t)(((uint32_t)(courseDd % 3600) * 256 + 1800) / 3600);
}
inline uint16_t decodeCourse(uint8_t v) {
    return (uint16_t)(((uint32_t)v * 3600 + 128) / 256);
}

// Move a position along its course: dtMs of flight at speedCms / courseDd
inline void predict(int32_t& lat, int32_t& lon, uint16_t speedCms, uint16_t courseDd,
                    uint32_t dtMs) {
    if (!PREDICT_ENABLED || speedCms < PREDICT_MIN_CMS || dtMs == 0)
        return;
    if (dtMs > PREDICT_MAX_MS)
        dtMs = PREDICT_MAX_MS;
    const double d     = speedCms / 100.0 * dtMs / 1000.0;  // metres
    const double c     = courseDd / 10.0 * DEG2RAD;
    const double north = d * cos(c), east = d * sin(c);
    const double latR  = lat * 1e-7 * DEG2RAD;
    lat += (int32_t)lround(north / 111320.0 * 1e7);
    lon += (int32_t)lround(east / (111320.0 * cos(latR)) * 1e7);
}

inline void distanceBearing(int32_t lat1e7, int32_t lon1e7, int32_t lat2e7, int32_t lon2e7,
                            double& distM, double& bearingDeg) {
    const double lat1 = lat1e7 * 1e-7 * DEG2RAD, lon1 = lon1e7 * 1e-7 * DEG2RAD;
    const double lat2 = lat2e7 * 1e-7 * DEG2RAD, lon2 = lon2e7 * 1e-7 * DEG2RAD;
    const double dLat = lat2 - lat1, dLon = lon2 - lon1;
    const double a    = sin(dLat / 2) * sin(dLat / 2) +
                     cos(lat1) * cos(lat2) * sin(dLon / 2) * sin(dLon / 2);
    distM          = 2.0 * 6371000.0 * atan2(sqrt(a), sqrt(1.0 - a));
    const double y = sin(dLon) * cos(lat2);
    const double x = cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dLon);
    bearingDeg     = fmod(atan2(y, x) / DEG2RAD + 360.0, 360.0);
}

// "850M <arrow> +40" or "850M 90R +40": distance | direction (arrow glyph, or degrees:
// "0" ahead, "180" behind; "?" when slower than MIN_SPEED_CMS) | height difference (+ = buddy higher)
inline void formatText(char* out, size_t n, int32_t ownLat, int32_t ownLon, int16_t ownAlt,
                       uint16_t ownSpeedCms, int16_t ownYawDeg, int32_t budLat, int32_t budLon,
                       int16_t budAlt, bool arrow) {
    double dist, brg;
    distanceBearing(ownLat, ownLon, budLat, budLon, dist, brg);

    char dStr[8];
    if (dist < 999.5)
        snprintf(dStr, sizeof(dStr), "%dM", (int)lround(dist));
    else if (dist < 9950.0)
        snprintf(dStr, sizeof(dStr), "%.1fK", dist / 1000.0);
    else {
        const int km = dist < 99000.0 ? (int)lround(dist / 1000.0) : 99;
        snprintf(dStr, sizeof(dStr), "%dK", km % 100);
    }

    int dAlt = (int)budAlt - (int)ownAlt;
    if (dAlt > 999)
        dAlt = 999;
    if (dAlt < -999)
        dAlt = -999;
    char aStr[8];
    snprintf(aStr, sizeof(aStr), "%+d", dAlt);

    char rStr[6];
    if (ownSpeedCms >= MIN_SPEED_CMS) {
        int rel = ((int)lround(brg) - ownYawDeg) % 360;
        if (rel < 0)
            rel += 360;  // 0..359, clockwise from the nose
        if (arrow) {
            rStr[0] = arrowGlyph(rel);
            rStr[1] = '\0';
        } else {
            if (rel > 180)
                rel -= 360;  // -180..180, positive = right
            const int mag = rel < 0 ? -rel : rel;
            const int deg = ((mag + ANGLE_STEP_DEG / 2) / ANGLE_STEP_DEG) * ANGLE_STEP_DEG;
            if (deg == 0)
                strcpy(rStr, "0");
            else if (deg >= 180)
                strcpy(rStr, "180");
            else
                snprintf(rStr, sizeof(rStr), "%d%c", deg, rel > 0 ? 'R' : 'L');
        }
    } else {
        strcpy(rStr, "?");
    }
    snprintf(out, n, "%s %s %s", dStr, rStr, aStr);
}

// TX interval respecting the duty-cycle guard
inline uint32_t txInterval(uint32_t airtimeMs) {
    const uint32_t minMs = (uint32_t)(airtimeMs / MAX_DUTY_CYCLE) + 1;
    return TX_INTERVAL_MS > minMs ? TX_INTERVAL_MS : minMs;
}

// Called on every buddy packet. If our next transmission would land in the buddy's
// next slot, move it half an interval away. Two quads settle into clean alternation
// (no collisions, no lost packets because both send at the same time).
// `jitter` is a random value in -TX_JITTER_MS..+TX_JITTER_MS.
inline void syncSlot(uint32_t& nextTxMs, uint32_t nowMs, uint32_t airtimeMs, uint32_t intervalMs,
                     int32_t jitter) {
    const uint32_t rxStart   = nowMs - airtimeMs;
    const uint32_t buddyNext = rxStart + intervalMs;
    const int32_t  diff      = (int32_t)(nextTxMs - buddyNext);
    const int32_t  window    = (int32_t)(airtimeMs + 2 * TX_JITTER_MS + 10);
    if (diff > -window && diff < window)
        nextTxMs = rxStart + intervalMs / 2 + jitter;
}

}  // namespace buddy
