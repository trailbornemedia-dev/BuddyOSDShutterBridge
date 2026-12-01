#pragma once

#include <cstdint>

struct RcState {
    static constexpr int MAX          = 18;
    uint16_t             ch[MAX]      = {0};
    uint8_t              count        = 0;
    bool                 valid        = false;
    uint32_t             lastUpdateMs = 0;

    // AUX number is 1-based: AUX1 -> index 4
    uint16_t aux(uint8_t auxNumber) const {
        const int i = 4 + (int)auxNumber - 1;
        return (i >= 0 && i < count) ? ch[i] : 0;
    }
    bool isFresh(uint32_t nowMs, uint32_t maxAgeMs = 500) const {
        return valid && (nowMs - lastUpdateMs) <= maxAgeMs;
    }
};

// UTC wall clock from the FC's RTC (populated from GPS)
struct FcTime {
    bool     valid   = false;
    uint16_t year    = 0;
    uint8_t  month   = 0;
    uint8_t  day     = 0;
    uint8_t  hours   = 0;
    uint8_t  minutes = 0;
    uint8_t  seconds = 0;
};

// Own position and heading from the FC (MSP_RAW_GPS + MSP_ATTITUDE), used by Buddy OSD
struct FcNav {
    bool     everGps  = false;  // at least one MSP_RAW_GPS reply since boot
    uint32_t gpsMs    = 0;      // millis() of the last MSP_RAW_GPS reply
    bool     fix      = false;
    uint8_t  sats     = 0;
    int32_t  lat      = 0;  // degrees * 1e7
    int32_t  lon      = 0;  // degrees * 1e7
    int16_t  altM     = 0;  // metres above sea level
    uint16_t speedCms = 0;  // ground speed, cm/s
    uint16_t courseDd = 0;  // course over ground, 0.1 deg
    int16_t  yawDeg   = 0;  // heading 0..359 (IMU, GPS-corrected without compass)
};

class FlightController {
   public:
    virtual ~FlightController()                                          = default;
    virtual void           begin()                                       = 0;
    virtual void           poll()                                        = 0;
    virtual const RcState& rc() const                                    = 0;
    virtual const FcTime&  time() const                                  = 0;
    virtual bool           armed() const                                 = 0;
    virtual bool           armedKnown() const                            = 0;
    virtual void           setOsdMessage(uint8_t slot, const char* text) = 0;
    virtual const FcNav&   nav() const                                   = 0;
};
