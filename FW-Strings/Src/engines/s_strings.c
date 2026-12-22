/*
 * s_strings.c
 *
 *  Created on: 21 дек. 2026 г.
 *      Author: Sx107
 */

#include "synth.h"
#include "synth_defines.h"
#include "synth_lut.h"
#include "engines/s_strings.h"

#include <pwm.h>
#include <adc.h>
#include <lfo.h>
#include <midi.h>

static const uint8_t s_knobs_list[] = {ADC_COAR_PITCH, ADC_FINE_PITCH, ADC_UNI, ADC_WF, ADC_SCALE, ADC_SPREAD};
static const uint8_t s_lfo_list[] = {LFO_TGT_COARSE, LFO_TGT_FINE, LFO_TGT_UNI, LFO_TGT_WF, LFO_TGT_SCALE, LFO_TGT_SPREAD};
static const uint8_t s_cc_list[] = {SYNTH_CC_COARSE, SYNTH_CC_FINE, SYNTH_CC_UNISON, 5, SYNTH_CC_SCALE, SYNTH_CC_SPREAD};
static uint16_t rndList[64] = {730, 839, 541, 399, 641, 180, 791, 1023, 591, 590, 664, 460, 150,
		505, 311, 187, 582, 385, 79, 403, 155, 712, 360, 322, 462, 911, 857,
		961, 858, 672, 8, 976, 209, 24, 381, 457, 0, 556, 12, 212, 456, 112,
		970, 847, 242, 438, 551, 466, 818, 565, 731, 542, 998, 930, 665, 604,
		730, 848, 225, 88, 672, 233, 155, 914};

void synth_strings_update(uint8_t ft) {

}

void synth_strings_process() {
	static uint32_t synth_phase[6] = {0, 0, 0, 0, 0, 0};
	static int32_t synth_prev[6] = {0, 0, 0, 0, 0, 0};
	static int32_t out_s1 = 0;
	static int32_t out_s2 = 0;

	if(midi_get_monophonic() != 0xFF) {_synth_last_midi = midi_get_monophonic();}
	uint32_t basePitch = midi_lut[57 - SYNTH_MIDI_BASE];
	if(_synth_last_midi != 0xFF) {basePitch = midi_lut[_synth_last_midi-SYNTH_MIDI_BASE];}

	//Pitchbend
	uint32_t pb = _synth_pb >> 2;
	if(pb < 0) {pb = 0;}
	else if(pb > 4095) {pb = 4095;}

	uint32_t lut_pb_low = pitchbend_lut[pb >> 4];
	uint32_t lut_pb_high = pitchbend_lut[(pb >> 4) + 1];
	uint32_t pb_ready = lut_pb_low + ((lut_pb_high - lut_pb_low) * (pb & 0b1111) >> 4);
	basePitch = basePitch * pb_ready >> 14;

	int32_t output = 0;
	uint32_t noiseMix = 0;

	for (uint8_t i = 0; i < 6; i++) {
		int16_t pmod = _synth_knob[s_knobs_list[i]] + lfoValue[s_lfo_list[i]] + (_synth_cc[s_cc_list[i]] << 5);
		if(pmod < 0) {pmod = 0;}
		else if (pmod > 4095) {pmod = 4095;}

		uint16_t lut_pmod_low = osc_pitch_lut[pmod >> 4];
		uint16_t lut_pmod_high = osc_pitch_lut[(pmod >> 4) + 1];
		uint16_t pmod_ready = lut_pmod_low + (((lut_pmod_high - lut_pmod_low) * (pmod & 0b1111)) >> 4);

		uint32_t this_pitch = (basePitch * pmod_ready) >> 15;
		if (i == 2 || i == 3) {this_pitch <<= 1;}
		else if (i == 4 || i == 5) {this_pitch <<= 2;}

		synth_phase[i] += this_pitch;

		int32_t v = (synth_phase[i] >> 6) & 2047;
		v = v < ((pmod >> 3) + 1023) ? -2047 : 2047;
		noiseMix |= (v < 1023 && pmod > 32 ? 1 : 0) << i;

		synth_prev[i] += ((v - synth_prev[i]) * (pmod)) >> 12;

		if (pmod > 63) {output += synth_prev[i];}
		else {output += (synth_prev[i] * pmod) >> 6;}
	}

	if(_synth_drone || midi_get_monophonic() != 0xFF) {
		if (synth_engine == 0) {
			output >>= 4; output += 512;
		} else if (synth_engine == 1) {
			output = 0;
			output += rndList[noiseMix];
		} else  {
			output &= 1023;
		}

		if (synth_easter_drone) {
			out_s1 += (2*output - out_s1) >> 5;
			out_s2 += (output - out_s2) >> 2;
			output = out_s1 + ((output - out_s2) >> 1);
		}

		if (output < 0) {output = 0;}
		if (output > 1023) {output = 1023;}



		PWM_AUDIO_OUT = output;
	}
}
