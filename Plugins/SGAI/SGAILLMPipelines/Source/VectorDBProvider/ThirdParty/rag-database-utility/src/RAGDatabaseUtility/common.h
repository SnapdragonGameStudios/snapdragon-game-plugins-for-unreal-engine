// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/Logging.h"

// Every .cpp belonging to this tool must include this, or that file logs under the plugin's default category instead.
// Nothing enforces it; the plugin sources compiled into this executable deliberately keep their own category.
#undef LLMP_LOG_CATEGORY_NAME // suppress macro redefinition warning
#define LLMP_LOG_CATEGORY_NAME "RAGDatabaseUtility"
