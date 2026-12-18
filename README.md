# ESP32 Art-Net to DMX512 Node

Firmware for ESP32 that receives 1 universe (512 channels) of DMX data over Art-Net (Wi-Fi UDP) or USB Serial and outputs standard DMX512 frames via an RS-485 transceiver (MAX485).

## Features

- **Art-Net UDP receiver** on port `6454` (`ArtDmx` opcode `0x5000`).
- **Auto-discovery** via `ArtPoll` (`0x2000`) and `ArtPollReply` (`0x2100`).
- **Dual Wi-Fi modes**:
  - **AP mode (`USE_STA 0`)**: ESP32 creates its own hotspot (`STAGE_DMX_NODE` at `192.168.4.1`).
  - **STA mode (`USE_STA 1`)**: ESP32 joins an existing Wi-Fi router so multiple nodes can share one network.
- **USB Serial DMX bridge**: Accepts raw 512-byte frames prefixed with `DMX:` at `500000` baud for wired operation.
- **DMX512 output** at `250000` baud (`8N2`) refreshed every `28 ms` (~35 Hz).

## Hardware & Modules Used

### Hardware Components

- **ESP32 DevKit** (ESP-WROOM-32, CH340 or CP2102 USB-UART)
- **MAX485 RS-485 Transceiver Module** (converts 3.3V UART into differential DMX512)
- **3-Pin Female XLR Connector** (for DMX lighting fixtures)

### Software Libraries / Core Modules

No third-party libraries are required. The sketch only uses built-in modules from the Espressif `arduino-esp32` board package:

- `WiFi.h` - Access Point (`WIFI_AP`) and Station (`WIFI_STA`) management
- `WiFiUdp.h` - UDP packet handling for Art-Net (`6454`)
- `HardwareSerial` (`UART2`) - DMX512 serial output (`GPIO 25`)

## Wiring

### ESP32 to MAX485

| ESP32 Pin | MAX485 Pin | Function |
| --- | --- | --- |
| `GPIO 25` | `DI` | DMX TX data |
| `GPIO 26` | `DE` & `RE` | Transmit enable (tie `DE` and `RE` together) |
| `VIN` (5V) | `VCC` | Power supply |
| `GND` | `GND` | Common ground |

### MAX485 to 3-Pin XLR

| MAX485 / ESP32 | XLR Pin | Signal |
| --- | --- | --- |
| `A` | Pin 3 | DMX Data + |
| `B` | Pin 2 | DMX Data - |
| `GND` | Pin 1 | Shield / Ground |

## Configuration & Flashing

Edit the constants at the top of `esp32_artnet_dmx.ino` before uploading if needed:

- `ARTNET_UNIVERSE`: Target Art-Net universe (default `0`).
- `USE_STA`: Set to `0` for standalone Access Point (`STAGE_DMX_NODE`, password `dmxpassword123`, IP `192.168.4.1`), or `1` to connect to an existing router via `sta_ssid` and `sta_password`.
- `NODE_SHORT_NAME` / `NODE_LONG_NAME`: Identifiers reported in `ArtPollReply`.

In Arduino IDE:

1. Select board **DOIT ESP32 DEVKIT V1** or **ESP32 Dev Module**.
2. Select the ESP32 COM port and upload.
3. Open Serial Monitor at **`500000` baud** to view the assigned IP address.
