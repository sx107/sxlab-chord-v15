/*
 * equations.h
 *
 *  Created on: Dec 24, 2026
 *      Author: Sx107
 */

#ifndef EQUATIONS_H_
#define EQUATIONS_H_

#include <main.h>

extern uint8_t a_hi[32], a_lo[32];
extern uint8_t b_hi[32], b_lo[32];
extern uint8_t c_hi[32], c_lo[32];

uint8_t eq(uint8_t eqId, int32_t t, int16_t a, int16_t b, int16_t c);


#endif /* EQUATIONS_H_ */
