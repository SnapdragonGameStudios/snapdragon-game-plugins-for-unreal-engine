// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>

namespace GenieLLMInternal
{
inline const std::string KEY_MODEL_FOLDER = "model_folder";
inline const std::string KEY_MODEL_FAMILY = "model_family";
inline const std::string KEY_LOG_LEVEL = "log_level";
// matched against the exact string "true"; any other value leaves engine sharing enabled
inline const std::string KEY_DISABLE_ENGINE_SHARING = "disable_engine_sharing";

inline const std::string KEY_LORA_ADAPTER_NAME = "lora_adapter_name";
// JSON object mapping LoRA alpha name -> strength; a single malformed entry discards the whole map
inline const std::string KEY_LORA_STRENGTH_MAP_JSON = "lora_strength_map_json";
inline const std::string KEY_SAMPLER_TEMP = "sampler_temp";
inline const std::string KEY_SAMPLER_TOP_K = "sampler_top_k";
inline const std::string KEY_SAMPLER_TOP_P = "sampler_top_p";
inline const std::string KEY_SAMPLER_SEED = "sampler_seed";
inline const std::string KEY_PROFILE_FILE_NAME = "profile_file_name";

inline const std::string FNAME_GENIE_CONFIG = "genie_config.json";
inline const std::string FNAME_TOKENIZER_CONFIG = "tokenizer_config.json";

inline const std::string MODEL_FAMILY_QWEN = "qwen";
inline const std::string MODEL_FAMILY_LLAMA = "llama";
inline const std::string DEFAULT_MODEL_FAMILY = MODEL_FAMILY_QWEN;
} // namespace GenieLLMInternal
