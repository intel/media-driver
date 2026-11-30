/*
* Copyright (c) 2020-2024, Intel Corporation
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
//! \file     sw_filter_handle.cpp
//! \brief    Factories for vp sw filter handle creation.
//!

#include "sw_filter_handle.h"

using namespace vp;
/****************************************************************************************************/
/*                                      SwFilterFeatureHandler                                      */
/****************************************************************************************************/

SwFilterFeatureHandler::SwFilterFeatureHandler(VpInterface& vpInterface, FeatureType type) : m_vpInterface(vpInterface), m_type(type)
{}

SwFilterFeatureHandler::~SwFilterFeatureHandler()
{}

bool SwFilterFeatureHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (isInputSurf && (uint32_t)surfIndex >= params.uSrcCount ||
        !isInputSurf && (uint32_t)surfIndex >= params.uDstCount)
    {
        // Invalid parameters.
        VP_PUBLIC_ASSERTMESSAGE("Surface index is bigger than surface count!");
        return false;
    }
    return true;
}

MOS_STATUS SwFilterFeatureHandler::CreateSwFilter(SwFilter*& swFilter, VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    swFilter = nullptr;
    if (!IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        // nullptr == swFilter means no such feature in params, which is also the valid case.
        return MOS_STATUS_SUCCESS;
    }
    swFilter = CreateSwFilter();
    VP_PUBLIC_CHK_NULL_RETURN(swFilter);
    MOS_STATUS status = swFilter->Configure(params, isInputSurf, surfIndex);
    if (MOS_FAILED(status))
    {
        Destory(swFilter);
        VP_PUBLIC_CHK_STATUS_RETURN(status);
    }
    return MOS_STATUS_SUCCESS;
}

bool SwFilterFeatureHandler::IsVeboxTypeHMode()
{
    VP_FUNC_CALL();
    bool veboxTypeH = false;
    if (m_vpInterface.GetHwInterface() &&
        m_vpInterface.GetHwInterface()->m_userFeatureControl)
    {
        auto userFeatureControl = m_vpInterface.GetHwInterface()->m_userFeatureControl;
        veboxTypeH              = userFeatureControl->IsVeboxTypeHMode();
    }
    return veboxTypeH;
}

bool SwFilterFeatureHandler::IsFeatureEnabled(VEBOX_SFC_PARAMS& params)
{
    VP_FUNC_CALL();

    return false;
}

MOS_STATUS SwFilterFeatureHandler::CreateSwFilter(SwFilter*& swFilter, VEBOX_SFC_PARAMS& params)
{
    VP_FUNC_CALL();

    swFilter = nullptr;
    if (!IsFeatureEnabled(params))
    {
        // nullptr == swFilter means no such feature in params, which is also the valid case.
        return MOS_STATUS_SUCCESS;
    }
    swFilter = CreateSwFilter();
    VP_PUBLIC_CHK_NULL_RETURN(swFilter);
    MOS_STATUS status = swFilter->Configure(params);
    if (MOS_FAILED(status))
    {
        Destory(swFilter);
        VP_PUBLIC_CHK_STATUS_RETURN(status);
    }
    return MOS_STATUS_SUCCESS;
}

/****************************************************************************************************/
/*                                      SwFilterCscHandler                                          */
/****************************************************************************************************/

SwFilterCscHandler::SwFilterCscHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeCsc),
    m_swFilterFactory(vpInterface)
{
}

SwFilterCscHandler::~SwFilterCscHandler()
{
}

bool SwFilterCscHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    if (isInputSurf && (SwFilterPipeType1To1 == pipeType || SwFilterPipeTypeNTo1 == pipeType) ||
        !isInputSurf && SwFilterPipeType1ToN == pipeType)
    {
        return true;
    }
    return false;
}

SwFilter* SwFilterCscHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilterCsc* swFilter = nullptr;
    swFilter = dynamic_cast<SwFilterCsc*>(m_swFilterFactory.Create());
    if (swFilter)
    {
        MOS_STATUS status = swFilter->SetFeatureType(FeatureTypeCsc);
        if (MOS_FAILED(status))
        {
            m_swFilterFactory.Destory(swFilter);
            return nullptr;
        }
        return swFilter;
    }
    return nullptr;
}

bool SwFilterCscHandler::IsFeatureEnabled(VEBOX_SFC_PARAMS& params)
{
    VP_FUNC_CALL();

    return true;
}

void SwFilterCscHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterCsc* filter = nullptr;
    filter = dynamic_cast<SwFilterCsc*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterRotMirHandler                                       */
/****************************************************************************************************/

SwFilterRotMirHandler::SwFilterRotMirHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeRotMir),
    m_swFilterFactory(vpInterface)
{}
SwFilterRotMirHandler::~SwFilterRotMirHandler()
{}

bool SwFilterRotMirHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    if (isInputSurf && (SwFilterPipeType1To1 == pipeType || SwFilterPipeTypeNTo1 == pipeType) ||
        !isInputSurf && SwFilterPipeType1ToN == pipeType)
    {
        return true;
    }
    return false;
}

SwFilter* SwFilterRotMirHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeRotMir);
    }

    return swFilter;
}

bool SwFilterRotMirHandler::IsFeatureEnabled(VEBOX_SFC_PARAMS& params)
{
    VP_FUNC_CALL();

    return true;
}

void SwFilterRotMirHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterRotMir* filter = nullptr;
    filter = dynamic_cast<SwFilterRotMir*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterScalingHandler                                      */
/****************************************************************************************************/

SwFilterScalingHandler::SwFilterScalingHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeScaling),
    m_swFilterFactory(vpInterface)
{}
SwFilterScalingHandler::~SwFilterScalingHandler()
{}

bool SwFilterScalingHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    if (isInputSurf && (SwFilterPipeType1To1 == pipeType || SwFilterPipeTypeNTo1 == pipeType) ||
        !isInputSurf && SwFilterPipeType1ToN == pipeType)
    {
        return true;
    }
    return false;
}

SwFilter* SwFilterScalingHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeScaling);
    }

    return swFilter;
}

bool SwFilterScalingHandler::IsFeatureEnabled(VEBOX_SFC_PARAMS& params)
{
    VP_FUNC_CALL();

    return true;
}

int SwFilterScalingHandler::GetPipeCountForProcessing(VP_PIPELINE_PARAMS& params)
{
    VP_FUNC_CALL();

    // For interlaced scaling field-to-interleave mode, need two submission for top field and bottom field,
    // thus we need 2 pipe to handle it.
    if (params.pSrc[0] && params.pSrc[0]->InterlacedScalingType == ISCALING_FIELD_TO_INTERLEAVED &&
        params.pSrc[0]->pBwdRef != nullptr)
    {
        return 2;
    }
    return 1;
}

MOS_STATUS SwFilterScalingHandler::UpdateParamsForProcessing(VP_PIPELINE_PARAMS& params, int index)
{
    VP_FUNC_CALL();

    // For second submission of field-to-interleaved mode, we will take second field as input surface,
    // second field is stored in pBwdRef.
    if (params.pSrc[0] && params.pSrc[0]->InterlacedScalingType == ISCALING_FIELD_TO_INTERLEAVED && index == 1)
    {
        if (index >= GetPipeCountForProcessing(params))
        {
            VP_PUBLIC_CHK_STATUS_RETURN(MOS_STATUS_INVALID_PARAMETER);
        }

        if (params.pSrc[0] && params.pSrc[0]->pBwdRef)
        {
            params.pSrc[0]->pBwdRef->ScalingMode = params.pSrc[0]->ScalingMode;
            params.pSrc[0]->pBwdRef->SurfType    = params.pSrc[0]->SurfType;
            params.pSrc[0]->pBwdRef->InterlacedScalingType = params.pSrc[0]->InterlacedScalingType;
            if (params.pSrc[0]->SampleType == SAMPLE_SINGLE_TOP_FIELD)
            {
                params.pSrc[0]->pBwdRef->SampleType = SAMPLE_SINGLE_BOTTOM_FIELD;
                params.pTarget[0]->SampleType       = SAMPLE_INTERLEAVED_EVEN_FIRST_TOP_FIELD;
            }
            else
            {
                params.pSrc[0]->pBwdRef->SampleType = SAMPLE_SINGLE_TOP_FIELD;
                params.pTarget[0]->SampleType       = SAMPLE_INTERLEAVED_ODD_FIRST_BOTTOM_FIELD;
            }
            if (params.pSrc[0]->pBwdRef->pDeinterlaceParams)
            {
                MOS_FreeMemAndSetNull(params.pSrc[0]->pBwdRef->pDeinterlaceParams);
            }
            params.pSrc[0] = params.pSrc[0]->pBwdRef;
        }
    }

    return MOS_STATUS_SUCCESS;
}

void SwFilterScalingHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterScaling* filter = nullptr;
    filter = dynamic_cast<SwFilterScaling*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterDnHandler                                      */
/****************************************************************************************************/

SwFilterDnHandler::SwFilterDnHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeDn),
    m_swFilterFactory(vpInterface)
{}
SwFilterDnHandler::~SwFilterDnHandler()
{}

bool SwFilterDnHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    PVPHAL_SURFACE vphalSurf = isInputSurf ? params.pSrc[surfIndex] : params.pTarget[surfIndex];
    if (!(vphalSurf                &&
        vphalSurf->pDenoiseParams &&
        (vphalSurf->pDenoiseParams->bEnableLuma || vphalSurf->pDenoiseParams->bEnableHVSDenoise)))
    {
        return false;
    }

    if (SwFilterFeatureHandler::IsVeboxTypeHMode())
    {
        VP_PUBLIC_WARNINGMESSAGE("Disable DN for veboxTypeH.");
        return false;
    }

    PVP_MHWINTERFACE hwInterface = m_vpInterface.GetHwInterface();
    // secure mode
    if (hwInterface->m_osInterface->osCpInterface &&
        (hwInterface->m_osInterface->osCpInterface->IsHMEnabled() 
            || hwInterface->m_osInterface->osCpInterface->IsIDMEnabled()))
    {
        VP_PUBLIC_NORMALMESSAGE("Dn is disabled in secure mode.");
        return false;
    }
    // clear mode
    else
    {
        auto userFeatureControl = hwInterface->m_userFeatureControl;
        if (userFeatureControl != nullptr)
        {
            bool disableDn = userFeatureControl->IsDisableDn();
            if (disableDn)
            {
                VP_PUBLIC_NORMALMESSAGE("Dn is disabled in clear mode.");
                return false;
            }
        }
       
    }

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    PVPHAL_SURFACE inputSurface = params.pSrc[surfIndex];

    if (inputSurface                               &&
        (inputSurface->Format == Format_A8R8G8B8   ||
        inputSurface->Format == Format_A16R16G16B16))
    {
        VP_PUBLIC_ASSERTMESSAGE("Unsupported Format '0x%08x' which DN will not supported", inputSurface->Format);
        return false;
    }

    // Disable VP features DN for resolution > 4K
    if (inputSurface &&
        (inputSurface->rcSrc.bottom > inputSurface->rcSrc.top + VPHAL_RNDR_4K_MAX_HEIGHT ||
         inputSurface->rcSrc.right > inputSurface->rcSrc.left + VPHAL_RNDR_4K_MAX_WIDTH))
    {
        VP_PUBLIC_NORMALMESSAGE("DN is disabled for 4K+ res");
        return false;
    }

    return true;
}

SwFilter* SwFilterDnHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeDn);
    }

    return swFilter;
}

void SwFilterDnHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterDenoise* filter = nullptr;
    filter = dynamic_cast<SwFilterDenoise*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterDiHandler                                           */
/****************************************************************************************************/

SwFilterDiHandler::SwFilterDiHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeDi),
    m_swFilterFactory(vpInterface)
{}
SwFilterDiHandler::~SwFilterDiHandler()
{}

bool SwFilterDiHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();
    PVPHAL_SURFACE vphalSurf = isInputSurf ? params.pSrc[surfIndex] : params.pTarget[surfIndex];
    if (!(vphalSurf && vphalSurf->pDeinterlaceParams))
    {
        return false;
    }

    if (SwFilterFeatureHandler::IsVeboxTypeHMode())
    {
        VP_PUBLIC_WARNINGMESSAGE("Disable Di for veboxTypeH.");
        return false;
    }

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    if (vphalSurf && vphalSurf->bQueryVariance &&
        vphalSurf->Format != Format_P010 &&
        vphalSurf->Format != Format_P016)
    {
        VP_PUBLIC_NORMALMESSAGE("Query Variance is enabled, but APG didn't support this feature yet");
    }

    if (vphalSurf->SampleType != SAMPLE_PROGRESSIVE)
    {
        return true;
    }
    else
    {
        VP_PUBLIC_NORMALMESSAGE("DI: pDeinterlaceParams != NULL and SampleType = SAMPLE_PROGRESSIVE, driver disable DI");
    }
    return false;
}

SwFilter* SwFilterDiHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeDi);
    }

    return swFilter;
}

void SwFilterDiHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterDeinterlace* filter = nullptr;
    filter = dynamic_cast<SwFilterDeinterlace*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterSteHandler                                      */
/****************************************************************************************************/

SwFilterSteHandler::SwFilterSteHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeSte),
    m_swFilterFactory(vpInterface)
{}
SwFilterSteHandler::~SwFilterSteHandler()
{}

bool SwFilterSteHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();
    PVPHAL_SURFACE vphalSurf = isInputSurf ? params.pSrc[surfIndex] : params.pTarget[surfIndex];
    if (!(vphalSurf && vphalSurf->pColorPipeParams    &&
        (vphalSurf->pColorPipeParams->bEnableSTE      ||
        vphalSurf->pColorPipeParams->bEnableSTD)))
    {
        return false;
    }

    if (SwFilterFeatureHandler::IsVeboxTypeHMode())
    {
        VP_PUBLIC_WARNINGMESSAGE("Disable Ste for veboxTypeH.");
        return false;
    }

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    return true;
}

SwFilter* SwFilterSteHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeSte);
    }

    return swFilter;
}

void SwFilterSteHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterSte* filter = nullptr;
    filter = dynamic_cast<SwFilterSte*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterTccHandler                                      */
/****************************************************************************************************/

SwFilterTccHandler::SwFilterTccHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeTcc),
    m_swFilterFactory(vpInterface)
{}
SwFilterTccHandler::~SwFilterTccHandler()
{}

bool SwFilterTccHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();
    PVPHAL_SURFACE vphalSurf = isInputSurf ? params.pSrc[surfIndex] : params.pTarget[surfIndex];
    if (!(vphalSurf                  &&
        vphalSurf->pColorPipeParams  &&
        vphalSurf->pColorPipeParams->bEnableTCC))
    {
        return false;
    }

    if (SwFilterFeatureHandler::IsVeboxTypeHMode())
    {
        VP_PUBLIC_WARNINGMESSAGE("Disable Tcc for veboxTypeH.");
        return false;
    }

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    return true;
}

SwFilter* SwFilterTccHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeTcc);
    }

    return swFilter;
}

void SwFilterTccHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterTcc* filter = nullptr;
    filter = dynamic_cast<SwFilterTcc*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterProcampHandler                                      */
/****************************************************************************************************/

SwFilterProcampHandler::SwFilterProcampHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeProcamp),
    m_swFilterFactory(vpInterface)
{}
SwFilterProcampHandler::~SwFilterProcampHandler()
{}

bool SwFilterProcampHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    PVPHAL_SURFACE vphalSurf = isInputSurf ? params.pSrc[surfIndex] : params.pTarget[surfIndex];
    if (!(vphalSurf                  &&
        vphalSurf->pProcampParams    &&
        vphalSurf->pProcampParams->bEnabled))
    {
        return false;
    }

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    if (!IS_RGB_FORMAT(vphalSurf->Format))
    {
        return true;
    }
    else
    {
        VP_PUBLIC_ASSERTMESSAGE("Procamp: input format is RGB format, driver disable Procamp");
    }

    return false;
}

SwFilter* SwFilterProcampHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeProcamp);
    }

    return swFilter;
}

void SwFilterProcampHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterProcamp* filter = nullptr;
    filter = dynamic_cast<SwFilterProcamp*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterHdrHandler                                          */
/****************************************************************************************************/

SwFilterHdrHandler::SwFilterHdrHandler(VpInterface &vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeHdr),
    m_swFilterFactory(vpInterface)
{}
SwFilterHdrHandler::~SwFilterHdrHandler()
{}

static bool IsRgb10Format(MOS_FORMAT format)
{
    return format == Format_R10G10B10A2 || format == Format_B10G10R10A2;
}

// Input/output formats for which HDR processing can be skipped when they are equivalent:
// FP16 -> FP16 or RGB10 -> RGB10. Mixed FP16 <-> RGB10 is excluded since the value range differs.
static bool IsHdrPassThroughFormatPair(MOS_FORMAT srcFormat, MOS_FORMAT dstFormat)
{
    return (IS_RGB64_FLOAT_FORMAT(srcFormat) && IS_RGB64_FLOAT_FORMAT(dstFormat)) ||
           (IsRgb10Format(srcFormat) && IsRgb10Format(dstFormat));
}

static void PrintHdrMetadata(const char *name, const VPHAL_HDR_PARAMS *hdr)
{
    if (hdr == nullptr)
    {
        VP_PUBLIC_NORMALMESSAGE("%s HDR metadata: none", name);
        return;
    }
    VP_PUBLIC_NORMALMESSAGE("%s HDR metadata: EOTF %d, primaries (%d,%d) (%d,%d) (%d,%d), white point (%d,%d), "
                            "mastering luminance max %d min %d, MaxCLL %d, MaxFALL %d",
        name,
        hdr->EOTF,
        hdr->display_primaries_x[0], hdr->display_primaries_y[0],
        hdr->display_primaries_x[1], hdr->display_primaries_y[1],
        hdr->display_primaries_x[2], hdr->display_primaries_y[2],
        hdr->white_point_x, hdr->white_point_y,
        hdr->max_display_mastering_luminance, hdr->min_display_mastering_luminance,
        hdr->MaxCLL, hdr->MaxFALL);
}

// Return true if input and output HDR metadata describe the same signal, so no tone mapping is needed.
static bool IsHdrMetadataEquivalent(const VPHAL_HDR_PARAMS *src, const VPHAL_HDR_PARAMS *dst)
{
    if (src == nullptr && dst == nullptr)
    {
        return true;
    }
    if (src == nullptr || dst == nullptr)
    {
        VP_PUBLIC_NORMALMESSAGE("HDR metadata mismatch: only %s has HDR metadata", src ? "input" : "output");
        return false;
    }
    if (src->EOTF != dst->EOTF)
    {
        VP_PUBLIC_NORMALMESSAGE("HDR metadata mismatch: EOTF %d vs %d", src->EOTF, dst->EOTF);
        return false;
    }
    for (uint32_t i = 0; i < 3; ++i)
    {
        if (src->display_primaries_x[i] != dst->display_primaries_x[i] ||
            src->display_primaries_y[i] != dst->display_primaries_y[i])
        {
            VP_PUBLIC_NORMALMESSAGE("HDR metadata mismatch: display primaries[%d] (%d,%d) vs (%d,%d)",
                i,
                src->display_primaries_x[i], src->display_primaries_y[i],
                dst->display_primaries_x[i], dst->display_primaries_y[i]);
            return false;
        }
    }
    if (src->white_point_x != dst->white_point_x || src->white_point_y != dst->white_point_y)
    {
        VP_PUBLIC_NORMALMESSAGE("HDR metadata mismatch: white point (%d,%d) vs (%d,%d)",
            src->white_point_x, src->white_point_y, dst->white_point_x, dst->white_point_y);
        return false;
    }
    if (src->max_display_mastering_luminance != dst->max_display_mastering_luminance ||
        src->min_display_mastering_luminance != dst->min_display_mastering_luminance)
    {
        VP_PUBLIC_NORMALMESSAGE("HDR metadata mismatch: mastering luminance max %d min %d vs max %d min %d",
            src->max_display_mastering_luminance, src->min_display_mastering_luminance,
            dst->max_display_mastering_luminance, dst->min_display_mastering_luminance);
        return false;
    }

    // MaxCLL check (mastering luminance already checked equal above):
    //   input MaxCLL == output MaxCLL, and
    //   MaxCLL == max_display_mastering_luminance, or MaxCLL is unknown.
    // MaxCLL 0 means unknown (CTA-861.3). The DDI (SetHDRParams) rewrites 0 to HDR_DEFAULT_MAXCLL
    // and sets bMaxCllDefaulted, so an app-provided 0 is identified by that flag.
    bool srcMaxCllUnknown = (src->MaxCLL == 0) || src->bMaxCllDefaulted;
    bool dstMaxCllUnknown = (dst->MaxCLL == 0) || dst->bMaxCllDefaulted;
    if (src->MaxCLL != dst->MaxCLL || srcMaxCllUnknown != dstMaxCllUnknown)
    {
        VP_PUBLIC_NORMALMESSAGE("HDR metadata mismatch: MaxCLL %d (unknown %d) vs %d (unknown %d)",
            src->MaxCLL, srcMaxCllUnknown, dst->MaxCLL, dstMaxCllUnknown);
        return false;
    }
    if (srcMaxCllUnknown)
    {
        VP_PUBLIC_NORMALMESSAGE("MaxCLL is 0 from app (unknown, DDI value %d), mastering peak %d, HDR metadata equivalent",
            src->MaxCLL, src->max_display_mastering_luminance);
        return true;
    }
    if (src->MaxCLL == src->max_display_mastering_luminance)
    {
        VP_PUBLIC_NORMALMESSAGE("MaxCLL %d equals mastering peak, HDR metadata equivalent", src->MaxCLL);
        return true;
    }
    VP_PUBLIC_NORMALMESSAGE("HDR metadata not equivalent: MaxCLL %d != mastering peak %d",
        src->MaxCLL, src->max_display_mastering_luminance);
    return false;
}

bool vp::IsFp16G10SdrBt2020YuvInputCase(VpInterface &vpInterface, PVPHAL_SURFACE pSrc, PVPHAL_SURFACE pTarget)
{
    auto hwInterface = vpInterface.GetHwInterface();
    if (!pSrc || !pTarget || !hwInterface || !hwInterface->m_vpPlatformInterface)
    {
        return false;
    }

    bool bPlatformSupported = hwInterface->m_vpPlatformInterface->IsSfcCscForFp16G10SdrYuvInputSupported();
    bool bBt2020YuvInput    = IS_COLOR_SPACE_BT2020_YUV(pSrc->ColorSpace) && !pSrc->p3DLutParams;
    bool bSdr               = !(pSrc->pHDRParams && pSrc->pHDRParams->EOTF != VPHAL_HDR_EOTF_TRADITIONAL_GAMMA_SDR) &&
                              !(pTarget->pHDRParams && pTarget->pHDRParams->EOTF != VPHAL_HDR_EOTF_TRADITIONAL_GAMMA_SDR);
    bool bFp16G10Output     = IS_RGB64_FLOAT_FORMAT(pTarget->Format) &&
                              IS_RGB_CSPACE(pTarget->ColorSpace) &&
                              pTarget->pGamutParams && pTarget->pGamutParams->GammaValue == GAMMA_1P0;

    return bPlatformSupported && bBt2020YuvInput && bSdr && bFp16G10Output;
}

// Linear FP16 -> linear FP16 with the same color space, the same (linear) gamma and equivalent (or no) HDR
// metadata needs no HDR processing, so it used to go to FC only. When scaling is needed, it can instead run on
// VEBOX + SFC (FeatureParamCsc::isFp16VeboxSfc, VP_EXECUTE_CAPS::bFp16VeboxSfc). The HDR feature is not used:
//   VEBOX: FP16 front end (1/125 gain, BT709->BT2020 CCM, PQ OETF) -> A16B16G16R16 BT2020 PQ,
//   SFC:   scaling, PQ EOTF, BT2020->BT709 CCM, x125 gain -> FP16 scRGB.
// The VEBOX -> SFC intermediate is unsigned 16 bit: the BT2020 gamut keeps the negative (out-of-BT709) scRGB
// values and PQ keeps the precision over 0 .. 125. The round trip is an identity for scRGB inside BT2020.
bool vp::IsFp16VeboxScalingCase(VpInterface &vpInterface, VP_PIPELINE_PARAMS &params, bool printLog)
{
    PVPHAL_SURFACE pSrc    = params.pSrc[0];
    PVPHAL_SURFACE pTarget = params.pTarget[0];
    auto           hwInterface = vpInterface.GetHwInterface();

    if (!pSrc || !pTarget || !hwInterface || !hwInterface->m_vpPlatformInterface || !hwInterface->m_userFeatureControl)
    {
        return false;
    }
    if (!IS_RGB64_FLOAT_FORMAT(pSrc->Format) || !IS_RGB64_FLOAT_FORMAT(pTarget->Format))
    {
        return false;
    }

    // Default off (render / FC): FP16 -> FP16 on VEBOX + SFC still has corruption, enable only by debug regkey
    // "VP Enable Vebox FP16 Scaling".
    bool bPlatformSupported = hwInterface->m_vpPlatformInterface->IsVeboxFp16ScalingSupported() &&
                              hwInterface->m_userFeatureControl->IsVeboxFp16ScalingEnabled();
    bool bSfcDisabled       = hwInterface->m_userFeatureControl->IsSfcDisabled();
    // VEBOX FP16 front end (isFp16Enable) is keyed on A16B16G16R16F input.
    bool bFormatSupported   = pSrc->Format == Format_A16B16G16R16F;
    bool bSingleLayer       = params.uSrcCount == 1 && params.uDstCount == 1;
    bool bSameEncoding      = !pSrc->p3DLutParams &&
                              IS_COLOR_SPACE_BT709_RGB(pSrc->ColorSpace) &&
                              pSrc->ColorSpace == pTarget->ColorSpace &&
                              pSrc->GammaType == pTarget->GammaType &&
                              !VPHAL_GAMMA_IS_NONLINEAR(pSrc->GammaType);
    // SFC FP16 output applies the PQ EOTF / CCM / gain only for G10 P709 output (FeatureParamCsc::isFullRgbG10P709).
    bool bG10Output         = pTarget->pGamutParams && pTarget->pGamutParams->GammaValue == GAMMA_1P0;
    bool bProgressive       = pSrc->SampleType == SAMPLE_PROGRESSIVE;
    bool bNoRotation        = pSrc->Rotation == VPHAL_ROTATION_IDENTITY;
    bool bScaling           = (pSrc->rcSrc.right - pSrc->rcSrc.left) != (pSrc->rcDst.right - pSrc->rcDst.left) ||
                              (pSrc->rcSrc.bottom - pSrc->rcSrc.top) != (pSrc->rcDst.bottom - pSrc->rcDst.top);
    bool bEquivalent        = bSameEncoding && IsHdrMetadataEquivalent(pSrc->pHDRParams, pTarget->pHDRParams);

    bool bCase = bPlatformSupported && !bSfcDisabled && bFormatSupported && bSingleLayer && bSameEncoding &&
                 bG10Output && bProgressive && bNoRotation && bScaling && bEquivalent;
    if (printLog)
    {
        VP_PUBLIC_NORMALMESSAGE("FP16->FP16 vebox scaling check: %d (platform %d, sfcDisabled %d, format %d->%d, layers %d/%d, "
            "colorspace %d->%d, gammatype %d->%d, G10 output %d, progressive %d, rotation %d, scaling %d, HDR metadata equivalent %d)",
            bCase, bPlatformSupported, bSfcDisabled, pSrc->Format, pTarget->Format, params.uSrcCount, params.uDstCount,
            pSrc->ColorSpace, pTarget->ColorSpace, pSrc->GammaType, pTarget->GammaType, bG10Output, bProgressive,
            pSrc->Rotation, bScaling, bEquivalent);
    }
    return bCase;
}

bool SwFilterHdrHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS &params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    // Avoid recheck when it is output or surfIndex > 0
    if (!isInputSurf)
    {
        return false;
    }
    // if  target surf is invalid, return false;
    PVPHAL_SURFACE pSrc            = params.pSrc[0];
    PVPHAL_SURFACE pRenderTarget   = params.pTarget[0];
    auto           userFeatureControl = m_vpInterface.GetHwInterface()->m_userFeatureControl;
    if (!pSrc || !pRenderTarget)
    {
        return false;
    }

    bool bBt2020Output       = false;
    bool bToneMapping        = false;
    bool bMultiLayerBt2020   = false;
    bool bFP16Format         = false;
    // Not all FP16 input / output need HDR processing, e.g, FP16 by pass, FP16 csc etc.
    bool bFP16HdrProcessing  = false;
    bool isExternal3DLutEnabled     = false;
    if (pSrc->p3DLutParams && userFeatureControl->IsExternal3DLutSupport())
    {
        isExternal3DLutEnabled = true;
    }

    // FP16 -> FP16 or RGB10 -> RGB10 with same color space, same gamma and equivalent (or no) HDR metadata:
    // input and output encodings are identical, so neither tone mapping nor FP16 HDR CSC is needed.
    bool bHdrInOutEquivalent = false;
    if (!pSrc->p3DLutParams &&
        IsHdrPassThroughFormatPair(pSrc->Format, pRenderTarget->Format) &&
        pSrc->ColorSpace == pRenderTarget->ColorSpace && pSrc->GammaType == pRenderTarget->GammaType)
    {
        VP_PUBLIC_NORMALMESSAGE("HDR passthrough candidate: format %d -> %d, colorspace %d, gammatype %d",
            pSrc->Format, pRenderTarget->Format, pSrc->ColorSpace, pSrc->GammaType);
        PrintHdrMetadata("Input", pSrc->pHDRParams);
        PrintHdrMetadata("Output", pRenderTarget->pHDRParams);

        bHdrInOutEquivalent = IsHdrMetadataEquivalent(pSrc->pHDRParams, pRenderTarget->pHDRParams);
        VP_PUBLIC_NORMALMESSAGE("HDR input/output equivalent %d", bHdrInOutEquivalent);
    }

    // Need to use HDR to process BT601/BT709->BT2020
    if (IS_COLOR_SPACE_BT2020(pRenderTarget->ColorSpace) &&
        !IS_COLOR_SPACE_BT2020(pSrc->ColorSpace))
    {
        bBt2020Output = true;
    }

    if ((pSrc->pHDRParams && (pSrc->pHDRParams->EOTF != VPHAL_HDR_EOTF_TRADITIONAL_GAMMA_SDR)) ||
        (pRenderTarget->pHDRParams && (pRenderTarget->pHDRParams->EOTF != VPHAL_HDR_EOTF_TRADITIONAL_GAMMA_SDR)))
    {
        if (bHdrInOutEquivalent)
        {
            // e.g. R10 BT2020 PQ -> R10 BT2020 PQ (or FP16 -> FP16) with the same HDR metadata.
            VP_PUBLIC_NORMALMESSAGE("Skip tone mapping: format %d -> %d, colorspace %d, gammatype %d, EOTF %d, same HDR metadata.",
                pSrc->Format,
                pRenderTarget->Format,
                pSrc->ColorSpace,
                pSrc->GammaType,
                pSrc->pHDRParams ? pSrc->pHDRParams->EOTF : -1);
        }
        else
        {
            bToneMapping = true;
        }
    }

    if ((pSrc->Format == Format_A16B16G16R16F) || (pSrc->Format == Format_A16R16G16B16F))
    {
        bFP16Format = true;
    }

    bFP16Format = bFP16Format || (pRenderTarget->Format == Format_A16B16G16R16F) || (pRenderTarget->Format == Format_A16R16G16B16F);

    if (bFP16Format && !pSrc->p3DLutParams)
    {
        // Check if input/output gamma is same(TBD)
        // Check if input/output color space is same
        bool bColorSpaceConversion = true;

        // FP16 OOR output: a nonlinear destination gamma means the VEBOX drives the
        // CCM/EOTF/OETF chain and emits FP16 out-of-range data, so no downstream color
        // space conversion must be applied on top of it.
        // The render target format must be tested too, not just its gamma: this block is
        // entered whenever EITHER the source OR the render target is FP16, so an FP16
        // source feeding a non-FP16 render target (e.g. scRGB FP16 -> NV12 SDR tone
        // mapping) also lands here. Such a render target is not an FP16 OOR output at all,
        // and suppressing the conversion for it disables the whole HDR feature.
        bool bNonLinearFp16 = VPHAL_IS_NONLINEAR_FP16(pRenderTarget);
        VP_PUBLIC_NORMALMESSAGE("FP16 HDR processing check: dstFormat %d, dstGammaType %d, bNonLinearFp16 %d",
            pRenderTarget->Format, pRenderTarget->GammaType, bNonLinearFp16);
        if (bNonLinearFp16)
        {
            bColorSpaceConversion = false;
        }
        else if (IS_COLOR_SPACE_BT2020(pRenderTarget->ColorSpace) &&
            IS_COLOR_SPACE_BT2020(pSrc->ColorSpace))
        {
            bColorSpaceConversion = false;
        }
        else if ((pRenderTarget->ColorSpace == CSpace_sRGB || pRenderTarget->ColorSpace == CSpace_stRGB) &&
                (pSrc->ColorSpace == CSpace_BT709 || pSrc->ColorSpace == CSpace_BT709_FullRange))
        {
            bColorSpaceConversion = false;
        }
        else if ((pRenderTarget->ColorSpace == CSpace_sRGB || pRenderTarget->ColorSpace == CSpace_stRGB) &&
            (pSrc->ColorSpace == CSpace_BT601 || pSrc->ColorSpace == CSpace_BT601_FullRange))
        {
            bColorSpaceConversion = false;
        }
        else if (IsFp16G10SdrBt2020YuvInputCase(m_vpInterface, pSrc, pRenderTarget))
        {
            // SDR BT2020 YUV -> FP16 G10 (scRGB): no tone mapping. The HDR path would run the 3DLUT with HDR mode
            // NONE (invalid) and the SFC would treat its BT2020 input as ST2084. Use SFC CSC (BT2020 YUV -> RGB) +
            // SFC FP16 stage (gamma2.2 EOTF, CCM BT2020 -> BT709, gain 1) instead.
            VP_PUBLIC_NORMALMESSAGE("Not use HDR path for SDR BT2020 YUV (cspace %d) -> FP16 G10 output.", pSrc->ColorSpace);
            bColorSpaceConversion = false;
        }
        else if (IS_RGB32_FORMAT(pSrc->Format))
        {
            bColorSpaceConversion = false;
            // HDR pipe cannot be used for ARGB8 input.
        }
        else if (IS_RGB64_FORMAT(pSrc->Format))
        {
            bColorSpaceConversion = false;
            // HDR pipe cannot be used for RGB16 input.
        }
        else if (IS_RGB64_FLOAT_FORMAT(pSrc->Format) && IS_RGB64_FLOAT_FORMAT(pRenderTarget->Format) && bHdrInOutEquivalent)
        {
            VP_PUBLIC_NORMALMESSAGE("Not use HDR path for FP16->FP16: same colorspace %d, gammatype %d, HDR metadata %s.",
                pSrc->ColorSpace,
                pSrc->GammaType,
                pSrc->pHDRParams ? "equivalent" : "none");
            bColorSpaceConversion = false;
        }
        bFP16HdrProcessing = bColorSpaceConversion;
    }

    // Temorary solution for menu/FBI not show up : route all S2S uage to HDR kernel path, need to consider RenderBlockedFromCp

    return (bBt2020Output || bToneMapping || bMultiLayerBt2020 || bFP16HdrProcessing || isExternal3DLutEnabled);
}

SwFilter *SwFilterHdrHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter *swFilter = nullptr;
    swFilter           = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeHdr);
    }

    return swFilter;
}

void SwFilterHdrHandler::Destory(SwFilter *&swFilter)
{
    VP_FUNC_CALL();

    SwFilterHdr *filter = nullptr;
    filter              = dynamic_cast<SwFilterHdr *>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterLumakeyHandler                                      */
/****************************************************************************************************/

SwFilterLumakeyHandler::SwFilterLumakeyHandler(VpInterface &vpInterface, FeatureType featureType) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeLumakey),
    m_swFilterFactory(vpInterface)
{}
SwFilterLumakeyHandler::~SwFilterLumakeyHandler()
{}

bool SwFilterLumakeyHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    PVPHAL_SURFACE surf = isInputSurf ? params.pSrc[surfIndex] : params.pTarget[surfIndex];
    if (surf && surf->pLumaKeyParams)
    {
        return true;
    }

    return false;
}

SwFilter* SwFilterLumakeyHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(m_type);
    }

    return swFilter;
}

void SwFilterLumakeyHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterLumakey* filter = nullptr;
    filter = dynamic_cast<SwFilterLumakey*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterBlendingHandler                                     */
/****************************************************************************************************/

SwFilterBlendingHandler::SwFilterBlendingHandler(VpInterface &vpInterface, FeatureType featureType) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeBlending),
    m_swFilterFactory(vpInterface)
{}
SwFilterBlendingHandler::~SwFilterBlendingHandler()
{}

bool SwFilterBlendingHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    PVPHAL_SURFACE surf = isInputSurf ? params.pSrc[surfIndex] : params.pTarget[surfIndex];
    if (surf && surf->pBlendingParams)
    {
        if (!isInputSurf)
        {
            VP_PUBLIC_NORMALMESSAGE("Skip blending parameters on target.");
            return false;
        }
        return true;
    }

    return false;
}

SwFilter* SwFilterBlendingHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(m_type);
    }

    return swFilter;
}

void SwFilterBlendingHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterBlending* filter = nullptr;
    filter = dynamic_cast<SwFilterBlending*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}


/****************************************************************************************************/
/*                                      SwFilterColorFillHandler                                    */
/****************************************************************************************************/

SwFilterColorFillHandler::SwFilterColorFillHandler(VpInterface &vpInterface, FeatureType featureType) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeColorFill),
    m_swFilterFactory(vpInterface)
{}
SwFilterColorFillHandler::~SwFilterColorFillHandler()
{}

bool SwFilterColorFillHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    if (!isInputSurf && params.pColorFillParams)
    {
        return true;
    }

    return false;
}

SwFilter* SwFilterColorFillHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(m_type);
    }

    return swFilter;
}

void SwFilterColorFillHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterColorFill* filter = nullptr;
    filter = dynamic_cast<SwFilterColorFill*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterAlphaHandler                                        */
/****************************************************************************************************/

SwFilterAlphaHandler::SwFilterAlphaHandler(VpInterface &vpInterface, FeatureType featureType) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeAlpha),
    m_swFilterFactory(vpInterface)
{}
SwFilterAlphaHandler::~SwFilterAlphaHandler()
{}

bool SwFilterAlphaHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    if (!isInputSurf && params.pCompAlpha)
    {
        return true;
    }

    return false;
}

SwFilter* SwFilterAlphaHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(m_type);
    }

    return swFilter;
}

void SwFilterAlphaHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterAlpha* filter = nullptr;
    filter = dynamic_cast<SwFilterAlpha*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}

/****************************************************************************************************/
/*                                      SwFilterCgcHandler                                          */
/****************************************************************************************************/

SwFilterCgcHandler::SwFilterCgcHandler(VpInterface& vpInterface) :
    SwFilterFeatureHandler(vpInterface, FeatureTypeCgc),
    m_swFilterFactory(vpInterface)
{}
SwFilterCgcHandler::~SwFilterCgcHandler()
{}

bool SwFilterCgcHandler::IsFeatureEnabled(VP_PIPELINE_PARAMS& params, bool isInputSurf, int surfIndex, SwFilterPipeType pipeType)
{
    VP_FUNC_CALL();

    PVPHAL_SURFACE inputSurf  = static_cast<PVPHAL_SURFACE>(isInputSurf ? params.pSrc[surfIndex] : params.pSrc[0]);
    PVPHAL_SURFACE outputSurf = static_cast<PVPHAL_SURFACE>(isInputSurf ? params.pTarget[0] : params.pTarget[surfIndex]);

    if (!(inputSurf && outputSurf))
    {
        return false;
    }

    if (SwFilterFeatureHandler::IsVeboxTypeHMode())
    {
        VP_PUBLIC_WARNINGMESSAGE("Disable Cgc for veboxTypeH.");
        return false;
    }

    if (!SwFilterFeatureHandler::IsFeatureEnabled(params, isInputSurf, surfIndex, pipeType))
    {
        return false;
    }

    // BT2020YUV->BT601/709YUV enable GC in Vebox for BT2020 to RGB process
    // SFC for other format conversion. For such case, add Cgc only to input
    // pipe for 1 to 1 or N to 1 case.
    if (isInputSurf && (SwFilterPipeType1ToN == pipeType) ||
        !isInputSurf && (SwFilterPipeType1To1 == pipeType || SwFilterPipeTypeNTo1 == pipeType))
    {
        return false;
    }

    if (IsFp16G10SdrBt2020YuvInputCase(m_vpInterface, inputSurf, outputSurf))
    {
        // BT2020 -> BT709 is done by the SFC FP16 stage (CCM, linear domain); the VEBOX gamut compression would
        // clip the out-of-BT709 colors that scRGB can carry, and its sRGB output would be taken as SFC input.
        VP_PUBLIC_NORMALMESSAGE("Disable Cgc for SDR BT2020 YUV -> FP16 G10 output, SFC does BT2020 -> BT709.");
        return false;
    }

    if (IS_COLOR_SPACE_BT2020_YUV(inputSurf->ColorSpace) &&
        (!(inputSurf->pHDRParams &&
        (inputSurf->pHDRParams->EOTF != VPHAL_HDR_EOTF_TRADITIONAL_GAMMA_SDR) &&
        !(outputSurf->pHDRParams &&
        (outputSurf->pHDRParams->EOTF != VPHAL_HDR_EOTF_TRADITIONAL_GAMMA_SDR)))))  // When HDR Enabled, GC should always be turn off, not to create the sw filter
    {
        if ((outputSurf->ColorSpace == CSpace_BT601) ||
            (outputSurf->ColorSpace == CSpace_BT709) ||
            (outputSurf->ColorSpace == CSpace_BT601_FullRange) ||
            (outputSurf->ColorSpace == CSpace_BT709_FullRange) ||
            (outputSurf->ColorSpace == CSpace_stRGB) ||
            (outputSurf->ColorSpace == CSpace_sRGB))
        {
            return true;
        }
    }
    return false;
}

SwFilter* SwFilterCgcHandler::CreateSwFilter()
{
    VP_FUNC_CALL();

    SwFilter* swFilter = nullptr;
    swFilter = m_swFilterFactory.Create();

    if (swFilter)
    {
        swFilter->SetFeatureType(FeatureTypeCgc);
    }

    return swFilter;
}

void SwFilterCgcHandler::Destory(SwFilter*& swFilter)
{
    VP_FUNC_CALL();

    SwFilterCgc* filter = nullptr;
    filter = dynamic_cast<SwFilterCgc*>(swFilter);
    m_swFilterFactory.Destory(filter);
    return;
}