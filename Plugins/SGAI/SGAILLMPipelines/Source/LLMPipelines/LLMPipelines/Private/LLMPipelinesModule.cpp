// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "LLMPipelinesModule.h"

#include "Framework/FrameworkUtils.h"
#include "HAL/FileManager.h"
#include "IProviderModuleInterface.h"
#include "LLMPipelinesNative/Logging.h"
#include "LLMPipelinesNative/Utils.h"
#include "Misc/Paths.h"
#include "ProviderHelpers.h"

#define LOCTEXT_NAMESPACE "FLLMPipelinesModule"

using namespace LLMPipelinesUE;

DEFINE_LOG_CATEGORY(LogLLMPipelines);

void FLLMPipelinesModule::StartupModule()
{
    LLMPipelinesNative::registerLogSink(LLMP_LOG_CATEGORY_NAME, MAKE_UE_LOG_SINK(LogLLMPipelines));

    // convert to absolute because some settings (e.g. PIE) make `FPaths::ProjectPersistentDownloadDir()` return a
    // relative path
    FString PersistentDownloadDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectPersistentDownloadDir());
    if (!FPaths::DirectoryExists(PersistentDownloadDir))
    {
        IFileManager::Get().MakeDirectory(*PersistentDownloadDir, true);
    }
    LLMPipelinesNative::setLocalPathRoot(ToStdString(PersistentDownloadDir));
}

void FLLMPipelinesModule::ShutdownModule()
{
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLLMPipelinesModule, LLMPipelines)
