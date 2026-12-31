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

#ifndef __SIRENGINE_SIROPENALBACKEND_H__
#define __SIRENGINE_SIROPENALBACKEND_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Audio/SIRAudioBackend.h>
#include <Audio/SIRWavDecoder.h>

constexpr uint32_t SIR_OPENAL_MAX_VOICES = 128;
constexpr uint32_t SIR_OPENAL_MAX_COMPLETIONS = 256;
constexpr uint32_t SIR_OPENAL_MAX_BUFFERS = 32;

// [ES] Slot de buffer PCM cargado y asociado a un nEventId para reproduccion en OpenAL.
// [EN] Loaded PCM buffer slot bound to an nEventId for OpenAL playback.
typedef struct sirOpenALBufferSlot_s
{
	uint64_t nEventId;
	uint32_t nNativeBuffer;
	uint32_t nDataBytes;
	uint32_t nSampleRate;
	bool bLoaded;
} sirOpenALBufferSlot_t;

typedef struct sirOpenALVoice_s
{
	sirAudioPlayingHandle_t hPlaying;
	uint64_t nEventId;
	uint32_t nNativeSource;
	float fVolume;
	float fPitch;
	sirAudioAttributes_t attributes;
	bool bActive;
	bool bPaused;
} sirOpenALVoice_t;

// [ES] Implementacion open-source de OpenAL / OpenAL Soft para el contrato ABI v2 de audio (sirAudioBackendOps_t).
//      Con SIR_AUDIO_OPENAL_NATIVE=1 controla dispositivos/fuentes OpenAL reales; si no, opera como mezclador software determinista.
// [EN] Open-source OpenAL / OpenAL Soft implementation of the portable sirAudioBackendOps_t ABI v2 contract.
//      When compiled with SIR_AUDIO_OPENAL_NATIVE=1, drives real OpenAL devices and sources; otherwise runs as a deterministic software/headless mixer.
class SIROpenALBackend
{
public:
	SIROpenALBackend( void ) noexcept;
	~SIROpenALBackend( void ) noexcept;

	SIROpenALBackend( const SIROpenALBackend& ) = delete;
	SIROpenALBackend& operator=( const SIROpenALBackend& ) = delete;

	static sirAudioBackendOps_t getBackendOps( void ) noexcept;

	sirAudioResult_t initialize( const sirAudioBackendConfig_t *pConfig ) noexcept;
	void shutdown( void ) noexcept;
	sirAudioResult_t submit( const sirAudioCommand_t *pCommands, uint32_t nCount ) noexcept;
	sirAudioResult_t submitSpatial( const sirAudioCommand_t *pCommand, const sirAudioAttributes_t *pAttributes ) noexcept;
	uint32_t drainCompletions( sirAudioCompletion_t *pOutput, uint32_t nCapacity ) noexcept;
	void update( void ) noexcept;
	uint64_t getCapabilities( void ) const noexcept;

	bool isInitialized( void ) const noexcept;
	bool isNativeDeviceOpen( void ) const noexcept;
	uint32_t getActiveVoiceCount( void ) const noexcept;
	uint32_t getLoadedBufferCount( void ) const noexcept;
	float getMasterVolume( void ) const noexcept;

	// [ES] Registra un buffer PCM decodificado (WAV) para el evento nEventId (sube a OpenAL si es nativo).
	// [EN] Registers a decoded PCM buffer (WAV) for nEventId (uploads to OpenAL when native).
	bool loadPcmBuffer( uint64_t nEventId, const sirWavPcmView_t& pcm ) noexcept;

private:
	static sirAudioResult_t apiInitialize( void *pContext, const sirAudioBackendConfig_t *pConfig ) noexcept;
	static void apiShutdown( void *pContext ) noexcept;
	static sirAudioResult_t apiSubmit( void *pContext, const sirAudioCommand_t *pCommands, uint32_t nCount ) noexcept;
	static uint32_t apiDrainCompletions( void *pContext, sirAudioCompletion_t *pOutput, uint32_t nCapacity ) noexcept;
	static void apiUpdate( void *pContext ) noexcept;
	static uint64_t apiGetCapabilities( const void *pContext ) noexcept;
	static sirAudioResult_t apiSubmitSpatial( void *pContext, const sirAudioCommand_t *pCommand,
	                                          const sirAudioAttributes_t *pAttributes ) noexcept;

	sirOpenALVoice_t *findVoice( sirAudioPlayingHandle_t hPlaying ) noexcept;
	sirOpenALVoice_t *allocateVoice( void ) noexcept;
	void releaseVoice( sirOpenALVoice_t& voice ) noexcept;
	void pushCompletion( sirAudioPlayingHandle_t hPlaying, uint64_t nSequence, sirAudioResult_t eResult,
	                     sirAudioCompletionType_t eType ) noexcept;
	void applyMasterGain( void ) noexcept;

	void *m_pDevice;
	void *m_pContext;
	sirOpenALVoice_t m_szVoices[SIR_OPENAL_MAX_VOICES];
	sirAudioCompletion_t m_szCompletions[SIR_OPENAL_MAX_COMPLETIONS];
	sirOpenALBufferSlot_t m_szBuffers[SIR_OPENAL_MAX_BUFFERS];
	sirAudioAttributes_t m_Listener;
	uint32_t m_nMaxVoices;
	uint32_t m_nActiveVoices;
	uint32_t m_nLoadedBuffers;
	uint32_t m_nCompletionHead;
	uint32_t m_nCompletionTail;
	uint32_t m_nCompletionCount;
	float m_fMasterVolume;
	bool m_bMasterMuted;
	bool m_bInitialized;
};

#endif // __SIRENGINE_SIROPENALBACKEND_H__
