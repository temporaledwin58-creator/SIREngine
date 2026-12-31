/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIRENGINE_SIRWAVDECODER_H__
#define __SIRENGINE_SIRWAVDECODER_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Codigos de resultado del decodificador PCM WAV sin asignacion en heap.
// [EN] Result codes for the allocation-free PCM WAV decoder.
typedef enum sirWavDecodeResult_e : uint8_t
{
	SIR_WAV_OK = 0,
	SIR_WAV_INVALID_ARGUMENT = 1,
	SIR_WAV_INVALID_HEADER = 2,
	SIR_WAV_UNSUPPORTED_FORMAT = 3,
	SIR_WAV_TRUNCATED = 4
} sirWavDecodeResult_t;

// [ES] Vista prestada sobre las muestras PCM decodificadas (sin copiar ni reservar memoria dinamica).
// [EN] Borrowed view over decoded PCM sample bytes (zero-copy, no heap allocation).
typedef struct sirWavPcmView_s
{
	const uint8_t *pSamples;
	uint32_t nDataBytes;
	uint32_t nSampleRate;
	uint16_t nChannels;
	uint16_t nBitsPerSample;
} sirWavPcmView_t;

// [ES] Decodifica un buffer RIFF/WAVE PCM (8 o 16 bits, mono o estereo) validando todos los limites de subchunks.
// [EN] Decodes a RIFF/WAVE PCM buffer (8-bit or 16-bit, mono or stereo) with strict subchunk bounds checking.
sirWavDecodeResult_t sirAudioDecodeWavMemory( const uint8_t *pBytes, size_t nBytes, sirWavPcmView_t *pOut ) noexcept;

// [ES] Sintetiza un archivo WAV PCM 16-bit mono con un tono senoidal corto en un buffer del llamador (util para SFX/tests).
// [EN] Synthesizes a valid 16-bit mono PCM WAV file with a short sine beep into a caller-owned buffer (useful for SFX/tests).
bool sirAudioSynthesizeBeepWav( uint8_t *pOutBytes, size_t nCapacity, uint32_t nSampleRate, float fFrequencyHz,
                                uint32_t nDurationMs, size_t *pOutWritten ) noexcept;

#endif // __SIRENGINE_SIRWAVDECODER_H__
