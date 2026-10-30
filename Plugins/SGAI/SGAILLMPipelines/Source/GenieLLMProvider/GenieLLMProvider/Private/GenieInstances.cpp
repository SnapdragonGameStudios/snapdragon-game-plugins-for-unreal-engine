// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieInstances.h"

#define ENGINE_ROLE_PRIMARY "primary"

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieDialogInstance"

bool GenieDialogInstance::bindLoggerImpl(GenieDialogConfigHandle &configHandle)
{
    return GENIE_CALL(GenieDialogConfig_bindLogger(configHandle.get(), m_logHandle.get()));
}

bool GenieDialogInstance::bindProfilerImpl(GenieDialogConfigHandle &configHandle)
{
    return GENIE_CALL(GenieDialogConfig_bindProfiler(configHandle.get(), m_profileHandle.get()));
}

void GenieDialogInstance::resetImpl()
{
    if (hasLoRA())
    {
        releaseLoRA();
    }
    m_dialogHandle.reset();
}

void GenieDialogInstance::releaseLoRA()
{
    if (!valid())
    {
        LLMP_LOG_ERROR("Cannot release LoRA memory when dialog is not initialized.");
        return;
    }
    if (!hasLoRA())
    {
        LLMP_LOG_ERROR("Cannot release LoRA memory when loRA has not been applied.");
        return;
    }

    GENIE_CALL(GenieDialog_releaseLoraMemory(m_dialogHandle.get(), ENGINE_ROLE_PRIMARY, m_loraAdapterName->c_str()));
    m_loraAdapterName = std::nullopt;
}

bool GenieDialogInstance::setupLoRA(const std::string &adapterName, const std::optional<LoRAStrengthMap> &strengths)
{
    auto dialogHandle = m_dialogHandle.get();
    if (!GENIE_CALL(GenieDialog_applyLora(dialogHandle, ENGINE_ROLE_PRIMARY, adapterName.c_str())))
    {
        LLMP_LOG_ERROR("Failed to apply LoRA adapter " + adapterName);
        return false;
    }

    m_loraAdapterName = adapterName;
    if (!strengths)
    {
        LLMP_LOG_INFO("Skipping LoRA strength setting for adapter " + adapterName);
        return true;
    }

    for (const auto &[alphaName, alphaValue] : strengths.value())
    {
        if (!GENIE_CALL(GenieDialog_setLoraStrength(dialogHandle, ENGINE_ROLE_PRIMARY, alphaName.c_str(), alphaValue)))
        {
            LLMP_LOG_ERROR("Failed to set the LoRA alpha strength for adapter " + adapterName + ": alpha name " +
                           alphaName + ", value " + std::to_string(alphaValue));

            releaseLoRA();
            return false;
        }
    }

    return true;
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieDialogInstance::Builder"

GenieDialogInstance GenieDialogInstance::Builder::build()
{
    const auto configJsonStr = m_config.toJsonString();
    LLMP_LOG_VERBOSE("Init Genie dialog with config: ``` " + configJsonStr + " ```");
    GenieDialogConfigHandle configHandle(configJsonStr);
    if (!configHandle)
    {
        LLMP_LOG_ERROR("Dialog config creation failed - cannot create dialog instance.");
        return {};
    }

    if (!m_genieLogLevel)
    {
        LLMP_LOG_INFO("Skipping Genie log setup.");
    }
    else if (m_instance.setupLogger(configHandle, *m_genieLogLevel))
    {
        LLMP_LOG_INFO("Logger setup succeeded - Genie log level: " + getGenieLogLevelString(*m_genieLogLevel));
    }
    else
    {
        LLMP_LOG_WARNING("Log setup failed - proceeding with logging disabled.");
    }

    if (!m_instance.m_profileOutputFile)
    {
        LLMP_LOG_INFO("Skipping Genie profile setup.");
    }
    else if (m_instance.setupProfiler(configHandle))
    {
        LLMP_LOG_INFO("Profiler setup succeeded - will save profiling data to: " +
                      m_instance.m_profileOutputFile->string());
    }
    else
    {
        LLMP_LOG_WARNING("Profiler setup failed - proceeding with profiling disabled.");
    }

    m_instance.m_dialogHandle = GenieDialogHandle(configHandle);
    if (!m_instance)
    {
        LLMP_LOG_ERROR("Dialog creation failed - cannot create dialog instance.");
        return {};
    }

    if (!m_loraAdapterName)
    {
        LLMP_LOG_INFO("Skipping Genie Dialog LoRA setup.");
    }
    else if (m_instance.setupLoRA(*m_loraAdapterName, m_loraStrengths))
    {
        LLMP_LOG_INFO("LoRA setup succeeded, adapter name: " + m_loraAdapterName.value());
    }
    else
    {
        LLMP_LOG_WARNING("LoRA setup failed - all LoRA memory has been released, "
                         "the instance will proceed without LoRA.");
    }

    return std::move(m_instance);
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieEmbeddingInstance"

bool GenieEmbeddingInstance::bindLoggerImpl(GenieEmbeddingConfigHandle &configHandle)
{
    return GENIE_CALL(GenieEmbeddingConfig_bindLogger(configHandle.get(), m_logHandle.get()));
}

bool GenieEmbeddingInstance::bindProfilerImpl(GenieEmbeddingConfigHandle &configHandle)
{
    return GENIE_CALL(GenieEmbeddingConfig_bindProfiler(configHandle.get(), m_profileHandle.get()));
}

void GenieEmbeddingInstance::resetImpl()
{
    m_embeddingHandle.reset();
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "GenieEmbeddingInstance::Builder"

GenieEmbeddingInstance GenieEmbeddingInstance::Builder::build()
{
    const auto configJsonStr = m_config.toJsonString();
    LLMP_LOG_VERBOSE("Init Genie embedding with config: ``` " + configJsonStr + " ```");
    GenieEmbeddingConfigHandle configHandle(configJsonStr);
    if (!configHandle)
    {
        LLMP_LOG_ERROR("Embedding config creation failed - cannot create embedding instance.");
        return {};
    }

    if (!m_genieLogLevel)
    {
        LLMP_LOG_INFO("Skipping Genie embedding log setup.");
    }
    else if (m_instance.setupLogger(configHandle, *m_genieLogLevel))
    {
        LLMP_LOG_INFO("Logger setup succeeded - Genie log level: " + getGenieLogLevelString(*m_genieLogLevel));
    }
    else
    {
        LLMP_LOG_WARNING("Log setup failed - proceeding with logging disabled.");
    }

    if (!m_instance.m_profileOutputFile)
    {
        LLMP_LOG_INFO("Skipping Genie embedding profile setup.");
    }
    else if (m_instance.setupProfiler(configHandle))
    {
        LLMP_LOG_INFO("Profiler setup succeeded - will save profiling data to: " +
                      m_instance.m_profileOutputFile->string());
    }
    else
    {
        LLMP_LOG_WARNING("Profiler setup failed - proceeding with profiling disabled.");
    }

    m_instance.m_embeddingHandle = GenieEmbeddingHandle(configHandle);
    if (!m_instance)
    {
        LLMP_LOG_ERROR("Embedding creation failed - cannot create embedding instance.");
        return {};
    }

    return std::move(m_instance);
}

} // namespace GenieLLMInternal
