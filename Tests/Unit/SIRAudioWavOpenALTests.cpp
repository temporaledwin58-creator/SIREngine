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

#include <Audio/OpenAL/SIROpenALBackend.h>
#include <Audio/SIRAudioSystem.h>
#include <Audio/SIRWavDecoder.h>
#include <Core/Memory/SIRMemoryManager.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *testAudioAlloc( void *pUserData, size_t nBytes, size_t nAlignment ) noexcept
{
	( void )pUserData;
	( void )nAlignment;
	return nBytes == 0 ? nullptr : malloc( nBytes );
}

static void testAudioFree( void *pUserData, void *pMemory, size_t nBytes, size_t nAlignment ) noexcept
{
	( void )pUserData;
	( void )nBytes;
	( void )nAlignment;
	free( pMemory );
}

// [ES] Verifica decodificacion PCM WAV, rechazo de archivos invalidos/truncados y reproduccion en SIROpenALBackend.
// [EN] Verifies PCM WAV decoding, rejection of malformed/truncated buffers, and SIROpenALBackend playback.
int main( void )
{
	// [ES] 1. Sintetizar y decodificar WAV PCM 16-bit mono / [EN] 1. Synthesize and decode 16-bit mono PCM WAV
	uint8_t szWav[44 + 2205 * 2] = {};
	size_t nWritten = 0;
	assert( sirAudioSynthesizeBeepWav( szWav, sizeof( szWav ), 22050u, 440.0f, 100u, &nWritten ) );
	assert( nWritten == sizeof( szWav ) );

	sirWavPcmView_t pcm = {};
	assert( sirAudioDecodeWavMemory( szWav, nWritten, &pcm ) == SIR_WAV_OK );
	assert( pcm.nSampleRate == 22050u && pcm.nChannels == 1u && pcm.nBitsPerSample == 16u );
	assert( pcm.nDataBytes == 2205u * 2u && pcm.pSamples == szWav + 44 );

	// [ES] 2. Casos negativos (nulo, truncado, cabecera invalida, formato no-PCM)
	// [EN] 2. Negative cases (null, truncated, invalid header, non-PCM format)
	sirWavPcmView_t badPcm = {};
	assert( sirAudioDecodeWavMemory( nullptr, nWritten, &badPcm ) == SIR_WAV_INVALID_ARGUMENT );
	assert( sirAudioDecodeWavMemory( szWav, 10, &badPcm ) == SIR_WAV_TRUNCATED );
	assert( sirAudioDecodeWavMemory( szWav, nWritten - 1, &badPcm ) == SIR_WAV_TRUNCATED );
	uint8_t szBad[64] = {};
	memcpy( szBad, szWav, sizeof( szBad ) );
	szBad[0] = 'X';
	assert( sirAudioDecodeWavMemory( szBad, sizeof( szBad ), &badPcm ) == SIR_WAV_INVALID_HEADER );
	memcpy( szBad, szWav, sizeof( szBad ) );
	szBad[20] = 3; // IEEE float (unsupported in PCM-only decoder)
	assert( sirAudioDecodeWavMemory( szBad, sizeof( szBad ), &badPcm ) == SIR_WAV_UNSUPPORTED_FORMAT );

	// [ES] 3. Cargar buffer PCM en SIROpenALBackend y disparar playEvent en SIRAudioSystem
	// [EN] 3. Load PCM buffer into SIROpenALBackend and trigger playEvent via SIRAudioSystem
	sirContainerAllocator_t alloc = {};
	alloc.pfnAllocate = &testAudioAlloc;
	alloc.pfnDeallocate = &testAudioFree;
	alloc.nDomainId = SIR_MEMORY_DOMAIN_AUDIO;

	SIROpenALBackend backend;
	SIRAudioSystem audio;
	sirAudioSystemConfig_t cfg = {};
	cfg.nMaxPlaying = 16;
	cfg.nMaxEmitters = 16;
	cfg.nCommandCapacity = 32;
	cfg.nCriticalCapacity = 8;
	cfg.nCompletionCapacity = 32;
	cfg.nMaxListeners = 2;

	assert( audio.initialize( cfg, &alloc, SIROpenALBackend::getBackendOps(), &backend, nullptr ) == SIR_AUDIO_OK );
	assert( backend.loadPcmBuffer( 1u, pcm ) );
	assert( backend.getLoadedBufferCount() == 1u );
	assert( backend.loadPcmBuffer( 1u, pcm ) ); // Replace existing slot
	assert( backend.getLoadedBufferCount() == 1u );

	sirAudioPlayingHandle_t hPlay = {};
	const sirAudioEmitterHandle_t hNone = { 0, 0, 0 };
	const sirAudioResult_t ePlay = audio.playEvent( 1u, hNone, hPlay );
	assert( ePlay == SIR_AUDIO_OK || ePlay == SIR_AUDIO_PENDING );
	( void )audio.update();
	assert( backend.getActiveVoiceCount() == 1u );
	const sirAudioResult_t eStop = audio.stopEvent( hPlay, SIR_AUDIO_STOP_IMMEDIATE );
	assert( eStop == SIR_AUDIO_OK || eStop == SIR_AUDIO_PENDING );
	( void )audio.update();
	assert( backend.getActiveVoiceCount() == 0u );

	audio.shutdown();
	puts( "SIRAudio WAV decoder and OpenAL buffer tests passed" );
	return 0;
}
