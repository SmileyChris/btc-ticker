# btc-ticker

ESP8266 firmware that displays the BTC price in NZD and USD plus the 24h change on a 4-panel MAX7219 8x8 LED matrix (32x8 total) as a scrolling ticker.

## Data source

Prices (NZD and USD) and 24-hour change (vs NZD) come from the [CoinGecko public API](https://www.coingecko.com/api/documentation), polled once every 60 seconds via HTTPS:

```
GET https://api.coingecko.com/api/v3/simple/price?ids=bitcoin&vs_currencies=nzd,usd&include_24hr_change=true
```

No API key required. TLS certificate validation is disabled (`setInsecure()`) — acceptable for a hobby project displaying public data, and avoids the maintenance burden of pinning a root CA.

## Hardware

- **MCU:** ESP-12E module ("ESP8266mod" by AI-Thinker) on a NodeMCU v1.0 development board.
- **Display:** 4× MAX7219-driven 8x8 LED matrix modules (1088AS panels), daisy-chained, FC16 "4-in-1" form factor.

### Wiring

| Display pin | NodeMCU label | GPIO |
|-------------|---------------|------|
| VCC         | VIN (5V)      | —    |
| GND         | GND           | —    |
| DIN         | D7            | 13   |
| CS          | D8            | 15   |
| CLK         | D5            | 14   |

USB power is sufficient at the default brightness (3/15). For higher brightness, use a 5V supply rated for at least 1A.

## Build

Requires [PlatformIO Core](https://platformio.org/install/cli).

```bash
pio run                         # build hardware firmware
pio run -t upload               # flash via USB
pio device monitor              # serial monitor (115200 baud)
pio test -e native              # run unit tests for the formatter on the host
```

## First-boot setup

The firmware does not contain WiFi credentials. On first boot:

1. Flash the firmware.
2. Open the serial monitor.
3. After ~15 s the device prints:
   ```
   [WiFi] No saved credentials or saved network not reachable.
   SSID:
   ```
4. Type your SSID and press Enter, then your password and press Enter.
5. Credentials are saved to the ESP's flash and survive re-flashing the sketch. Subsequent boots connect automatically.

If you need to change networks, either flash a fresh ESP, or run `WiFi.disconnect(true, true)` in a one-off sketch to wipe the saved creds.

## Display behaviour

- Boot / WiFi reconnect: a single column sweeps left↔right across all 32 columns ("Knight Rider").
- Ticker: displays the 24h change (with an up/down arrow glyph), then the NZD and USD prices rounded to thousands with a `k` suffix — e.g. `BTC ↑2.3%  NZ$109k   USD$67k` — scrolling right-to-left, looping forever.
- During each 60 s price refresh, a 3x3 "rotating gap" spinner appears in the top-right corner overlaying the ticker.
