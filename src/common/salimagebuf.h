// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salimagebuf.h
//
// Feature 537: the size of the memory for a picture, computed in 64 bits.
//
// The width and the height come from the header of a file, so they can be anything. In 32 bits
// 65536 x 16385 points of 4 bytes are 262144 bytes; a decoder told so is asked to write 4 GB there.
// Windows takes such sizes as 32-bit numbers: one that does not fit is refused, never cut.
//
// Header-only, no globals; saltests checks it.
//
//*****************************************************************************

// the row (aligned to 4 bytes, as DIBs and IWICImagingFactory::CreateBitmapFromMemory take it) and
// the whole buffer of 'width' x 'height' points of 'bitsPerPixel'; false = empty or over 32 bits,
// '*stride' and '*size' are 0 then
inline bool SalImageBufferSize(unsigned int width, unsigned int height, unsigned int bitsPerPixel,
                               unsigned int* stride, unsigned int* size)
{
    *stride = *size = 0;
    if (width == 0 || height == 0 || bitsPerPixel == 0)
        return false;
    // two 32-bit numbers: the product and the 31 always fit 64 bits
    unsigned long long row = ((unsigned long long)width * bitsPerPixel + 31) / 32 * 4;
    if (row > 0xFFFFFFFFull)
        return false;
    unsigned long long all = row * height;
    if (all > 0xFFFFFFFFull)
        return false;
    *stride = (unsigned int)row;
    *size = (unsigned int)all;
    return true;
}

// the bytes of the points alone, to be shown; the largest number when 64 bits are not enough
inline unsigned long long SalImageBytes(unsigned int width, unsigned int height, unsigned int bitsPerPixel)
{
    unsigned long long row = ((unsigned long long)width * bitsPerPixel + 7) / 8;
    if (height != 0 && row > 0xFFFFFFFFFFFFFFFFull / height)
        return 0xFFFFFFFFFFFFFFFFull;
    return row * height;
}

// the width a viewer computes with: at least 1, never negative as an int
inline int SalImageShownWidth(unsigned int width)
{
    return width == 0 ? 1 : (width > 0x7FFFFFFF ? 0x7FFFFFFF : (int)width);
}

// the height shown for a picture whose points are not square (resolutions in dots per inch, 0 = not
// known): at least 1 - a flat picture gave 0, a division by zero once it was turned - and never
// negative as an int
inline int SalImageShownHeight(unsigned int height, unsigned int horDpi, unsigned int verDpi)
{
    unsigned long long h = height;
    if (horDpi != 0 && verDpi != 0)
        h = h * horDpi / verDpi; // two 32-bit numbers
    return h == 0 ? 1 : (h > 0x7FFFFFFF ? 0x7FFFFFFF : (int)h);
}

// has the picture more than 'limit' megapixels (1024 * 1024 points)?
inline bool SalImageOverMegapixels(unsigned int width, unsigned int height, unsigned int limit)
{
    return (unsigned long long)width * height > (unsigned long long)limit * 1024 * 1024;
}
