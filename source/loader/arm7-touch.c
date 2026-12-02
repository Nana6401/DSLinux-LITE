/* SPDX-License-Identifier: GPL-2.0-only */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#define REG16(address) (*(volatile u16 *)(address))
#define REG32(address) (*(volatile u32 *)(address))
#define SPI_CONTROL REG16(0x040001c0)
#define SPI_DATA REG16(0x040001c2)
#define FIFO_CONTROL REG16(0x04000184)
#define FIFO_SEND REG32(0x04000188)
#define EXT_KEYS REG16(0x04000136)
#define VCOUNT REG16(0x04000006)
#define TOUCH_MSG 0xa7000000U
#define TOUCH_DOWN 0x00010000U

struct calibration {
	u16 x1, y1;
	u8 pixel_x1, pixel_y1;
	u16 x2, y2;
	u8 pixel_x2, pixel_y2;
};

static void spi_wait(void)
{
	while (SPI_CONTROL & 0x80)
		;
}

static unsigned touch_adc(unsigned command)
{
	unsigned value;

	spi_wait();
	SPI_CONTROL = 0x8a01; /* Enabled, touch device, held CS, 2 MHz. */
	SPI_DATA = command;
	spi_wait();
	SPI_DATA = 0;
	spi_wait();
	value = (SPI_DATA & 0x7f) << 5;
	SPI_CONTROL = 0x8201;
	SPI_DATA = 0;
	spi_wait();
	value |= SPI_DATA >> 3;
	SPI_CONTROL = 0;
	return value;
}

static int div_signed(int n, int d)
{
	unsigned a = n < 0 ? -n : n;
	unsigned b = d < 0 ? -d : d;
	unsigned quotient = 0, bit = 1;

	while ((b << 1) <= a) {
		b <<= 1;
		bit <<= 1;
	}
	while (bit) {
		if (a >= b) {
			a -= b;
			quotient |= bit;
		}
		b >>= 1;
		bit >>= 1;
	}
	return (n < 0) != (d < 0) ? -(int)quotient : (int)quotient;
}

static unsigned axis(int value, int a, int b, int pa, int pb, int limit)
{
	int span = b - a;
	int pixel;

	if (a <= 4095 && b <= 4095 && (span >= 32 || span <= -32) && pa != pb)
		pixel = pa + div_signed((value - a) * (pb - pa), span);
	else
		pixel = value >> 4;
	if (pixel < 0)
		return 0;
	return pixel < limit ? pixel : limit - 1;
}

void touch_main(void)
{
	const volatile struct calibration *fw = (const void *)0x027ffcd8;
	const unsigned ax = fw->x1, bx = fw->x2, ay = fw->y1, by = fw->y2;
	const unsigned pax = fw->pixel_x1, pbx = fw->pixel_x2;
	const unsigned pay = fw->pixel_y1, pby = fw->pixel_y2;

	FIFO_CONTROL = 0xc008;
	touch_adc(0xd0);
	for (;;) {
		u32 message = TOUCH_MSG;

		while (VCOUNT < 192)
			;
		/* EXTKEYIN bits 0/1 carry active-low X/Y, which ARM9 cannot read. */
		message |= ((~EXT_KEYS) & 3u) << 17;
		if (!(EXT_KEYS & 0x40)) {
			unsigned x = touch_adc(0xd0);
			unsigned y = touch_adc(0x90);

			if (!(EXT_KEYS & 0x40))
				message |= TOUCH_DOWN |
					axis(x, ax, bx, pax, pbx, 256) |
					(axis(y, ay, by, pay, pby, 192) << 8);
		}
		if (!(FIFO_CONTROL & 2))
			FIFO_SEND = message;
		while (VCOUNT >= 192)
			;
	}
}

