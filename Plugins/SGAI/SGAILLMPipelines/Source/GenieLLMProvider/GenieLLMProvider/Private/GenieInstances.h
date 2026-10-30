// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "GenieConfig.h"
#include "GenieHandles.h"
#include "GenieLogUtils.h"
#include "LLMPipelinesNative/Utils.h"

#include "Genie/GenieDialog.h"
#include "Genie/GenieEmbedding.h"
#include "Genie/GenieLog.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace GenieLLMInternal
{
template <typename Derived, typename ConfigHandleT> class GenieInstanceBase
{
    template <typename, typename> friend class GenieInstanceBuilderBase;

  public:
    bool hasLogger() const
    {
        return m_logHandle.valid();
    }

    bool hasProfiler() const
    {
        return m_profileHandle.valid() && m_profileOutputFile.has_value();
    }

    void reset()
    {
        static_cast<Derived *>(this)->resetImpl();
        if (hasLogger())
        {
            m_logHandle.reset();
        }
        if (hasProfiler())
        {
            saveProfile();
            m_profileHandle.reset();
        }
    }

    void saveProfile()
    {
        if (!hasProfiler())
        {
            LLMP_LOG_ERROR("Cannot save profile - profiler not initialized.");
            return;
        }

        const char *jsonData = nullptr;

        // Genie fills a buffer allocated by this callback and hands ownership back to us,
        // so the release below has to match whatever is used here.
        const Genie_AllocCallback_t allocCallback = [](size_t size, const char **data) {
            *data = reinterpret_cast<char *>(malloc(size));

            if (*data == nullptr)
            {
                LLMP_LOG_ERROR("Failed to allocate profile buffer.");
            }
        };

        if (!GENIE_CALL(GenieProfile_getJsonData(m_profileHandle.get(), allocCallback, &jsonData)) ||
            jsonData == nullptr)
        {
            LLMP_LOG_ERROR("Failed to retrieve profile JSON data.");
            return;
        }

        std::string result(jsonData);

        free(const_cast<char *>(jsonData));

        if (!LLMPipelinesNative::writeStringToFile(m_profileOutputFile.value(), result))
        {
            LLMP_LOG_ERROR("Failed to write profile to file: " + m_profileOutputFile->string());
        }
    }

  protected:
    bool setupLogger(ConfigHandleT &configHandle, GenieLog_Level_t level)
    {
        m_logHandle = GenieLogHandle(level);
        return m_logHandle && static_cast<Derived *>(this)->bindLoggerImpl(configHandle);
    }

    bool setupProfiler(ConfigHandleT &configHandle)
    {
        m_profileHandle = GenieProfileHandle();
        return m_profileHandle && static_cast<Derived *>(this)->bindProfilerImpl(configHandle);
    }

    GenieLogHandle m_logHandle;
    GenieProfileHandle m_profileHandle;
    std::optional<std::filesystem::path> m_profileOutputFile;
};

template <typename Derived, typename InstanceT> class GenieInstanceBuilderBase
{
  public:
    explicit GenieInstanceBuilderBase(GenieConfig config) : m_config(std::move(config))
    {
    }

    Derived &withLogger(std::optional<GenieLog_Level_t> level)
    {
        m_genieLogLevel = level;
        return static_cast<Derived &>(*this);
    }

    Derived &withProfiler(std::optional<std::filesystem::path> outputFile)
    {
        m_instance.m_profileOutputFile = std::move(outputFile);
        return static_cast<Derived &>(*this);
    }

  protected:
    GenieConfig m_config;
    InstanceT m_instance;
    std::optional<GenieLog_Level_t> m_genieLogLevel;
};
} // namespace GenieLLMInternal

namespace GenieLLMInternal
{
using LoRAStrengthMap = std::map<std::string, float>;

class GenieDialogInstance final : public GenieInstanceBase<GenieDialogInstance, GenieDialogConfigHandle>
{
  public:
    class Builder;

    GenieDialogInstance() = default;
    ~GenieDialogInstance()
    {
        reset();
    }

    GenieDialogInstance(const GenieDialogInstance &) = delete;
    GenieDialogInstance &operator=(const GenieDialogInstance &) = delete;

    GenieDialogInstance(GenieDialogInstance &&) noexcept = default;
    GenieDialogInstance &operator=(GenieDialogInstance &&) noexcept = default;

    bool valid() const
    {
        return m_dialogHandle.valid();
    }

    bool hasLoRA() const
    {
        return m_loraAdapterName.has_value();
    }

    operator bool() const
    {
        return valid();
    }

    GenieDialog_Handle_t get() const
    {
        return valid() ? m_dialogHandle.get() : nullptr;
    }

    void releaseLoRA();

    bool bindLoggerImpl(GenieDialogConfigHandle &configHandle);
    bool bindProfilerImpl(GenieDialogConfigHandle &configHandle);
    void resetImpl();

  private:
    bool setupLoRA(const std::string &adapterName, const std::optional<LoRAStrengthMap> &strengths);

    GenieDialogHandle m_dialogHandle;
    std::optional<std::string> m_loraAdapterName;
};

class GenieDialogInstance::Builder : public GenieInstanceBuilderBase<Builder, GenieDialogInstance>
{
  public:
    using GenieInstanceBuilderBase::GenieInstanceBuilderBase;

    Builder &withLoRA(std::optional<std::string> adapterName, std::optional<LoRAStrengthMap> strengths)
    {
        m_loraAdapterName = std::move(adapterName);
        m_loraStrengths = std::move(strengths);
        return *this;
    }

    GenieDialogInstance build();

  private:
    std::optional<std::string> m_loraAdapterName;
    std::optional<LoRAStrengthMap> m_loraStrengths;
};
} // namespace GenieLLMInternal

namespace GenieLLMInternal
{
class GenieEmbeddingInstance final : public GenieInstanceBase<GenieEmbeddingInstance, GenieEmbeddingConfigHandle>
{
  public:
    class Builder;

    GenieEmbeddingInstance() = default;
    ~GenieEmbeddingInstance()
    {
        reset();
    }

    GenieEmbeddingInstance(const GenieEmbeddingInstance &) = delete;
    GenieEmbeddingInstance &operator=(const GenieEmbeddingInstance &) = delete;

    GenieEmbeddingInstance(GenieEmbeddingInstance &&) noexcept = default;
    GenieEmbeddingInstance &operator=(GenieEmbeddingInstance &&) noexcept = default;

    bool valid() const
    {
        return m_embeddingHandle.valid();
    }

    operator bool() const
    {
        return valid();
    }

    GenieEmbedding_Handle_t get() const
    {
        return valid() ? m_embeddingHandle.get() : nullptr;
    }

    bool bindLoggerImpl(GenieEmbeddingConfigHandle &configHandle);
    bool bindProfilerImpl(GenieEmbeddingConfigHandle &configHandle);
    void resetImpl();

  private:
    GenieEmbeddingHandle m_embeddingHandle;
};

class GenieEmbeddingInstance::Builder : public GenieInstanceBuilderBase<Builder, GenieEmbeddingInstance>
{
  public:
    using GenieInstanceBuilderBase::GenieInstanceBuilderBase;

    GenieEmbeddingInstance build();
};
} // namespace GenieLLMInternal
