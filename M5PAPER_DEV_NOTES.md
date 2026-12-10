# M5Paper NerdMiner Port - Dev Notes

## Summary
Custom port of **NerdMiner_v2** (ESP32 Bitcoin solo/lottery miner) for **M5Stack M5Paper (ESP32 + 4.7" e-ink IT8951, 960x540)**.

This build is inspired by the CYD NerdMiner experience: it shows mining/network/device stats on-screen, but adapted for M5Paper e-ink constraints (slower refresh, no backlight).

> **Important:** This is a **Bitcoin solo/lottery miner** (educational/novelty). It is **not profitable** and has an effectively negligible chance of finding a block.

## What was implemented

### M5Paper support
- Added new PlatformIO environment: `env:M5Paper`
- Added M5Paper board/device/display wiring:
  - `src/drivers/devices/m5paper.h`
  - `src/drivers/displays/m5paperDisplayDriver.cpp`
  - Registered display in:
    - `src/drivers/displays/displayDriver.h`
    - `src/drivers/displays/display.cpp`
    - `src/drivers/devices/device.h`
- Uses `M5EPD` library (`m5stack/M5EPD@^0.1.5`).

### Display/UI (landscape, full width)
- Orientation: **landscape 960x540** (`M5.EPD.SetRotation(0)` on this device).
- High-contrast e-ink rendering (white background / black text) using `UPDATE_MODE_GC16` for readability.
- Periodic full refresh to reduce ghosting.

### Screens / controls (M5Paper thumbwheel)
Mapped M5Paper hardware buttons (`BtnL` / `BtnR` / `BtnP`):
- **Dial Left/Right:** switch between
  - **Info Screen** (mining + network/market + device/pool info)
  - **Hash Graph Screen** (hashrate history graph + key mining stats)
- **Push (BtnP):** force a **full screen refresh** (clear ghosting/repaint)

### Info shown (CYD-style, adapted)
**Info Screen**
- Mining: hashrate, total hashes (MH/kH), uptime, templates, 32-bit shares, best difficulty, valid blocks, temp
- Network/market: BTC price, block height, network difficulty, global hashrate, mempool fee (30m), halving progress/blocks left
- Device/pool: wallet (shortened), pool, workers, pool hash, pool best diff, Wi-Fi status/RSSI, heap/PSRAM, UTC time
- Controls/help text

**Hash Graph Screen**
- Current hashrate (large)
- Rolling hashrate graph (kH/s history, ~120 samples / ~20 min at 10s refresh interval)
- Best diff, shares, valids, templates, uptime, temp, total hashes, pool, wallet, IP/RSSI/UTC

### Pool / config defaults (user requested)
- Default pool preset: `pool.nerdminers.org`
- Default port: `3333`
- Wi-Fi and BTC wallet are **user-enterable/changeable** via NerdMiner WiFiManager setup portal (captive portal / AP mode).
  - Users can also change pool/port/password/timezone in the same portal.

## Files changed/added (M5Paper port)
- `platformio.ini` (added `[env:M5Paper]`)
- `src/drivers/devices/m5paper.h` (new)
- `src/drivers/displays/m5paperDisplayDriver.cpp` (new)
- `src/drivers/devices/device.h` (M5Paper device selection)
- `src/drivers/displays/displayDriver.h` (driver extern)
- `src/drivers/displays/display.cpp` (driver selection)
- `src/drivers/storage/storage.h` (default pool/port preset)
- `src/NerdMinerV2.ino.cpp` (M5Paper button handling for screen switch / force refresh)

## Build / flash (local)

### Prereqs (used on this machine)
- Python venv + PlatformIO (`pio`)
- Project path: `/home/nefariamus/m5paper-nerdminer`

### Build
```bash
cd /home/nefariamus/m5paper-nerdminer
/home/nefariamus/.venv-pio/bin/pio run -e M5Paper
```

### Flash (M5Paper over USB serial)
Device appeared as:
- `/dev/ttyACM0`
- `/dev/serial/by-id/usb-1a86_USB_Single_Serial_5713046693-if00` (QinHeng/WCH USB serial)

```bash
cd /home/nefariamus/m5paper-nerdminer
/home/nefariamus/.venv-pio/bin/pio run -e M5Paper -t upload --upload-port /dev/ttyACM0
```

### Build artifacts
- `.pio/build/M5Paper/M5Paper_firmware.bin`
- `.pio/build/M5Paper/M5Paper_factory.bin`

## Runtime/config notes
- On first boot / no Wi-Fi config, device should enter NerdMiner AP/config mode (WiFiManager).
- Connect to the NerdMiner AP from phone/PC, open captive portal (or `192.168.4.1`), then enter:
  - Wi-Fi SSID/password
  - BTC wallet address
  - Pool/port/password/timezone (pool prefilled to `pool.nerdminers.org:3333`)

## Known limitations / TODOs
- **E-ink refresh is slow** (no smooth animation like CYD TFT). Screen updates are throttled (~10s) and use full refreshes for contrast.
- M5Paper has **no backlight**; readability depends on ambient light and e-ink refresh quality.
- No touch UI integration for this port yet (touch disabled in init).
- No dedicated on-device "enter config mode" button mapping yet (beyond WiFiManager behavior). Push button is currently used for full refresh.
- Hashrate graph is in-memory only (resets on reboot).
- `boot_app0.bin` warning appeared during merged binary creation (firmware upload still succeeded via PlatformIO upload target).
- This is a port/prototype; mining/network behavior is inherited from NerdMiner_v2 and should be validated on-device over time.

## Validation performed (this session)
- `pio run -e M5Paper` build: **SUCCESS**
- Upload to connected M5Paper (`/dev/ttyACM0`): **SUCCESS**
- Serial boot snippet observed: `M5EPD initializing...OK` / `M5Paper loading screen`
- User-confirmed on device: landscape orientation, full-width layout, contrast good, inputs work.
