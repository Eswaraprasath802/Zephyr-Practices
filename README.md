# Zephyr-Practices

Hands-on practice repository for learning Zephyr RTOS on embedded boards (Raspberry Pi Pico and ESP32). Topics: Zephyr architecture, west workspace, devicetree and overlays, GPIO, interrupts, PWM, threads, message queues, mutexes, UART, I2C (HD44780 LCD), SPI and drivers.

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
| I2C LCD | `lcd_hd44780.c` + `lcd_i2c.c` + `lcd_i2c.h` | HD44780 16x2 LCD through a PCF8574 I2C backpack, custom 4-bit driver | Pico |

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
- `lcd_init()` looks for the backpack at `0x27`, then `0x3F`, and prints the address it found. It then runs the standard 4-bit reset sequence.
- Backpack pin map: P0=RS, P1=RW (kept low), P2=EN, P3=backlight, P4..P7=D4..D7.
- `lcd_hd44780.c` is the demo `main()`: it alternates two screens every 3 seconds and prints the error code if an LCD call fails.
- Wiring (Pico): SDA = GPIO 14, SCL = GPIO 15 (`i2c1`), GND common, backpack VCC to 5 V or 3.3 V as your module requires.
- If the screen is blank but the console prints `LCD found at 0x..`, adjust the contrast pot on the backpack. If it prints `LCD not found`, check wiring, power and pull-ups. Many backpacks pull SDA/SCL up to their own VCC, which is not safe for the Pico's 3.3 V GPIOs when the backpack runs at 5 V.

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
```

Use exactly one of these lines in `CMakeLists.txt`. The checked-in `CMakeLists.txt` currently builds the I2C LCD example.

## Project structure

```
.
├── CMakeLists.txt                          # Zephyr app build file (selects the example)
├── prj.conf                                # Kconfig options (GPIO, PWM, SERIAL, I2C, PRINTK)
├── boards/
│   ├── rpi_pico.overlay                    # Pico overlay: LED, button, PWM LED, UART1, I2C1, pinctrl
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
    └── lcd_i2c.h           # LCD driver API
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
| `uart1` | UART | TX = GPIO 4, RX = GPIO 5 | 115200 baud, RX pull-up |
| `i2c1` | I2C | SDA = GPIO 14, SCL = GPIO 15 | fast mode (400 kHz), internal pull-ups |

The `&pwm` node is enabled with `divider-int-2 = <5>` and `divider-frac-2 = <15>`.

### `esp32_devkitc_wroom_procpu.overlay`

| Node label | Type | Pin | Notes |
|------------|------|-----|-------|
| `gled` | `gpio-leds` | `gpio0` pin 2 | active high, on-board LED used by `msgq_sample.c` and `sensor_logger.c` |

The ESP32 overlay has no UART or I2C configuration yet, so `uart_echo.c` and the LCD example are Pico-only for now.

## Requirements

- Zephyr RTOS and SDK, set up with a west workspace
- `ZEPHYR_BASE` environment variable set (used by `CMakeLists.txt`)
- Raspberry Pi Pico or ESP32 DevKitC
- For `pwm_blink.c` / `interrupt.c`: an LED on GPIO 20 (through a resistor) and a button on GPIO 21 to ground
- For `uart_echo.c`: a USB-serial adapter on GPIO 4 (TX) / GPIO 5 (RX) with a common ground
- For the LCD example: a 16x2 HD44780 LCD with a PCF8574 I2C backpack on GPIO 14 / GPIO 15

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

Use any serial terminal at the board's console baud rate to see the `printk()` output.

## Learning roadmap

- [x] GPIO output with devicetree and overlays
- [x] GPIO interrupts (button callback)
- [x] PWM
- [x] Threads (`K_THREAD_DEFINE`)
- [x] Message queues (multithreaded message passing)
- [x] Multithreaded sensor data logger with synchronization (mutex, race demo)
- [x] UART (polling echo)
- [x] I2C (HD44780 LCD driver)
- [ ] Preemptive vs cooperative threads (two LEDs)
- [ ] Semaphore (button ISR wakes a thread to turn on an LED)
- [ ] Mutex with a shared peripheral (two threads sharing an I2C LCD)
- [ ] Priority inversion with three threads
- [ ] Timers: one-shot, periodic, start/stop/restart with buttons
- [ ] Timer + workqueue, GPIO interrupt + workqueue
- [ ] SPI
- [ ] Custom drivers

## Author

Eswaraprasath
