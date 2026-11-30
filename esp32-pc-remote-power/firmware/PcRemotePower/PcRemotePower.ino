// ============================================================================
//  PC Remote Power  -  ESP32
//
//  Turn your PC on / off / sleep / restart from your phone, from anywhere,
//  using a Telegram bot. No port forwarding needed.
//
//  How the ESP32 controls the PC:
//    * Wake-on-LAN magic packet over the network (Ethernet)
//    * Optocoupler on the motherboard POWER switch pins  (press / hold)
//    * Optocoupler on the motherboard RESET switch pins  (optional)
//    * Serial link to pc-serial-agent.ps1 on the PC - either the ESP32's own
//      USB port (Super Mini) or an RS232 module - for clean shutdown /
//      restart / sleep / hibernate / lock
//
//  Libraries (Arduino Library Manager):
//    - UniversalTelegramBot  (by Brian Lough)
//    - ArduinoJson           (by Benoit Blanchon, v6 or v7)
//  Board: "ESP32C3 Dev Module" for the C3 Super Mini
//         (Tools -> USB CDC On Boot: Enabled), or "ESP32 Dev Module".
// ============================================================================

#if __has_include("config.h")
  #include "config.h"
#else
  #warning "config.h not found - using config.example.h. Copy it to config.h and edit it!"
  #include "config.example.h"
#endif

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiUdp.h>
#include <UniversalTelegramBot.h>
#if NET_MODE == NET_MODE_ETHERNET
  #include <ETH.h>
#endif

// ---------------------------------------------------------------------------
WiFiClientSecure secureClient;
UniversalTelegramBot bot(BOT_TOKEN, secureClient);
WiFiUDP udp;

// Link to the PC agent. With PC_LINK_USB the ESP32's own USB port is the
// link, so debug logging is switched off (it would go to the agent).
#if PC_LINK == PC_LINK_USB
  #define PcSerial Serial
  #define LOG(x) do {} while (0)
#else
  #define LOG(x) Serial.println(x)
  #if PC_LINK == PC_LINK_RS232
    #define PcSerial Serial1
  #endif
#endif

volatile bool netUp = false;
unsigned long lastBotPoll = 0;
bool bootMessageSent = false;

// After an "on"/"off" command we check again later and report the result.
struct PendingCheck {
  bool active = false;
  unsigned long at = 0;
  bool expectOn = false;
  String chatId;
} pending;

// ============================================================================
//  Network
// ============================================================================
void onNetEvent(arduino_event_id_t event) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
    case ARDUINO_EVENT_ETH_GOT_IP:
      netUp = true;
      LOG("[net] connected");
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      netUp = false;
      LOG("[net] disconnected");
      break;
    default:
      break;
  }
}

IPAddress localIP() {
#if NET_MODE == NET_MODE_ETHERNET
  return ETH.localIP();
#else
  return WiFi.localIP();
#endif
}

void startNetwork() {
  WiFi.onEvent(onNetEvent);
#if NET_MODE == NET_MODE_ETHERNET
  // WT32-ETH01 / LAN8720 wiring
  #if ESP_ARDUINO_VERSION_MAJOR >= 3
    ETH.begin(ETH_PHY_LAN8720, 1, 23, 18, 16, ETH_CLOCK_GPIO0_IN);
  #else
    ETH.begin(1, 16, 23, 18, ETH_PHY_LAN8720, ETH_CLOCK_GPIO0_IN);
  #endif
#else
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
#endif
}

// ============================================================================
//  Wake-on-LAN
// ============================================================================
bool parseMac(const char* str, uint8_t mac[6]) {
  int v[6];
  if (sscanf(str, "%x%*c%x%*c%x%*c%x%*c%x%*c%x",
             &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) mac[i] = (uint8_t)v[i];
  return true;
}

bool sendWakeOnLan() {
  uint8_t mac[6];
  if (!parseMac(PC_MAC, mac)) return false;

  uint8_t packet[102];
  memset(packet, 0xFF, 6);
  for (int i = 1; i <= 16; i++) memcpy(packet + i * 6, mac, 6);

  // Send to global broadcast and to the subnet broadcast, ports 9 and 7.
  IPAddress ip = localIP();
  IPAddress subnetBcast(ip[0], ip[1], ip[2], 255);
  IPAddress targets[] = { IPAddress(255, 255, 255, 255), subnetBcast };
  uint16_t ports[] = { 9, 7 };
  for (auto& t : targets) {
    for (auto p : ports) {
      for (int r = 0; r < 3; r++) {
        udp.beginPacket(t, p);
        udp.write(packet, sizeof(packet));
        udp.endPacket();
        delay(20);
      }
    }
  }
  LOG("[wol] magic packet sent");
  return true;
}

// ============================================================================
//  Front-panel buttons (optocouplers)
// ============================================================================
void pressPin(int pin, unsigned long ms) {
  if (pin < 0) return;
  digitalWrite(pin, HIGH);
  delay(ms);
  digitalWrite(pin, LOW);
}

// ============================================================================
//  Serial link (USB or RS232) to the PC agent
// ============================================================================
// Sends "CMD:<name>" and waits for "OK:<name>" (or PONG for PING).
bool pcAgentCommand(const String& cmd, unsigned long timeoutMs = 1500) {
#if PC_LINK != PC_LINK_NONE
  while (PcSerial.available()) PcSerial.read();   // flush old data
  PcSerial.print("CMD:" + cmd + "\n");
  String expect = (cmd == "PING") ? String("PONG") : String("OK:") + cmd;
  String line;
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    while (PcSerial.available()) {
      char c = PcSerial.read();
      if (c == '\n' || c == '\r') {
        line.trim();
        if (line == expect) return true;
        line = "";
      } else if (line.length() < 64) {
        line += c;
      }
    }
    delay(5);
  }
#endif
  return false;
}

bool pcAgentAlive() { return pcAgentCommand("PING", 800); }

// ============================================================================
//  PC status
// ============================================================================
bool pcIsOn() {
#if PIN_PWR_LED >= 0
  // Opto output pulls the pin LOW while the power LED is lit.
  return digitalRead(PIN_PWR_LED) == LOW;
#else
  if (pcAgentAlive()) return true;
  IPAddress ip;
  if (!ip.fromString(PC_IP)) return false;
  WiFiClient c;
  bool ok = c.connect(ip, PC_PROBE_PORT, 800);
  c.stop();
  return ok;
#endif
}

// ============================================================================
//  Telegram
// ============================================================================
bool isAllowed(const String& chatId) {
  String list = String(",") + ALLOWED_CHAT_IDS + ",";
  list.replace(" ", "");
  return list.indexOf("," + chatId + ",") >= 0;
}

const char* MENU_KEYBOARD =
  "["
  "[{\"text\":\"🟢 Turn ON\",\"callback_data\":\"/on\"},"
  " {\"text\":\"🔴 Shut down\",\"callback_data\":\"/off\"}],"
  "[{\"text\":\"😴 Sleep\",\"callback_data\":\"/sleep\"},"
  " {\"text\":\"🔄 Restart\",\"callback_data\":\"/restart\"}],"
  "[{\"text\":\"🔒 Lock\",\"callback_data\":\"/lock\"},"
  " {\"text\":\"ℹ️ Status\",\"callback_data\":\"/status\"}],"
  "[{\"text\":\"⚠️ Force OFF\",\"callback_data\":\"/forceoff\"},"
  " {\"text\":\"⚠️ Hard reset\",\"callback_data\":\"/reset\"}]"
  "]";

void sendMenu(const String& chatId, const String& text) {
  bot.sendMessageWithInlineKeyboard(chatId, text, "", MENU_KEYBOARD);
}

void askConfirm(const String& chatId, const String& text, const String& yesCmd) {
  String kb = "[[{\"text\":\"✅ Yes\",\"callback_data\":\"" + yesCmd +
              "\"},{\"text\":\"❌ Cancel\",\"callback_data\":\"/menu\"}]]";
  bot.sendMessageWithInlineKeyboard(chatId, text, "", kb);
}

void scheduleCheck(const String& chatId, bool expectOn, unsigned long afterMs) {
  pending.active = true;
  pending.at = millis() + afterMs;
  pending.expectOn = expectOn;
  pending.chatId = chatId;
}

String statusText() {
  String s = pcIsOn() ? "🟢 PC is ON" : "⚫ PC is OFF";
#if PC_LINK != PC_LINK_NONE
  s += pcAgentAlive() ? "\n🔌 PC agent: connected" : "\n🔌 PC agent: not answering";
#endif
  s += "\n📶 ESP32 IP: " + localIP().toString();
  s += "\n⏱ ESP32 uptime: " + String(millis() / 60000) + " min";
  return s;
}

// Graceful action via the PC agent; returns true if the agent confirmed it.
bool agentAction(const String& chatId, const String& cmd, const String& okText) {
  if (pcAgentCommand(cmd)) {
    bot.sendMessage(chatId, okText);
    return true;
  }
  return false;
}

void handleCommand(const String& chatId, String cmd) {
  cmd.trim();
  int at = cmd.indexOf('@');            // "/on@MyBot" -> "/on"
  if (at > 0) cmd = cmd.substring(0, at);
  cmd.toLowerCase();

  if (cmd == "/start" || cmd == "/menu" || cmd == "/help") {
    sendMenu(chatId, "PC remote control. Pick an action:\n\n" + statusText());
  }
  else if (cmd == "/status") {
    sendMenu(chatId, statusText());
  }
  else if (cmd == "/on") {
    if (pcIsOn()) { bot.sendMessage(chatId, "PC is already ON 🟢"); return; }
    sendWakeOnLan();
#if PIN_POWER_BTN >= 0
    pressPin(PIN_POWER_BTN, SHORT_PRESS_MS);
    bot.sendMessage(chatId, "⏳ Power button pressed + Wake-on-LAN sent. Checking in 45 s...");
#else
    bot.sendMessage(chatId, "⏳ Wake-on-LAN sent. Checking in 45 s...");
#endif
    scheduleCheck(chatId, true, 45000);
  }
  else if (cmd == "/wol") {
    bot.sendMessage(chatId, sendWakeOnLan() ? "📨 Wake-on-LAN packet sent." : "❌ PC_MAC in config.h is invalid.");
  }
  else if (cmd == "/off") {
    if (!pcIsOn()) { bot.sendMessage(chatId, "PC is already OFF ⚫"); return; }
    if (!agentAction(chatId, "SHUTDOWN", "🔴 Shutting down (via PC agent)...")) {
#if PIN_POWER_BTN >= 0
      // Windows default: pressing the power button = shut down.
      pressPin(PIN_POWER_BTN, SHORT_PRESS_MS);
      bot.sendMessage(chatId, "🔴 Power button pressed (PC should shut down)...");
#else
      bot.sendMessage(chatId, "❌ PC agent not answering and no power button wired.");
      return;
#endif
    }
    scheduleCheck(chatId, false, 60000);
  }
  else if (cmd == "/sleep") {
    if (!agentAction(chatId, "SLEEP", "😴 PC is going to sleep..."))
      bot.sendMessage(chatId, "❌ PC agent is not answering.");
  }
  else if (cmd == "/hibernate") {
    if (!agentAction(chatId, "HIBERNATE", "💤 PC is hibernating..."))
      bot.sendMessage(chatId, "❌ PC agent is not answering.");
  }
  else if (cmd == "/restart") {
    if (!agentAction(chatId, "RESTART", "🔄 PC is restarting..."))
      bot.sendMessage(chatId, "❌ PC agent is not answering. Use /reset for a hard reset.");
  }
  else if (cmd == "/lock") {
    if (!agentAction(chatId, "LOCK", "🔒 PC locked."))
      bot.sendMessage(chatId, "❌ PC agent is not answering.");
  }
  else if (cmd == "/forceoff") {
    askConfirm(chatId, "⚠️ Force OFF holds the power button for 6 s. Unsaved work is lost. Continue?", "/forceoff_yes");
  }
  else if (cmd == "/forceoff_yes") {
#if PIN_POWER_BTN >= 0
    bot.sendMessage(chatId, "⏳ Holding power button...");
    pressPin(PIN_POWER_BTN, LONG_PRESS_MS);
    scheduleCheck(chatId, false, 5000);
#else
    bot.sendMessage(chatId, "❌ No power button wired (PIN_POWER_BTN = -1).");
#endif
  }
  else if (cmd == "/reset") {
    askConfirm(chatId, "⚠️ Hard reset restarts the PC immediately. Unsaved work is lost. Continue?", "/reset_yes");
  }
  else if (cmd == "/reset_yes") {
#if PIN_RESET_BTN >= 0
    pressPin(PIN_RESET_BTN, SHORT_PRESS_MS);
    bot.sendMessage(chatId, "🔄 Reset button pressed.");
#else
    bot.sendMessage(chatId, "❌ No reset button wired (PIN_RESET_BTN = -1).");
#endif
  }
  else {
    sendMenu(chatId, "Unknown command. Pick an action:");
  }
}

void handleUpdates(int count) {
  for (int i = 0; i < count; i++) {
    telegramMessage& m = bot.messages[i];
    if (m.type == "callback_query") bot.answerCallbackQuery(m.query_id);
    if (!isAllowed(m.chat_id)) {
      LOG("[bot] rejected chat id " + m.chat_id);
      bot.sendMessage(m.chat_id, "⛔ Not authorized. Your chat id: " + m.chat_id);
      continue;
    }
    LOG("[bot] " + m.from_name + ": " + m.text);
    handleCommand(m.chat_id, m.text);
  }
}

void registerBotCommands() {
  bot.setMyCommands(
    "["
    "{\"command\":\"menu\",\"description\":\"Show control buttons\"},"
    "{\"command\":\"status\",\"description\":\"Is the PC on?\"},"
    "{\"command\":\"on\",\"description\":\"Turn PC on\"},"
    "{\"command\":\"off\",\"description\":\"Shut PC down\"},"
    "{\"command\":\"sleep\",\"description\":\"Put PC to sleep\"},"
    "{\"command\":\"hibernate\",\"description\":\"Hibernate PC\"},"
    "{\"command\":\"restart\",\"description\":\"Restart PC (clean)\"},"
    "{\"command\":\"lock\",\"description\":\"Lock PC\"},"
    "{\"command\":\"wol\",\"description\":\"Send Wake-on-LAN only\"},"
    "{\"command\":\"forceoff\",\"description\":\"Hold power button 6 s\"},"
    "{\"command\":\"reset\",\"description\":\"Press reset button\"}"
    "]");
}

void notifyAll(const String& text) {
  String list = String(ALLOWED_CHAT_IDS) + ",";
  list.replace(" ", "");
  int start = 0, comma;
  while ((comma = list.indexOf(',', start)) >= 0) {
    String id = list.substring(start, comma);
    if (id.length()) bot.sendMessage(id, text);
    start = comma + 1;
  }
}

// ============================================================================
void setup() {
  Serial.begin(115200);   // USB (debug log, or the PC agent link)
  delay(200);
  LOG("\n=== PC Remote Power ===");

  // Optocoupler outputs: LOW = not pressed. Set before anything else so
  // the PC never sees a "press" while the ESP32 boots.
  if (PIN_POWER_BTN >= 0) { pinMode(PIN_POWER_BTN, OUTPUT); digitalWrite(PIN_POWER_BTN, LOW); }
  if (PIN_RESET_BTN >= 0) { pinMode(PIN_RESET_BTN, OUTPUT); digitalWrite(PIN_RESET_BTN, LOW); }
#if PIN_PWR_LED >= 0
  pinMode(PIN_PWR_LED, INPUT_PULLUP);   // add external 10k on input-only pins (GPIO34-39)
#endif

#if PC_LINK == PC_LINK_RS232
  PcSerial.begin(RS232_BAUD, SERIAL_8N1, PIN_RS232_RX, PIN_RS232_TX);
#endif

  secureClient.setCACert(TELEGRAM_CERTIFICATE_ROOT);
  startNetwork();
}

void loop() {
  if (!netUp) { delay(100); return; }

  if (!bootMessageSent) {
    bootMessageSent = true;
    registerBotCommands();
    notifyAll("✅ PC remote is online (" + localIP().toString() + ").\nSend /menu for buttons.");
  }

  if (millis() - lastBotPoll > BOT_POLL_MS) {
    lastBotPoll = millis();
    int n = bot.getUpdates(bot.last_message_received + 1);
    while (n) {
      handleUpdates(n);
      n = bot.getUpdates(bot.last_message_received + 1);
    }
  }

  if (pending.active && (long)(millis() - pending.at) >= 0) {
    pending.active = false;
    bool on = pcIsOn();
    String msg;
    if (on == pending.expectOn)
      msg = on ? "✅ PC is now ON 🟢" : "✅ PC is now OFF ⚫";
    else
      msg = on ? "⚠️ PC still seems ON. Try /forceoff." : "⚠️ PC still seems OFF. Check wiring / Wake-on-LAN settings.";
    sendMenu(pending.chatId, msg);
  }
}
