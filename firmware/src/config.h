#pragma once

#define FW_VERSION "0.3.1-buddy5"

#if defined(BOARD_XIAO_ESP32C3)
// Seeed XIAO ESP32-C3 + Ai-Thinker Ra-02 (SX1278) = ShutterBridge + Buddy OSD module.
// Pin layout "v2.1": FC on the right (VUSB, GND, D7, D8), LoRa on the left (D1..D6).
#define BOARD_ID              "xiao-esp32c3"
#define FC_RX_PIN             8    // D8 <- FC TX
#define FC_TX_PIN             20   // D7 -> FC RX
#define STATUS_LED_PIN        -1   // the XIAO has no user LED (GPIO8 is our FC RX)
#define STATUS_LED_RGB        false
#define STATUS_LED_ACTIVE_LOW false

#define BUDDY_ENABLED         1
#define LORA_PIN_SCK          3    // D1
#define LORA_PIN_MISO         4    // D2
#define LORA_PIN_MOSI         5    // D3
#define LORA_PIN_NSS          6    // D4
#define LORA_PIN_DIO0         7    // D5
#define LORA_PIN_RST          21   // D6 (prints the ROM boot log briefly; radio is reset after)
#elif defined(BOARD_ESP32C3_SUPERMINI)
// ESP32-C3 Super Mini: FC UART on 20/21, single-color LED on GPIO8
#define BOARD_ID              "esp32c3-supermini"
#define FC_RX_PIN             20
#define FC_TX_PIN             21
#define STATUS_LED_PIN        8
#define STATUS_LED_RGB        false
#define STATUS_LED_ACTIVE_LOW true
// Many C3 Super Mini clones have a poorly matched antenna and the AP never comes up at full
// TX power; 8.5 dBm is plenty for a phone next to the quad
#define WIFI_AP_TX_POWER      WIFI_POWER_8_5dBm
#else
// Waveshare ESP32-S3-Zero: FC UART on GPIO43/44, WS2812 RGB LED on GPIO21
#define BOARD_ID              "esp32s3-zero"
#define FC_RX_PIN             44
#define FC_TX_PIN             43
#define STATUS_LED_PIN        21
#define STATUS_LED_RGB        true
#define STATUS_LED_ACTIVE_LOW false
#endif

#define FC_UART       Serial1
#define FC_BAUD       115200
#define FC_RC_POLL_MS 50

#define OSD_UPDATE_MS  100  // Buddy OSD: 10 Hz (other slots are only re-sent on change)
#define OSD_REFRESH_MS 1000

#define CONSOLE_BAUD 115200
