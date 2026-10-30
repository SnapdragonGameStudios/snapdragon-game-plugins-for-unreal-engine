// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/IProvider.h"

#include <map>
#include <memory>
#include <string>

class FHttpLLMProvider : public IProvider
{
  public:
    virtual std::unique_ptr<LLMPipelinesNative::ILLMModel> CreateLLMModel(
        const std::map<std::string, std::string> &config) override;
    virtual std::unique_ptr<LLMPipelinesNative::IEmbedder> CreateEmbedder(
        const std::map<std::string, std::string> &config) override;
    virtual std::unique_ptr<LLMPipelinesNative::IVectorDB> CreateVectorDB(
        const std::map<std::string, std::string> &config) override;

  private:
    /** Reads [HttpLLMProvider] section from DefaultEngine.ini into a config map. */
    std::map<std::string, std::string> LoadINIDefaults() const;
};
