#include "buddy/BuddyLink.h"

#include "config.h"

#if BUDDY_ENABLED

#include <Arduino.h>
#include <RadioLib.h>
#include <SPI.h>
#include <driver/gpio.h>

#include "buddy/BuddyCore.h"

using namespace buddy;

static const uint32_t TEXT_INTERVAL_MS = 50;  // OSD text rebuild (prediction moves it on)

static SX1278        s_radio = new Module(LORA_PIN_NSS, LORA_PIN_DIO0, LORA_PIN_RST, RADIOLIB_NC);
static volatile bool s_radioIrq = false;

static void IRAM_ATTR onRadioIrq() {
    s_radioIrq = true;
}

static int32_t randomJitter() {
    return (int32_t)random(-(long)TX_JITTER_MS, (long)TX_JITTER_MS + 1);
}

void BuddyLink::begin() {
    const uint64_t mac = ESP.getEfuseMac();
    nodeId_            = (uint16_t)(mac >> 32);  // last two MAC bytes, unique per chip
    // random() uses the hardware RNG as long as randomSeed() is never called

    SPI.begin(LORA_PIN_SCK, LORA_PIN_MISO, LORA_PIN_MOSI, LORA_PIN_NSS);
    // Unplugged Ra-02: MISO would float and could fake a chip version. Pulled low it
    // reads 0x00, so the radio is reliably reported as missing (harmless when plugged in)
    gpio_pullup_dis((gpio_num_t)LORA_PIN_MISO);
    gpio_pulldown_en((gpio_num_t)LORA_PIN_MISO);
#if defined(RADIOLIB_VERSION_MAJOR) && (RADIOLIB_VERSION_MAJOR >= 8)
    // RadioLib 8.x: configuration struct, frequency and bandwidth in Hz
    ConfigLoRa_t cfg;
    cfg.frequency       = LORA_FREQ_HZ;
    cfg.bandwidth       = LORA_BW_HZ;
    cfg.spreadingFactor = LORA_SF;
    cfg.codingRate      = LORA_CR;
    cfg.syncWord        = LORA_SYNC_WORD;
    cfg.power           = LORA_POWER_DBM;
    const int16_t st    = s_radio.begin(cfg);
#else
    // RadioLib 6.x / 7.x: individual parameters in MHz / kHz
    const int16_t st = s_radio.begin(LORA_FREQ_HZ / 1.0e6f, LORA_BW_HZ / 1.0e3f, LORA_SF,
                                     LORA_CR, LORA_SYNC_WORD, LORA_POWER_DBM);
#endif
    if (st != RADIOLIB_ERR_NONE) {
        radioOk_  = false;
        radioErr_ = st;
        strcpy(text_, "NO LORA");
        Serial.printf("[buddy] no LoRa radio (%d) - solo mode, Buddy OSD off\n", st);
        return;
    }
    s_radio.setCRC(true);
    s_radio.setDio0Action(onRadioIrq, RISING);
    s_radio.startReceive();
    radioOk_   = true;
    airMs_     = (uint32_t)((s_radio.getTimeOnAir(sizeof(Packet)) + 999) / 1000);
    txEveryMs_ = txInterval(airMs_);
    nextTxMs_  = millis() + random(0, (long)txEveryMs_);
    strcpy(text_, "NO FC");

    Serial.printf("[buddy] v2 ID %04X | %.3f MHz BW%lu SF%u %d dBm | airtime %lu ms, every %lu ms "
                  "(duty %.1f %%)\n",
                  nodeId_, LORA_FREQ_HZ / 1.0e6, (unsigned long)(LORA_BW_HZ / 1000), LORA_SF,
                  LORA_POWER_DBM, (unsigned long)airMs_, (unsigned long)txEveryMs_,
                  100.0 * airMs_ / txEveryMs_);
}

bool BuddyLink::fcAlive(const FcNav& nav) const {
    return nav.everGps && (millis() - nav.gpsMs) < FC_TIMEOUT_MS;
}

void BuddyLink::sendOwnPacket(const FcNav& nav) {
    Packet p{};
    p.group  = GROUP_ID;
    p.sender = nodeId_;
    p.seq    = txSeq_++;
    if (fcAlive(nav) && nav.fix) {
        // Position predicted to "now" = start of transmission
        int32_t lat = nav.lat, lon = nav.lon;
        predict(lat, lon, nav.speedCms, nav.courseDd, millis() - nav.gpsMs + PREDICT_LEAD_MS);
        p.flags  = FLAG_FIX | FLAG_VELOCITY;
        p.lat    = lat;
        p.lon    = lon;
        p.alt    = nav.altM;
        p.speed  = encodeSpeed(nav.speedCms);
        p.course = encodeCourse(nav.courseDd);
    }
    const int16_t st = s_radio.startTransmit((uint8_t*)&p, sizeof(p));
    if (st == RADIOLIB_ERR_NONE) {
        transmitting_ = true;
        txStartMs_    = millis();
        txCount_++;
    } else {
        Serial.printf("[buddy] TX error %d\n", st);
        s_radio.startReceive();
    }
}

void BuddyLink::handleRadio() {
    // Safety net in case a TX-done interrupt is missed
    if (transmitting_ && millis() - txStartMs_ > 1000) {
        transmitting_ = false;
        s_radio.finishTransmit();
        s_radio.startReceive();
    }
    if (!s_radioIrq)
        return;
    s_radioIrq = false;

    if (transmitting_) {  // interrupt = transmission finished
        transmitting_ = false;
        s_radio.finishTransmit();
        s_radio.startReceive();
        return;
    }

    const uint32_t now = millis();  // interrupt = packet received
    uint8_t        buf[64];
    const size_t   len = s_radio.getPacketLength();
    if (len > 0 && len <= sizeof(buf)) {
        const int16_t st = s_radio.readData(buf, len);
        // 18 bytes = v2; a 16-byte v1 packet is read as v2 without velocity
        if (st == RADIOLIB_ERR_NONE && (len == sizeof(Packet) || len == 16)) {
            Packet p{};
            memcpy(&p, buf, len);
            if (len == 16)
                p.flags &= (uint8_t)~FLAG_VELOCITY;
            if (p.group == GROUP_ID && p.sender != nodeId_) {
                seen_     = true;
                lastRxMs_ = now;
                buddyId_  = p.sender;
                buddyFix_ = p.flags & FLAG_FIX;
                buddyLat_ = p.lat;
                buddyLon_ = p.lon;
                buddyAlt_ = p.alt;
                buddyVel_ = p.flags & FLAG_VELOCITY;
                buddySpd_ = buddyVel_ ? decodeSpeed(p.speed) : 0;
                buddyCrs_ = buddyVel_ ? decodeCourse(p.course) : 0;
                rssi_     = s_radio.getRSSI();
                snr_      = s_radio.getSNR();
                rxCount_++;
                if (!transmitting_)
                    syncSlot(nextTxMs_, now, airMs_, txEveryMs_, randomJitter());
            }
        }
    }
    s_radio.startReceive();
}

void BuddyLink::buildText(const FcNav& nav, char* out, size_t n) const {
    const uint32_t now = millis();
    if (!radioOk_) {
        snprintf(out, n, "NO LORA");
        return;
    }
    if (!fcAlive(nav)) {
        snprintf(out, n, "NO FC");
        return;
    }
    if (!seen_) {
        snprintf(out, n, "NO BUDDY");
        return;
    }
    const uint32_t age = now - lastRxMs_;
    if (age > BUDDY_TIMEOUT_MS) {
        unsigned s = age / 1000;
        if (s > 999)
            s = 999;
        snprintf(out, n, "BUDDY LOST %uS", s);
        return;
    }
    if (!buddyFix_) {
        snprintf(out, n, "BUDDY NO FIX");
        return;
    }
    if (!nav.fix) {
        snprintf(out, n, "NO GPS FIX");
        return;
    }

    // Both positions moved on to "now": own since the GPS reply (+ GPS latency),
    // the buddy's since its transmission started (it already added its own latency)
    int32_t ownLat = nav.lat, ownLon = nav.lon;
    predict(ownLat, ownLon, nav.speedCms, nav.courseDd, now - nav.gpsMs + PREDICT_LEAD_MS);
    int32_t budLat = buddyLat_, budLon = buddyLon_;
    if (buddyVel_)
        predict(budLat, budLon, buddySpd_, buddyCrs_, age + airMs_);

    // Custom Msg slots take the font's arrow glyphs as they are
    formatText(out, n, ownLat, ownLon, nav.altM, nav.speedCms, nav.yawDeg, budLat, budLon,
               buddyAlt_, DIRECTION_ARROW);
}

void BuddyLink::poll(const FcNav& nav) {
    const uint32_t now = millis();
    ownFix_            = nav.fix;
    ownSats_           = nav.sats;
    fcAlive_           = fcAlive(nav);

    if (radioOk_) {
        handleRadio();
        if ((int32_t)(now - nextTxMs_) >= 0 && !transmitting_ && !s_radioIrq) {
            sendOwnPacket(nav);
            nextTxMs_ = now + txEveryMs_ + randomJitter();
        }
    }

    if (now - lastTextMs_ >= TEXT_INTERVAL_MS) {
        lastTextMs_ = now;
        char buf[sizeof(text_)];
        buildText(nav, buf, sizeof(buf));
        memcpy(text_, buf, sizeof(text_));
    }
}

BuddyStatus BuddyLink::status() const {
    BuddyStatus s;
    s.radioOk   = radioOk_;
    s.radioErr  = radioErr_;
    s.nodeId    = nodeId_;
    s.fcAlive   = fcAlive_;
    s.ownFix    = ownFix_;
    s.ownSats   = ownSats_;
    s.seen      = seen_;
    s.ageMs     = seen_ ? millis() - lastRxMs_ : 0;
    s.airMs     = airMs_;
    s.txEveryMs = txEveryMs_;
    s.buddyId   = buddyId_;
    s.buddyFix  = buddyFix_;
    s.rssi      = rssi_;
    s.snr       = snr_;
    s.rxCount   = rxCount_;
    s.txCount   = txCount_;
    return s;
}

#else  // !BUDDY_ENABLED: boards without a LoRa radio

void BuddyLink::begin() {
}
void BuddyLink::poll(const FcNav&) {
}
BuddyStatus BuddyLink::status() const {
    BuddyStatus s;
    return s;
}

#endif
