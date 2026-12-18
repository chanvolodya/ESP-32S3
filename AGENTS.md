# AGENTS.md

Instructions for AI coding agents working in this repository.

## Project

A custom XiaoZhi-style AI voice assistant on **ESP32-S3-N16R8** (16MB flash, 8MB **octal** PSRAM) with an **INMP441** I2S mic, a **MAX98357A** I2S amp and a **0.96" SSD1306 I2C OLED**. The device handles audio I/O, display and GPIO. ASR, LLM and TTS run on a separate server.

Read before working:
- [KE_HOACH.md](KE_HOACH.md): the overall plan (hardware, firmware, server, roadmap). Follow it unless the user says otherwise.
- [PROCESS.md](PROCESS.md): log of what was done and why. Check the "Trạng thái hiện tại" checklist at the end to see where the project stands.

## Layout

| Path | What |
|---|---|
| `oled_test/` | ESP-IDF app: I2C scan + SSD1306 OLED test (framebuffer + 5x7 font, no LVGL) |
| `audio_test/` | ESP-IDF app: INMP441 mic on I2S0 → RMS/dB SPL → VU meter on OLED + serial log |
| `components/oled/` | Shared SSD1306 driver (I2C bus recovery, framebuffer, 5x7 font). Apps pull it in with `set(EXTRA_COMPONENT_DIRS ../components)` and `REQUIRES oled`. Put shared drivers here, never copy them into an app. |
| `scripts/` | `setup.sh` (env check/install), `serial_log.py` (read the log without resetting the board) |
| `docs/` | `wiring.svg` (source) and `wiring.png` (rendered with cairosvg from `.venv`) |
| `KE_HOACH.md` | Plan |
| `PROCESS.md` | Step log with reasoning and code explanations |

Planned (not yet created): `audio_test/` (mic→speaker loopback), the firmware (fork of `xiaozhi-esp32`), and `server/` (Python: VAD → ASR → LLM → TTS over WebSocket).

## Environment

- Check the machine with `scripts/setup.sh --check`. Without `--check` it installs missing pieces; that needs sudo, so ask the user to run it. Project-side Python deps live in `requirements.txt` and the `.venv/` at the repo root. ESP-IDF's own Python deps are managed by ESP-IDF itself.
- When adding a new tool or library the project depends on, add it to `requirements.txt` (Python) or to `APT_PACKAGES` in `scripts/setup.sh` (system), so other machines can reproduce the setup.
- To read the board's serial log **without resetting it** (a reset mid-I2C-transfer can latch the OLED with SDA held low), use `.venv/bin/python` + pyserial with DTR and RTS both deasserted before opening the port.
- ESP-IDF **v5.5** at `~/esp/esp-idf`. Load it in every shell before building: `. ~/esp/esp-idf/export.sh`
- First-time setup: `~/esp/esp-idf/install.sh esp32s3`. This needs the `python3.14-venv` apt package. Installing it requires sudo, which agents cannot do: ask the user to run it.
- The board is on `/dev/ttyACM0` through a **CH343 USB-UART** (`1a86:55d3`), so the console is UART0 (the default). Do not switch the console to USB-Serial-JTAG.
- Serial access needs the `dialout` group. The user is in it, but a session started before `usermod` won't have it. Wrap serial commands in `sg dialout -c "..."` (no sudo needed), for example `sg dialout -c "idf.py -p /dev/ttyACM0 flash"`. Do not attempt sudo.
- If the I2C scan shows phantom addresses (0x08/0x09) or every probe times out, the OLED has latched SDA low after an ESP32 reset mid-transfer. `i2c_bus_recover()` handles mild cases. Otherwise ask the user to unplug USB for about 5 seconds (see PROCESS.md, step 9).

## Build, flash, monitor

```bash
. ~/esp/esp-idf/export.sh
cd oled_test
idf.py set-target esp32s3        # only once per fresh checkout; regenerates sdkconfig
idf.py build
idf.py -p /dev/ttyACM0 flash
```

- `idf.py monitor` is interactive and never exits by itself. Agents should not run it bare. To capture boot logs, run it in the background with a timeout (for example `timeout 15 idf.py -p /dev/ttyACM0 monitor --no-reset`), or read the port with a short Python/pyserial script.
- If flashing fails to connect, the user has to hold BOOT, tap RST, then release BOOT. Ask them to do it.
- Flashing changes physical hardware. Only flash when the user asked for it in this task.

## Hardware rules (do not break)

Pin map (matches XiaoZhi `bread-compact-wifi` on purpose, so stock XiaoZhi firmware can be used to check the hardware):

| Signal | GPIO |
|---|---|
| Mic INMP441: WS / SCK / SD | 4 / 5 / 6 |
| Amp MAX98357A: DIN / BCLK / LRC | 7 / 15 / 16 |
| OLED I2C: SDA / SCL | 41 / 42 |
| Buttons: Boot / Touch / Vol+ / Vol- | 0 / 47 / 40 / 39 |
| RGB LED | 48 |

- **Never assign GPIO26–32** (flash/PSRAM) **or GPIO35–37** (used by octal PSRAM on N16R8).
- Avoid strapping pins 0, 3, 45, 46 for anything driven at boot. GPIO0 as a button is fine.
- Keep GPIO19/20 free (USB).
- The mic uses I2S0 (RX, 16 kHz) and the amp uses I2S1 (TX, 24 kHz). Keep them on separate I2S peripherals.
- The OLED runs at 3.3V. Its I2C pull-ups go to its VCC, so never tell the user to power it from 5V.
- Changing a pin means updating **KE_HOACH.md (section 2.2), README.md, AGENTS.md and the code together**.

## Code conventions

- **ESP-IDF APIs only, current drivers.** Use `driver/i2c_master.h` (not the legacy `driver/i2c.h`) and `driver/i2s_std.h` (not the legacy `driver/i2s.h`). The legacy drivers are removed in IDF v6.
- Components must list their dependencies in `REQUIRES` in `main/CMakeLists.txt` (for example `esp_driver_i2c`, `esp_driver_i2s`, `esp_lcd`).
- Config changes go in **`sdkconfig.defaults`**, never in `sdkconfig`, which is generated and git-ignored. Each new app must keep the N16R8 settings: 16MB flash, `CONFIG_SPIRAM_MODE_OCT=y`, 240 MHz, `CONFIG_FREERTOS_HZ=1000`.
- Error handling: return `esp_err_t` and use `ESP_RETURN_ON_ERROR` / `ESP_GOTO_ON_ERROR` from `esp_check.h`. In `app_main`, log the failure and return rather than `ESP_ERROR_CHECK`-panicking during hardware bring-up, so the log stays readable instead of looping on reboot.
- Log messages (`ESP_LOGx`) are ASCII, Vietnamese without diacritics, matching existing code. Code comments may be Vietnamese with diacritics or English.
- Put large buffers (audio ring buffers, Opus frames) in PSRAM (`heap_caps_malloc(..., MALLOC_CAP_SPIRAM)`). Keep ISR- or DMA-touched buffers in internal RAM.
- The OLED font is ASCII-only. Vietnamese with diacritics needs LVGL plus a font generated with `lv_font_conv` (see KE_HOACH.md 3.3). Don't add diacritics to strings drawn with `oled_text`.

## Documentation rules

- **After every meaningful step, append a section to `PROCESS.md`**: what was done, **why** it was done that way (alternatives rejected), and for new code an explanation of the non-obvious parts (register/protocol details, magic numbers, timing math). Update the "Trạng thái hiện tại" checklist.
- User-facing docs (`README.md`, `KE_HOACH.md`, `PROCESS.md`) are written in **Vietnamese with full diacritics**.
- Be honest about verification status. If code was not compiled or not run on hardware, say so in `PROCESS.md` and to the user.

## Git

- Remote: `git@github.com:chanvolodya/ESP-32S3.git`, branch `main`.
- Commit or push only when the user asks. **Never force-push**, never rewrite published history.
- Never commit `build/`, `sdkconfig`, `managed_components/`, `.vscode/`, `.env` or any API key or Wi-Fi credential. Server secrets go in `.env`, which is git-ignored.
- Commit messages: short English summary line, then a body describing what changed.

## Server (when it exists)

- Python, in `server/`, with dependencies in `requirements.txt` or `pyproject.toml` and a local `.venv/`.
- WebSocket protocol compatible with XiaoZhi (see KE_HOACH.md 3.4) so the stock `xiaozhi-esp32-server` and our server are interchangeable.
- LLM: Claude via the official `anthropic` Python SDK. Default model `claude-opus-5-5`, stream responses, and keep replies short because they are spoken aloud. Read the API key from the environment (`ANTHROPIC_API_KEY`), never hard-code it.
