
#define F_CPU 8000000UL

#include <avr/io.h>
#include <util/delay.h>
#include <stdint.h>

// ======================================
// PIN DEFINITIONS
// ======================================

// PA0-PA7: Data D0-D7
// PC0-PC7: Address A0-A7
// PD0-PD4: Address A8-A12
// PD5: /WE
// PD6: /OE
// PB0: /CE
// PB1: Status LED

#define WE   PD5
#define OE   PD6
#define CE   PB0
#define LED  PB1

#define EEPROM_SIZE 8192

// ======================================
// CONTROL MACROS
// ======================================

#define WE_LOW()   (PORTD &= ~(1 << WE))
#define WE_HIGH()  (PORTD |= (1 << WE))

#define OE_LOW()   (PORTD &= ~(1 << OE))
#define OE_HIGH()  (PORTD |= (1 << OE))

#define CE_LOW()   (PORTB &= ~(1 << CE))
#define CE_HIGH()  (PORTB |= (1 << CE))

#define LED_ON()   (PORTB |= (1 << LED))
#define LED_OFF()  (PORTB &= ~(1 << LED))

// ======================================
// INITIALIZATION
// ======================================

void EEPROM_Init(void)
{
	// Disable JTAG
	MCUCSR |= (1 << JTD);
	MCUCSR |= (1 << JTD);

	// Data bus
	DDRA = 0xFF;

	// Address A0-A7
	DDRC = 0xFF;

	// Address A8-A12, WE, OE
	DDRD |= 0x7F;

	// CE and LED
	DDRB |= (1 << CE) | (1 << LED);

	// Initial states
	WE_HIGH();
	OE_HIGH();
	CE_HIGH();

	PORTA = 0x00;
	PORTC = 0x00;

	LED_OFF();
}

// ======================================
// SET ADDRESS
// ======================================

void EEPROM_SetAddress(uint16_t address)
{
	// A0-A7
	PORTC = (uint8_t)(address & 0xFF);

	// A8-A12
	PORTD = (PORTD & 0xE0) |
	((address >> 8) & 0x1F);
}

// ======================================
// WRITE BYTE
// ======================================

void EEPROM_WriteByte(uint16_t address,
uint8_t data)
{
	WE_HIGH();
	OE_HIGH();

	EEPROM_SetAddress(address);

	// Data bus output
	DDRA = 0xFF;
	PORTA = data;

	CE_LOW();

	_delay_us(1);

	WE_LOW();
	_delay_us(1);
	WE_HIGH();

	CE_HIGH();

	// Wait for write cycle
	_delay_ms(10);
}

// ======================================
// READ BYTE
// ======================================

uint8_t EEPROM_ReadByte(uint16_t address)
{
	uint8_t data;

	WE_HIGH();
	OE_HIGH();

	EEPROM_SetAddress(address);

	// Data bus input
	DDRA = 0x00;
	PORTA = 0x00;

	CE_LOW();
	OE_LOW();

	_delay_us(1);

	data = PINA;

	OE_HIGH();
	CE_HIGH();

	return data;
}

// ======================================
// DISABLE SOFTWARE DATA PROTECTION
// AT28C64B
// ======================================

void EEPROM_DisableSDP(void)
{
	// Step 1
	EEPROM_WriteByte(0x1555, 0xAA);

	// Step 2
	EEPROM_WriteByte(0x0AAA, 0x55);

	// Step 3
	EEPROM_WriteByte(0x1555, 0x80);

	// Step 4
	EEPROM_WriteByte(0x1555, 0xAA);

	// Step 5
	EEPROM_WriteByte(0x0AAA, 0x55);

	// Step 6
	EEPROM_WriteByte(0x1555, 0x20);

	// Allow final command to complete
	_delay_ms(10);
}

// ======================================
// WRITE BLOCK
// ======================================

uint8_t EEPROM_WriteBlock(const uint8_t *data,
uint16_t length)
{
	if (length > EEPROM_SIZE)
	return 0;

	for (uint16_t i = 0; i < length; i++)
	{
		EEPROM_WriteByte(i, data[i]);
	}

	return 1;
}

// ======================================
// VERIFY BLOCK
// ======================================

uint8_t EEPROM_Verify(const uint8_t *data,
uint16_t length)
{
	for (uint16_t i = 0; i < length; i++)
	{
		uint8_t received = EEPROM_ReadByte(i);

		if (received != data[i])
		return 0;
	}

	return 1;
}

// ======================================
// LED STATUS
// ======================================

void Indicate_Failure(void)
{
	LED_OFF();

	while (1)
	{
		LED_ON();
		_delay_ms(300);

		LED_OFF();
		_delay_ms(300);
	}
}

void Indicate_Success(void)
{
	LED_ON();

	while (1);
}

// ======================================
// TEST DATA
// ======================================

const uint8_t test_data[] =
{
	0x00, 0x01, 0x02, 0x03,
	0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0A, 0x0B,
	0x0C, 0x0D, 0x0E, 0x0F
};

// ======================================
// MAIN
// ======================================

int main(void)
{
	EEPROM_Init();

	_delay_ms(100);

	// Disable SDP first
	EEPROM_DisableSDP();

	// Write test data
	if (!EEPROM_WriteBlock(
	test_data,
	sizeof(test_data)))
	{
		Indicate_Failure();
	}

	// Verify written data
	if (EEPROM_Verify(
	test_data,
	sizeof(test_data)))
	{
		Indicate_Success();
	}
	else
	{
		Indicate_Failure();
	}

	while (1);
}
