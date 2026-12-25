/*
 * synth.c
 *
 *  Created on: Jan 12, 2022
 *      Author: Sx107
 */

#include <main.h>
#include <clock.h>
#include <pwm.h>
#include <synth.h>
#include <adc.h>
#include <lfo.h>
#include <synth_lut.h>
#include <stm32f0xx.h>
#include <eeprom.h>
#include <midi.h>
#include <equations.h>

#include "synth_defines.h"

volatile uint8_t synth_engine = 0;

volatile uint16_t _synth_knob_hlast[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
volatile uint8_t _synth_knob_active[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
volatile uint16_t _synth_knob[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};

static volatile uint16_t _synth_scale_raw;
static volatile uint8_t _synth_scale_prev = 0xFF;
static volatile uint16_t _synth_spread_raw;
static volatile uint8_t _synth_spread_prev = 0xFF;
static volatile uint16_t _synth_wf_raw;
static volatile uint8_t _synth_wf_prev = 0xFF;


volatile uint8_t _synth_drone = 1;
volatile uint8_t _synth_midisync = 0;

volatile uint16_t _synth_pb = 8192;
volatile uint8_t _synth_mod = 0;
volatile uint8_t _synth_last_midi = 0xFF;
volatile uint8_t _synth_cc[6] = {0, 0, 0, 0, 0, 0};

volatile uint8_t synth_easter_m1 = 0;
volatile uint8_t synth_easter_m2 = 0;
volatile uint8_t synth_easter_drone = 0;

volatile uint32_t synth_t = 0;

void synth_init() {
	NVIC_SetPriority(TIM6_IRQn, 1);
	NVIC_EnableIRQ(TIM6_IRQn);

	RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;
	TIM6->PSC = 3;
	TIM6->ARR = 4096;
	TIM6->DIER |= TIM_DIER_UIE;
	TIM6->CR1 |= TIM_CR1_ARPE;
	__DSB();
	TIM6->CR1 |= TIM_CR1_CEN;
}


void synth_load_preset(uint8_t preset) {
	for(uint8_t i = 0; i < 9; i++) {
		_synth_knob_active[i] = 0;
		_synth_knob_hlast[i] = adcData[i];
	}
	uint8_t data[48];
	eeprom_read_buffer(preset * 48, data, 16);
	eeprom_read_buffer(preset * 48+16, data+16, 16);
	eeprom_read_buffer(preset * 48+32, data+32, 16);

	_synth_knob[ADC_FINE_PITCH] = 	*(uint16_t*)(&data[0]);
	_synth_knob[ADC_COAR_PITCH] = 	*(uint16_t*)(&data[2]);
	_synth_knob[ADC_UNI] 		= 	*(uint16_t*)(&data[4]);
	_synth_knob[ADC_WF] 		= 	*(uint16_t*)(&data[6]);
	_synth_knob[ADC_SCALE] 		= 	*(uint16_t*)(&data[8]);
	_synth_knob[ADC_SPREAD] 	= 	*(uint16_t*)(&data[10]);

	lfo_panic();
	for(uint8_t i = 0; i < 6; i++) {
		_lfo_wf[i] = *(uint16_t*)(&data[12+i*4]);
		_lfo_rate[i] = *(uint16_t*)(&data[12+i*4+2]);
	}

	// Other data starts at 6*2 + 6*4 = 36
	_synth_drone = data[36];
	_synth_midisync = data[37];

	synth_update(1);
}
void synth_save_preset(uint8_t preset) {
	//eeprom_wait_available(100);

	uint8_t data[48];

	*(uint16_t*)(&data[0]) = _synth_knob[ADC_FINE_PITCH];
	*(uint16_t*)(&data[2]) = _synth_knob[ADC_COAR_PITCH];
	*(uint16_t*)(&data[4]) = _synth_knob[ADC_UNI];
	*(uint16_t*)(&data[6]) = _synth_knob[ADC_WF];
	*(uint16_t*)(&data[8]) = _synth_knob[ADC_SCALE];
	*(uint16_t*)(&data[10]) = _synth_knob[ADC_SPREAD];

	for(uint8_t i = 0; i < 6; i++) {
		*(uint16_t*)(&data[12+i*4]) = _lfo_wf[i];
		*(uint16_t*)(&data[12+i*4+2]) = _lfo_rate[i];
	}

	data[36] = _synth_drone;
	data[37] = _synth_midisync;

	eeprom_write_buffer(preset * 48, data, 16);
	eeprom_wait_available(100);
	eeprom_write_buffer(preset * 48+16, data + 16, 16);
	eeprom_wait_available(100);
	eeprom_write_buffer(preset * 48+32, data + 32, 16);
	eeprom_wait_available(100);
	_delayMs(10);
}
void synth_set_engine(uint8_t engine) {
	uint8_t new_engine = synth_engine;
	if (engine <= 2) {
		new_engine = engine;
	}

	uint8_t prev_engine = synth_engine;
	synth_engine = new_engine;

	if(prev_engine != engine) {
		//synth_strings_update(1);
	}
}

void synth_set_pb(uint16_t pb) {
	_synth_pb = pb;
}
void synth_set_mod(uint8_t mod) {
	_synth_mod = mod;
}
void synth_set_cc(uint8_t id, uint8_t cc) {
	_synth_cc[id] = cc;
}
void synth_reset_midi() {
	_synth_pb = 8192;
	_synth_mod = 0;
	_synth_last_midi = 0xFF;
	for(uint8_t i = 0; i < 6; i++) {
		_synth_cc[i] = 0;
	}
}

void synth_midi_stack_update() {

}

void synth_update(uint8_t force) {
	for(uint8_t i = 0; i < 9; i++) {
		int16_t h = adcData[i] - _synth_knob_hlast[i];
		if (h > SYNTH_POT_HYST || h < -SYNTH_POT_HYST) {_synth_knob_active[i] = 1;}
		if(_synth_knob_active[i]) {_synth_knob[i] = adcData[i];}
	}

	uint16_t scale_r = _synth_knob[ADC_SCALE];
	uint16_t scale_v = scale_r / OSC_SCALE_DIV;
	uint16_t scale_h = scale_r % OSC_SCALE_DIV;

	if(((scale_h > OSC_SCALE_HYST) && (scale_h < OSC_SCALE_DIV - OSC_SCALE_HYST) && _synth_scale_prev != scale_v) || (force == 1)) {
		_synth_scale_raw = scale_v * OSC_SCALE_DIV + OSC_SCALE_HDIV;
		_synth_scale_prev = scale_v;
	}

	uint16_t spread_r = _synth_knob[ADC_SPREAD];
	uint16_t spread_v = spread_r / OSC_SPREAD_DIV;
	uint16_t spread_h = spread_r % OSC_SPREAD_DIV;

	if(((spread_h > OSC_SPREAD_HYST) && (spread_h < OSC_SPREAD_DIV - OSC_SPREAD_HYST) && _synth_spread_prev != spread_v) || (force == 1)) {
		_synth_spread_raw = spread_v * OSC_SPREAD_DIV + OSC_SPREAD_HDIV;
		_synth_spread_prev = spread_v;
	}

	uint16_t wf_r = _synth_knob[ADC_WF];
	uint16_t wf_v = wf_r / OSC_WF_DIV;
	uint16_t wf_h = wf_r % OSC_WF_DIV;

	if(((wf_h > OSC_WF_HYST) && (wf_h < OSC_WF_DIV - OSC_WF_HYST) && _synth_wf_prev != wf_v) || (force == 1)) {
		_synth_wf_raw = wf_v * OSC_WF_DIV + OSC_WF_HDIV;
		_synth_wf_prev = wf_v;
	}
}

static uint8_t eqId = 0;
static volatile int32_t a, b, c, sh;

void synth_process() {
	// Synth_process is still called together with LFOs.
	int32_t ek = _synth_scale_raw + lfoValue[LFO_TGT_SCALE] + (_synth_cc[SYNTH_CC_SCALE] << 5);
	ek = ek < 0 ? 0 : (ek > 4095 ? 4095 : ek);
	ek = (ek >> 8) + (synth_engine == 1 ? 16 : 0);
	eqId = ek;

	int32_t ak = _synth_knob[ADC_COAR_PITCH] + lfoValue[LFO_TGT_COARSE] + (_synth_cc[SYNTH_CC_COARSE] << 5);
	ak = ak < 0 ? 0 : (ak > 4095 ? 4095 : ak);
	int32_t bk = _synth_knob[ADC_FINE_PITCH] + lfoValue[LFO_TGT_FINE] + (_synth_cc[SYNTH_CC_FINE] << 5);
	bk = bk < 0 ? 0 : (bk > 4095 ? 4095 : bk);
	int32_t ck = _synth_knob[ADC_UNI] + lfoValue[LFO_TGT_UNI] + (_synth_cc[SYNTH_CC_UNISON] << 5);
	ck = ck < 0 ? 0 : (ck > 4095 ? 4095 : ck);

	a = a_lo[eqId] + (((a_hi[eqId] - a_lo[eqId]) * (ak+1)) >> 12);
	b = b_lo[eqId] + (((b_hi[eqId] - b_lo[eqId]) * (bk+1)) >> 12);
	c = c_lo[eqId] + (((c_hi[eqId] - c_lo[eqId]) * (ck+1)) >> 12);

	if (!(_synth_midisync && midi_is_connected())) {
		int32_t sr = _synth_knob[ADC_SPREAD] + (_synth_cc[SYNTH_CC_SPREAD] << 5);
		if (!_synth_midisync) {sr += lfoValue[LFO_TGT_SPREAD];}
		sr = sr < 0 ? 0 : (sr > 4095 ? 4095 : sr);

		int32_t lo = sr_lut[sr >> 5];
		int32_t hi = sr_lut[(sr >> 5) + 1];
		uint32_t sr_div = lo + (((hi - lo) * (sr & 0b11111)) >> 5);

		TIM6->ARR = sr_div & 0xFFFF;
	}

	int32_t shk = _synth_wf_raw + lfoValue[LFO_TGT_WF] + (_synth_mod << 5);
	shk = shk < 0 ? 0 : (shk > 4095 ? 4095 : shk);
	sh = shk >> 9;
}

void TIM6_IRQHandler() {
	uint32_t st = synth_t;
	if (_synth_midisync && midi_is_connected()) {
		int32_t srk = _synth_spread_raw + lfoValue[LFO_TGT_SPREAD] + (_synth_cc[SYNTH_CC_SPREAD] << 5);
		srk = srk < 0 ? 0 : (srk > 4095 ? 4095 : srk);
		srk = (4095 - srk) >> 9;
		srk -= 4;
		if (srk < 0) {st <<= -srk;}
		else {st >>= srk;}
	} else if (_synth_midisync) {
		 int32_t srk = -(lfoValue[LFO_TGT_SPREAD] >> 9);
		 if (srk < 0) {st <<= -srk;}
		 else {st >>= srk;}
	}

	uint8_t out = eq(eqId + (synth_engine == 2 ? 32 : 0), st, a, b, c);
	out = (uint8_t)((out >> sh) | (out << (8 - sh)));

	if (!(_synth_midisync && midi_is_connected()) || _lfo_sync_running) {
		if(_synth_drone) {PWM_AUDIO_OUT = out;}
		synth_t++;
	}
	TIM6->SR &= ~TIM_SR_UIF;
}

