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
	// [ES] Precarga un efecto SFX sintetizado por defecto (ID 1) en stack sin asignar heap.
	// [EN] Preloads a default synthesized SFX beep (ID 1) on the stack with zero heap allocation.
	uint8_t szBeepWav[44 + 4410 * 2] = {};
	size_t nWavBytes = 0;
	sirWavPcmView_t pcm = {};
	if ( sirAudioSynthesizeBeepWav( szBeepWav, sizeof( szBeepWav ), 22050u, 880.0f, 100u, &nWavBytes ) &&
	     sirAudioDecodeWavMemory( szBeepWav, nWavBytes, &pcm ) == SIR_WAV_OK ) {
		( void )m_OpenAL.loadPcmBuffer( 1u, pcm );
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
