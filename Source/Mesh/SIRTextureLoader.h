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

#ifndef __SIRENGINE_SIRTEXTURELOADER_H__
#define __SIRENGINE_SIRTEXTURELOADER_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Dimension maxima segura por eje para evitar desbordamientos en presupuestos UMA de 512 MB.
// [EN] Safe maximum texture dimension per axis to prevent overflows under 512 MB UMA budgets.
static constexpr uint32_t SIR_TEX_MAX_DIMENSION = 4096u;

// [ES] Codigos de resultado del cargador de texturas 2D (.bmp / .tga) acotado en memoria y sin dependencias externas.
// [EN] Result codes for the zero-dependency, memory-bounded 2D texture loader (.bmp / .tga).
typedef enum sirTextureLoadResult_e : uint8_t
{
	SIR_TEX_OK = 0,
	SIR_TEX_INVALID_ARGUMENT = 1,
	SIR_TEX_INVALID_FORMAT = 2,
	SIR_TEX_UNSUPPORTED = 3,
	SIR_TEX_CAPACITY = 4
} sirTextureLoadResult_t;

// [ES] Formato fuente detectado por el decodificador de texturas 2D.
// [EN] Source image format detected by the 2D texture decoder.
typedef enum sirTextureFormat_e : uint8_t
{
	SIR_TEX_FORMAT_UNKNOWN = 0,
	SIR_TEX_FORMAT_BMP = 1,
	SIR_TEX_FORMAT_TGA = 2
} sirTextureFormat_t;

// [ES] Metadatos de la textura RGBA8 decodificada (origen inferior-izquierdo compatible con OpenGL y UVs .obj).
// [EN] Decoded RGBA8 texture metadata (bottom-left origin matching OpenGL and Wavefront .obj UVs).
typedef struct sirTextureInfo_s
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nBytesWritten;
	uint8_t nSourceBitsPerPixel;
	sirTextureFormat_t eFormat;
} sirTextureInfo_t;

// [ES] Decodifica una imagen Windows BMP (24/32 bits BI_RGB, bottom-up o top-down) a RGBA8 en el buffer del llamador.
// [EN] Decodes a Windows BMP image (24/32-bit BI_RGB, bottom-up or top-down) into caller-owned RGBA8 memory.
sirTextureLoadResult_t sirTextureLoadBmpMemory( const uint8_t *pData, size_t nBytes, uint8_t *pOutRGBA8, size_t nMaxOutBytes,
                                                sirTextureInfo_t *pOutInfo ) noexcept;

// [ES] Decodifica una imagen TGA true-color (24/32 bits sin compresion o RLE, bottom-up o top-down) a RGBA8 acotado.
// [EN] Decodes a true-color TGA image (24/32-bit uncompressed or RLE, bottom-up or top-down) into bounded RGBA8 memory.
sirTextureLoadResult_t sirTextureLoadTgaMemory( const uint8_t *pData, size_t nBytes, uint8_t *pOutRGBA8, size_t nMaxOutBytes,
                                                sirTextureInfo_t *pOutInfo ) noexcept;

// [ES] Autodetecta BMP (firma "BM") o TGA y decodifica la textura a RGBA8 con origen inferior-izquierdo (OpenGL).
// [EN] Auto-detects BMP ("BM" signature) or TGA and decodes the texture into bottom-left-origin RGBA8 (OpenGL).
sirTextureLoadResult_t sirTextureLoadMemory( const uint8_t *pData, size_t nBytes, uint8_t *pOutRGBA8, size_t nMaxOutBytes,
                                             sirTextureInfo_t *pOutInfo ) noexcept;

#endif // __SIRENGINE_SIRTEXTURELOADER_H__
