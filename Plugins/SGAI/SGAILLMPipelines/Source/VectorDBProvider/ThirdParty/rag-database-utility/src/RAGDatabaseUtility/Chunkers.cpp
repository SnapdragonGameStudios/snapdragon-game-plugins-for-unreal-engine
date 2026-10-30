// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Chunkers.h"

#include "LLMPipelinesNative/Logging.h"
#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>

#include "common.h"
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "Chunkers"

namespace Chunkers
{
Chunker byParagraph()
{
    return [](const std::filesystem::path &docFilePath) {
        std::vector<std::string> chunks;
        std::ifstream ifs(docFilePath);
        if (!ifs)
        {
            LLMP_LOG_ERROR(std::format("Failed to open document: {}", docFilePath.string()));
            return chunks;
        }

        std::string currentChunk;
        std::string line;
        while (std::getline(ifs, line))
        {
            if (line.empty())
            {
                if (!currentChunk.empty())
                {
                    chunks.push_back(std::move(currentChunk));
                    currentChunk.clear();
                }
            }
            else
            {
                // getline drops the delimiter and the stream is in text mode, so chunks come out LF-terminated
                // whatever the source file's line endings were.
                currentChunk += line + "\n";
            }
        }
        if (!currentChunk.empty())
        {
            chunks.push_back(std::move(currentChunk));
        }
        LLMP_LOG_INFO(std::format("Built {} paragraph chunks from {}", chunks.size(), docFilePath.string()));
        return chunks;
    };
}

Chunker byMarkdownHeading()
{
    return [](const std::filesystem::path &docFilePath) {
        std::vector<std::string> chunks;
        std::ifstream ifs(docFilePath);
        if (!ifs)
        {
            LLMP_LOG_ERROR(std::format("Failed to open document: {}", docFilePath.string()));
            return chunks;
        }

        std::string currentChunk;
        std::string line;
        bool inCodeFence = false;
        while (std::getline(ifs, line))
        {
            // Tracked so that a '#' inside a fenced block -- a shell comment, a preprocessor directive -- does not
            // get mistaken for a heading and split the chunk.
            if (line.starts_with("```"))
            {
                inCodeFence = !inCodeFence;
            }
            // A heading opens the next chunk instead of closing the current one, which keeps each heading attached to
            // the body that follows it; the empty check suppresses a leading blank chunk when the file opens on one.
            if (!inCodeFence && line.starts_with('#') && !currentChunk.empty())
            {
                chunks.push_back(std::move(currentChunk));
                currentChunk.clear();
            }
            currentChunk += line + "\n";
        }
        if (!currentChunk.empty())
        {
            chunks.push_back(std::move(currentChunk));
        }
        LLMP_LOG_INFO(std::format("Built {} markdown chunks from {}", chunks.size(), docFilePath.string()));
        return chunks;
    };
}

Chunker forFile(const std::filesystem::path &docFilePath)
{
    auto ext = docFilePath.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".md" || ext == ".markdown")
    {
        return byMarkdownHeading();
    }
    return byParagraph();
}
} // namespace Chunkers
