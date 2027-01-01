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

#include <Mesh/SIRTextureLoader.h>

// [ES] Lectura segura little-endian de 16 y 32 bits sin accesos desalineados.
// [EN] Safe little-endian 16-bit and 32-bit reads without unaligned memory access.
static uint16_t sirTexReadU16LE( const uint8_t *p ) noexcept
{
	return ( uint16_t )( ( uint16_t )p[0] | ( ( uint16_t )p[1] << 8u ) );
}

static uint32_t sirTexReadU32LE( const uint8_t *p ) noexcept
{
	return ( uint32_t )p[0] | ( ( uint32_t )p[1] << 8u ) | ( ( uint32_t )p[2] << 16u ) | ( ( uint32_t )p[3] << 24u );
}

static int32_t sirTexReadI32LE( const uint8_t *p ) noexcept
{
	return ( int32_t )sirTexReadU32LE( p );
}

// [ES] Escribe un pixel BGR/BGRA en el destino RGBA8 normalizando el origen a esquina inferior-izquierda (OpenGL).
// [EN] Writes one BGR/BGRA pixel into the RGBA8 destination normalized to bottom-left origin (OpenGL).
static void sirTexStorePixelRGBA8( uint8_t *pOutRGBA8, uint32_t nWidth, uint32_t nHeight, uint32_t x, uint32_t y, bool bTopDown,
                                   bool bRightToLeft, const uint8_t *pBgrPixel, uint8_t nBytesPerPixel ) noexcept
{
	const uint32_t nDstX = bRightToLeft ? ( nWidth - 1u - x ) : x;
	const uint32_t nDstY = bTopDown ? ( nHeight - 1u - y ) : y;
	uint8_t *pDst = pOutRGBA8 + ( ( size_t )nDstY * ( size_t )nWidth + ( size_t )nDstX ) * 4u;
	pDst[0] = pBgrPixel[2]; // R
	pDst[1] = pBgrPixel[1]; // G
	pDst[2] = pBgrPixel[0]; // B
	pDst[3] = nBytesPerPixel == 4u ? pBgrPixel[3] : 255u; // A
}

sirTextureLoadResult_t sirTextureLoadBmpMemory( const uint8_t *pData, size_t nBytes, uint8_t *pOutRGBA8, size_t nMaxOutBytes,
                                                sirTextureInfo_t *pOutInfo ) noexcept
{
	if ( pData == nullptr || pOutRGBA8 == nullptr || pOutInfo == nullptr ) {
		return SIR_TEX_INVALID_ARGUMENT;
	}
	*pOutInfo = {};

	// [ES] Cabecera minima BMP: 14 bytes BITMAPFILEHEADER + 40 bytes BITMAPINFOHEADER.
	// [EN] Minimum BMP header: 14-byte BITMAPFILEHEADER + 40-byte BITMAPINFOHEADER.
	if ( nBytes < 54u || pData[0] != 'B' || pData[1] != 'M' ) {
		return SIR_TEX_INVALID_FORMAT;
	}

	const uint32_t nPixelOffset = sirTexReadU32LE( pData + 10 );
	const uint32_t nDibSize = sirTexReadU32LE( pData + 14 );
	if ( nDibSize < 40u || nPixelOffset < 54u || nPixelOffset > nBytes || ( uint64_t )14u + ( uint64_t )nDibSize > nPixelOffset ) {
		return SIR_TEX_INVALID_FORMAT;
	}

	const int32_t nWidthSigned = sirTexReadI32LE( pData + 18 );
	const int32_t nHeightSigned = sirTexReadI32LE( pData + 22 );
	const uint16_t nPlanes = sirTexReadU16LE( pData + 26 );
	const uint16_t nBpp = sirTexReadU16LE( pData + 28 );
	const uint32_t nCompression = sirTexReadU32LE( pData + 30 );

	if ( nWidthSigned <= 0 || nHeightSigned == 0 || nHeightSigned == INT32_MIN || nPlanes != 1u ) {
		return SIR_TEX_INVALID_FORMAT;
	}
	if ( ( nBpp != 24u && nBpp != 32u ) || nCompression != 0u ) {
		return SIR_TEX_UNSUPPORTED;
	}

	const uint32_t nWidth = ( uint32_t )nWidthSigned;
	const bool bTopDown = nHeightSigned < 0;
	const uint32_t nHeight = bTopDown ? ( uint32_t )( -nHeightSigned ) : ( uint32_t )nHeightSigned;
	if ( nWidth > SIR_TEX_MAX_DIMENSION || nHeight > SIR_TEX_MAX_DIMENSION ) {
		return SIR_TEX_CAPACITY;
	}

	const size_t nOutBytes = ( size_t )nWidth * ( size_t )nHeight * 4u;
	if ( nOutBytes > nMaxOutBytes ) {
		return SIR_TEX_CAPACITY;
	}

	const uint8_t nBytesPerPixel = ( uint8_t )( nBpp / 8u );
	// [ES] Cada fila BMP se alinea a multiplos de 4 bytes.
	// [EN] Each BMP scanline is padded to a 4-byte boundary.
	const size_t nRowStride = ( ( size_t )nWidth * ( size_t )nBytesPerPixel + 3u ) & ~( size_t )3u;
	const size_t nPixelBytesNeeded = nRowStride * ( size_t )nHeight;
	if ( ( size_t )nPixelOffset + nPixelBytesNeeded > nBytes ) {
		return SIR_TEX_INVALID_FORMAT;
	}

	const uint8_t *pPixels = pData + nPixelOffset;
	for ( uint32_t y = 0; y < nHeight; ++y ) {
		const uint8_t *pRow = pPixels + ( size_t )y * nRowStride;
		for ( uint32_t x = 0; x < nWidth; ++x ) {
			sirTexStorePixelRGBA8( pOutRGBA8, nWidth, nHeight, x, y, bTopDown, false, pRow + ( size_t )x * nBytesPerPixel,
			                       nBytesPerPixel );
		}
	}

	pOutInfo->nWidth = nWidth;
	pOutInfo->nHeight = nHeight;
	pOutInfo->nBytesWritten = ( uint32_t )nOutBytes;
	pOutInfo->nSourceBitsPerPixel = ( uint8_t )nBpp;
	pOutInfo->eFormat = SIR_TEX_FORMAT_BMP;
	return SIR_TEX_OK;
}

sirTextureLoadResult_t sirTextureLoadTgaMemory( const uint8_t *pData, size_t nBytes, uint8_t *pOutRGBA8, size_t nMaxOutBytes,
                                                sirTextureInfo_t *pOutInfo ) noexcept
{
	if ( pData == nullptr || pOutRGBA8 == nullptr || pOutInfo == nullptr ) {
		return SIR_TEX_INVALID_ARGUMENT;
	}
	*pOutInfo = {};

	// [ES] Cabecera TGA fija de 18 bytes.
	// [EN] Fixed 18-byte TGA header.
	if ( nBytes < 18u ) {
		return SIR_TEX_INVALID_FORMAT;
	}

	const uint8_t nIdLength = pData[0];
	const uint8_t nColorMapType = pData[1];
	const uint8_t nImageType = pData[2];
	const uint32_t nWidth = sirTexReadU16LE( pData + 12 );
	const uint32_t nHeight = sirTexReadU16LE( pData + 14 );
	const uint8_t nBpp = pData[16];
	const uint8_t nDescriptor = pData[17];

	if ( nColorMapType != 0u || ( nImageType != 2u && nImageType != 10u ) || ( nBpp != 24u && nBpp != 32u ) ) {
		return SIR_TEX_UNSUPPORTED;
	}
	if ( nWidth == 0u || nHeight == 0u ) {
		return SIR_TEX_INVALID_FORMAT;
	}
	if ( nWidth > SIR_TEX_MAX_DIMENSION || nHeight > SIR_TEX_MAX_DIMENSION ) {
		return SIR_TEX_CAPACITY;
	}

	const size_t nOutBytes = ( size_t )nWidth * ( size_t )nHeight * 4u;
	if ( nOutBytes > nMaxOutBytes ) {
		return SIR_TEX_CAPACITY;
	}

	size_t iSrc = 18u + ( size_t )nIdLength;
	if ( iSrc > nBytes ) {
		return SIR_TEX_INVALID_FORMAT;
	}

	const uint8_t nBytesPerPixel = ( uint8_t )( nBpp / 8u );
	const bool bTopDown = ( nDescriptor & 0x20u ) != 0u;
	const bool bRightToLeft = ( nDescriptor & 0x10u ) != 0u;
	const size_t nTotalPixels = ( size_t )nWidth * ( size_t )nHeight;

	if ( nImageType == 2u ) {
		// [ES] TGA true-color sin compresion.
		// [EN] Uncompressed true-color TGA.
		if ( iSrc + nTotalPixels * ( size_t )nBytesPerPixel > nBytes ) {
			return SIR_TEX_INVALID_FORMAT;
		}
		for ( size_t iPixel = 0; iPixel < nTotalPixels; ++iPixel ) {
			const uint32_t x = ( uint32_t )( iPixel % nWidth );
			const uint32_t y = ( uint32_t )( iPixel / nWidth );
			sirTexStorePixelRGBA8( pOutRGBA8, nWidth, nHeight, x, y, bTopDown, bRightToLeft, pData + iSrc, nBytesPerPixel );
			iSrc += nBytesPerPixel;
		}
	} else {
		// [ES] TGA true-color comprimido con RLE (tipo 10), con validacion estricta por paquete.
		// [EN] RLE-compressed true-color TGA (type 10), with strict per-packet bounds validation.
		size_t iPixel = 0;
		while ( iPixel < nTotalPixels ) {
			if ( iSrc >= nBytes ) {
				return SIR_TEX_INVALID_FORMAT;
			}
			const uint8_t nPacket = pData[iSrc++];
			const uint32_t nRunCount = ( uint32_t )( nPacket & 0x7Fu ) + 1u;
			if ( iPixel + ( size_t )nRunCount > nTotalPixels ) {
				return SIR_TEX_INVALID_FORMAT;
			}
			if ( ( nPacket & 0x80u ) != 0u ) {
				// [ES] Paquete RLE: repite el mismo pixel nRunCount veces.
				// [EN] RLE packet: repeats the same pixel nRunCount times.
				if ( iSrc + ( size_t )nBytesPerPixel > nBytes ) {
					return SIR_TEX_INVALID_FORMAT;
				}
				const uint8_t *pPixel = pData + iSrc;
				iSrc += nBytesPerPixel;
				for ( uint32_t k = 0; k < nRunCount; ++k ) {
					const uint32_t x = ( uint32_t )( iPixel % nWidth );
					const uint32_t y = ( uint32_t )( iPixel / nWidth );
					sirTexStorePixelRGBA8( pOutRGBA8, nWidth, nHeight, x, y, bTopDown, bRightToLeft, pPixel, nBytesPerPixel );
					++iPixel;
				}
			} else {
				// [ES] Paquete crudo: lee nRunCount pixeles consecutivos.
				// [EN] Raw packet: reads nRunCount consecutive pixels.
				if ( iSrc + ( size_t )nRunCount * ( size_t )nBytesPerPixel > nBytes ) {
					return SIR_TEX_INVALID_FORMAT;
				}
				for ( uint32_t k = 0; k < nRunCount; ++k ) {
					const uint32_t x = ( uint32_t )( iPixel % nWidth );
					const uint32_t y = ( uint32_t )( iPixel / nWidth );
					sirTexStorePixelRGBA8( pOutRGBA8, nWidth, nHeight, x, y, bTopDown, bRightToLeft, pData + iSrc, nBytesPerPixel );
					iSrc += nBytesPerPixel;
					++iPixel;
				}
			}
		}
	}

	pOutInfo->nWidth = nWidth;
	pOutInfo->nHeight = nHeight;
	pOutInfo->nBytesWritten = ( uint32_t )nOutBytes;
	pOutInfo->nSourceBitsPerPixel = nBpp;
	pOutInfo->eFormat = SIR_TEX_FORMAT_TGA;
	return SIR_TEX_OK;
}

sirTextureLoadResult_t sirTextureLoadMemory( const uint8_t *pData, size_t nBytes, uint8_t *pOutRGBA8, size_t nMaxOutBytes,
                                             sirTextureInfo_t *pOutInfo ) noexcept
{
	if ( pData == nullptr || pOutRGBA8 == nullptr || pOutInfo == nullptr ) {
		return SIR_TEX_INVALID_ARGUMENT;
	}
	if ( nBytes >= 2u && pData[0] == 'B' && pData[1] == 'M' ) {
		return sirTextureLoadBmpMemory( pData, nBytes, pOutRGBA8, nMaxOutBytes, pOutInfo );
	}
	return sirTextureLoadTgaMemory( pData, nBytes, pOutRGBA8, nMaxOutBytes, pOutInfo );
}
