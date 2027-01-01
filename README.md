# Zephyr-Practices

Hands-on practice repository for learning Zephyr RTOS on embedded boards (Raspberry Pi Pico and ESP32). Topics: Zephyr architecture, west workspace, devicetree and overlays, GPIO, interrupts, PWM, threads, message queues, mutexes, UART, I2C (HD44780 LCD), SPI (MCP3002 ADC) and drivers.

Each file in `src/` is a small standalone example. Pick the example you want to build in `CMakeLists.txt` (see [Choosing what to build](#choosing-what-to-build)).

## Examples in `src/`

| Example | Files | What it does | Board |
|---------|-------|--------------|-------|
| Sensor logger | `sensor_logger.c` | Producers + logger + reporter threads, shared data protected by a mutex (`USE_LOCK` race demo) | Pico, ESP32 |
| Message queue | `msgq_sample.c` | Two producer threads + one consumer over a `k_msgq` (8 slots, 10 ms put timeout) | Pico, ESP32 |
| PWM + interrupt | `pwm_blink.c` | GPIO blink + button interrupt + PWM breathing thread (LED on GPIO 20, button on GPIO 21) | Pico |
| Button interrupt | `interrupt.c` | GPIO blink + button interrupt callback | Pico |
| RGB LED | `main.c` | RGB LED on/off sequence on three GPIOs (needs its own `redled` / `greenled` / `blueled` overlay nodes) | any with those nodes |
| UART echo | `uart_echo.c` | Sends `UART1 is ready!` on UART1, then echoes every received character (polling) | Pico |
| I2C LCD | `lcd_hd44780.c` + `lcd_i2c.c` + `lcd_i2c.h` | HD44780 16x2 LCD through a PCF8574 I2C backpack, custom 4-bit driver (working on the Pico) | Pico |
| SPI ADC | `spi_adc.c` | Reads both channels of an MCP3002 10-bit ADC over SPI1 and prints the result over UART | Pico |

Every `.c` file except `lcd_i2c.c` defines its own `main()`, so only **one** example can be built at a time.

### Highlight: multithreaded sensor logger with a mutex (`sensor_logger.c`)

Builds on the message queue example. Two producer threads send readings through a `k_msgq`, a logger thread stores them in shared data, and a reporter thread reads that data. A mutex (`K_MUTEX_DEFINE(log_mtx)`) keeps the shared data consistent.

1. **Producers:** `soil_th` (id 1, every 500 ms) and `ldr_th` (id 2, every 300 ms) share one `producer()` function and put a `struct sensor_msg` (`id`, `ts`, `value`) on the queue with a 10 ms timeout.
2. **Logger (`log_th`, priority 4):** takes messages from the queue and, while holding the mutex, writes them into a 32-entry ring buffer (`log_buf`) and updates per-sensor counts and sums in `struct stats`. A 20 ms `k_busy_wait()` inside the locked section pretends to be a slow flash write, which widens the race window on purpose. It also toggles the LED (`gled`).
3. **Reporter (`rep_th`, priority 3, the highest):** every 500 ms it locks, copies the stats, unlocks, then checks the invariant `count[1] + count[2] == total` and prints a summary every 10 rounds.
4. **Race demo:** set `USE_LOCK` to `0` at the top of the file. The reporter can then preempt the logger between `count[id]++` and `total++` and prints `!! INCONSISTENT`. With `USE_LOCK 1` the message never appears.
5. **Design points:** the reporter copies the stats and prints after unlocking so the lock is held for as short a time as possible. Zephyr mutexes use priority inheritance, so the higher-priority reporter waiting on the lock boosts the logger.

### I2C LCD driver (`lcd_hd44780.c`, `lcd_i2c.c`, `lcd_i2c.h`)

A small HD44780 driver for the common PCF8574 I2C backpack, using the Zephyr I2C API with no external LCD library.

- `lcd_i2c.h` exposes `lcd_init()`, `lcd_clear()`, `lcd_home()`, `lcd_set_cursor(col, row)` and `lcd_print(text)`. All of them return `0` or a negative errno.
- `lcd_init()` scans the I2C bus (`0x08`-`0x77`), prints every device that answers, and uses the first one in `0x20`-`0x27` (PCF8574) or `0x38`-`0x3F` (PCF8574A). It then runs the standard 4-bit reset sequence.
- Backpack pin map: P0=RS, P1=RW (kept low), P2=EN, P3=backlight, P4..P7=D4..D7.
- `lcd_hd44780.c` is the demo `main()`: it alternates two screens every 3 seconds and prints the error code if an LCD call fails.

**Wiring (Raspberry Pi Pico)**

| LCD backpack | Pico |
|--------------|------|
| GND | GND |
| VCC | 3V3 (pin 36) |
| SDA | GPIO 14 (pin 19) |
| SCL | GPIO 15 (pin 20) |

Power the backpack from 3V3. Many backpacks pull SDA and SCL up to their own VCC, so running them at 5 V puts 5 V on the Pico's 3.3 V pins. If the text is faint at 3.3 V, turn the contrast pot on the backpack.

**Expected console output**

```
LCD application starting
I2C device at 0x27
LCD backpack at 0x27
```

**Troubleshooting**

| Symptom | Cause |
|---------|-------|
| `I2C scan: no device answered (last error -116)` (`-ETIMEDOUT`) | The I2C pins are missing `input-enable` in the overlay, so the Pico cannot read SDA/SCL and every transfer hangs |
| `I2C scan: no device answered (last error -5)` (`-EIO`) | Nothing acknowledged: check wiring, power and ground |
| `devices found, but none at 0x20-0x27 / 0x38-0x3F` | A different I2C device answered: check the addresses printed |
| Backlight on, only solid blocks | The LCD was never initialised (the scan failed), or the contrast pot is set too high |

### SPI ADC: MCP3002 (`spi_adc.c`)

The Pico reads an MCP3002 (2-channel, 10-bit ADC) over SPI1 and prints the values over the console UART. There are two separate interfaces:

- **SPI:** Pico <-> MCP3002 (MOSI, MISO, SCK, CS)
- **UART:** Pico <-> computer (`printk()` output in minicom)

No potentiometer is needed to start: put one input on GND and the other on 3V3 to get fixed readings (about 0 and about 1023).

**Wiring (MCP3002 to Raspberry Pi Pico)**

| MCP3002 pin | Name | Pico GPIO | Pico physical pin |
|-------------|------|-----------|-------------------|
| 1 | CS / SHDN | GPIO 9 (`SPI1_CSN_P9`) | 12 |
| 2 | CH0 | GND (reads about 0) | 13 |
| 3 | CH1 | 3V3 (reads about 1023) | 36 |
| 4 | VSS | GND | 13 |
| 5 | DIN (MOSI) | GPIO 11 (`SPI1_TX_P11`) | 15 |
| 6 | DOUT (MISO) | GPIO 8 (`SPI1_RX_P8`) | 11 |
| 7 | CLK | GPIO 10 (`SPI1_SCK_P10`) | 14 |
| 8 | VDD / VREF | 3V3 | 36 |

DOUT goes to the Pico's RX pin and DIN to its TX pin. Power the chip from 3V3 only: VDD is also the ADC reference, and a 5 V supply would put 5 V on the Pico's GPIO8. A 0.1 uF capacitor between pins 8 and 4 reduces noise.

**How one reading works**

1. Send two bytes: the command `0x68` (CH0) or `0x78` (CH1), then a dummy `0x00`. The command bits are `0 | START | SGL/DIFF=1 | ODD (channel) | MSBF=1 | 000`.
2. The chip answers during the same 16 clocks.
3. Decode the 10-bit result: `((rx[0] & 0x03) << 8) | rx[1]`.
4. Voltage in mV is `value * 3300 / 1024` (VDD is the reference).

**Why 8-bit words and SPI mode 3**

- The RP2040 SPI driver in Zephyr (`spi_pl022`) only supports **8-bit words**, so a conversion is two bytes. A 16-bit word size makes `spi_transceive()` return `-134` (`-ENOTSUP`).
- The overlay uses the hardware CSn pin (GPIO 9). In SPI mode 0 that pin pulses high between bytes and breaks the conversion. **Mode 3** (`SPI_MODE_CPOL | SPI_MODE_CPHA`, which the MCP3002 supports) keeps CS low across both bytes.
- The clock is 1 MHz, below the MCP3002 limit of 1.2 MHz at 2.7 V.

**Expected console output** (CH0 on GND, CH1 on 3V3)

```
MCP3002 SPI demo (3.3 V reference)
CH0:    0 (   0 mV)   CH1: 1023 (3296 mV)
```

A few counts of jitter are normal.

**Troubleshooting**

| Symptom | Cause |
|---------|-------|
| `SPI read failed: -134 -134` | `-ENOTSUP`: the driver rejected the config, usually a word size other than 8 bits |
| A channel on 3V3 reads far below 1023 (for example 570 or 970) and jitters | A loose or high-resistance connection: wire the input directly to pin 8 and check VDD is on 3V3, not VBUS/VSYS |
| A channel on GND reads a few counts, not 0 | Floating or noisy input: check the GND wire and add the 0.1 uF capacitor |
| Always `0` or garbage on both channels | DIN/DOUT swapped, or CS not connected to GPIO 9 |
| Build error: `SPI1_RX_P16` / `SPI1_SCK_P19` undefined | GPIO 16-19 are **SPI0** pins (`SPI0_RX_P16`, `SPI0_SCK_P18`, ...). SPI1 only exists on GPIO 8-11, 12-15 and 24-29 |

## Choosing what to build

`target_sources()` does not expand wildcards, so list the file names explicitly (not `src/*.c`).

```cmake
# Sensor logger
target_sources(app PRIVATE src/sensor_logger.c)

# Message queue
target_sources(app PRIVATE src/msgq_sample.c)

# PWM + button interrupt
target_sources(app PRIVATE src/pwm_blink.c)

# Button interrupt
target_sources(app PRIVATE src/interrupt.c)

# RGB LED
target_sources(app PRIVATE src/main.c)

# UART echo
target_sources(app PRIVATE src/uart_echo.c)

# I2C LCD (two source files)
target_sources(app PRIVATE src/lcd_hd44780.c src/lcd_i2c.c)

# SPI ADC (MCP3002)
target_sources(app PRIVATE src/spi_adc.c)
```

Use exactly one of these lines in `CMakeLists.txt`. Check which line is active before you build.

## Project structure

```
.
├── CMakeLists.txt                          # Zephyr app build file (selects the example)
├── prj.conf                                # Kconfig options (GPIO, PWM, SERIAL, I2C, SPI, PRINTK)
├── boards/
│   ├── rpi_pico.overlay                    # Pico overlay: LED, button, PWM LED, UART1, I2C1, SPI1, pinctrl
│   └── esp32_devkitc_wroom_procpu.overlay  # ESP32 overlay: LED on GPIO 2
└── src/
    ├── main.c              # RGB LED sequence
    ├── interrupt.c         # Button interrupt example
    ├── pwm_blink.c         # PWM breathing + interrupt + thread
    ├── msgq_sample.c       # Message queue: producers + consumer
    ├── sensor_logger.c     # Message queue + mutex-protected shared data
    ├── uart_echo.c         # UART1 polling echo
    ├── lcd_hd44780.c       # I2C LCD demo main()
    ├── lcd_i2c.c           # HD44780 + PCF8574 driver
    ├── lcd_i2c.h           # LCD driver API
    └── spi_adc.c           # MCP3002 ADC over SPI1
```

## Devicetree overlays (`boards/`)

Zephyr applies `boards/<board>.overlay` automatically when building for that board.

### `rpi_pico.overlay`

| Node label | Type | Pin / channel | Notes |
|------------|------|---------------|-------|
| `gled` | GPIO LED | `gpio0` pin 25 | active high |
| `first_button` | `gpio-keys` button | `gpio0` pin 21 | active low, pull-up |
| `pwm_led` | `pwm-leds` | PWM channel 4 (`pwm`), 1 MHz period | normal polarity |
| `pwm_ch2a_default` | pinctrl | `PWM_2A_P20` | PWM channel 2A on GPIO 20 |
| `uart1` | UART | TX = GPIO 4, RX = GPIO 5 | 115200 baud, RX has `input-enable` and pull-up |
| `i2c1` | I2C | SDA = GPIO 14, SCL = GPIO 15 | standard mode (100 kHz) |
| `spi1` | SPI | RX = GPIO 8, CSn = GPIO 9, SCK = GPIO 10, TX = GPIO 11 | 1 MHz, RX has `input-enable` |

The `&pwm` node is enabled with `divider-int-2 = <5>` and `divider-frac-2 = <15>`.

**I2C pin settings.** Both I2C pins need `input-enable` and `input-schmitt-enable` besides `bias-pull-up`:

```dts
i2c_default: i2c_default {
    group4 {
        pinmux = <I2C1_SDA_P14>;
        input-enable;
        input-schmitt-enable;
        bias-pull-up;
    };
    group5 {
        pinmux = <I2C1_SCL_P15>;
        input-enable;
        input-schmitt-enable;
        bias-pull-up;
    };
};
```

Without `input-enable` the RP2040 pad cannot read the line, so every I2C transfer times out (`-116`). The bus runs at 100 kHz (`I2C_BITRATE_STANDARD`) because a PCF8574 backpack is only specified for standard mode and the Pico's internal pull-ups are weak.

**SPI pin settings.** SPI1 sits on GPIO 8-11, which no other node uses (I2C is on 14/15, UART1 on 4/5, PWM on 20):

```dts
&spi1 {
    clock-frequency = <DT_FREQ_M(1)>;
    status = "okay";
    pinctrl-0 = <&spi_default>;
    pinctrl-names = "default";
};

spi_default: spi_default {
    group6 { pinmux = <SPI1_RX_P8>; input-enable; };
    group7 { pinmux = <SPI1_CSN_P9>; };
    group8 { pinmux = <SPI1_SCK_P10>; };
    group9 { pinmux = <SPI1_TX_P11>; };
};
```

The `Pxx` in a pinmux name is the **GPIO number**, not the physical pin number. Check that two pinctrl groups never use the same GPIO: a pin can have only one function, so I2C on GPIO 14/15 cannot also be SPI1 SCK/TX.

### `esp32_devkitc_wroom_procpu.overlay`

| Node label | Type | Pin | Notes |
|------------|------|-----|-------|
| `gled` | `gpio-leds` | `gpio0` pin 2 | active high, on-board LED used by `msgq_sample.c` and `sensor_logger.c` |

The ESP32 overlay has no UART, I2C or SPI configuration yet, so `uart_echo.c`, the LCD example and the SPI ADC example are Pico-only for now.

## Requirements

- Zephyr RTOS and SDK, set up with a west workspace
- `ZEPHYR_BASE` environment variable set (used by `CMakeLists.txt`)
- Raspberry Pi Pico or ESP32 DevKitC
- For `pwm_blink.c` / `interrupt.c`: an LED on GPIO 20 (through a resistor) and a button on GPIO 21 to ground
- For `uart_echo.c`: a USB-serial adapter on GPIO 4 (TX) / GPIO 5 (RX) with a common ground
- For the LCD example: a 16x2 HD44780 LCD with a PCF8574 I2C backpack on GPIO 14 / GPIO 15, powered from 3V3
- For the SPI ADC example: an MCP3002 on GPIO 8-11 (see the wiring table), powered from 3V3, and `CONFIG_SPI=y` in `prj.conf`

## Build and flash

```bash
# from your west workspace, with the Zephyr environment active

# Raspberry Pi Pico
west build -b rpi_pico /path/to/Zephyr-Practices -p always
west flash

# ESP32 DevKitC
west build -b esp32_devkitc_wroom/esp32/procpu /path/to/Zephyr-Practices -p always
west flash
```

Use `-p always` after changing an overlay so the new devicetree is picked up. Use any serial terminal at the board's console baud rate to see the `printk()` output, for example `minicom -D /dev/ttyUSB0 -b 115200`.

## Learning roadmap

- [x] GPIO output with devicetree and overlays
- [x] GPIO interrupts (button callback)
- [x] PWM
- [x] Threads (`K_THREAD_DEFINE`)
- [x] Message queues (multithreaded message passing)
- [x] Multithreaded sensor data logger with synchronization (mutex, race demo)
- [x] UART (polling echo)
- [x] I2C (HD44780 LCD driver, working on the Pico)
- [x] SPI (MCP3002 ADC on SPI1)
- [ ] Preemptive vs cooperative threads (two LEDs)
- [ ] Semaphore (button ISR wakes a thread to turn on an LED)
- [ ] Mutex with a shared peripheral (two threads sharing an I2C LCD)
- [ ] Priority inversion with three threads
- [ ] Timers: one-shot, periodic, start/stop/restart with buttons
- [ ] Timer + workqueue, GPIO interrupt + workqueue
- [ ] Custom drivers

## Author

Eswaraprasath
