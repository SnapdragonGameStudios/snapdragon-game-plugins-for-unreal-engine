// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "IEmbedder.h"
#include "ILLMModel.h"
#include "IVectorDB.h"

#include <map>
#include <memory>
#include <string>

#ifndef LLMPIPELINES_API
#define LLMPIPELINES_API
#endif

// Export macro for standalone provider DLL entry points.
// UE providers use the module system instead; UBT handles export attribution.
#ifndef LLMP_PROVIDER_EXPORT
#ifdef _WIN32
#define LLMP_PROVIDER_EXPORT __declspec(dllexport)
#else
#define LLMP_PROVIDER_EXPORT __attribute__((visibility("default")))
#endif
#endif

// Place at file scope (not inside a namespace) at the bottom of your provider .cpp.
// Expands to nothing in monolithic builds (e.g. as defined by Unreal), where all modules share one binary and
// CreateProvider would collide.
#if defined(IS_MONOLITHIC) && IS_MONOLITHIC
#define LLMP_IMPLEMENT_PROVIDER(ClassName)
#else
#define LLMP_IMPLEMENT_PROVIDER(ClassName)                                                                             \
    extern "C" LLMP_PROVIDER_EXPORT IProvider *CreateProvider()                                                        \
    {                                                                                                                  \
        return new ClassName();                                                                                        \
    }
#endif

/** Pure C++ factory interface implemented by each provider.
 *  In UE, accessed via IProviderModuleInterface::GetProvider().
 *  In standalone, loaded dynamically via CreateProvider() C export. */
class LLMPIPELINES_API IProvider
{
  public:
    virtual std::unique_ptr<LLMPipelinesNative::ILLMModel> CreateLLMModel(
        const std::map<std::string, std::string> &config) = 0;

    virtual std::unique_ptr<LLMPipelinesNative::IEmbedder> CreateEmbedder(
        const std::map<std::string, std::string> &config) = 0;

    virtual std::unique_ptr<LLMPipelinesNative::IVectorDB> CreateVectorDB(
        const std::map<std::string, std::string> &config) = 0;

    virtual ~IProvider() = default;
};
