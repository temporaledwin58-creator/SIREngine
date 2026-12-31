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

#include <Audio/SIRWavDecoder.h>
#include <math.h>
#include <string.h>

// [ES] Lectura little-endian segura sin problemas de alineacion.
// [EN] Alignment-safe little-endian readers.
static uint16_t sirWavReadU16LE( const uint8_t *p ) noexcept
{
	return ( uint16_t )( ( uint16_t )p[0] | ( ( uint16_t )p[1] << 8 ) );
}

static uint32_t sirWavReadU32LE( const uint8_t *p ) noexcept
{
	return ( uint32_t )p[0] | ( ( uint32_t )p[1] << 8 ) | ( ( uint32_t )p[2] << 16 ) | ( ( uint32_t )p[3] << 24 );
}

static void sirWavWriteU16LE( uint8_t *p, uint16_t v ) noexcept
{
	p[0] = ( uint8_t )( v & 0xFFu );
	p[1] = ( uint8_t )( ( v >> 8 ) & 0xFFu );
}

static void sirWavWriteU32LE( uint8_t *p, uint32_t v ) noexcept
{
	p[0] = ( uint8_t )( v & 0xFFu );
	p[1] = ( uint8_t )( ( v >> 8 ) & 0xFFu );
	p[2] = ( uint8_t )( ( v >> 16 ) & 0xFFu );
	p[3] = ( uint8_t )( ( v >> 24 ) & 0xFFu );
}

sirWavDecodeResult_t sirAudioDecodeWavMemory( const uint8_t *pBytes, size_t nBytes, sirWavPcmView_t *pOut ) noexcept
{
	if ( pBytes == nullptr || pOut == nullptr ) {
		return SIR_WAV_INVALID_ARGUMENT;
	}
	*pOut = {};
	// [ES] Cabecera minima RIFF (12 bytes: "RIFF", tamano, "WAVE").
	// [EN] Minimum RIFF header (12 bytes: "RIFF", size, "WAVE").
	if ( nBytes < 12 ) {
		return SIR_WAV_TRUNCATED;
	}
	if ( memcmp( pBytes, "RIFF", 4 ) != 0 || memcmp( pBytes + 8, "WAVE", 4 ) != 0 ) {
		return SIR_WAV_INVALID_HEADER;
	}

	bool bHasFmt = false;
	bool bHasData = false;
	sirWavPcmView_t view = {};

	// [ES] Recorre subchunks RIFF saltando bloques auxiliares (JUNK, LIST, etc.) con verificacion de limites.
	// [EN] Walks RIFF subchunks, skipping auxiliary chunks (JUNK, LIST, etc.) with strict bounds checks.
	size_t nOffset = 12;
	while ( nOffset + 8 <= nBytes ) {
		const uint8_t *pChunk = pBytes + nOffset;
		const uint32_t nChunkSize = sirWavReadU32LE( pChunk + 4 );
		nOffset += 8;
		if ( nChunkSize > nBytes - nOffset ) {
			return SIR_WAV_TRUNCATED;
		}
		if ( memcmp( pChunk, "fmt ", 4 ) == 0 ) {
			if ( nChunkSize < 16 ) {
				return SIR_WAV_INVALID_HEADER;
			}
			const uint16_t nFormatTag = sirWavReadU16LE( pBytes + nOffset );
			const uint16_t nChannels = sirWavReadU16LE( pBytes + nOffset + 2 );
			const uint32_t nSampleRate = sirWavReadU32LE( pBytes + nOffset + 4 );
			const uint16_t nBitsPerSample = sirWavReadU16LE( pBytes + nOffset + 14 );
			if ( nFormatTag != 1 || ( nChannels != 1 && nChannels != 2 ) || ( nBitsPerSample != 8 && nBitsPerSample != 16 ) ||
			     nSampleRate == 0 ) {
				return SIR_WAV_UNSUPPORTED_FORMAT;
			}
			view.nChannels = nChannels;
			view.nSampleRate = nSampleRate;
			view.nBitsPerSample = nBitsPerSample;
			bHasFmt = true;
		} else if ( memcmp( pChunk, "data", 4 ) == 0 ) {
			view.pSamples = pBytes + nOffset;
			view.nDataBytes = nChunkSize;
			bHasData = true;
		}
		// [ES] Los chunks RIFF de tamano impar llevan 1 byte de relleno (pad byte).
		// [EN] Odd-sized RIFF chunks are padded by 1 trailing byte.
		const size_t nAdvance = ( size_t )nChunkSize + ( ( size_t )nChunkSize & 1u );
		if ( nAdvance > nBytes - nOffset ) {
			nOffset = nBytes;
		} else {
			nOffset += nAdvance;
		}
	}

	if ( !bHasFmt || !bHasData || view.nDataBytes == 0 ) {
		return SIR_WAV_TRUNCATED;
	}
	const uint32_t nFrameBytes = ( uint32_t )view.nChannels * ( uint32_t )( view.nBitsPerSample / 8u );
	if ( nFrameBytes == 0 || ( view.nDataBytes % nFrameBytes ) != 0 ) {
		return SIR_WAV_INVALID_HEADER;
	}
	*pOut = view;
	return SIR_WAV_OK;
}

bool sirAudioSynthesizeBeepWav( uint8_t *pOutBytes, size_t nCapacity, uint32_t nSampleRate, float fFrequencyHz,
                                uint32_t nDurationMs, size_t *pOutWritten ) noexcept
{
	if ( pOutBytes == nullptr || pOutWritten == nullptr || nSampleRate == 0 || nDurationMs == 0 || fFrequencyHz <= 0.0f ) {
		return false;
	}
	const uint64_t nSampleCount = ( ( uint64_t )nSampleRate * ( uint64_t )nDurationMs ) / 1000ULL;
	if ( nSampleCount == 0 || nSampleCount > UINT32_MAX / 2u ) {
		return false;
	}
	const uint32_t nDataBytes = ( uint32_t )( nSampleCount * 2ULL );
	const size_t nTotalBytes = 44u + ( size_t )nDataBytes;
	if ( nTotalBytes > nCapacity ) {
		return false;
	}

	memcpy( pOutBytes, "RIFF", 4 );
	sirWavWriteU32LE( pOutBytes + 4, ( uint32_t )( 36u + nDataBytes ) );
	memcpy( pOutBytes + 8, "WAVE", 4 );
	memcpy( pOutBytes + 12, "fmt ", 4 );
	sirWavWriteU32LE( pOutBytes + 16, 16u );
	sirWavWriteU16LE( pOutBytes + 20, 1u ); // PCM
	sirWavWriteU16LE( pOutBytes + 22, 1u ); // Mono
	sirWavWriteU32LE( pOutBytes + 24, nSampleRate );
	sirWavWriteU32LE( pOutBytes + 28, nSampleRate * 2u ); // Byte rate
	sirWavWriteU16LE( pOutBytes + 32, 2u );               // Block align
	sirWavWriteU16LE( pOutBytes + 34, 16u );              // Bits per sample
	memcpy( pOutBytes + 36, "data", 4 );
	sirWavWriteU32LE( pOutBytes + 40, nDataBytes );

	// [ES] Genera tono senoidal con envolvente suave de decaimiento para evitar clics.
	// [EN] Generates a sine tone with a smooth decay envelope to avoid audio clicks.
	constexpr double D_TWO_PI = 6.28318530717958647692;
	uint8_t *pDst = pOutBytes + 44;
	for ( uint64_t i = 0; i < nSampleCount; ++i ) {
		const double dEnv = 1.0 - ( ( double )i / ( double )nSampleCount );
		const double dSample = sin( D_TWO_PI * ( double )fFrequencyHz * ( double )i / ( double )nSampleRate ) * dEnv * 14000.0;
		const int16_t nPcm = ( int16_t )dSample;
		sirWavWriteU16LE( pDst + i * 2u, ( uint16_t )nPcm );
	}
	*pOutWritten = nTotalBytes;
	return true;
}
