// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "HttpASRModule.h"
#include "HttpASRProvider.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FHttpASRModule, HttpASR)

void FHttpASRModule::StartupModule()
{
}

void FHttpASRModule::ShutdownModule()
{
}

TUniquePtr<ISGAISpeechRecognizer> FHttpASRModule::GetSpeechRecognizer()
{
    return MakeUnique<FHttpASRProvider>();
}
