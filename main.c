/*
 * LCD-kello Timer1:n CTC-keskeytyksellä (ATmega32)
 *
 *  - Timer1 CTC-tilassa -> TIMER1_COMPA keskeytys kerran sekunnissa
 *  - INT0 (PD2): kellon nollaus
 *  - INT1 (PD3): pysäytys / jatkaminen
 *
 * TARKISTA: F_CPU (projektin asetukset) ja lcd.h:n funktioiden nimet.
 */

#ifndef F_CPU
#define F_CPU 1000000UL
#endif

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include "lcd.h"

/* --- Timer1:n esijakaja ja vertailuarvo F_CPU:n mukaan ---
 * OCR1A = F_CPU / (esijakaja * 1 Hz) - 1, oltava <= 65535 ja mieluiten tasaluku */
#if F_CPU == 1000000UL
  #define T1_PRESCALER_BITS ((1 << CS11) | (1 << CS10))   /* /64   */
  #define T1_COMPARE        15624
#elif F_CPU == 8000000UL
  #define T1_PRESCALER_BITS (1 << CS12)                   /* /256  */
  #define T1_COMPARE        31249
#elif F_CPU == 16000000UL
  #define T1_PRESCALER_BITS ((1 << CS12) | (1 << CS10))   /* /1024 */
  #define T1_COMPARE        15624
#else
  #error "Laske T1_PRESCALER_BITS ja T1_COMPARE tälle F_CPU:lle"
#endif

#define DEBOUNCE_MS 200

/* ISR:ien ja main():n yhteinen data -> volatile */
volatile uint8_t hours = 0, minutes = 0, seconds = 0;
volatile uint8_t display_flag = 1;   /* 1 = näyttö pitää päivittää   */
volatile uint8_t reset_flag   = 0;   /* INT0-nappia painettu          */
volatile uint8_t pause_flag   = 0;   /* INT1-nappia painettu          */

/* ---------- Keskeytysaliohjelmat: lyhyitä, ei viiveitä ---------- */

ISR(TIMER1_COMPA_vect)               /* kerran sekunnissa */
{
    if (++seconds >= 60) {           /* 0..59 */
        seconds = 0;
        if (++minutes >= 60) {
            minutes = 0;
            if (++hours >= 24)
                hours = 0;
        }
    }
    display_flag = 1;
}

ISR(INT0_vect) { reset_flag = 1; }   /* nollausnappi       */
ISR(INT1_vect) { pause_flag = 1; }   /* pysäytys/jatko     */

/* ---------- Apufunktiot ---------- */

static void timer1_init(void)
{
    TCCR1B |= (1 << WGM12);          /* CTC-tila (mode 4), TOP = OCR1A  */
    OCR1A   = T1_COMPARE;            /* 1 Hz                             */
    TIMSK  |= (1 << OCIE1A);         /* Compare A -keskeytys päälle      */
    TCCR1B |= T1_PRESCALER_BITS;     /* kello timerille -> laskenta alkaa */
}

static void buttons_init(void)
{
    DDRD  &= ~((1 << PD2) | (1 << PD3));   /* tuloiksi                       */
    PORTD |=  (1 << PD2) | (1 << PD3);     /* sisäiset ylösvedot (aktiivi-0) */

    MCUCR |= (1 << ISC01) | (1 << ISC11);  /* INT0 ja INT1: laskeva reuna    */
    GIFR   = (1 << INTF0) | (1 << INTF1);  /* nollaa vanhat odottavat liput  */
    GICR  |= (1 << INT0) | (1 << INT1);    /* keskeytykset päälle            */
}

/* Kirjoittaa luvun 0..99 aina kahdella numerolla, esim. 5 -> "05" */
static void put2(char *dst, uint8_t v)
{
    dst[0] = '0' + v / 10;
    dst[1] = '0' + v % 10;
}

static void show_time(uint8_t h, uint8_t m, uint8_t s, uint8_t running)
{
    char line[] = "00:00:00";
    put2(&line[0], h);
    put2(&line[3], m);
    put2(&line[6], s);

    lcd_gotoxy(0, 0);
    lcd_puts(line);
    lcd_gotoxy(0, 1);
    lcd_puts(running ? "        " : "PAUSE   ");
}

/* ---------- Pääohjelma ---------- */

int main(void)
{
    uint8_t running = 1;

    lcd_init(LCD_DISP_ON);
    lcd_clrscr();

    buttons_init();
    timer1_init();
    sei();                                  /* I-bitti SREG:ssä */

    for (;;)
    {
        /* --- Nollaus (INT0) --- */
        if (reset_flag) {
            cli();
            hours = minutes = seconds = 0;
            TCNT1 = 0;                      /* seuraava sekunti täysimittainen */
            reset_flag = 0;
            display_flag = 1;
            sei();

            _delay_ms(DEBOUNCE_MS);         /* viive = debounce-aika */
            cli();
            GIFR = (1 << INTF0);            /* hylkää vain INT0:n kertyneet */
            reset_flag = 0;
            sei();
        }

        /* --- Pysäytys / jatko (INT1) --- */
        if (pause_flag) {
            running = !running;
            if (running)
                TCCR1B |= T1_PRESCALER_BITS;                         /* jatka   */
            else
                TCCR1B &= ~((1 << CS12) | (1 << CS11) | (1 << CS10)); /* pysäytä */
            display_flag = 1;

            _delay_ms(DEBOUNCE_MS);
            cli();
            GIFR = (1 << INTF1);            /* hylkää vain INT1:n kertyneet */
            pause_flag = 0;
            sei();
        }

        /* --- Näytön päivitys --- */
        if (display_flag) {
            cli();                          /* kopioi aika yhtenäisenä */
            uint8_t h = hours, m = minutes, s = seconds;
            display_flag = 0;
            sei();

            show_time(h, m, s, running);
        }
    }
}