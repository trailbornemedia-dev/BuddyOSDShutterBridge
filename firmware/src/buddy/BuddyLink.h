// Buddy OSD: swaps GPS positions with a buddy quad over 433 MHz LoRa (SX1278 / Ra-02)
// and renders distance, height difference and turn angle for an OSD slot.
//
// Protocol v2 (see BuddyCore.h) - identical to the Arduino sketch "BuddyOSD.ino" v2,
// so both kinds of modules see each other. Not compatible with v1 modules.
#pragma once

#include <cstddef>
#include <cstdint>

#include "fc/FlightController.h"

struct BuddyStatus {
    bool     radioOk  = false;  // SX1278 found and configured
    int16_t  radioErr = 0;      // RadioLib error code when !radioOk
    uint16_t nodeId   = 0;      // own ID (from the MAC)
    bool     fcAlive  = false;  // GPS replies from the FC are fresh
    bool     ownFix   = false;
    uint8_t  ownSats  = 0;
    bool     seen     = false;  // any buddy packet since boot
    uint32_t ageMs    = 0;      // since the last buddy packet
    uint32_t airMs    = 0;      // airtime of one packet
    uint32_t txEveryMs = 0;     // transmit interval
    uint16_t buddyId  = 0;
    bool     buddyFix = false;
    float    rssi     = 0;
    float    snr      = 0;
    uint32_t rxCount  = 0;
    uint32_t txCount  = 0;
};

class BuddyLink {
   public:
    // Radio up, receive mode. Without a Ra-02 plugged in (solo flights) this fails
    // quickly and everything else keeps working; the radio is only looked for here
    void begin();

    // Ra-02 found at power-up
    bool radioOk() const {
        return radioOk_;
    }

    // Call every loop() with the FC's latest nav data
    void poll(const FcNav& nav);

    // OSD text, max 16 chars, e.g. "850M <arrow> +40" (rebuilt every 50 ms)
    const char* text() const {
        return text_;
    }

    BuddyStatus status() const;

   private:
    void sendOwnPacket(const FcNav& nav);
    void handleRadio();
    void buildText(const FcNav& nav, char* out, size_t n) const;
    bool fcAlive(const FcNav& nav) const;

    bool     radioOk_      = false;
    int16_t  radioErr_     = 0;
    bool     transmitting_ = false;
    uint32_t txStartMs_    = 0;
    uint32_t nextTxMs_     = 0;
    uint32_t lastTextMs_   = 0;
    uint32_t airMs_        = 26;
    uint32_t txEveryMs_    = 333;
    uint16_t nodeId_       = 0;
    uint8_t  txSeq_        = 0;
    uint32_t rxCount_      = 0;
    uint32_t txCount_      = 0;

    // Buddy (last packet)
    bool     seen_     = false;
    uint32_t lastRxMs_ = 0;
    uint16_t buddyId_  = 0;
    bool     buddyFix_ = false;
    int32_t  buddyLat_ = 0;
    int32_t  buddyLon_ = 0;
    int16_t  buddyAlt_ = 0;
    bool     buddyVel_ = false;
    uint16_t buddySpd_ = 0;  // cm/s
    uint16_t buddyCrs_ = 0;  // 0.1 deg
    float    rssi_     = 0;
    float    snr_      = 0;

    // Snapshot of own nav for status()
    bool    ownFix_   = false;
    uint8_t ownSats_  = 0;
    bool    fcAlive_  = false;

    char text_[17] = "NO LORA";
};
