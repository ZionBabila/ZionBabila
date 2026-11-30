// ============================================================================
//  PC Remote Power - configuration
//  Copy this file to "config.h" (same folder) and fill in your values.
//  config.h is git-ignored so your passwords/tokens never get committed.
// ============================================================================
#pragma once

// ---------------------------------------------------------------------------
// 1. Network
//    NET_MODE_WIFI      -> normal ESP32 DevKit, connects to your Wi-Fi router
//    NET_MODE_ETHERNET  -> ESP32 board with a LAN8720 Ethernet port
//                          (e.g. WT32-ETH01), plugged into your router/switch
// ---------------------------------------------------------------------------
#define NET_MODE_WIFI      1
#define NET_MODE_ETHERNET  2
#define NET_MODE           NET_MODE_WIFI

#define WIFI_SSID      "YourWiFiName"
#define WIFI_PASSWORD  "YourWiFiPassword"

// ---------------------------------------------------------------------------
// 2. Telegram bot (lets you control the PC from your phone, from anywhere)
//    - Talk to @BotFather in Telegram, send /newbot, copy the token here.
//    - Talk to @userinfobot to get YOUR numeric chat id, put it below.
//      Only chat ids in this list can control the PC. Separate with commas.
// ---------------------------------------------------------------------------
#define BOT_TOKEN         "123456789:AAAA-your-bot-token-here"
#define ALLOWED_CHAT_IDS  "123456789"

// ---------------------------------------------------------------------------
// 3. Your PC
// ---------------------------------------------------------------------------
// MAC address of the PC's Ethernet card (Windows: `ipconfig /all`
// -> "Physical Address" of the Ethernet adapter).
#define PC_MAC         "AA:BB:CC:DD:EE:FF"

// PC's local IP (give it a fixed/reserved IP in your router).
// Used to check if the PC is on when no power-LED sensor is wired.
#define PC_IP          "192.168.1.50"
// A TCP port that is open on the PC while it is running.
// Windows: 445 (file sharing) or 3389 (Remote Desktop) usually work.
#define PC_PROBE_PORT  445

// ---------------------------------------------------------------------------
// 4. Pins  (defaults work on both ESP32 DevKit and WT32-ETH01)
// ---------------------------------------------------------------------------
// Optocoupler that "presses" the motherboard POWER switch pins
#define PIN_POWER_BTN   32
// Optocoupler that "presses" the motherboard RESET switch pins (-1 = not used)
#define PIN_RESET_BTN   33
// Optocoupler input from the motherboard POWER LED pins (-1 = not used,
// then PC on/off status is detected over the network instead).
// GPIO35 is input-only: it needs an external 10k pull-up to 3.3V.
#define PIN_PWR_LED     -1

// RS232 module (MAX3232) - set USE_RS232 to 0 if you don't connect it.
#define USE_RS232       1
#if NET_MODE == NET_MODE_ETHERNET
  // WT32-ETH01: GPIO16 is used by the Ethernet chip, so use 5/17
  #define PIN_RS232_RX  5
  #define PIN_RS232_TX  17
#else
  // ESP32 DevKit: UART2 default pins
  #define PIN_RS232_RX  16
  #define PIN_RS232_TX  17
#endif
#define RS232_BAUD      9600

// ---------------------------------------------------------------------------
// 5. Timing
// ---------------------------------------------------------------------------
#define SHORT_PRESS_MS    500    // normal power button press
#define LONG_PRESS_MS     6000   // force power off (hold)
#define BOT_POLL_MS       1500   // how often to check Telegram for messages
