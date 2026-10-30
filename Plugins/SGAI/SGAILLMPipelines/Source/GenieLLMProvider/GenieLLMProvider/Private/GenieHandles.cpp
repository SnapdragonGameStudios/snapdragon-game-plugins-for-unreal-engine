// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieHandles.h"

#include "GenieLogUtils.h"

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieLogHandle"

GenieLogHandle::GenieLogHandle(GenieLog_Level_t genieLogLevel)
{
    if (!GENIE_CALL(GenieLog_create(nullptr, genieLogCallback, genieLogLevel, &m_handle)))
    {
        m_handle = nullptr;
    }
}

void GenieLogHandle::resetImpl()
{
    GENIE_CALL(GenieLog_free(m_handle));
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieProfileHandle"

GenieProfileHandle::GenieProfileHandle()
{
    if (!GENIE_CALL(GenieProfile_create(nullptr, &m_handle)))
    {
        m_handle = nullptr;
    }
}

void GenieProfileHandle::resetImpl()
{
    GENIE_CALL(GenieProfile_free(m_handle));
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieDialogConfigHandle"

GenieDialogConfigHandle::GenieDialogConfigHandle(const std::string &configJsonStr)
{
    if (!GENIE_CALL(GenieDialogConfig_createFromJson(configJsonStr.c_str(), &m_handle)))
    {
        m_handle = nullptr;
    }
}

void GenieDialogConfigHandle::resetImpl()
{
    GENIE_CALL(GenieDialogConfig_free(m_handle));
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieDialogHandle"

GenieDialogHandle::GenieDialogHandle(const GenieDialogConfigHandle &configHandle)
{
    if (!GENIE_CALL(GenieDialog_create(configHandle.get(), &m_handle)))
    {
        m_handle = nullptr;
    }
}

void GenieDialogHandle::resetImpl()
{
    GENIE_CALL(GenieDialog_free(m_handle));
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieEmbeddingConfigHandle"

GenieEmbeddingConfigHandle::GenieEmbeddingConfigHandle(const std::string &configJsonStr)
{
    if (!GENIE_CALL(GenieEmbeddingConfig_createFromJson(configJsonStr.c_str(), &m_handle)))
    {
        m_handle = nullptr;
    }
}

void GenieEmbeddingConfigHandle::resetImpl()
{
    GENIE_CALL(GenieEmbeddingConfig_free(m_handle));
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieEmbeddingHandle"

GenieEmbeddingHandle::GenieEmbeddingHandle(const GenieEmbeddingConfigHandle &configHandle)
{
    if (!GENIE_CALL(GenieEmbedding_create(configHandle.get(), &m_handle)))
    {
        m_handle = nullptr;
    }
}

void GenieEmbeddingHandle::resetImpl()
{
    GENIE_CALL(GenieEmbedding_free(m_handle));
}

} // namespace GenieLLMInternal
