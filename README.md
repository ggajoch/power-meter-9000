# What is power meter 9000?

![isometric view](docs/isometric.jpg)

Power Meter 9000 is a device to measure power drawn by electrical devices in your house. It can measure up to 8 current channels, each with 20 A current capability.

# Architecture

Power meter 9000 consists of 4 measurement channels (A, B, C, D), each with 1 voltage measurement and 2 current/power channels (total of 8 power measurements). Each channel uses BL0939 IC.

To get correct active power measurements, the current channel needs to be connected to the same phase as the corresponding voltage channels.

For example, if you have dishwasher on L1 phase, TV on L1, homelab on L2 and PC on L3 you should connect:
 - L1 to Va
 - L2 to Vb
 - L3 to Vc
 - dishwasher clamp to A1
 - TV clamp to A2
 - homelab clamp to B1
 - pc clamp to C1

Device is supplied by integrated AC-DC power supply, with power input on channel Va.

ESP32-S2 is a brain of the power meter, running esphome. Schematics/PCBs are in the repo.

# How to connect it?

![top view](docs/top.jpg)

 - decide on the power lines you want to measure
 - connect neutral to top terminal (either one - they are connected internally, and there are two if you would want to daisy-chain the power meters 9000)
 - for each power line, find the corresponding phase it belongs to (L1, L2, L3)
 - connect voltage inputs to corresponding terminals (Va, Vb, Vc, Vd)
 - install current clamps on the measurement lines
 - connect clamps to corresponding current input lines

# Software

Device has [`power-meter-9000.yaml`](esphome/power-meter-9000.yaml) flashed by default.

This means that the device has captive portal by default with its Wi-Fi in AP mode.

To change Wi-Fi credentials and connect to home assistant:
 - power on the device
 - connect to the Wi-Fi of the device (`power-meter-9000` with password `power-meter-9000`)
 - change Wi-Fi credentials
 - device should be discovered in Home Assistant

# But I want to flash it normally!

Sure, just **disconnect it from mains power before connecting it to computer**, undo 4 screws and connect USB to the ESP32 module. To start in bootloader, press user button during reset.

You can use https://adafruit.github.io/Adafruit_WebSerial_ESPTool/ or just esphome command line tool.

# FAQ

## My device reset itself and just don't appear on Wi-Fi

Have you re-flashed your device?

Due to the bug in the ESP32S2 modules, Wi-Fi power needs to be brought down to around 8.5 - 11 - 15 dBm for stable operation (varies on the specific copy and Wi-Fi coverage).

If you still have problems, turn the output power down.

## Weak Wi-Fi signal in electrical cabinet

By default, output_power of Wi-Fi is set to 11 dBm. If you have weak Wi-Fi, you may try increasing output_power to 15 dBm and see if that would help.

## I get correct reading of current, but power is not measured correctly

Have you connected properly current clamp to the same phase as the corresponding voltage input?

## Energy went negative or jumped after around 850 kWh

Firmware before PR #4 (September 2026) read the BL0939 energy counter as a signed 24-bit value, so a channel flipped negative after 2^23 pulses (about 851 kWh) and wrapped to 0 at about 1702 kWh. Update the firmware: the counter is now accumulated on the ESP with wrap handling, so energy grows without limit.

Negative energy is still valid when a clamp sees power flowing the other way, for example a grid feed with PV export. Energy is counted net: import adds, export subtracts.

## Energy resets to 0 after a reboot or OTA

By design. The chip keeps counting across an ESP reboot, but the firmware cannot tell how the counter got there, so every boot starts energy at 0. Home Assistant treats it as a meter reset (`total_increasing`) and keeps long-term statistics continuous. Only the consumption during the reboot itself is lost.

If a channel's energy jumps by more than `max_power` (default 10000 W per channel) times the time since the last reading, the firmware assumes the chip reset its counter (brownout) and continues from the new value, but only if that new value is itself small enough; otherwise the frame is treated as corrupt and dropped (log: `implausible CF_CNT ... frame dropped`). The BL0939 8-bit checksum cannot see two flipped MSBs in one frame, and a flipped bit 23 of the counter looks like a jump of about 851 kWh. Set `max_power` on the `bl0939addr` platform if a single channel can exceed 10 kW.

## Idle channel shows -1 W, or a small load shows 0 W and 0 A

The BL0939 has an anti-creep threshold (WA_CREEP register): below it, the chip reports 0 W, 0 A and counts no energy, so board noise does not add up as consumption. The firmware keeps the chip default `0x0B`, about 0.23 W. If an idle channel shows -1 W, raise `wa_creep` on the `bl0939addr` platform:

| `wa_creep` | Threshold |
|---|---|
| `0` | off |
| `0x0B` (default) | 0.23 W |
| `0x2F` | 1 W |
| `0x5E` | 2 W |
| `0xFF` (max) | 5.4 W |

Threshold [W] = `wa_creep` × 24.414 / `power_reference`, so about `wa_creep` / 47 with the default `power_reference: 1147.908`.

Mind low power factor standby loads: an air conditioner on standby drew 0.19 A but only 2 W, so with `0x5E` it flickered between 0 W / 0 A and 2 W / 0.19 A.
