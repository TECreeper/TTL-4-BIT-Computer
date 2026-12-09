/*
 * VGA 800x600 @ 60 Hz display for the 4-bit CPU Pong board
 * MCU: ATmega32A @ 10 MHz crystal   (1 AVR cycle = 4 monitor pixels @ 40 MHz)
 *
 * Pins
 *   PD0 = RED   PD1 = GREEN   PD2 = BLUE   (470 ohm series resistors to VGA)
 *   PD5 = HSYNC (OC1A, Timer1 hardware output)   PD6 = VSYNC
 *   PC0..PC3 = VID_BUS0..3 (inputs from the output latches)
 *   PC4, PC5 = VID_SEL0, VID_SEL1 (outputs to 74HC139 half 2: choose the latch)
 *   PB5..PB7 = ISP only (leave unconnected to anything else)
 *
 * Latch ports (same numbers as the CPU's OUT instruction):
 *   0 = Ball X   1 = Ball Y   2 = Left paddle Y   3 = Right paddle Y   (0..15)
 *
 * Screen: 16 x 16 cells of 36 x 36 pixels (9 AVR cycles wide) = 576 x 576 px, centred.
 *   Ball = 1 cell, paddles = PADDLE_H cells tall in column 0 (left) and 15 (right).
 *
 * Line = 264 cycles: 0..31 HSYNC high, 32..53 back porch, 54..253 visible, 254..263 front porch.
 * Frame = 628 lines: 0..3 VSYNC, 4..26 back porch, 27..626 visible, 627 front porch.
 *
 * Build:  avr-gcc -mmcu=atmega32 -Os -DF_CPU=10000000UL -o vga.elf vga_pong.c
 *         avr-objcopy -O ihex -R .eeprom vga.elf vga.hex
 *
 * !! Pixel timing depends on the compiler's code before the pixel loop. If you change
 * !! the code or the compiler flags, re-tune START_OCR / START_LOOPS / START_NOPS.
 */
#ifdef HOST_TEST
  #include <stdint.h>
  extern uint8_t PORTD, PORTC, DDRC, DDRD;
  uint8_t host_pinc(void);
  #define PINC host_pinc()
  #define ISR(v) void v(void)
#else
  #include <avr/io.h>
  #include <avr/interrupt.h>
  #include <avr/sleep.h>
  #include <stdint.h>
#endif
#define  F_CPU 10000000
/* ---------- options ---------- */
#define TEST_PATTERN  0      /* 1 = fixed picture, ignore the CPU (use this to check the VGA first) */
#define PADDLE_H      3

/* ---------- timing constants ---------- */
#define LINE_CYCLES   264
#define LINES_TOTAL   628
#define VSYNC_LINES   4
#define PF_FIRST      39                   /* 27 + 12 margin lines */
#define PF_LAST       (PF_FIRST + 16*36)   /* exclusive = 615 */
#define CELL_H        36

/* ---------- tuning (see notes above) ---------- */
#define START_OCR     30     /* Timer1 compare B value: when the line interrupt fires        */
#define START_LOOPS   5      /* delay before the first pixel: 3 cycles per loop (1..255)     */
#define START_NOPS    0      /* 0..2 extra cycles                                            */

#if START_NOPS == 0
  #define NOPS ""
#elif START_NOPS == 1
  #define NOPS "nop\n\t"
#else
  #define NOPS "nop\n\tnop\n\t"
#endif

/* one cell = 9 cycles; "out" happens at the 5th cycle of every block */
#define CELL \
    "lsl  %A0\n\t" \
    "rol  %B0\n\t" \
    "sbc  %1,%1\n\t" \
    "andi %1,7\n\t" \
    "out  %2,%1\n\t" \
    "nop\n\tnop\n\tnop\n\tnop\n\t"
#define CELL4  CELL CELL CELL CELL

static uint16_t rowmask[16];   /* bit15 = left cell, bit0 = right cell */
static uint16_t line;
static uint8_t  row, sub;
static uint8_t  bx = 8, by = 8, lp = 6, rp = 6;

static uint8_t read_port(uint8_t p)
{
    PORTC = (uint8_t)((PORTC & 0x0F) | (uint8_t)(p << 4));
#ifndef HOST_TEST
    __asm__ volatile("nop\n\tnop\n\tnop\n\t");     /* decoder + latch + input sync delay */
#endif
    return PINC & 0x0F;
}

static void read_game_state(void)
{
#if TEST_PATTERN
    bx = 8; by = 5; lp = 6; rp = 4;
#else
    bx = read_port(0);
    by = read_port(1);
    lp = read_port(2);
    rp = read_port(3);
#endif
}

static uint16_t build_mask(uint8_t r)
{
    uint16_t m = 0;
    if (r == by)                          m |= (uint16_t)(0x8000u >> bx);
    if (r >= lp && r < lp + PADDLE_H)     m |= 0x8000u;   /* left paddle  */
    if (r >= rp && r < rp + PADDLE_H)     m |= 0x0001u;   /* right paddle */
    return m;
}

ISR(TIMER1_COMPB_vect)
{
    uint16_t l = line;

    if (l >= PF_FIRST && l < PF_LAST) {
        /* ---- visible playfield line: keep the path to the asm block identical every line ---- */
        uint16_t m = rowmask[row];
#ifndef HOST_TEST
        uint8_t t;
        __asm__ volatile(
            "ldi  %1,%3\n\t"
            "1: dec %1\n\t"
            "brne 1b\n\t"
            NOPS
            CELL4 CELL4 CELL4 CELL4
            "ldi  %1,0\n\t"
            "nop\n\tnop\n\tnop\n\t"
            "out  %2,%1\n\t"
            : "+r"(m), "=&d"(t)
            : "I"(_SFR_IO_ADDR(PORTD)), "M"(START_LOOPS)
            : "cc");
#else
        (void)m;
#endif
        if (++sub == CELL_H) { sub = 0; row++; }
    } else {
        /* ---- non-visible line: sync and housekeeping ---- */
        if (l < VSYNC_LINES) PORTD |=  (1 << 6);
        else                 PORTD &= ~(1 << 6);
        if (l == 0)  { row = 0; sub = 0; }
        if (l == 4)  read_game_state();
        if (l >= 5 && l < 21) rowmask[l - 5] = build_mask((uint8_t)(l - 5));
    }

    l++;
    if (l == LINES_TOTAL) l = 0;
    line = l;
}

#ifndef HOST_TEST
int main(void)
{
    uint8_t jtd = (1 << JTD);
    MCUCSR = jtd;  MCUCSR = jtd;            /* disable JTAG so PC2..PC5 are normal pins */

    DDRD = (1<<PD0)|(1<<PD1)|(1<<PD2)|(1<<PD5)|(1<<PD6);
    PORTD = 0;
    DDRC = (1<<PC4)|(1<<PC5);
    PORTC = 0;

    /* Timer1: fast PWM, TOP = ICR1 = 263 -> 264-cycle line; OC1A (HSYNC) high for 32 cycles */
    ICR1  = LINE_CYCLES - 1;
    OCR1A = 31;
    OCR1B = START_OCR;
    TCNT1 = 0;
    TCCR1A = (1 << COM1A1) | (1 << WGM11);
    TCCR1B = (1 << WGM13) | (1 << WGM12) | (1 << CS10);
    TIMSK  = (1 << OCIE1B);

    set_sleep_mode(SLEEP_MODE_IDLE);        /* sleeping between lines makes the interrupt latency constant */
    sleep_enable();
    sei();
    for (;;) sleep_cpu();
}
#endif
