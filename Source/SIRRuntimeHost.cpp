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

#include <SIRRuntimeHost.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// [ES] Inicializa el dominio de memoria y el planificador de tareas con hasta 4 workers locales.
// [EN] Initializes the memory domain and task scheduler with up to 4 local worker threads.
sirSystemResult_t SIRRuntimeJobsSystem::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIR_SYSTEM_BUSY;
	}
	constexpr uint64_t N_MIB = UINT64_C( 1024 ) * 1024;
	const sirMemoryConfig_t memConfig = { 64 * N_MIB, 16 * N_MIB, 4 * N_MIB, 2 };
	if ( !m_Memory.init( memConfig ) ) {
		return SIR_SYSTEM_ERROR;
	}
	const uint32_t nHardware = ( uint32_t )std::thread::hardware_concurrency();
	m_nWorkers = nHardware > 1 ? ( nHardware > 4 ? 4u : nHardware - 1u ) : 1u;
	sirTaskSchedulerConfig_t jobConfig = {};
	jobConfig.nTaskCapacity = 256;
	jobConfig.nWorkerCount = m_nWorkers;
	if ( !m_Scheduler.init( &m_Memory, jobConfig ) ) {
		m_Memory.shutdown();
		return SIR_SYSTEM_ERROR;
	}
	m_bInitialized = true;
	return SIR_SYSTEM_OK;
}

// [ES] Bombea hasta 64 tareas destinadas al hilo principal en cada tick.
// [EN] Pumps up to 64 main-thread tasks on each engine tick.
void SIRRuntimeJobsSystem::update( float fDeltaSeconds ) noexcept
{
	( void )fDeltaSeconds;
	if ( m_bInitialized ) {
		( void )m_Scheduler.pumpMain( 64 );
	}
}

sirSystemResult_t SIRRuntimeJobsSystem::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIR_SYSTEM_OK;
	}
	if ( !m_Scheduler.shutdown() ) {
		return SIR_SYSTEM_BUSY;
	}
	m_Memory.shutdown();
	m_nWorkers = 0;
	m_bInitialized = false;
	return SIR_SYSTEM_OK;
}

void *SIRRuntimeAudioSystem::audioAlloc( void *pUserData, size_t nBytes, size_t nAlignment ) noexcept
{
	( void )pUserData;
	( void )nAlignment;
	return nBytes == 0 ? nullptr : malloc( nBytes );
}

void SIRRuntimeAudioSystem::audioFree( void *pUserData, void *pMemory, size_t nBytes, size_t nAlignment ) noexcept
{
	( void )pUserData;
	( void )nBytes;
	( void )nAlignment;
	free( pMemory );
}

void SIRRuntimeAudioSystem::setCustomSfxPath( const char *pszWavPath ) noexcept
{
	m_szCustomSfxPath[0] = '\0';
	if ( pszWavPath == nullptr || pszWavPath[0] == '\0' ) {
		return;
	}
	const size_t nLen = strlen( pszWavPath );
	if ( nLen < sizeof( m_szCustomSfxPath ) ) {
		memcpy( m_szCustomSfxPath, pszWavPath, nLen + 1u );
	}
}

bool SIRRuntimeAudioSystem::loadWavFile( uint64_t nEventId, const char *pszWavPath ) noexcept
{
	if ( nEventId == 0u || pszWavPath == nullptr || pszWavPath[0] == '\0' ) {
		return false;
	}
	FILE *pFile = fopen( pszWavPath, "rb" );
	if ( pFile == nullptr ) {
		fprintf( stderr, "SIRAudio: cannot open WAV file %s\n", pszWavPath );
		return false;
	}
	// [ES] Tope de 4 MiB por archivo SFX .wav para mantener disciplina de memoria UMA 512 MB.
	// [EN] 4 MiB cap per SFX .wav file to uphold the 512 MB UMA runtime memory budget.
	constexpr size_t MAX_WAV_BYTES = 4u * 1024u * 1024u;
	uint8_t *pRaw = ( uint8_t * )malloc( MAX_WAV_BYTES );
	if ( pRaw == nullptr ) {
		( void )fclose( pFile );
		return false;
	}
	const size_t nRead = fread( pRaw, 1u, MAX_WAV_BYTES, pFile );
	const int nExtra = fgetc( pFile );
	const bool bReadOk = !ferror( pFile ) && nExtra == EOF && nRead > 0u;
	( void )fclose( pFile );
	if ( !bReadOk ) {
		free( pRaw );
		fprintf( stderr, "SIRAudio: failed reading WAV file %s (empty or >4 MiB)\n", pszWavPath );
		return false;
	}
	sirWavPcmView_t pcm = {};
	const sirWavDecodeResult_t eDec = sirAudioDecodeWavMemory( pRaw, nRead, &pcm );
	const bool bLoaded = eDec == SIR_WAV_OK && m_OpenAL.loadPcmBuffer( nEventId, pcm );
	free( pRaw );
	if ( bLoaded ) {
		printf( "SIRAudio: loaded WAV SFX %s (%u Hz, %u ch, %u-bit -> event %llu, %s)\n", pszWavPath, pcm.nSampleRate,
		        ( unsigned )pcm.nChannels, ( unsigned )pcm.nBitsPerSample, ( unsigned long long )nEventId,
		        m_OpenAL.isNativeDeviceOpen() ? "OpenAL native" : "headless" );
	} else {
		fprintf( stderr, "SIRAudio: invalid PCM WAV file %s (code %u)\n", pszWavPath, ( unsigned )eDec );
	}
	return bLoaded;
}

// [ES] Inicializa el sistema de audio usando SIROpenALBackend y el asignador del dominio de audio.
// [EN] Initializes the audio system using SIROpenALBackend and the audio-domain allocator.
sirSystemResult_t SIRRuntimeAudioSystem::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIR_SYSTEM_BUSY;
	}
	m_Allocator = {};
	m_Allocator.pContext = this;
	m_Allocator.pfnAllocate = &SIRRuntimeAudioSystem::audioAlloc;
	m_Allocator.pfnDeallocate = &SIRRuntimeAudioSystem::audioFree;
	m_Allocator.nDomainId = SIR_MEMORY_DOMAIN_AUDIO;

	sirAudioSystemConfig_t config = {};
	config.nMaxPlaying = 64;
	config.nMaxEmitters = 64;
	config.nCommandCapacity = 128;
	config.nCriticalCapacity = 32;
	config.nCompletionCapacity = 128;
	config.nMaxListeners = 4;

	const sirAudioBackendOps_t ops = SIROpenALBackend::getBackendOps();
	if ( m_Audio.initialize( config, &m_Allocator, ops, &m_OpenAL, nullptr ) != SIR_AUDIO_OK ) {
		return SIR_SYSTEM_ERROR;
	}
	// [ES] Si el usuario indico --sfx <archivo.wav>, lo carga en ID 1; si no, precarga el beep sintetizado de 880 Hz.
	// [EN] If the user supplied --sfx <file.wav>, loads it into ID 1; otherwise preloads the synthesized 880 Hz beep.
	bool bLoadedCustom = false;
	if ( m_szCustomSfxPath[0] != '\0' ) {
		bLoadedCustom = loadWavFile( 1u, m_szCustomSfxPath );
	}
	if ( !bLoadedCustom ) {
		uint8_t szBeepWav[44 + 4410 * 2] = {};
		size_t nWavBytes = 0;
		sirWavPcmView_t pcm = {};
		if ( sirAudioSynthesizeBeepWav( szBeepWav, sizeof( szBeepWav ), 22050u, 880.0f, 100u, &nWavBytes ) &&
		     sirAudioDecodeWavMemory( szBeepWav, nWavBytes, &pcm ) == SIR_WAV_OK ) {
			( void )m_OpenAL.loadPcmBuffer( 1u, pcm );
		}
	}
	m_bInitialized = true;
	return SIR_SYSTEM_OK;
}

void SIRRuntimeAudioSystem::update( float fDeltaSeconds ) noexcept
{
	( void )fDeltaSeconds;
	if ( m_bInitialized ) {
		( void )m_Audio.update();
	}
}

sirSystemResult_t SIRRuntimeAudioSystem::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIR_SYSTEM_OK;
	}
	m_Audio.shutdown();
	m_bInitialized = false;
	return SIR_SYSTEM_OK;
}

sirSystemResult_t SIRRuntimeGraphicsSystem::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIR_SYSTEM_BUSY;
	}
	m_FrameGraph.reset();
	m_bInitialized = true;
	return SIR_SYSTEM_OK;
}

void SIRRuntimeGraphicsSystem::update( float fDeltaSeconds ) noexcept
{
	( void )fDeltaSeconds;
}

sirSystemResult_t SIRRuntimeGraphicsSystem::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIR_SYSTEM_OK;
	}
	m_FrameGraph.reset();
	m_bInitialized = false;
	return SIR_SYSTEM_OK;
}

bool SIRRuntimeHost::registerInto( SIRApplication& application ) noexcept
{
	return application.registerSystem( &m_Jobs ) && application.registerSystem( &m_Audio ) && application.registerSystem( &m_Graphics );
}

void SIRRuntimeHost::printSummary( const SIRApplication& application ) const noexcept
{
	printf( "SIREngine integrated runtime %s\n", SIR_VERSION );
	printf( "  Systems registered: %u\n", application.getSystemCount() );
	printf( "  Job workers (lock-free Chase-Lev): %u\n", m_Jobs.getWorkerCount() );
	printf( "  Audio backend: OpenAL (%s)\n", m_Audio.getBackend().isNativeDeviceOpen() ? "native device" : "software/headless" );
	printf( "  Graphics registry & FrameGraph: ready\n" );
	printf( "  Ticks executed: %llu\n", ( unsigned long long )application.getTickCount() );
}
