// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ILLMModelContext.h"

#include <map>
#include <memory>
#include <string>

namespace LLMPipelinesNative
{
/** Abstract interface for a loaded LLM. Stateless across conversations; each CreateContext() call produces an
 * independent session. */
class ILLMModel
{
  public:
    virtual ~ILLMModel() = default;

    /** @brief Initializes the model from the provider config. Called internally by the provider module - not invoked
     * directly by callers. */
    virtual bool Init(const std::map<std::string, std::string> &configurations) = 0;
    /** @brief Creates a new inference context for an independent conversation session.
     *  @param config Per-context config merged with (and taking precedence over) model-level config.
     *  @return Owning pointer to the new context, or null on failure. */
    virtual std::unique_ptr<ILLMModelContext> CreateContext(const std::map<std::string, std::string> &) = 0;
    virtual void Destroy() = 0;
};
} // namespace LLMPipelinesNative
