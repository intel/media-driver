/*
* Copyright (c) 2017, Intel Corporation
*
* Permission is hereby granted, free of charge, to any person obtaining a
* copy of this software and associated documentation files (the "Software"),
* to deal in the Software without restriction, including without limitation
* the rights to use, copy, modify, merge, publish, distribute, sublicense,
* and/or sell copies of the Software, and to permit persons to whom the
* Software is furnished to do so, subject to the following conditions:
*
* The above copyright notice and this permission notice shall be included
* in all copies or substantial portions of the Software.
*
* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
* OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
* FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
* THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR
* OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
* ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
* OTHER DEALINGS IN THE SOFTWARE.
*/
//!
//! \file     codec_def_decode_jpeg.h
//! \brief    Defines decode JPEG types and macros shared by CodecHal, MHW, and DDI layer
//! \details  Applies to JPEG decode only. Should not contain any DDI specific code.
//!
#ifndef __CODEC_DEF_DECODE_JPEG_H__
#define __CODEC_DEF_DECODE_JPEG_H__

#include "codec_def_common_jpeg.h"
#include "media_defs.h"
#define CODEC_DECODE_JPEG_BLOCK_SIZE 8
//!
//! \enum CodecDecodeJpegRotationType
//! \brief JPEG Rotation Types
//!
enum CodecDecodeJpegRotationType
{
    jpegRotation0       = 0,    //!< Rotation of 0 digree
    jpegRotation90      = 1,    //!< Rotation of 90 digrees
    jpegRotation270     = 2,    //!< Rotation of 270 digrees
    jpegRotation180     = 3,    //!< Rotation of 180 digrees
};

//!
//! \struct CodecDecodeJpegImageLayout
//! \brief Information pertaining to the output of the decode render target
//!
struct CodecDecodeJpegImageLayout
{
    uint32_t       m_componentDataOffset[jpegNumComponent];       //!< The offset within the decode render target for YUV components (Y/U/V/A)
    uint32_t       m_pitch;                                       //!< Pitch of the decode render target
};

//!
//! JPEG Scan Parameter
//! \brief JPEG Scan Parameter
//! Note: Some DDIs treat scans as slices
//!
struct CodecDecodeJpegScanParameter
{
    struct
    {
        uint16_t              NumComponents;                         //!<  Number of components
        uint8_t               ComponentSelector[jpegNumComponent];   //!<  Component selector
        uint8_t               DcHuffTblSelector[jpegNumComponent];   //!<  DC Huffman table selector
        uint8_t               AcHuffTblSelector[jpegNumComponent];   //!<  AC Huffman table selector
        uint16_t              RestartInterval;                       //!<  Indicate restart interval
        uint32_t              MCUCount;                              //!<  MCU count
        uint16_t              ScanHoriPosition;                      //!<  Scan horizontal position
        uint16_t              ScanVertPosition;                      //!<  Scan vertical position
        uint32_t              DataOffset;                            //!<  Data offset
        uint32_t              DataLength;                            //!<  Data length
    }ScanHeader[jpegNumComponent];

    uint16_t              NumScans;
};

typedef struct tagJPEG_DECODE_QUERY_STATUS
{
    uint32_t StatusReportFeedbackNumber;
    uint8_t  bStatus;
    uint8_t  reserved8bits;
    uint16_t reserved16bits;
} JPEG_DECODE_QUERY_STATUS, *PJPEG_DECODE_QUERY_STATUS;

inline bool CodecDecodeJpegScanParamsValid(
    const CodecDecodeJpegPicParams &picture, const CodecDecodeJpegScanParameter &scans)
{
    if (picture.m_frameWidth == 0 || picture.m_frameHeight == 0 ||
        (picture.m_numCompInFrame != 1 && picture.m_numCompInFrame != 3) ||
        scans.NumScans == 0 || scans.NumScans > jpegNumComponent)
    {
        return false;
    }
    uint32_t horizontal[jpegNumComponent] = {1, 1, 1};
    uint32_t vertical[jpegNumComponent]   = {1, 1, 1};
    switch (picture.m_chromaType)
    {
    case jpegYUV400:
        if (picture.m_numCompInFrame != 1) return false;
        break;
    case jpegYUV420: horizontal[0] = 2; vertical[0] = 2; break;
    case jpegYUV422H2Y: horizontal[0] = 2; break;
    case jpegYUV422V2Y: vertical[0] = 2; break;
    case jpegYUV411: horizontal[0] = 4; break;
    case jpegYUV422H4Y:
        horizontal[0] = 2;
        vertical[0] = vertical[1] = vertical[2] = 2;
        break;
    case jpegYUV422V4Y:
        horizontal[0] = horizontal[1] = horizontal[2] = 2;
        vertical[0] = 2;
        break;
    case jpegYUV444:
    case jpegRGB:
    case jpegBGR: break;
    default: return false;
    }
    if (picture.m_chromaType != jpegYUV400 && picture.m_numCompInFrame != 3)
    {
        return false;
    }
    for (uint32_t i = 0; i < picture.m_numCompInFrame; ++i)
    {
        for (uint32_t j = 0; j < i; ++j)
        {
            if (picture.m_componentIdentifier[i] == picture.m_componentIdentifier[j]) return false;
        }
    }
    uint32_t maxHorizontal = horizontal[0];
    uint32_t maxVertical   = vertical[0];
    for (uint32_t i = 0; i < scans.NumScans; ++i)
    {
        const auto &scan = scans.ScanHeader[i];
        if (scan.NumComponents == 0 || scan.NumComponents > picture.m_numCompInFrame ||
            scan.ScanHoriPosition > 0x1fff || scan.ScanVertPosition > 0x1fff ||
            scan.ScanHoriPosition >= picture.m_frameWidth || scan.ScanVertPosition >= picture.m_frameHeight ||
            scan.MCUCount == 0 || scan.MCUCount > 0x3ffffff)
        {
            return false;
        }
        uint32_t componentIndex = 0;
        uint32_t selected = 0;
        for (uint32_t j = 0; j < scan.NumComponents; ++j)
        {
            uint32_t index = 0;
            while (index < picture.m_numCompInFrame &&
                   picture.m_componentIdentifier[index] != scan.ComponentSelector[j]) ++index;
            if (index == picture.m_numCompInFrame || (selected & (1u << index))) return false;
            selected |= 1u << index;
            componentIndex = index;
        }
        // A single-component scan counts component blocks rather than interleaved MCUs.
        uint32_t denominatorX = maxHorizontal * CODEC_DECODE_JPEG_BLOCK_SIZE;
        uint32_t denominatorY = maxVertical * CODEC_DECODE_JPEG_BLOCK_SIZE;
        uint64_t width  = picture.m_frameWidth;
        uint64_t height = picture.m_frameHeight;
        if (scan.NumComponents == 1)
        {
            width  *= horizontal[componentIndex];
            height *= vertical[componentIndex];
        }
        uint64_t columns = (width + denominatorX - 1) / denominatorX;
        uint64_t rows    = (height + denominatorY - 1) / denominatorY;
        if (scan.MCUCount > columns * rows) return false;
    }
    return true;
}
#endif  // __CODEC_DEF_DECODE_JPEG_H__

