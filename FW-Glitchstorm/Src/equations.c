/*
 * equations.c
 *
 *  Created on: Dec 24, 2026
 *      Author: Sx107
 */

#include <equations.h>
#include <synth.h>

uint8_t a_hi[32] = {	10, 12, 30, 12, 24, 10, 10, 12, 16, 8, 16, 18, 18, 8, 8, 8,
						25, 5, 16, 16, 255, 16, 16, 3, 16, 16, 16, 16, 16, 16, 16, 16,};
uint8_t a_lo[32] = {	0, 0, 6, 0, 0, 3, 0, 0, 0, 0, 4, 0, 10, 0, 0, 0,
						1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

uint8_t b_hi[32] = {	14, 20, 16, 16, 22, 28, 22, 20, 86, 22, 22, 8, 14, 16, 9, 9,
						25, 5, 10, 9, 16, 255, 10, 16,     25, 5, 10, 9, 16, 255, 10, 16,};
uint8_t b_lo[32] = {	0, 4, 0, 0, 0, 0, 10, 0, 0, 0, 1, 1, 1, 0, 0, 0,
						1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};

uint8_t c_hi[32] = {	14, 12, 10, 10, 16, 10, 8, 20, 26, 13, 9, 14, 10, 1, 5, 6,
						8, 5, 11, 7, 255, 5, 7, 15,			8, 5, 11, 7, 255, 5, 7, 15};
uint8_t c_lo[32] = {	0, 5, 0, 0, 0, 3, 0, 0, 0,  0,  2, 5, 1, 6, 0, 0,
						4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

uint8_t eq(uint8_t eqId, int32_t t, int16_t a, int16_t b, int16_t c) {
	int16_t value = 0;
	uint32_t v32 = 0;
	uint32_t x = t;
	uint32_t A = a;
	uint32_t B = b;
	uint32_t C = c;

	uint32_t q, d;

	if (eqId >= 32 && eqId < 48) {
		x = eq(eqId - 32, t, a, b, c) << 8;
		return eq(eqId - 16, x, a, b, c);
	}

		switch(eqId) {
		// From glitchstorm mk2.
			case 0: value = ((t & ((t >> a))) + (t | ((t >> b)))) & (t >> (c + 1)) | (t >> a) & (t * (t >> b)); break;
			case 1:
				t &= ((1 << 17) - 1); // Limit to 17-bit signed
				value = (t >> c | a | t >> (t >> 16)) * b + ((t >> (b + 1)) & (a + 1)); break;
			case 2: value = t >> c ^ t & 37 | t + (t ^ t >> a) - t * ((t >> a ? 2 : 6)&t >> b)^t << 1 & (t & b ? t >> 4 : t >> 10); break;
			case 3: value = b * t >> a ^ t & (37 - c) | t + ((t ^ t >> 11)) - t * ((t >> 6 ? 2 : a)&t >> (c + b))^t << 1 & (t & 6 ? t >> 4 : t >> c); break;
			case 4: value = c * t >> 2 ^ t & (30 - b) | t + ((t ^ t >> b)) - t * ((t >> 6 ? a : c)&t >> (a))^t << 1 & (t & b ? t >> 4 : t >> c); break;
			case 5: value = ((t >> a & t) - (t >> a) + (t >> a & t)) + (t * ((t >> c)&b)); break;
			case 6: value =  t >> b & t ? t >> a : -t >> c ; break;
			case 7:
				t &= ((1 << 17) - 1); // Limit to 17-bit signed
				value = (t >> a | c | t >> (t >> 16)) * b + ((t >> (b + 1))); break;
			case 8: value = ((t * (t >> a | t >> (a & c))&b & t >> 8)) ^ (t & t >> c | t >> 6); break;
			case 9: value = ((t >> c) * 7 | (t >> a) * 8 | (t >> b) * 7) & (t >> 7); break;
			case 10: value = ((t >> a % (128 - b << (t >> (9 - c))))) * b * t >> ( c * t << 4) * t >> 18; break;
			case 11: value = (t * 12 & t >> a | t * b & t >> c | t * b & c / (b << 2)) - 2; break;
			case 12: value = ((t * (t >> a) & (b * t >> 7) & (8 * t >> c))); break;
			case 13: value = t >> c ^ t & 1 | t + (t ^ t >> 21) - t * ((t >> 4 ? b : a)&t >> (12 - (a >> 1)))^t << 1 & (a & 12 ? t >> 4 : t >> 10); break;
			case 14: value = ((t &  (4 << a)) ? ((-t * (t ^ t ) | (t >> b)) >> c) : (t >> 4) | ((t & (c << b)) ? t << 1 : t)); break;
			case 15: value = ((t &  (4 << a)) ? ((-t * (t ^ t ) | (t >> b)) >> 3) : (t >> c) | ((t & (3 << b)) ? t << 1 : t)); break;

			case 16:
			case 24:
				// Running man
				// https://github.com/schollz/nyblcore/blob/main/bytebeat/bytebeat.ino
				v32 = (x >> (6 + C) | x | x >> C) * A + B * (x & x >> 4 | x >> C);
				break;
			case 17:
			case 25:
				// Ass kicking vocals (starting properly after 50s or so) by Tundrah (2011-10-05)
				// https://bytebeat.ficial.net/
				q = (x & 65535) + (A << 16);
				v32 = q>>B|q>>C|(q%42*(q>>B)|(357052691)-(q>>C))/(q>>16)^(q|q>>4);
				break;
			case 18:
			case 26:
				// OUR task is infinity
				// https://bytebeat.ficial.net/
				q = ((x & 131071) + (A << 18)) >> 1;
				v32 = q*(((q>>(11 - B)&(q>>(12-C)))*(q>>8&(q>>16)))%34)+4e5/(q&4095);
				break;
			case 19:
			case 27:
				// ONE MILLION alarm clocks
				// https://bytebeat.ficial.net/
				q = (x & 32767) + (A << 15);
				v32 = q*q/(q>>(12-B)&q>>(8 + (q & C)))<<7;
				break;
			case 20:
			case 28:
				// Combination of "Protoss engine" and "generic 3/4 buildup"
				// https://bytebeat.ficial.net/
				x &= ((1 << 17) - 1);
				v32 = (x&((44 + A) << 1)?x>>4:x>>10) & ~(B*(-x%128|x%(C+130)));
				break;
			case 21:
			case 29:
				// Tunnel sounds music? 2022-10-18 8000Hz
				// https://chasyxx.github.io/EnBeat_NEW/
				x = (x & 32767) + (A << 16);
				v32 = (43*(t|t>>(11-C))&255)*(8|~t>>6&(55+B))>>6;
				break;
			case 22:
			case 30:
				// "Yes" by Cool_ObbyDeveloper
				// https://chasyxx.github.io/EnBeat_NEW/
				x = (x & 65535) + (A << 18);
				v32 = -((3+(x & (1+(C << 1))))*x&x>>(13-B)&x>>6)*x>>7;
				break;
			case 23:
			case 31:
				// "an random song i made" c compatible by  PortablePorcelain
				// https://chasyxx.github.io/EnBeat_NEW/
				x <<= 2;
				x = (x & 131071) + (A << 17);
				v32 = (x*(x&(1<<4+(x>>(17 - B)&3))+3)>>8)+x*(1+C);
				break;

		}

	if (eqId >= 16) {
		if (eqId >= 24) {t >= 1; v32 &= (t>>9&1+t>>12&7?0:9001/(t%4096)-t/9&8?-1:0)^t>>4;} // "the perfect c compatible drums 2024-10-16 8000Hz"
		return v32 & 0xFF;
	} else {
		return value & 0xFF;
	}
}
