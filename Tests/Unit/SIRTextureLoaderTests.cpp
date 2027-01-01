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
#include <assert.h>
#include <stdio.h>
#include <string.h>

// [ES] Utilidades little-endian para sintetizar cabeceras BMP y TGA en memoria de prueba.
// [EN] Little-endian helpers to synthesize BMP and TGA headers in test memory.
static void sirWriteU16LE( uint8_t *p, uint16_t v ) noexcept
{
	p[0] = ( uint8_t )( v & 0xFFu );
	p[1] = ( uint8_t )( ( v >> 8u ) & 0xFFu );
}

static void sirWriteU32LE( uint8_t *p, uint32_t v ) noexcept
{
	p[0] = ( uint8_t )( v & 0xFFu );
	p[1] = ( uint8_t )( ( v >> 8u ) & 0xFFu );
	p[2] = ( uint8_t )( ( v >> 16u ) & 0xFFu );
	p[3] = ( uint8_t )( ( v >> 24u ) & 0xFFu );
}

// [ES] Prueba decodificacion acotada de BMP 24/32-bit (bottom-up y top-down), TGA sin compresion y RLE, y casos de error.
// [EN] Tests bounded decoding of 24/32-bit BMP (bottom-up and top-down), uncompressed and RLE TGA, and error cases.
int main( void )
{
	// [ES] 1. BMP 24-bit bottom-up de 3x2 (ancho impar para probar padding de fila a 4 bytes: 3*3=9 -> stride 12).
	// [EN] 1. 3x2 bottom-up 24-bit BMP (odd width exercises 4-byte row padding: 3*3=9 -> stride 12).
	uint8_t szBmp24[54 + 24] = {};
	szBmp24[0] = 'B';
	szBmp24[1] = 'M';
	sirWriteU32LE( szBmp24 + 2, ( uint32_t )sizeof( szBmp24 ) );
	sirWriteU32LE( szBmp24 + 10, 54u );
	sirWriteU32LE( szBmp24 + 14, 40u );
	sirWriteU32LE( szBmp24 + 18, 3u );
	sirWriteU32LE( szBmp24 + 22, 2u );
	sirWriteU16LE( szBmp24 + 26, 1u );
	sirWriteU16LE( szBmp24 + 28, 24u );
	sirWriteU32LE( szBmp24 + 30, 0u );
	// [ES] Fila 0 (inferior): rojo, verde, azul en BGR + 3 bytes padding.
	// [EN] Row 0 (bottom): red, green, blue in BGR + 3 padding bytes.
	szBmp24[54 + 0] = 0;   szBmp24[54 + 1] = 0;   szBmp24[54 + 2] = 255;
	szBmp24[54 + 3] = 0;   szBmp24[54 + 4] = 255; szBmp24[54 + 5] = 0;
	szBmp24[54 + 6] = 255; szBmp24[54 + 7] = 0;   szBmp24[54 + 8] = 0;
	// [ES] Fila 1 (superior): blanco en (0,1). / [EN] Row 1 (top): white at (0,1).
	szBmp24[54 + 12] = 200; szBmp24[54 + 13] = 150; szBmp24[54 + 14] = 100;

	uint8_t szOut[64] = {};
	sirTextureInfo_t info = {};
	assert( sirTextureLoadMemory( szBmp24, sizeof( szBmp24 ), szOut, sizeof( szOut ), &info ) == SIR_TEX_OK );
	assert( info.eFormat == SIR_TEX_FORMAT_BMP && info.nWidth == 3u && info.nHeight == 2u && info.nSourceBitsPerPixel == 24u );
	assert( info.nBytesWritten == 24u );
	assert( szOut[0] == 255 && szOut[1] == 0 && szOut[2] == 0 && szOut[3] == 255 );
	assert( szOut[4] == 0 && szOut[5] == 255 && szOut[6] == 0 && szOut[7] == 255 );
	assert( szOut[8] == 0 && szOut[9] == 0 && szOut[10] == 255 && szOut[11] == 255 );
	assert( szOut[12] == 100 && szOut[13] == 150 && szOut[14] == 200 && szOut[15] == 255 );

	// [ES] 2. BMP 32-bit top-down (height = -2) de 1x2: fila 0 del archivo debe ir a fila 1 de salida (OpenGL).
	// [EN] 2. 1x2 top-down 32-bit BMP (height = -2): file row 0 must land in output row 1 (OpenGL bottom-left origin).
	uint8_t szBmp32[54 + 8] = {};
	szBmp32[0] = 'B';
	szBmp32[1] = 'M';
	sirWriteU32LE( szBmp32 + 2, ( uint32_t )sizeof( szBmp32 ) );
	sirWriteU32LE( szBmp32 + 10, 54u );
	sirWriteU32LE( szBmp32 + 14, 40u );
	sirWriteU32LE( szBmp32 + 18, 1u );
	sirWriteU32LE( szBmp32 + 22, ( uint32_t )( -2 ) );
	sirWriteU16LE( szBmp32 + 26, 1u );
	sirWriteU16LE( szBmp32 + 28, 32u );
	// Top row (file row 0) = BGRA(10, 20, 30, 128), Bottom row (file row 1) = BGRA(40, 50, 60, 200)
	szBmp32[54 + 0] = 10; szBmp32[54 + 1] = 20; szBmp32[54 + 2] = 30; szBmp32[54 + 3] = 128;
	szBmp32[54 + 4] = 40; szBmp32[54 + 5] = 50; szBmp32[54 + 6] = 60; szBmp32[54 + 7] = 200;
	assert( sirTextureLoadBmpMemory( szBmp32, sizeof( szBmp32 ), szOut, sizeof( szOut ), &info ) == SIR_TEX_OK );
	assert( info.nWidth == 1u && info.nHeight == 2u && info.nSourceBitsPerPixel == 32u );
	assert( szOut[0] == 60 && szOut[1] == 50 && szOut[2] == 40 && szOut[3] == 200 ); // bottom row
	assert( szOut[4] == 30 && szOut[5] == 20 && szOut[6] == 10 && szOut[7] == 128 ); // top row

	// [ES] 3. TGA 24-bit sin compresion (tipo 2, bottom-up) de 2x1 con 2 bytes de ID.
	// [EN] 3. 2x1 uncompressed 24-bit TGA (type 2, bottom-up) with 2-byte ID field.
	uint8_t szTgaRaw[18 + 2 + 6] = {};
	szTgaRaw[0] = 2u; // idLength
	szTgaRaw[2] = 2u; // uncompressed true-color
	sirWriteU16LE( szTgaRaw + 12, 2u );
	sirWriteU16LE( szTgaRaw + 14, 1u );
	szTgaRaw[16] = 24u;
	szTgaRaw[17] = 0x00u; // bottom-left
	szTgaRaw[20] = 11; szTgaRaw[21] = 22; szTgaRaw[22] = 33;
	szTgaRaw[23] = 44; szTgaRaw[24] = 55; szTgaRaw[25] = 66;
	assert( sirTextureLoadMemory( szTgaRaw, sizeof( szTgaRaw ), szOut, sizeof( szOut ), &info ) == SIR_TEX_OK );
	assert( info.eFormat == SIR_TEX_FORMAT_TGA && info.nWidth == 2u && info.nHeight == 1u );
	assert( szOut[0] == 33 && szOut[1] == 22 && szOut[2] == 11 && szOut[3] == 255 );
	assert( szOut[4] == 66 && szOut[5] == 55 && szOut[6] == 44 && szOut[7] == 255 );

	// [ES] 4. TGA 32-bit RLE (tipo 10, top-down) de 2x2: paquete RLE de 2 pixeles + paquete crudo de 2 pixeles.
	// [EN] 4. 2x2 RLE 32-bit TGA (type 10, top-down): 2-pixel RLE run + 2-pixel raw packet.
	uint8_t szTgaRle[18 + 1 + 4 + 1 + 8] = {};
	szTgaRle[2] = 10u; // RLE true-color
	sirWriteU16LE( szTgaRle + 12, 2u );
	sirWriteU16LE( szTgaRle + 14, 2u );
	szTgaRle[16] = 32u;
	szTgaRle[17] = 0x20u; // top-down
	// Packet 1 (top row): RLE count=2 (0x81), BGRA(1, 2, 3, 250)
	szTgaRle[18] = 0x81u;
	szTgaRle[19] = 1; szTgaRle[20] = 2; szTgaRle[21] = 3; szTgaRle[22] = 250;
	// Packet 2 (bottom row): Raw count=2 (0x01), BGRA(10, 20, 30, 255), BGRA(40, 50, 60, 127)
	szTgaRle[23] = 0x01u;
	szTgaRle[24] = 10; szTgaRle[25] = 20; szTgaRle[26] = 30; szTgaRle[27] = 255;
	szTgaRle[28] = 40; szTgaRle[29] = 50; szTgaRle[30] = 60; szTgaRle[31] = 127;
	assert( sirTextureLoadTgaMemory( szTgaRle, sizeof( szTgaRle ), szOut, sizeof( szOut ), &info ) == SIR_TEX_OK );
	assert( info.nWidth == 2u && info.nHeight == 2u && info.nBytesWritten == 16u );
	// Bottom row (output y=0)
	assert( szOut[0] == 30 && szOut[1] == 20 && szOut[2] == 10 && szOut[3] == 255 );
	assert( szOut[4] == 60 && szOut[5] == 50 && szOut[6] == 40 && szOut[7] == 127 );
	// Top row (output y=1)
	assert( szOut[8] == 3 && szOut[9] == 2 && szOut[10] == 1 && szOut[11] == 250 );
	assert( szOut[12] == 3 && szOut[13] == 2 && szOut[14] == 1 && szOut[15] == 250 );

	// [ES] 5. Casos negativos: buffer de salida insuficiente, compresion no soportada, archivo truncado y argumentos nulos.
	// [EN] 5. Negative cases: insufficient output capacity, unsupported compression, truncated data, and null arguments.
	assert( sirTextureLoadMemory( szBmp24, sizeof( szBmp24 ), szOut, 8u, &info ) == SIR_TEX_CAPACITY );
	assert( sirTextureLoadBmpMemory( szBmp24, 20u, szOut, sizeof( szOut ), &info ) == SIR_TEX_INVALID_FORMAT );
	assert( sirTextureLoadTgaMemory( szTgaRle, sizeof( szTgaRle ) - 3u, szOut, sizeof( szOut ), &info ) == SIR_TEX_INVALID_FORMAT );
	assert( sirTextureLoadMemory( nullptr, 0u, szOut, sizeof( szOut ), &info ) == SIR_TEX_INVALID_ARGUMENT );

	puts( "SIRTextureLoader bounded BMP/TGA tests passed" );
	return 0;
}
