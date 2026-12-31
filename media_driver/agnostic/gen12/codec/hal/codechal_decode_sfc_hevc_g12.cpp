/*
* Copyright (c) 2017-2023, Intel Corporation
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
//! \file     codechal_decode_sfc_hevc_g12.cpp
//! \brief    Implements the decode interface extension for CSC and scaling via SFC for HEVC decoder for G12+ platform.
//! \details  Downsampling in this case is supported by the SFC fixed function HW unit.
//!

#include "codechal_decode_sfc_hevc_g12.h"
#include "mos_os_cp_interface_specific.h"

CodechalHevcSfcStateG12::CodechalHevcSfcStateG12()
{
    CODECHAL_HW_FUNCTION_ENTER;
}

CodechalHevcSfcStateG12::~CodechalHevcSfcStateG12()
{
    CODECHAL_HW_FUNCTION_ENTER;

    // Free AVS Line Buffer
    if (m_resAvsLineBuffers)
    {
        for (int i = 0; i < m_numBuffersAllocated; i++)
        {
            m_osInterface->pfnFreeResource(m_osInterface, m_resAvsLineBuffers + i);
        }
        MOS_FreeMemory(m_resAvsLineBuffers);
        m_resAvsLineBuffers = nullptr;
    }
    // Free SFD Line Buffer
    if (m_resSfdLineBuffers)
    {
        for (int i = 0; i < m_numBuffersAllocated; i++)
        {
            m_osInterface->pfnFreeResource(m_osInterface, m_resSfdLineBuffers + i);
        }
        MOS_FreeMemory(m_resSfdLineBuffers);
        m_resSfdLineBuffers = nullptr;
    }
    // Free AVS Line Tile Buffer
    m_osInterface->pfnFreeResource(m_osInterface, &m_resAvsLineTileBuffer);
    // Free SFD Line Tile Buffer
    m_osInterface->pfnFreeResource(m_osInterface, &m_resSfdLineTileBuffer);
}

MOS_STATUS CodechalHevcSfcStateG12::AllocateResources()
{
    const uint64_t avsLineSize = ((uint64_t(m_inputFrameWidth) + 7) / 8) * 6 * MHW_SFC_CACHELINE_SIZE;
    const uint64_t sfdLineSize = ((uint64_t(m_outputSurfaceRegion.m_width) + 9) / 10) * MHW_SFC_CACHELINE_SIZE;
    const uint64_t avsTileSize = ((uint64_t(m_inputFrameHeight) + 7) / 8) * 6 * MHW_SFC_CACHELINE_SIZE * 2;
    const uint64_t sfdTileSize = sfdLineSize * 2;
    if (m_numPipe <= 0 || !avsLineSize || !sfdLineSize || !avsTileSize ||
        avsLineSize > INT32_MAX - 4095 || sfdLineSize > INT32_MAX - 4095 ||
        avsTileSize > INT32_MAX - 4095 || sfdTileSize > INT32_MAX - 4095)
    {
        return MOS_STATUS_INVALID_PARAMETER;
    }

    if (m_numBuffersAllocated < m_numPipe ||
        m_avsLineBufferSize < avsLineSize || m_sfdLineBufferSize < sfdLineSize ||
        m_avsLineTileBufferSize < avsTileSize || m_sfdLineTileBufferSize < sfdTileSize)
    {
        // Keep the current set usable until every replacement has been allocated.
        const int numBuffers = MOS_MAX(m_numBuffersAllocated, m_numPipe);
        const uint32_t avsBytes = MOS_MAX(m_avsLineBufferSize, uint32_t(avsLineSize));
        const uint32_t sfdBytes = MOS_MAX(m_sfdLineBufferSize, uint32_t(sfdLineSize));
        const uint32_t avsTileBytes = MOS_MAX(m_avsLineTileBufferSize, uint32_t(avsTileSize));
        const uint32_t sfdTileBytes = MOS_MAX(m_sfdLineTileBufferSize, uint32_t(sfdTileSize));
        MOS_RESOURCE *avsBuffers = (MOS_RESOURCE *)MOS_AllocAndZeroMemory(sizeof(MOS_RESOURCE) * numBuffers);
        MOS_RESOURCE *sfdBuffers = (MOS_RESOURCE *)MOS_AllocAndZeroMemory(sizeof(MOS_RESOURCE) * numBuffers);
        MOS_RESOURCE avsTile = {};
        MOS_RESOURCE sfdTile = {};
        auto freeResource = [&](MOS_RESOURCE *resource)
        {
            m_osInterface->pfnFreeResource(m_osInterface, resource);
            // A failed BO allocation can leave its GMM description live.
            if (resource->pGmmResInfo)
            {
                auto gmmContext = m_osInterface->pfnGetGmmClientContext(m_osInterface);
                if (gmmContext)
                {
                    gmmContext->DestroyResInfoObject(resource->pGmmResInfo);
                }
                resource->pGmmResInfo = nullptr;
            }
        };
        auto freeBuffers = [&](MOS_RESOURCE *buffers, int count)
        {
            if (buffers)
            {
                for (int i = 0; i < count; ++i)
                {
                    freeResource(buffers + i);
                }
                MOS_FreeMemory(buffers);
            }
        };
        auto cleanup = [&]()
        {
            freeBuffers(avsBuffers, numBuffers);
            freeBuffers(sfdBuffers, numBuffers);
            freeResource(&avsTile);
            freeResource(&sfdTile);
        };
        if (!avsBuffers || !sfdBuffers)
        {
            cleanup();
            return MOS_STATUS_NO_SPACE;
        }
        MOS_ALLOC_GFXRES_PARAMS allocParams = {};
        allocParams.Type = MOS_GFXRES_BUFFER;
        allocParams.TileType = MOS_TILE_LINEAR;
        allocParams.Format = Format_Buffer;
        auto allocate = [&](MOS_RESOURCE *resource, uint32_t bytes, const char *name)
        {
            allocParams.dwBytes = bytes;
            allocParams.pBufName = name;
            return m_osInterface->pfnAllocateResource(m_osInterface, &allocParams, resource);
        };
        MOS_STATUS status = MOS_STATUS_SUCCESS;
        for (int i = 0; i < numBuffers && status == MOS_STATUS_SUCCESS; ++i)
        {
            status = allocate(avsBuffers + i, avsBytes, "SfcAvsLineBuffer");
            if (status == MOS_STATUS_SUCCESS)
            {
                status = allocate(sfdBuffers + i, sfdBytes, "SfcSfdLineBuffer");
            }
        }
        if (status == MOS_STATUS_SUCCESS)
        {
            status = allocate(&avsTile, avsTileBytes, "SfcAvsLineTileBuffer");
        }
        if (status == MOS_STATUS_SUCCESS)
        {
            status = allocate(&sfdTile, sfdTileBytes, "SfcSfdLineTileBuffer");
        }
        if (status != MOS_STATUS_SUCCESS)
        {
            cleanup();
            return status;
        }
        freeBuffers(m_resAvsLineBuffers, m_numBuffersAllocated);
        freeBuffers(m_resSfdLineBuffers, m_numBuffersAllocated);
        m_osInterface->pfnFreeResource(m_osInterface, &m_resAvsLineTileBuffer);
        m_osInterface->pfnFreeResource(m_osInterface, &m_resSfdLineTileBuffer);
        m_resAvsLineBuffers = avsBuffers;
        m_resSfdLineBuffers = sfdBuffers;
        m_resAvsLineTileBuffer = avsTile;
        m_resSfdLineTileBuffer = sfdTile;
        m_numBuffersAllocated = numBuffers;
        m_avsLineBufferSize = avsBytes;
        m_sfdLineBufferSize = sfdBytes;
        m_avsLineTileBufferSize = avsTileBytes;
        m_sfdLineTileBufferSize = sfdTileBytes;
    }

    //Initialize AVS parameters, try to do once
    if (m_scaling && !m_avsParams.piYCoefsX)
    {
        m_avsParams.Format = Format_None;
        m_avsParams.fScaleX = 0.0F;
        m_avsParams.fScaleY = 0.0F;
        m_avsParams.piYCoefsX = nullptr;

        uint32_t ycoeffTableSize = POLYPHASE_Y_COEFFICIENT_TABLE_SIZE_G9;
        uint32_t uvcoeffTableSize = POLYPHASE_UV_COEFFICIENT_TABLE_SIZE_G9;

        int32_t size = (ycoeffTableSize + uvcoeffTableSize) * 2;

        uint8_t *ptr = (uint8_t*)MOS_AllocAndZeroMemory(size);
        CODECHAL_DECODE_CHK_NULL_RETURN(ptr);

        m_avsParams.piYCoefsX = (int32_t *)ptr;

        ptr += ycoeffTableSize;
        m_avsParams.piUVCoefsX = (int32_t *)ptr;

        ptr += uvcoeffTableSize;
        m_avsParams.piYCoefsY = (int32_t *)ptr;

        ptr += ycoeffTableSize;
        m_avsParams.piUVCoefsY = (int32_t *)ptr;
    }

    return MOS_STATUS_SUCCESS;
}

MOS_STATUS CodechalHevcSfcStateG12::CheckAndInitialize(
    DecodeProcessingParams             *decProcessingParams,
    PCODEC_HEVC_PIC_PARAMS              hevcPicParams,
    PCODECHAL_DECODE_SCALABILITY_STATE  scalabilityState,
    PMOS_SURFACE                        histogramSurface)
{
    MOS_STATUS eStatus = MOS_STATUS_SUCCESS;

    CODECHAL_HW_FUNCTION_ENTER;

    if (decProcessingParams)
    {
        if (IsSfcOutputSupported(decProcessingParams, MhwSfcInterfaceG12::SFC_PIPE_MODE_HCP))
        {
            m_sfcPipeOut        = true;
            m_hevcPicParams     = hevcPicParams;
            m_scalabilityState  = static_cast<PCODECHAL_DECODE_SCALABILITY_STATE_G12>(scalabilityState);
            m_histogramSurface  = histogramSurface;
            m_numPipe           = m_scalabilityState ? m_scalabilityState->ucScalablePipeNum : 1;

            // Set the input region as the HCP output frame region
            m_inputFrameWidth                                = m_hevcPicParams->PicWidthInMinCbsY << (m_hevcPicParams->log2_min_luma_coding_block_size_minus3 + 3);
            m_inputFrameHeight                               = m_hevcPicParams->PicHeightInMinCbsY << (m_hevcPicParams->log2_min_luma_coding_block_size_minus3 + 3);
            decProcessingParams->m_inputSurfaceRegion.m_x = 0;
            decProcessingParams->m_inputSurfaceRegion.m_y = 0;
            // Honor the region width from the setting of API instead of overriding.
            if (decProcessingParams->m_inputSurfaceRegion.m_width == 0 || decProcessingParams->m_inputSurfaceRegion.m_width > m_inputFrameWidth)
            {
                decProcessingParams->m_inputSurfaceRegion.m_width = m_inputFrameWidth;
            }
            // Honor the region height from the setting of API instead of overriding.
            if (decProcessingParams->m_inputSurfaceRegion.m_height == 0 || decProcessingParams->m_inputSurfaceRegion.m_height > m_inputFrameHeight)
            {
                decProcessingParams->m_inputSurfaceRegion.m_height = m_inputFrameHeight;
            }

            CODECHAL_HW_CHK_STATUS_RETURN(Initialize(decProcessingParams, MhwSfcInterfaceG12::SFC_PIPE_MODE_HCP));

            if(m_decoder)
            {
                m_decoder->SetVdSfcSupportedFlag(true);
            }
        }
        else
        {
            if(m_decoder)
            {
                m_decoder->SetVdSfcSupportedFlag(false);
            }
        }
    }

    return eStatus;
}

bool CodechalHevcSfcStateG12::IsSfcFormatSupported(
    MOS_FORMAT                  inputFormat,
    MOS_FORMAT                  outputFormat)
{
    if ((inputFormat != Format_NV12) &&
        (inputFormat != Format_400P) &&
        (inputFormat != Format_IMC3) &&
        (inputFormat != Format_422H) &&
        (inputFormat != Format_444P) &&
        (inputFormat != Format_P010) &&
        (inputFormat != Format_YUY2) &&
        (inputFormat != Format_AYUV) &&
        (inputFormat != Format_Y210) &&
        (inputFormat != Format_Y410) &&
        (inputFormat != Format_P016) &&
        (inputFormat != Format_Y216) &&
        (inputFormat != Format_Y416))
    {
        CODECHAL_DECODE_ASSERTMESSAGE("Unsupported Input Format '0x%08x' for SFC.", inputFormat);
        return false;
    }

    if ((outputFormat != Format_A8R8G8B8) &&
        (outputFormat != Format_NV12) &&
        (outputFormat != Format_P010) &&
        (outputFormat != Format_YUY2) &&
        (outputFormat != Format_AYUV) &&
        (outputFormat != Format_P016) &&
        (outputFormat != Format_Y210) &&
        (outputFormat != Format_Y216) &&
        (outputFormat != Format_Y410) &&
        (outputFormat != Format_Y416))
    {
        CODECHAL_DECODE_ASSERTMESSAGE("Unsupported Output Format '0x%08x' for SFC.", outputFormat);
        return false;
    }

    return true;
}

MOS_STATUS CodechalHevcSfcStateG12::UpdateInputInfo(
    PMHW_SFC_STATE_PARAMS   sfcStateParams)
{
    MOS_STATUS eStatus = MOS_STATUS_SUCCESS;

    CODECHAL_HW_FUNCTION_ENTER;

    CODECHAL_HW_CHK_NULL_RETURN(m_hevcPicParams);
    CODECHAL_HW_CHK_NULL_RETURN(sfcStateParams);

    PMHW_SFC_STATE_PARAMS_G12 sfcStateParamsG12 = static_cast<PMHW_SFC_STATE_PARAMS_G12>(sfcStateParams);

    uint32_t  lcuSize = 1 << (m_hevcPicParams->log2_diff_max_min_luma_coding_block_size +
        m_hevcPicParams->log2_min_luma_coding_block_size_minus3 + 3);

    sfcStateParamsG12->sfcPipeMode                = MhwSfcInterfaceG12::SFC_PIPE_MODE_HCP;
    sfcStateParamsG12->dwAVSFilterMode            = MEDIASTATE_SFC_AVS_FILTER_8x8;
    sfcStateParamsG12->dwVDVEInputOrderingMode    = (16 == lcuSize) ? MhwSfcInterfaceG12::LCU_16_16_HEVC : 
        (32 == lcuSize) ? MhwSfcInterfaceG12::LCU_32_32_HEVC : MhwSfcInterfaceG12::LCU_64_64_HEVC;
    sfcStateParamsG12->dwInputChromaSubSampling   = (HCP_CHROMA_FORMAT_YUV444 == m_hevcPicParams->chroma_format_idc) ? 4 : m_hevcPicParams->chroma_format_idc;
    sfcStateParamsG12->dwInputFrameWidth          = m_inputFrameWidth;
    sfcStateParamsG12->dwInputFrameHeight         = m_inputFrameHeight;
    if (m_sfcOutputSurface->Format == Format_NV12 ||
        m_sfcOutputSurface->Format == Format_P010 ||
        m_sfcOutputSurface->Format == Format_P016)
    {
        sfcStateParams->dwChromaDownSamplingHorizontalCoef = (m_chromaSiting & MHW_CHROMA_SITING_HORZ_CENTER) ? MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_4_OVER_8 : ((m_chromaSiting & MHW_CHROMA_SITING_HORZ_RIGHT) ? MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_8_OVER_8 : MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_0_OVER_8);
        sfcStateParams->dwChromaDownSamplingVerticalCoef = (m_chromaSiting & MHW_CHROMA_SITING_VERT_CENTER) ? MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_4_OVER_8 : ((m_chromaSiting & MHW_CHROMA_SITING_VERT_BOTTOM) ? MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_8_OVER_8 : MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_0_OVER_8);
    }
    else if (m_sfcOutputSurface->Format == Format_YUY2 ||
        m_sfcOutputSurface->Format == Format_Y210 ||
        m_sfcOutputSurface->Format == Format_Y216)
    {
        sfcStateParams->dwChromaDownSamplingHorizontalCoef = (m_chromaSiting & MHW_CHROMA_SITING_HORZ_CENTER) ? MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_4_OVER_8 : ((m_chromaSiting & MHW_CHROMA_SITING_HORZ_RIGHT) ? MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_8_OVER_8 : MEDIASTATE_SFC_CHROMA_DOWNSAMPLING_COEF_0_OVER_8);
        sfcStateParams->dwChromaDownSamplingVerticalCoef = 0;
    }
    else
    {
        sfcStateParamsG12->dwChromaDownSamplingHorizontalCoef = 0;
        sfcStateParamsG12->dwChromaDownSamplingVerticalCoef = 0;
    }

    sfcStateParamsG12->inputBitDepth              = 0;
    if (m_inputSurface)
    {
        if (m_inputSurface->Format == Format_P010 ||
            m_inputSurface->Format == Format_Y210 ||
            m_inputSurface->Format == Format_Y410)
        {
            sfcStateParamsG12->inputBitDepth = 1;
        }
        else if (m_inputSurface->Format == Format_P016 ||
                 m_inputSurface->Format == Format_Y216 ||
                 m_inputSurface->Format == Format_Y416)
        {
            sfcStateParamsG12->inputBitDepth = 2;
        }
    }

    // Scalability parameters
    if (CodecHalDecodeScalabilityIsScalableMode(m_scalabilityState))
    {
        CODECHAL_DECODE_SFC_SCALABILITY_PARAMS  sfcScalaParams;

        MOS_ZeroMemory(&sfcScalaParams, sizeof(sfcScalaParams));
        CODECHAL_HW_CHK_STATUS_RETURN(CodecHalDecodeScalability_SetSfcState(
            m_scalabilityState,
            m_hevcPicParams,
            &m_inputSurfaceRegion,
            &m_outputSurfaceRegion,
            &sfcScalaParams));
        sfcStateParamsG12->engineMode   = sfcScalaParams.engineMode;
        sfcStateParamsG12->tileType     = sfcScalaParams.tileType;
        sfcStateParamsG12->srcStartX    = sfcScalaParams.srcStartX;
        sfcStateParamsG12->srcEndX      = sfcScalaParams.srcEndX;
        sfcStateParamsG12->dstStartX    = sfcScalaParams.dstStartX;
        sfcStateParamsG12->dstEndX      = sfcScalaParams.dstEndX;
        
        if (m_scalabilityState->bIsRtMode)
        {
            m_curPipe = m_scalabilityState->u8RtCurPipe;
        }
        else if (CodecHalDecodeScalabilityIsBEPhaseG12(m_scalabilityState))
        {
            m_curPipe = m_scalabilityState->HcpDecPhase - CODECHAL_HCP_DECODE_PHASE_BE0;
        }
        else
        {
            m_curPipe = 0;
        }        
    }

    // Histogram stream out
    sfcStateParamsG12->histogramSurface = m_histogramSurface;

    return eStatus;
}

MOS_STATUS CodechalHevcSfcStateG12::AddSfcCommands(
    PMOS_COMMAND_BUFFER             cmdBuffer)
{
    MOS_STATUS eStatus = MOS_STATUS_SUCCESS;

    MEDIA_WA_TABLE *m_waTable = m_osInterface->pfnGetWaTable(m_osInterface);
    MHW_CHK_NULL_RETURN(m_waTable);

    CODECHAL_HW_FUNCTION_ENTER;

    CODECHAL_HW_CHK_NULL_RETURN(cmdBuffer);

    if (m_sfcPipeOut == false)
    {
        return eStatus;
    }

    MHW_SFC_LOCK_PARAMS sfcLockParams;
    MOS_ZeroMemory(&sfcLockParams, sizeof(sfcLockParams));

    sfcLockParams.sfcPipeMode = m_sfcPipeMode;
    sfcLockParams.bOutputToMemory = ((MhwSfcInterface::SFC_PIPE_MODE_VEBOX != m_sfcPipeMode) && !m_jpegInUse);

    MHW_SFC_STATE_PARAMS_G12 sfcStateParams;
    MOS_ZeroMemory(&sfcStateParams, sizeof(sfcStateParams));
    MHW_SFC_OUT_SURFACE_PARAMS sfcOutSurfaceParams;
    MOS_ZeroMemory(&sfcOutSurfaceParams, sizeof(sfcOutSurfaceParams));
    CODECHAL_HW_CHK_STATUS_RETURN(SetSfcStateParams(&sfcStateParams, &sfcOutSurfaceParams));

    CODECHAL_HW_CHK_STATUS_RETURN(m_sfcInterface->AddSfcLock(cmdBuffer, &sfcLockParams));
    //insert 2 dummy VD_CONTROL_STATE packets with data=0 after every HCP_SFC_LOCK
    if (MEDIA_IS_WA(m_waTable, Wa_14010222001))
    {
        MHW_MI_VD_CONTROL_STATE_PARAMS vdCtrlParam;
        MOS_ZeroMemory(&vdCtrlParam, sizeof(MHW_MI_VD_CONTROL_STATE_PARAMS));
        for (int i = 0; i < 2; i++)
        {
            CODECHAL_HW_CHK_STATUS_RETURN(static_cast<MhwMiInterfaceG12 *>(m_miInterface)->AddMiVdControlStateCmd(cmdBuffer, &vdCtrlParam));
        }
    }
    CODECHAL_HW_CHK_STATUS_RETURN(m_sfcInterface->AddSfcState(cmdBuffer, &sfcStateParams, &sfcOutSurfaceParams));

    if (m_scaling)
    {
        CODECHAL_HW_CHK_STATUS_RETURN(SetSfcAvsStateParams());
        CODECHAL_HW_CHK_STATUS_RETURN(m_sfcInterface->AddSfcAvsState(cmdBuffer, &m_avsState));
        CODECHAL_HW_CHK_STATUS_RETURN(m_sfcInterface->AddSfcAvsLumaTable(cmdBuffer, &m_lumaTable));
        CODECHAL_HW_CHK_STATUS_RETURN(m_sfcInterface->AddSfcAvsChromaTable(cmdBuffer, &m_chromaTable));
    }

    if (m_csc)
    {
        MHW_SFC_IEF_STATE_PARAMS sfcIefStateParams;
        MOS_ZeroMemory(&sfcIefStateParams, sizeof(sfcIefStateParams));
        CODECHAL_HW_CHK_STATUS_RETURN(SetSfcIefStateParams(&sfcIefStateParams));
        CODECHAL_HW_CHK_STATUS_RETURN(m_sfcInterface->AddSfcIefState(cmdBuffer, &sfcIefStateParams));
    }

    CODECHAL_HW_CHK_STATUS_RETURN(m_sfcInterface->AddSfcFrameStart(cmdBuffer, m_sfcPipeMode));

    return eStatus;
}

MOS_STATUS CodechalHevcSfcStateG12::SetSfcStateParams(
    PMHW_SFC_STATE_PARAMS               sfcStateParams,
    PMHW_SFC_OUT_SURFACE_PARAMS         outSurfaceParams)
{
    MOS_STATUS eStatus = MOS_STATUS_SUCCESS;

    CODECHAL_HW_FUNCTION_ENTER;

    CODECHAL_HW_CHK_STATUS_RETURN(CodechalSfcState::SetSfcStateParams(sfcStateParams, outSurfaceParams));

    PMHW_SFC_STATE_PARAMS_G12 sfcStateParamsG12 = static_cast<PMHW_SFC_STATE_PARAMS_G12>(sfcStateParams);
    sfcStateParamsG12->pOsResAVSLineBuffer = m_resAvsLineBuffers + m_curPipe;
    sfcStateParamsG12->resSfdLineBuffer = m_resSfdLineBuffers + m_curPipe;
    sfcStateParamsG12->resAvsLineTileBuffer = &m_resAvsLineTileBuffer;
    sfcStateParamsG12->resSfdLineTileBuffer = &m_resSfdLineTileBuffer;

    // Force output frame size same as output region size
    sfcStateParamsG12->dwOutputFrameWidth = sfcStateParamsG12->dwScaledRegionWidth;
    sfcStateParamsG12->dwOutputFrameHeight = sfcStateParamsG12->dwScaledRegionHeight;

    if (m_mmcEnabled)
    {
        MOS_MEMCOMP_STATE mmcMode   = MOS_MEMCOMP_DISABLED;
        CODECHAL_HW_CHK_STATUS_RETURN(m_osInterface->pfnGetMemoryCompressionMode(m_osInterface, &m_sfcOutputSurface->OsResource, &mmcMode));
        sfcStateParams->bMMCEnable  = (mmcMode != MOS_MEMCOMP_DISABLED) ? true : false;
        sfcStateParams->MMCMode     = (mmcMode == MOS_MEMCOMP_RC) ? MOS_MMC_RC : MOS_MMC_MC;
        CODECHAL_HW_CHK_STATUS_RETURN(m_osInterface->pfnGetMemoryCompressionFormat(
            m_osInterface, &m_sfcOutputSurface->OsResource, &outSurfaceParams->dwCompressionFormat));
    }

    return eStatus;
}

MOS_STATUS CodechalHevcSfcStateG12::SetSfcAvsStateParams()
{
    CODECHAL_HW_FUNCTION_ENTER;

    CODECHAL_HW_CHK_STATUS_RETURN(CodechalSfcState::SetSfcAvsStateParams());

    PMHW_SFC_AVS_STATE mhwSfcAvsState = &m_avsState;

    if (HCP_CHROMA_FORMAT_YUV444 == m_hevcPicParams->chroma_format_idc) // 444
    {
        mhwSfcAvsState->dwInputHorizontalSiting = 0;
        mhwSfcAvsState->dwInputVerticalSitting = 0;
    }
    else if (HCP_CHROMA_FORMAT_YUV422 == m_hevcPicParams->chroma_format_idc) // 422
    {
        mhwSfcAvsState->dwInputHorizontalSiting = (m_chromaSiting & MHW_CHROMA_SITING_HORZ_CENTER) ? SFC_AVS_INPUT_SITING_COEF_4_OVER_8 : ((m_chromaSiting & MHW_CHROMA_SITING_HORZ_RIGHT) ? SFC_AVS_INPUT_SITING_COEF_8_OVER_8 : SFC_AVS_INPUT_SITING_COEF_0_OVER_8);
        mhwSfcAvsState->dwInputVerticalSitting = 0;
    }
    else // 420
    {
        mhwSfcAvsState->dwInputHorizontalSiting = (m_chromaSiting & MHW_CHROMA_SITING_HORZ_CENTER) ? SFC_AVS_INPUT_SITING_COEF_4_OVER_8 : ((m_chromaSiting & MHW_CHROMA_SITING_HORZ_RIGHT) ? SFC_AVS_INPUT_SITING_COEF_8_OVER_8 : SFC_AVS_INPUT_SITING_COEF_0_OVER_8);
        mhwSfcAvsState->dwInputVerticalSitting = (m_chromaSiting & MHW_CHROMA_SITING_VERT_CENTER) ? SFC_AVS_INPUT_SITING_COEF_4_OVER_8 : ((m_chromaSiting & MHW_CHROMA_SITING_VERT_BOTTOM) ? SFC_AVS_INPUT_SITING_COEF_8_OVER_8 : SFC_AVS_INPUT_SITING_COEF_0_OVER_8);
    }

    return MOS_STATUS_SUCCESS;
}
