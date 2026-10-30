// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "VectorDBProviderModule.h"
#include "Framework/FrameworkUtils.h"
#include "Modules/ModuleManager.h"
#include "VectorDBCommon.h"

#define LOCTEXT_NAMESPACE "VectorDBProviderModule"

DEFINE_LOG_CATEGORY(LogVectorDBProvider);

void VectorDBProviderModule::StartupModule()
{
    LLMPipelinesNative::registerLogSink(LLMP_LOG_CATEGORY_NAME, MAKE_UE_LOG_SINK(LogVectorDBProvider));
}

void VectorDBProviderModule::ShutdownModule()
{
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(VectorDBProviderModule, VectorDBProvider)
