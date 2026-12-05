# LCD clock on an ATmega32

A 24-hour clock (`HH:MM:SS`) on a 16×2 character LCD, written in bare-metal C for the **ATmega32**. The time is kept by a hardware timer interrupt, and two buttons reset the clock and pause or resume it.

```
┌────────────────┐
│12:34:56        │
│PAUSE           │   ← shown only while the clock is paused
└────────────────┘
```

## How it works

- **Timekeeping:** Timer1 runs in **CTC mode** (clear timer on compare match) and raises a `TIMER1_COMPA` interrupt exactly once a second. The interrupt only advances the seconds, minutes and hours and sets a "display needs updating" flag. All LCD work happens in the main loop, so the interrupt stays short.
- **Timer settings for different clock speeds:** the timer's prescaler and compare value are chosen at compile time from `F_CPU`, the CPU clock speed. 1 MHz, 8 MHz and 16 MHz are supported, and any other speed stops the build with an `#error`.

  | F_CPU | Prescaler | OCR1A |
  |---|---|---|
  | 1 MHz | /64 | 15624 |
  | 8 MHz | /256 | 31249 |
  | 16 MHz | /1024 | 15624 |

- **Buttons on external interrupts:**
  - **INT0 (PD2)** resets the clock to `00:00:00` and clears the Timer1 counter, so the first second after a reset is a full second.
  - **INT1 (PD3)** pauses and resumes the clock by turning the timer's clock source off and on, so no time is lost or gained.
  - Both buttons use the internal pull-ups and trigger on the falling edge. They are debounced by waiting 200 ms and then clearing any interrupt flags that piled up while the button bounced.
- **Safe shared data:** the variables shared with the interrupts are `volatile`. The main loop copies the time with interrupts briefly disabled (`cli()`/`sei()`), so the display never shows a half-updated time.

The code comments are in Finnish.

## Building

The LCD driver is **Peter Fleury's HD44780 library** (`lcd.c` / `lcd.h`, GPLv3). It isn't included here. Download it and copy both files next to `main.c`, then set these in `lcd.h`:

```c
#define LCD_LINES  2        // 16×2 display
#define LCD_PORT   PORTx    // the port your LCD is wired to
```

Then build and flash:

```sh
make                         # builds clock.hex (F_CPU = 1 MHz, the factory default)
make F_CPU=8000000UL         # for an 8 MHz clock
make flash                   # flashes with avrdude (USBasp by default)
```

The program takes about 1.3 kB of flash and 33 bytes of RAM (avr-gcc 15, `-Os`).

Made for the embedded systems course at VAMK.
