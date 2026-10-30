// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Genie/GenieDialog.h"
#include "Genie/GenieEmbedding.h"
#include "Genie/GenieLog.h"
#include "Genie/GenieProfile.h"

#include <string>

namespace GenieLLMInternal
{
template <typename HandleT, typename Derived> class GenieHandleBase
{
  public:
    ~GenieHandleBase()
    {
        reset();
    }

    GenieHandleBase(const GenieHandleBase &) = delete;
    GenieHandleBase &operator=(const GenieHandleBase &) = delete;

    GenieHandleBase(GenieHandleBase &&other) : m_handle(other.m_handle)
    {
        other.m_handle = nullptr;
    }

    GenieHandleBase &operator=(GenieHandleBase &&other)
    {
        if (this != &other)
        {
            reset();
            m_handle = other.m_handle;
            other.m_handle = nullptr;
        }
        return *this;
    }

    bool valid() const
    {
        return m_handle != nullptr;
    }

    operator bool() const
    {
        return valid();
    }

    void reset()
    {
        if (m_handle != nullptr)
        {
            static_cast<Derived *>(this)->resetImpl();
            m_handle = nullptr;
        }
    }

    HandleT get() const
    {
        return m_handle;
    }

  protected:
    GenieHandleBase() = default;

    HandleT m_handle = nullptr;
};

class GenieLogHandle final : public GenieHandleBase<GenieLog_Handle_t, GenieLogHandle>
{
  public:
    GenieLogHandle() = default;
    explicit GenieLogHandle(GenieLog_Level_t genieLogLevel);

    void resetImpl();
};

class GenieProfileHandle final : public GenieHandleBase<GenieProfile_Handle_t, GenieProfileHandle>
{
  public:
    GenieProfileHandle();

    void resetImpl();
};

class GenieDialogConfigHandle final : public GenieHandleBase<GenieDialogConfig_Handle_t, GenieDialogConfigHandle>
{
  public:
    GenieDialogConfigHandle() = default;
    explicit GenieDialogConfigHandle(const std::string &configJsonStr);

    void resetImpl();
};

class GenieDialogHandle final : public GenieHandleBase<GenieDialog_Handle_t, GenieDialogHandle>
{
  public:
    GenieDialogHandle() = default;
    explicit GenieDialogHandle(const GenieDialogConfigHandle &configHandle);

    void resetImpl();
};

class GenieEmbeddingConfigHandle final
    : public GenieHandleBase<GenieEmbeddingConfig_Handle_t, GenieEmbeddingConfigHandle>
{
  public:
    GenieEmbeddingConfigHandle() = default;
    explicit GenieEmbeddingConfigHandle(const std::string &configJsonStr);

    void resetImpl();
};

class GenieEmbeddingHandle final : public GenieHandleBase<GenieEmbedding_Handle_t, GenieEmbeddingHandle>
{
  public:
    GenieEmbeddingHandle() = default;
    explicit GenieEmbeddingHandle(const GenieEmbeddingConfigHandle &configHandle);

    void resetImpl();
};
} // namespace GenieLLMInternal
