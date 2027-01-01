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

#ifndef __SIRENGINE_SIRRUNTIMEHOST_H__
#define __SIRENGINE_SIRRUNTIMEHOST_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/OpenAL/SIROpenALBackend.h>
#include <Audio/SIRAudioSystem.h>
#include <Core/Containers/SIRRawStorage.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/SIRApplication.h>
#include <Core/Systems/SIREngineSystem.h>
#include <Renderer/Graph/SIRFrameGraph.h>
#include <Renderer/SIRGraphicsRegistry.h>

// [ES] Sistema de trabajos del runtime: inicializa memoria acotada (64 MiB virtual / 16 MiB commit) y el planificador de tareas lock-free.
// [EN] Runtime jobs system: initializes bounded memory (64 MiB virtual / 16 MiB commit) and the lock-free task scheduler.
class SIRRuntimeJobsSystem final : public SIREngineSystem
{
public:
	SIRRuntimeJobsSystem( void ) noexcept = default;
	~SIRRuntimeJobsSystem( void ) noexcept override = default;

	sirSystemResult_t initialize( void ) noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	sirSystemResult_t shutdown( void ) noexcept override;

	SIRMemoryManager& getMemory( void ) noexcept { return m_Memory; }
	SIRTaskScheduler& getScheduler( void ) noexcept { return m_Scheduler; }
	uint32_t getWorkerCount( void ) const noexcept { return m_nWorkers; }

private:
	SIRMemoryManager m_Memory;
	SIRTaskScheduler m_Scheduler;
	uint32_t m_nWorkers = 0;
	bool m_bInitialized = false;
};

// [ES] Sistema de audio del runtime: conecta SIRAudioSystem con el backend open-source SIROpenALBackend.
// [EN] Runtime audio system: wires SIRAudioSystem with the open-source SIROpenALBackend.
class SIRRuntimeAudioSystem final : public SIREngineSystem
{
public:
	SIRRuntimeAudioSystem( void ) noexcept = default;
	~SIRRuntimeAudioSystem( void ) noexcept override = default;

	sirSystemResult_t initialize( void ) noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	sirSystemResult_t shutdown( void ) noexcept override;

	SIRAudioSystem& getAudio( void ) noexcept { return m_Audio; }
	const SIROpenALBackend& getBackend( void ) const noexcept { return m_OpenAL; }

	// [ES] Configura un archivo .wav opcional para el evento SFX ID 1 antes de initialize().
	// [EN] Configures an optional .wav file for SFX event ID 1 prior to initialize().
	void setCustomSfxPath( const char *pszWavPath ) noexcept;

	// [ES] Carga un archivo .wav PCM (tope 4 MiB UMA) y lo registra en SIROpenALBackend para nEventId.
	// [EN] Loads a PCM .wav file (4 MiB UMA cap) and uploads it into SIROpenALBackend for nEventId.
	bool loadWavFile( uint64_t nEventId, const char *pszWavPath ) noexcept;

private:
	static void *audioAlloc( void *pUserData, size_t nBytes, size_t nAlignment ) noexcept;
	static void audioFree( void *pUserData, void *pMemory, size_t nBytes, size_t nAlignment ) noexcept;

	sirContainerAllocator_t m_Allocator = {};
	SIROpenALBackend m_OpenAL;
	SIRAudioSystem m_Audio;
	char m_szCustomSfxPath[512] = {};
	bool m_bInitialized = false;
};

// [ES] Sistema grafico del runtime: mantiene el registro ABI de drivers y el FrameGraph activo.
// [EN] Runtime graphics system: owns the graphics driver ABI registry and active FrameGraph.
class SIRRuntimeGraphicsSystem final : public SIREngineSystem
{
public:
	SIRRuntimeGraphicsSystem( void ) noexcept = default;
	~SIRRuntimeGraphicsSystem( void ) noexcept override = default;

	sirSystemResult_t initialize( void ) noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	sirSystemResult_t shutdown( void ) noexcept override;

	SIRGraphicsRegistry& getRegistry( void ) noexcept { return m_Registry; }
	SIRFrameGraph& getFrameGraph( void ) noexcept { return m_FrameGraph; }

private:
	SIRGraphicsRegistry m_Registry;
	SIRFrameGraph m_FrameGraph;
	bool m_bInitialized = false;
};

// [ES] Anfitrion integrado del runtime que conecta Jobs, Audio (OpenAL) y Graficos en el ciclo de vida determinista de SIRApplication.
// [EN] Integrated runtime host that wires Core/Jobs, Audio (OpenAL), and Graphics into SIRApplication's deterministic lifecycle.
class SIRRuntimeHost
{
public:
	SIRRuntimeHost( void ) noexcept = default;
	~SIRRuntimeHost( void ) noexcept = default;

	bool registerInto( SIRApplication& application ) noexcept;
	void printSummary( const SIRApplication& application ) const noexcept;

	SIRRuntimeJobsSystem& getJobs( void ) noexcept { return m_Jobs; }
	SIRRuntimeAudioSystem& getAudio( void ) noexcept { return m_Audio; }
	SIRRuntimeGraphicsSystem& getGraphics( void ) noexcept { return m_Graphics; }

private:
	SIRRuntimeJobsSystem m_Jobs;
	SIRRuntimeAudioSystem m_Audio;
	SIRRuntimeGraphicsSystem m_Graphics;
};

#endif // __SIRENGINE_SIRRUNTIMEHOST_H__
