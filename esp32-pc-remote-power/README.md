# ESP32 PC Remote Power 📱➡️🖥️

Turn your PC **ON / OFF / Sleep / Restart / Lock** from your phone, **from anywhere**,
with a Telegram bot. You don't need to open any ports on your router, and only your own Telegram account can control the PC.

```
  Phone (Telegram, anywhere)
          │  internet
          ▼
     Telegram servers  ◄──── ESP32 checks for new commands every 1.5 s
                                 │
            ┌────────────────────┼────────────────────────────┐
            │ Ethernet / Wi-Fi   │ optocouplers               │ RS232 (MAX3232)
            ▼                    ▼                            ▼
   Wake-on-LAN packet   Motherboard POWER / RESET pins   PC COM port → pc-serial-agent.ps1
   (turn ON)            (ON, OFF, force OFF, reset)      (clean shutdown, sleep, restart, lock)
```

## ⭐ Quick setup: ESP32-C3 Super Mini + HP Z2 G9 (no extra parts)

The simplest version needs **only the Super Mini and a USB-C cable**:

```
 HP Z2 G9  ── Ethernet cable ──►  Router  ◄── Wi-Fi ──  ESP32-C3 Super Mini
    ▲                                                        │
    └──────────────── USB-C cable (power + COM port) ────────┘
```
- **Turn ON:** Wake-on-LAN, sent over Wi-Fi to your router and then down the PC's Ethernet cable.
- **Shut down / restart / sleep / lock:** the ESP32 sends the command through the USB cable to `pc-serial-agent.ps1`.
- No RS232 module and no wires inside the PC.

**Why not plug an Ethernet cable from the ESP32 into the PC?** The Super Mini has no Ethernet port.
The PC's Ethernet port also has to stay connected to the router for internet and for Wake-on-LAN.

**The USB port must stay powered when the PC is off.** Otherwise the ESP32 turns off too and can't wake the PC. Test it:
shut the PC down. If the Super Mini's LED stays on and the bot still answers `/status`, the port works. If it doesn't:
- Try a different USB port on the back. In the HP BIOS, look for USB power or charging settings in S4/S5 / off state.
- Or power the Super Mini from a **phone charger**. Then use the RS232 module for the agent link (set `PC_LINK_RS232`,
  module TXD→GPIO20, RXD→GPIO21), or skip the agent: `/on` still works, and the shutdown commands won't.

**HP Z2 G9 BIOS (press F10 at boot):**
- *Advanced → Power Management Options*: **disable "S5 Maximum Power Savings"**. While it is on, the network card has no power when the PC is off, so Wake-on-LAN can't work.
- *Advanced → Built-In Device Options*: **Wake On LAN = Boot to Hard Drive**.
- Then do the Windows steps in **Setup → B** below (network adapter wake settings, and turn off Fast Startup).

**Arduino IDE settings for the Super Mini:**
Board **"ESP32C3 Dev Module"**, *USB CDC On Boot*: **Enabled**. If upload fails, hold **BOOT**, tap **RESET**, then upload.
Keep `PC_LINK = PC_LINK_USB` (the default) in `config.h`. Windows will show the Super Mini as a new COM port;
pass that port to the agent with `-Port COMx`. While `PC_LINK_USB` is set, the Serial Monitor shows no debug output,
because the USB port is being used for the agent.

**Power button wiring on the HP:** HP uses its own front-panel connector, not the standard PWR_SW pins.
With Wake-on-LAN working you don't need it. If you still want it (e.g. for `/forceoff` when Windows freezes), find the two
power-switch wires with a multimeter, connect the optocoupler as in section 1 below, and set `PIN_POWER_BTN 3`.

## What each part does

| Method | Turn ON | Clean shutdown | Sleep / Lock / Restart | Force OFF / Reset | Works when Windows is frozen |
|---|---|---|---|---|---|
| Wake-on-LAN (Ethernet) | ✅ | – | – | – | – |
| Optocoupler on POWER/RESET pins | ✅ | ✅ (short press) | – | ✅ | ✅ |
| RS232 + PC agent script | – | ✅ | ✅ | – | – |

You don't need all three. **The most reliable setup is the optocoupler on the POWER pins.**
Wake-on-LAN needs no wiring inside the PC. RS232 adds the extra commands.

## Parts

- ESP32 DevKit (Wi-Fi) **or** WT32-ETH01 (ESP32 with an Ethernet port)
- 2 × **PC817 optocoupler** (or one PC817 module board) + 2 × 330 Ω resistors
- Your **RS232 ↔ TTL module (MAX3232)** + a DB9 serial cable
- Jumper wires and a 2-pin "Y" splitter (so the case button still works)
- A 5 V USB power supply (see "Power" below)

## Important: powering the ESP32

The ESP32 **must stay powered while the PC is off**, or it can't turn the PC on. Pick one:
1. A separate USB phone charger (easiest), **or**
2. A USB port on the PC that stays on in standby. In the BIOS, enable "USB power in S5 / ErP disabled". Test it: turn the PC off. If the ESP32 LED stays on, the port works.

## Wiring

### 1. Power button (optocoupler) — required for ON/OFF without Wake-on-LAN

On the motherboard, find the front-panel header pins `PWR_SW` (also called `PWRBTN` or `POWER SW`). Your manual shows the layout.

```
ESP32 GPIO3  ──[330Ω]──► PC817 pin1 (anode)           PC817 pin4 (collector) ──► PWR_SW +  (the pin that is NOT ground)
ESP32 GND    ──────────► PC817 pin2 (cathode)         PC817 pin3 (emitter)   ──► PWR_SW −  (ground pin)
```
- Keep the case power button connected **in parallel**: use the Y-splitter on the same two pins.
- If pressing from the phone does nothing, swap the two wires on the PWR_SW side. Polarity matters for the optocoupler.
- The optocoupler keeps the ESP32 and the PC electrically separated, which is safe.

### 2. Reset button (optional)
The same circuit using **GPIO4**, connected to the `RESET_SW` pins.

### 3. Power LED sense (optional, best way to know if the PC is on)
```
PWR_LED + ──► PC817 pin1        PC817 pin4 ──► ESP32 GPIO1 (internal pull-up)
PWR_LED − ──► PC817 pin2        PC817 pin3 ──► ESP32 GND
```
Then set `#define PIN_PWR_LED 1` in `config.h`.
Without this sensor, the ESP32 decides whether the PC is on by asking the PC agent over RS232, or by checking whether a network port on the PC answers.

### 4. RS232 module
| MAX3232 module | ESP32-C3 Super Mini | ESP32 DevKit |
|---|---|---|
| VCC | 3.3V | 3.3V |
| GND | GND | GND |
| TXD | GPIO20 | GPIO16 |
| RXD | GPIO21 | GPIO17 |

Set `PC_LINK` to `PC_LINK_RS232` and `PIN_RS232_RX/TX` in `config.h`.

Connect the module's DB9 to the PC's **COM port** with a serial cable.
- Power the module with **3.3 V**, not 5 V. The ESP32 pins are 3.3 V only.
- If nothing happens, swap TXD/RXD, or use a **null-modem** cable/adapter.
- The PC needs a real COM port: a DB9 on the back or a `COM` header on the motherboard (use a header-to-DB9 bracket). If your PC has no COM port, skip RS232; power button + Wake-on-LAN are enough.

### 5. Ethernet
Plug the **PC** and (if you use a WT32-ETH01) the **ESP32** into the **same router/switch**.
Wake-on-LAN only works when the ESP32 and the PC are on the same local network.

## Setup

### A. Telegram bot (2 minutes)
1. In Telegram, open **@BotFather**, send `/newbot`, and follow the steps. Copy the **token**.
2. Open **@userinfobot** and copy your **chat id** (a number).

### B. PC settings
1. **BIOS:** enable *Wake on LAN* / *Power On By PCI-E*. Disable *ErP*.
2. **Windows → Device Manager → Network adapter (Ethernet) → Properties:**
   - *Power Management*: tick "Allow this device to wake the computer" and "Only allow a magic packet".
   - *Advanced*: set *Wake on Magic Packet* = Enabled.
3. Turn **off** *Fast Startup* (Control Panel → Power Options → "Choose what the power buttons do"). Wake-on-LAN often fails while Fast Startup is on.
4. In the same screen, set "When I press the power button" = **Shut down**.
5. In your router, give the PC a **fixed IP** (DHCP reservation).
6. Find the MAC address: `ipconfig /all` → Ethernet adapter → *Physical Address*.

### C. Flash the ESP32
1. Install the **Arduino IDE** and the ESP32 board package (Espressif, version 2.x or 3.x).
2. In Library Manager, install **UniversalTelegramBot** (Brian Lough) and **ArduinoJson**.
3. Copy `firmware/PcRemotePower/config.example.h` → `config.h` in the same folder, and fill in:
   Wi-Fi, `BOT_TOKEN`, `ALLOWED_CHAT_IDS`, `PC_MAC`, `PC_IP`. For a WT32-ETH01, set `NET_MODE` to `NET_MODE_ETHERNET`.
4. Open `PcRemotePower.ino`, select the board (**ESP32 Dev Module** or **WT32-ETH01**), and upload.
5. You should get a message in Telegram: *"✅ PC remote is online"*.

(PlatformIO users: `cd firmware && pio run -e devkit -t upload`.)

### D. PC agent (only if you use RS232)
1. Copy the `pc-agent` folder to e.g. `C:\PcRemote\`.
2. Test it: `powershell -ExecutionPolicy Bypass -File C:\PcRemote\pc-serial-agent.ps1 -Port COM1`
   (Device Manager → Ports shows your COM number.) In Telegram, `/status` should now show "PC agent: connected".
3. Start it automatically: open **Task Scheduler → Create Task**:
   - Trigger: **At log on** (your user)
   - Action: `powershell.exe` with arguments
     `-WindowStyle Hidden -ExecutionPolicy Bypass -File C:\PcRemote\pc-serial-agent.ps1 -Port COM1`
   - Tick "Run with highest privileges".

   The agent runs only after you log on. Before that (for example, on the login screen), `/off` falls back to pressing the power button, which still shuts down cleanly.

## Using it

Send `/menu` to your bot to get these buttons:

| Button / command | What happens |
|---|---|
| 🟢 `/on` | Sends Wake-on-LAN and presses the power button (only if the PC is off). Reports the result after 45 s. |
| 🔴 `/off` | Clean shutdown through the agent, or a short power-button press if the agent doesn't answer. |
| 😴 `/sleep`, 💤 `/hibernate` | Sleep or hibernate (needs the agent). |
| 🔄 `/restart` | Clean restart (needs the agent). |
| 🔒 `/lock` | Lock Windows (needs the agent). |
| ℹ️ `/status` | PC on/off, agent connected, ESP32 IP, uptime. |
| `/wol` | Sends only the Wake-on-LAN packet. |
| ⚠️ `/forceoff` | Holds the power button for 6 s, after you confirm. |
| ⚠️ `/reset` | Presses the reset button, after you confirm. |

> **Check `/status` first.** `/on` presses the power button only when it thinks the PC is OFF.
> If status detection is wrong (for example, the firewall blocks `PC_PROBE_PORT`), pressing could
> turn a running PC off. Use the RS232 agent or the power-LED sensor for reliable status, or pick
> a port that is really open (445 = file sharing, 3389 = Remote Desktop).

## Security
- Only the chat ids in `ALLOWED_CHAT_IDS` can control the PC. Other people get "Not authorized".
- Keep your bot token secret. `config.h` is git-ignored. If the token leaks, use `/revoke` in @BotFather.
- Nothing on your home network is exposed to the internet. The ESP32 only makes outgoing connections to Telegram.

## Troubleshooting
| Problem | Fix |
|---|---|
| No "online" message | Open the Serial Monitor (115200). Check Wi-Fi details, the token and the chat id. |
| `/on` doesn't work | Check that the ESP32 still has power when the PC is off. Swap the PWR_SW wires. Check the WoL BIOS settings and turn off Fast Startup. |
| "PC agent not answering" | Wrong COM port, TX/RX swapped, or the agent isn't running. Look in `pc-serial-agent.log`. |
| Status always OFF | The firewall is blocking `PC_PROBE_PORT`. Use the agent or the LED sensor instead. |
