#define F_CPU 16000000UL
#include <avr/io.h>
#include <util/delay.h>

// LCD Control Pins on PORTB (PB0 = RS, PB1 = E)
#define LCD_RS PB0
#define LCD_E  PB1

static void lcd_pulse_e(void) {
	PORTB |= (1 << LCD_E);
	_delay_us(2);
	PORTB &= ~(1 << LCD_E);
	_delay_us(50);
}

static void lcd_send_nibble(uint8_t nibble) {
	// Clear PD4-PD7, then load upper 4 bits
	PORTD = (PORTD & 0x0F) | ((nibble & 0x0F) << 4);
	lcd_pulse_e();
}

static void lcd_cmd(uint8_t cmd) {
	PORTB &= ~(1 << LCD_RS); // RS = 0 for command
	lcd_send_nibble(cmd >> 4);
	lcd_send_nibble(cmd & 0x0F);
	if (cmd < 4) _delay_ms(2);
}

static void lcd_data(uint8_t data) {
	PORTB |= (1 << LCD_RS);  // RS = 1 for character
	lcd_send_nibble(data >> 4);
	lcd_send_nibble(data & 0x0F);
}

static void lcd_print(const char *str) {
	while (*str) {
		lcd_data(*str++);
	}
}

static void lcd_print_2digit(uint8_t val) {
	lcd_data('0' + (val / 10));
	lcd_data('0' + (val % 10));
}

static void lcd_init(void) {
	DDRB |= (1 << LCD_RS) | (1 << LCD_E);
	DDRD |= 0xF0; // PD4-PD7 as outputs
	_delay_ms(20);

	PORTB &= ~(1 << LCD_RS);
	lcd_send_nibble(0x03); _delay_ms(5);
	lcd_send_nibble(0x03); _delay_us(150);
	lcd_send_nibble(0x03); _delay_us(150);
	lcd_send_nibble(0x02); // 4-bit mode

	lcd_cmd(0x28); // 4-bit, 2 lines, 5x7 font
	lcd_cmd(0x0C); // Display ON, Cursor OFF
	lcd_cmd(0x06); // Auto-increment cursor
	lcd_cmd(0x01); // Clear screen
}

// Read one 74HC173 register (port 0..3) via 74HC139 U2:B
static uint8_t read_cpu_port(uint8_t port_num) {
	// Set PC4 (Bit 4) and PC5 (Bit 5) to select Y0..Y3 on U2:B
	PORTC = (PORTC & 0xCF) | ((port_num & 0x03) << 4);
	_delay_us(2); // Wait for 74HC139 + 74HC173 tri-state settle
	return (PINC & 0x0F); // Read Q0..Q3 from PC0..PC3
}

int main(void) {
	// Configure PORTC: PC0..PC3 as Inputs (shared bus), PC4..PC5 as Outputs (U2:B A, B)
	DDRC = (DDRC & 0xC0) | 0x30;
	PORTC &= ~0x0F; // Disable internal pull-ups on PC0..PC3

	lcd_init();

	// Draw static labels once
	lcd_cmd(0x80); // Line 1, Col 0
	lcd_print("BX:00  BY:00");
	lcd_cmd(0xC0); // Line 2, Col 0
	lcd_print("PL:00  PR:00");

	while (1) {
		uint8_t bx = read_cpu_port(0); // U3 (OUT0)
		uint8_t by = read_cpu_port(1); // U5 (OUT1)
		uint8_t pl = read_cpu_port(2); // U7 (OUT2)
		uint8_t pr = read_cpu_port(3); // U6 (OUT3)

		// Update numbers in-place without flickering
		lcd_cmd(0x83); lcd_print_2digit(bx);
		lcd_cmd(0x8A); lcd_print_2digit(by);
		lcd_cmd(0xC3); lcd_print_2digit(pl);
		lcd_cmd(0xCA); lcd_print_2digit(pr);

		_delay_ms(20);
	}
}