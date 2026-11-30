// ============================================================================
//  PC Remote Power - configuration
//  Copy this file to "config.h" (same folder) and fill in your values.
//  config.h is git-ignored so your passwords/tokens never get committed.
//
//  Defaults below are for an ESP32-C3 SUPER MINI plugged into a USB port of
//  the PC (HP Z2 G9), using Wi-Fi + Wake-on-LAN + USB serial to the PC agent.
// ============================================================================
#pragma once

// ---------------------------------------------------------------------------
// 1. Network
//    NET_MODE_WIFI      -> ESP32 / ESP32-C3 Super Mini / S3 (Wi-Fi to your router)
//    NET_MODE_ETHERNET  -> only for boards with a LAN8720 port (WT32-ETH01)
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
// Used to check if the PC is on when the PC agent doesn't answer.
#define PC_IP          "192.168.1.50"
// A TCP port that is open on the PC while it is running.
// Windows: 445 (file sharing) or 3389 (Remote Desktop) usually work.
#define PC_PROBE_PORT  445

// ---------------------------------------------------------------------------
// 4. Link to the PC agent script (clean shutdown / sleep / restart / lock)
//    PC_LINK_USB    -> ESP32 plugged into a PC USB port (Super Mini native USB).
//                      Shows up as a COM port in Windows. No RS232 module needed.
//    PC_LINK_RS232  -> through the MAX3232 RS232 module to a real COM port.
//    PC_LINK_NONE   -> no agent (only Wake-on-LAN / power button).
// ---------------------------------------------------------------------------
#define PC_LINK_NONE   0
#define PC_LINK_USB    1
#define PC_LINK_RS232  2
#define PC_LINK        PC_LINK_USB

// RS232 module pins (only used with PC_LINK_RS232), UART1.
// ESP32-C3 Super Mini: RX=20, TX=21.  ESP32 DevKit: RX=16, TX=17.
#define PIN_RS232_RX   20
#define PIN_RS232_TX   21
#define RS232_BAUD     9600

// ---------------------------------------------------------------------------
// 5. Optional optocoupler wiring to the motherboard (-1 = not used)
//    ESP32-C3 Super Mini safe pins: 0,1,3,4,5,6,7,10
//    (avoid 2, 8, 9 = boot pins; 8 = on-board LED)
//    HP Z2 G9 uses an HP front-panel connector, so this needs care - see README.
// ---------------------------------------------------------------------------
#define PIN_POWER_BTN   -1     // e.g. 3
#define PIN_RESET_BTN   -1     // e.g. 4
#define PIN_PWR_LED     -1     // e.g. 1 (opto output, internal pull-up used)

// ---------------------------------------------------------------------------
// 6. Timing
// ---------------------------------------------------------------------------
#define SHORT_PRESS_MS    500    // normal power button press
#define LONG_PRESS_MS     6000   // force power off (hold)
#define BOT_POLL_MS       1500   // how often to check Telegram for messages
