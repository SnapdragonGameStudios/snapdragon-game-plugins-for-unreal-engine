// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// Chunkers report failure by returning no chunks rather than throwing, so callers must treat an empty result as an
// error and not as "document had nothing in it".
using Chunker = std::function<std::vector<std::string>(const std::filesystem::path &)>;

namespace Chunkers
{
Chunker byParagraph();
Chunker byMarkdownHeading();
// Picks a chunker from the file extension; anything unrecognised silently falls back to byParagraph().
Chunker forFile(const std::filesystem::path &docFilePath);
} // namespace Chunkers
