// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "SGAIHttpTTSModule.h"
#include "HttpTTS.h"

void FSGAIHttpTTSModule::StartupModule()
{
}

void FSGAIHttpTTSModule::ShutdownModule()
{
}

TUniquePtr<ISGAITextToSpeech> FSGAIHttpTTSModule::GetTTS()
{
    return MakeUnique<HttpTTS>();
}

IMPLEMENT_MODULE(FSGAIHttpTTSModule, SGAIHttpTTS)
