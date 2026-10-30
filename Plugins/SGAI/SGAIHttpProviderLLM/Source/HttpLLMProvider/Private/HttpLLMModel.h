// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/ILLMModel.h"

/** Represents a connection to an OpenAI-compatible HTTP endpoint.
 *  Stateless across conversations — each CreateContext() produces an independent session. */
class FHttpLLMModel : public LLMPipelinesNative::ILLMModel
{
  public:
    virtual ~FHttpLLMModel() = default;

    bool Init(const std::map<std::string, std::string> &configurations) override;
    std::unique_ptr<LLMPipelinesNative::ILLMModelContext> CreateContext(
        const std::map<std::string, std::string> &contextConfig) override;
    void Destroy() override;

    const std::map<std::string, std::string> &GetConfig() const
    {
        return Configuration;
    }

  private:
    std::map<std::string, std::string> Configuration;
};
