#define F_CPU 16000000UL
#include <avr/io.h>
#include <util/delay.h>

// LCD Control Pins on PORTB (PB0 = RS, PB1 = E)
#define LCD_RS PB0
#define LCD_E  PB1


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