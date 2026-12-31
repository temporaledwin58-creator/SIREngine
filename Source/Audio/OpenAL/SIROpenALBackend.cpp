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
#include <string.h>

#if defined( SIR_AUDIO_OPENAL_NATIVE )
#if defined( __APPLE__ )
#include <OpenAL/al.h>
#include <OpenAL/alc.h>
#else
#include <AL/al.h>
#include <AL/alc.h>
#endif
#endif

static bool sirOpenALSameHandle( sirAudioPlayingHandle_t a, sirAudioPlayingHandle_t b ) noexcept
{
	return a.nSlot == b.nSlot && a.nGeneration == b.nGeneration && a.nEpoch == b.nEpoch;
}

SIROpenALBackend::SIROpenALBackend( void ) noexcept
    : m_pDevice( nullptr ), m_pContext( nullptr ), m_szVoices{}, m_szCompletions{}, m_szBuffers{}, m_Listener{}, m_nMaxVoices( 0 ),
      m_nActiveVoices( 0 ), m_nLoadedBuffers( 0 ), m_nCompletionHead( 0 ), m_nCompletionTail( 0 ), m_nCompletionCount( 0 ),
      m_fMasterVolume( 1.0f ), m_bMasterMuted( false ), m_bInitialized( false )
{
}

SIROpenALBackend::~SIROpenALBackend( void ) noexcept
{
	shutdown();
}

sirAudioBackendOps_t SIROpenALBackend::getBackendOps( void ) noexcept
{
	sirAudioBackendOps_t ops = {};
	ops.nAbiVersion = 2;
	ops.initialize = &SIROpenALBackend::apiInitialize;
	ops.shutdown = &SIROpenALBackend::apiShutdown;
	ops.submit = &SIROpenALBackend::apiSubmit;
	ops.drainCompletions = &SIROpenALBackend::apiDrainCompletions;
	ops.update = &SIROpenALBackend::apiUpdate;
	ops.getCapabilities = &SIROpenALBackend::apiGetCapabilities;
	ops.submitSpatial = &SIROpenALBackend::apiSubmitSpatial;
	return ops;
}

sirAudioResult_t SIROpenALBackend::initialize( const sirAudioBackendConfig_t *pConfig ) noexcept
{
	if ( m_bInitialized ) {
		return SIR_AUDIO_BUSY;
	}
	if ( pConfig == nullptr || pConfig->nMaxVoices == 0 ) {
		return SIR_AUDIO_INVALID_ARGUMENT;
	}
	memset( m_szVoices, 0, sizeof( m_szVoices ) );
	memset( m_szCompletions, 0, sizeof( m_szCompletions ) );
	memset( m_szBuffers, 0, sizeof( m_szBuffers ) );
	m_Listener = {};
	m_Listener.fForward[2] = -1.0f;
	m_Listener.fUp[1] = 1.0f;
	m_nMaxVoices = pConfig->nMaxVoices < SIR_OPENAL_MAX_VOICES ? pConfig->nMaxVoices : SIR_OPENAL_MAX_VOICES;
	m_nActiveVoices = 0;
	m_nLoadedBuffers = 0;
	m_nCompletionHead = 0;
	m_nCompletionTail = 0;
	m_nCompletionCount = 0;
	m_fMasterVolume = 1.0f;
	m_bMasterMuted = false;

#if defined( SIR_AUDIO_OPENAL_NATIVE )
	ALCdevice *pDevice = alcOpenDevice( nullptr );
	if ( pDevice != nullptr ) {
		ALCcontext *pContext = alcCreateContext( pDevice, nullptr );
		if ( pContext != nullptr && alcMakeContextCurrent( pContext ) == ALC_TRUE ) {
			m_pDevice = pDevice;
			m_pContext = pContext;
		} else {
			if ( pContext != nullptr ) {
				alcDestroyContext( pContext );
			}
			alcCloseDevice( pDevice );
		}
	}
#endif

	m_bInitialized = true;
	applyMasterGain();
	return SIR_AUDIO_OK;
}

void SIROpenALBackend::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return;
	}
	for ( uint32_t i = 0; i < m_nMaxVoices; ++i ) {
		if ( m_szVoices[i].bActive ) {
			releaseVoice( m_szVoices[i] );
		}
	}
#if defined( SIR_AUDIO_OPENAL_NATIVE )
	if ( m_pContext != nullptr ) {
		for ( uint32_t i = 0; i < SIR_OPENAL_MAX_BUFFERS; ++i ) {
			if ( m_szBuffers[i].bLoaded && m_szBuffers[i].nNativeBuffer != 0 ) {
				const ALuint nBuf = ( ALuint )m_szBuffers[i].nNativeBuffer;
				alDeleteBuffers( 1, &nBuf );
			}
		}
		alcMakeContextCurrent( nullptr );
		alcDestroyContext( ( ALCcontext * )m_pContext );
		m_pContext = nullptr;
	}
	if ( m_pDevice != nullptr ) {
		alcCloseDevice( ( ALCdevice * )m_pDevice );
		m_pDevice = nullptr;
	}
#endif
	memset( m_szBuffers, 0, sizeof( m_szBuffers ) );
	m_nLoadedBuffers = 0;
	m_nActiveVoices = 0;
	m_nCompletionHead = 0;
	m_nCompletionTail = 0;
	m_nCompletionCount = 0;
	m_bInitialized = false;
}

sirOpenALVoice_t *SIROpenALBackend::findVoice( sirAudioPlayingHandle_t hPlaying ) noexcept
{
	for ( uint32_t i = 0; i < m_nMaxVoices; ++i ) {
		if ( m_szVoices[i].bActive && sirOpenALSameHandle( m_szVoices[i].hPlaying, hPlaying ) ) {
			return &m_szVoices[i];
		}
	}
	return nullptr;
}

sirOpenALVoice_t *SIROpenALBackend::allocateVoice( void ) noexcept
{
	for ( uint32_t i = 0; i < m_nMaxVoices; ++i ) {
		if ( !m_szVoices[i].bActive ) {
			m_szVoices[i] = {};
			m_szVoices[i].bActive = true;
			m_szVoices[i].fVolume = 1.0f;
			m_szVoices[i].fPitch = 1.0f;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
			if ( m_pContext != nullptr ) {
				ALuint nSource = 0;
				alGenSources( 1, &nSource );
				m_szVoices[i].nNativeSource = ( uint32_t )nSource;
			}
#endif
			++m_nActiveVoices;
			return &m_szVoices[i];
		}
	}
	return nullptr;
}

void SIROpenALBackend::releaseVoice( sirOpenALVoice_t& voice ) noexcept
{
#if defined( SIR_AUDIO_OPENAL_NATIVE )
	if ( m_pContext != nullptr && voice.nNativeSource != 0 ) {
		const ALuint nSource = ( ALuint )voice.nNativeSource;
		alSourceStop( nSource );
		alDeleteSources( 1, &nSource );
	}
#endif
	voice = {};
	if ( m_nActiveVoices != 0 ) {
		--m_nActiveVoices;
	}
}

void SIROpenALBackend::pushCompletion( sirAudioPlayingHandle_t hPlaying, uint64_t nSequence, sirAudioResult_t eResult,
                                       sirAudioCompletionType_t eType ) noexcept
{
	if ( m_nCompletionCount >= SIR_OPENAL_MAX_COMPLETIONS ) {
		return;
	}
	m_szCompletions[m_nCompletionTail] = { hPlaying, nSequence, eResult, eType, {} };
	m_nCompletionTail = ( m_nCompletionTail + 1 ) % SIR_OPENAL_MAX_COMPLETIONS;
	++m_nCompletionCount;
}

void SIROpenALBackend::applyMasterGain( void ) noexcept
{
#if defined( SIR_AUDIO_OPENAL_NATIVE )
	if ( m_pContext != nullptr ) {
		const float fGain = m_bMasterMuted ? 0.0f : ( m_fMasterVolume < 0.0f ? 0.0f : m_fMasterVolume );
		alListenerf( AL_GAIN, fGain );
	}
#endif
}

sirAudioResult_t SIROpenALBackend::submit( const sirAudioCommand_t *pCommands, uint32_t nCount ) noexcept
{
	if ( !m_bInitialized ) {
		return SIR_AUDIO_NOT_INITIALIZED;
	}
	if ( pCommands == nullptr && nCount != 0 ) {
		return SIR_AUDIO_INVALID_ARGUMENT;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const sirAudioCommand_t& cmd = pCommands[i];
		switch ( cmd.eType ) {
		case SIR_AUDIO_COMMAND_PLAY: {
			sirOpenALVoice_t *pVoice = allocateVoice();
			if ( pVoice == nullptr ) {
				pushCompletion( cmd.hPlaying, cmd.nSequence, SIR_AUDIO_CAPACITY, SIR_AUDIO_COMPLETION_FAILED );
				break;
			}
			pVoice->hPlaying = cmd.hPlaying;
			pVoice->nEventId = cmd.nEventId;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
			if ( m_pContext != nullptr && pVoice->nNativeSource != 0 ) {
				// [ES] Enlaza el buffer PCM cargado para este evento si existe.
				// [EN] Attaches the loaded PCM buffer for this event when available.
				for ( uint32_t iBuf = 0; iBuf < SIR_OPENAL_MAX_BUFFERS; ++iBuf ) {
					if ( m_szBuffers[iBuf].bLoaded && m_szBuffers[iBuf].nEventId == cmd.nEventId && m_szBuffers[iBuf].nNativeBuffer != 0 ) {
						alSourcei( ( ALuint )pVoice->nNativeSource, AL_BUFFER, ( ALint )m_szBuffers[iBuf].nNativeBuffer );
						break;
					}
				}
				alSourcef( ( ALuint )pVoice->nNativeSource, AL_GAIN, pVoice->fVolume );
				alSourcef( ( ALuint )pVoice->nNativeSource, AL_PITCH, pVoice->fPitch );
				alSourcePlay( ( ALuint )pVoice->nNativeSource );
			}
#endif
			pushCompletion( cmd.hPlaying, cmd.nSequence, SIR_AUDIO_OK, SIR_AUDIO_COMPLETION_STARTED );
			break;
		}
		case SIR_AUDIO_COMMAND_STOP: {
			sirOpenALVoice_t *pVoice = findVoice( cmd.hPlaying );
			if ( pVoice != nullptr ) {
				releaseVoice( *pVoice );
				pushCompletion( cmd.hPlaying, cmd.nSequence, SIR_AUDIO_OK, SIR_AUDIO_COMPLETION_STOPPED );
			}
			break;
		}
		case SIR_AUDIO_COMMAND_SET_PLAYING_VOLUME: {
			sirOpenALVoice_t *pVoice = findVoice( cmd.hPlaying );
			if ( pVoice != nullptr ) {
				pVoice->fVolume = cmd.fValue < 0.0f ? 0.0f : cmd.fValue;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
				if ( m_pContext != nullptr && pVoice->nNativeSource != 0 ) {
					alSourcef( ( ALuint )pVoice->nNativeSource, AL_GAIN, pVoice->fVolume );
				}
#endif
			}
			break;
		}
		case SIR_AUDIO_COMMAND_SET_PLAYING_PITCH: {
			sirOpenALVoice_t *pVoice = findVoice( cmd.hPlaying );
			if ( pVoice != nullptr ) {
				pVoice->fPitch = cmd.fValue <= 0.0f ? 0.01f : cmd.fValue;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
				if ( m_pContext != nullptr && pVoice->nNativeSource != 0 ) {
					alSourcef( ( ALuint )pVoice->nNativeSource, AL_PITCH, pVoice->fPitch );
				}
#endif
			}
			break;
		}
		case SIR_AUDIO_COMMAND_SET_PLAYING_PAUSED: {
			sirOpenALVoice_t *pVoice = findVoice( cmd.hPlaying );
			if ( pVoice != nullptr ) {
				pVoice->bPaused = cmd.fValue != 0.0f;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
				if ( m_pContext != nullptr && pVoice->nNativeSource != 0 ) {
					if ( pVoice->bPaused ) {
						alSourcePause( ( ALuint )pVoice->nNativeSource );
					} else {
						alSourcePlay( ( ALuint )pVoice->nNativeSource );
					}
				}
#endif
			}
			break;
		}
		case SIR_AUDIO_COMMAND_SET_BUS_VOLUME:
		case SIR_AUDIO_COMMAND_SET_VCA_VOLUME:
			m_fMasterVolume = cmd.fValue < 0.0f ? 0.0f : cmd.fValue;
			applyMasterGain();
			break;
		case SIR_AUDIO_COMMAND_SET_BUS_MUTE:
			m_bMasterMuted = cmd.fValue != 0.0f;
			applyMasterGain();
			break;
		case SIR_AUDIO_COMMAND_SHUTDOWN:
			for ( uint32_t iVoice = 0; iVoice < m_nMaxVoices; ++iVoice ) {
				if ( m_szVoices[iVoice].bActive ) {
					const sirAudioPlayingHandle_t hPlaying = m_szVoices[iVoice].hPlaying;
					releaseVoice( m_szVoices[iVoice] );
					pushCompletion( hPlaying, cmd.nSequence, SIR_AUDIO_OK, SIR_AUDIO_COMPLETION_STOPPED );
				}
			}
			break;
		default:
			break;
		}
	}
	return SIR_AUDIO_OK;
}

sirAudioResult_t SIROpenALBackend::submitSpatial( const sirAudioCommand_t *pCommand, const sirAudioAttributes_t *pAttributes ) noexcept
{
	if ( !m_bInitialized ) {
		return SIR_AUDIO_NOT_INITIALIZED;
	}
	if ( pCommand == nullptr || pAttributes == nullptr ) {
		return SIR_AUDIO_INVALID_ARGUMENT;
	}
	if ( pCommand->eType == SIR_AUDIO_COMMAND_SET_LISTENER_ATTRIBUTES ) {
		m_Listener = *pAttributes;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
		if ( m_pContext != nullptr ) {
			alListener3f( AL_POSITION, pAttributes->fPosition[0], pAttributes->fPosition[1], pAttributes->fPosition[2] );
			alListener3f( AL_VELOCITY, pAttributes->fVelocity[0], pAttributes->fVelocity[1], pAttributes->fVelocity[2] );
			const float szOrientation[6] = { pAttributes->fForward[0], pAttributes->fForward[1], pAttributes->fForward[2],
			                                 pAttributes->fUp[0],      pAttributes->fUp[1],      pAttributes->fUp[2] };
			alListenerfv( AL_ORIENTATION, szOrientation );
		}
#endif
		return SIR_AUDIO_OK;
	}
	if ( pCommand->eType == SIR_AUDIO_COMMAND_SET_ATTRIBUTES ) {
		sirOpenALVoice_t *pVoice = findVoice( pCommand->hPlaying );
		if ( pVoice != nullptr ) {
			pVoice->attributes = *pAttributes;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
			if ( m_pContext != nullptr && pVoice->nNativeSource != 0 ) {
				alSource3f( ( ALuint )pVoice->nNativeSource, AL_POSITION, pAttributes->fPosition[0], pAttributes->fPosition[1],
				            pAttributes->fPosition[2] );
				alSource3f( ( ALuint )pVoice->nNativeSource, AL_VELOCITY, pAttributes->fVelocity[0], pAttributes->fVelocity[1],
				            pAttributes->fVelocity[2] );
			}
#endif
		}
		return SIR_AUDIO_OK;
	}
	return submit( pCommand, 1 );
}

uint32_t SIROpenALBackend::drainCompletions( sirAudioCompletion_t *pOutput, uint32_t nCapacity ) noexcept
{
	if ( !m_bInitialized || pOutput == nullptr || nCapacity == 0 ) {
		return 0;
	}
	uint32_t nDrained = 0;
	while ( nDrained < nCapacity && m_nCompletionCount > 0 ) {
		pOutput[nDrained++] = m_szCompletions[m_nCompletionHead];
		m_nCompletionHead = ( m_nCompletionHead + 1 ) % SIR_OPENAL_MAX_COMPLETIONS;
		--m_nCompletionCount;
	}
	return nDrained;
}

void SIROpenALBackend::update( void ) noexcept
{
#if defined( SIR_AUDIO_OPENAL_NATIVE )
	if ( !m_bInitialized || m_pContext == nullptr ) {
		return;
	}
	for ( uint32_t i = 0; i < m_nMaxVoices; ++i ) {
		if ( m_szVoices[i].bActive && !m_szVoices[i].bPaused && m_szVoices[i].nNativeSource != 0 ) {
			ALint nState = 0;
			alGetSourcei( ( ALuint )m_szVoices[i].nNativeSource, AL_SOURCE_STATE, &nState );
			if ( nState == AL_STOPPED ) {
				const sirAudioPlayingHandle_t hPlaying = m_szVoices[i].hPlaying;
				releaseVoice( m_szVoices[i] );
				pushCompletion( hPlaying, 0, SIR_AUDIO_OK, SIR_AUDIO_COMPLETION_FINISHED );
			}
		}
	}
#endif
}

uint64_t SIROpenALBackend::getCapabilities( void ) const noexcept
{
	return UINT64_C( 0x3 );
}

bool SIROpenALBackend::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}

bool SIROpenALBackend::isNativeDeviceOpen( void ) const noexcept
{
	return m_pContext != nullptr;
}

uint32_t SIROpenALBackend::getActiveVoiceCount( void ) const noexcept
{
	return m_nActiveVoices;
}

uint32_t SIROpenALBackend::getLoadedBufferCount( void ) const noexcept
{
	return m_nLoadedBuffers;
}

// [ES] Registra o reemplaza un buffer PCM decodificado para nEventId (sin asignacion en heap propio).
// [EN] Registers or replaces a decoded PCM buffer for nEventId (zero engine heap allocation).
bool SIROpenALBackend::loadPcmBuffer( uint64_t nEventId, const sirWavPcmView_t& pcm ) noexcept
{
	if ( !m_bInitialized || nEventId == 0 || pcm.pSamples == nullptr || pcm.nDataBytes == 0 || pcm.nSampleRate == 0 ) {
		return false;
	}
	uint32_t iSlot = SIR_OPENAL_MAX_BUFFERS;
	for ( uint32_t i = 0; i < SIR_OPENAL_MAX_BUFFERS; ++i ) {
		if ( m_szBuffers[i].bLoaded && m_szBuffers[i].nEventId == nEventId ) {
			iSlot = i;
			break;
		}
		if ( !m_szBuffers[i].bLoaded && iSlot == SIR_OPENAL_MAX_BUFFERS ) {
			iSlot = i;
		}
	}
	if ( iSlot == SIR_OPENAL_MAX_BUFFERS ) {
		return false;
	}
	const bool bNewSlot = !m_szBuffers[iSlot].bLoaded;
#if defined( SIR_AUDIO_OPENAL_NATIVE )
	if ( m_pContext != nullptr ) {
		ALenum eFormat = 0;
		if ( pcm.nChannels == 1 && pcm.nBitsPerSample == 8 ) {
			eFormat = AL_FORMAT_MONO8;
		} else if ( pcm.nChannels == 1 && pcm.nBitsPerSample == 16 ) {
			eFormat = AL_FORMAT_MONO16;
		} else if ( pcm.nChannels == 2 && pcm.nBitsPerSample == 8 ) {
			eFormat = AL_FORMAT_STEREO8;
		} else if ( pcm.nChannels == 2 && pcm.nBitsPerSample == 16 ) {
			eFormat = AL_FORMAT_STEREO16;
		} else {
			return false;
		}
		if ( m_szBuffers[iSlot].nNativeBuffer == 0 ) {
			ALuint nBuf = 0;
			alGenBuffers( 1, &nBuf );
			m_szBuffers[iSlot].nNativeBuffer = ( uint32_t )nBuf;
		}
		if ( m_szBuffers[iSlot].nNativeBuffer != 0 ) {
			alBufferData( ( ALuint )m_szBuffers[iSlot].nNativeBuffer, eFormat, pcm.pSamples, ( ALsizei )pcm.nDataBytes,
			              ( ALsizei )pcm.nSampleRate );
		}
	}
#endif
	m_szBuffers[iSlot].nEventId = nEventId;
	m_szBuffers[iSlot].nDataBytes = pcm.nDataBytes;
	m_szBuffers[iSlot].nSampleRate = pcm.nSampleRate;
	m_szBuffers[iSlot].bLoaded = true;
	if ( bNewSlot ) {
		++m_nLoadedBuffers;
	}
	return true;
}

float SIROpenALBackend::getMasterVolume( void ) const noexcept
{
	return m_bMasterMuted ? 0.0f : m_fMasterVolume;
}

sirAudioResult_t SIROpenALBackend::apiInitialize( void *pContext, const sirAudioBackendConfig_t *pConfig ) noexcept
{
	return ( ( SIROpenALBackend * )pContext )->initialize( pConfig );
}

void SIROpenALBackend::apiShutdown( void *pContext ) noexcept
{
	( ( SIROpenALBackend * )pContext )->shutdown();
}

sirAudioResult_t SIROpenALBackend::apiSubmit( void *pContext, const sirAudioCommand_t *pCommands, uint32_t nCount ) noexcept
{
	return ( ( SIROpenALBackend * )pContext )->submit( pCommands, nCount );
}

uint32_t SIROpenALBackend::apiDrainCompletions( void *pContext, sirAudioCompletion_t *pOutput, uint32_t nCapacity ) noexcept
{
	return ( ( SIROpenALBackend * )pContext )->drainCompletions( pOutput, nCapacity );
}

void SIROpenALBackend::apiUpdate( void *pContext ) noexcept
{
	( ( SIROpenALBackend * )pContext )->update();
}

uint64_t SIROpenALBackend::apiGetCapabilities( const void *pContext ) noexcept
{
	return ( ( const SIROpenALBackend * )pContext )->getCapabilities();
}

sirAudioResult_t SIROpenALBackend::apiSubmitSpatial( void *pContext, const sirAudioCommand_t *pCommand,
                                                     const sirAudioAttributes_t *pAttributes ) noexcept
{
	return ( ( SIROpenALBackend * )pContext )->submitSpatial( pCommand, pAttributes );
}
