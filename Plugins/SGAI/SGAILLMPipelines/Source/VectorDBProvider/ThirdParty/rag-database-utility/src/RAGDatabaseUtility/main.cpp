// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <args/args.hxx>

#include <spdlog/cfg/env.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <nlohmann/json.hpp>

#include <windows.h>

#include "Chunkers.h"
#include "GenieEmbedder.h"
#include "GenieLLMProviderConstants.h"
#include "LLMPipelinesNative/Logging.h"
#include "LLMPipelinesNative/Utils.h"
#include "RAGDatabase.h"
#include "VectorDBProviderConstants.h"
#include "WritableVectorDB.h"

#include "common.h"
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "main"

static std::shared_ptr<spdlog::logger> gUserOut;
static bool g_exitSuccess = true;

// This tool links the Genie embedder and vector DB implementations directly, so these are not module names to load --
// they are the JSON section keys, kept identical to the plugin's provider module names so that one config file can be
// shared between the plugin and this tool.
static const std::string EMBEDDER_PROVIDER_NAME = "GenieLLMProvider";
static const std::string VECTORDB_PROVIDER_NAME = "VectorDBProvider";

bool tryLoadConfigs(std::filesystem::path configPath, LLMPipelinesNative::ConfigType &outEmbedderConfig,
                    LLMPipelinesNative::ConfigType &outVectorDBConfig)
{
    LLMP_LOG_INFO(std::format("Loading config: {}", configPath.string()));
    auto configStr = LLMPipelinesNative::loadFileToString(configPath);
    if (configStr.empty())
    {
        gUserOut->critical("\nFailed to load config from file: {}\n", configPath.string());
        return false;
    }

    nlohmann::json configJson;
    try
    {
        configJson = nlohmann::json::parse(configStr);
    }
    catch (const nlohmann::json::exception &e)
    {
        LLMP_LOG_VERBOSE(std::format("Config contents:\n{}", configStr));
        gUserOut->critical("\nFailed to parse config from file: {} ({})\n", configPath.string(), e.what());
        return false;
    }

    auto sectionLoader = LLMPipelinesNative::makeJsonConfigSectionLoader(configJson);
    // Only the provider tier is read: the instance-section argument is deliberately left off, so a per-instance
    // section (and any "_provider" override inside one) is ignored without comment. Paths in the sections that follow
    // are resolved relative to the current working directory, not to this config file, because the tool never
    // establishes a local path root.
    LLMPipelinesNative::applyConfigOverrides(outEmbedderConfig, sectionLoader, EMBEDDER_PROVIDER_NAME);
    LLMPipelinesNative::applyConfigOverrides(outVectorDBConfig, sectionLoader, VECTORDB_PROVIDER_NAME);
    return true;
}

bool tryInitEmbedder(GenieLLMInternal::GenieEmbedder &embedder, const LLMPipelinesNative::ConfigType &embedderConfig)
{
    if (!embedder.Init(embedderConfig))
    {
        gUserOut->critical("\nFailed to initialize embedding model\n");
        return false;
    }
    gUserOut->info("\nEmbedding model loaded");
    return true;
}

bool tryInitVectorDB(WritableVectorDB &vectorDB, LLMPipelinesNative::ConfigType vectorDBConfig)
{
    if (!vectorDB.Init(vectorDBConfig))
    {
        gUserOut->critical("\nFailed to initialize vector database\n");
        return false;
    }
    return true;
}

bool checkEmbeddingModel(std::filesystem::path configPath, std::string query, std::string chunk)
{
    LLMPipelinesNative::ConfigType embedderConfig;
    LLMPipelinesNative::ConfigType vectorDBConfig;
    if (!tryLoadConfigs(configPath, embedderConfig, vectorDBConfig))
    {
        return false;
    }

    GenieLLMInternal::GenieEmbedder embedder{};
    if (!tryInitEmbedder(embedder, embedderConfig))
    {
        return false;
    }

    gUserOut->info("Checking embedding similarity...");
    LLMP_LOG_VERBOSE(std::format("Query length = {}, chunk length = {}", query.size(), chunk.size()));
    auto queryEmbedding = embedder.Generate(query, true);
    auto chunkEmbedding = embedder.Generate(chunk, true);
    if (queryEmbedding.empty() || chunkEmbedding.empty())
    {
        gUserOut->critical("\nFailed to generate embeddings\n");
        return false;
    }
    LLMP_LOG_VERBOSE(
        std::format("Embedding sizes: query = {}, chunk = {}", queryEmbedding.size(), chunkEmbedding.size()));

    // compute cosine similarity between q & c (query & chunk embeds)
    float cosineSim;
    {
        float qDotC = 0.0f;
        float qDotQ = 0.0f;
        float cDotC = 0.0f;
        for (size_t i = 0; i < queryEmbedding.size(); ++i)
        {
            qDotC += queryEmbedding[i] * chunkEmbedding[i];
            qDotQ += queryEmbedding[i] * queryEmbedding[i];
            cDotC += chunkEmbedding[i] * chunkEmbedding[i];
        }

        cosineSim = qDotC / std::sqrt(qDotQ * cDotC);
    }

    gUserOut->info("Embed check: cosine similarity = {:.1f}%\n", cosineSim * 100.0f);
    return true;
}

bool buildDatabase(std::filesystem::path configPath, std::filesystem::path docFilePath)
{
    if (!std::filesystem::is_regular_file(docFilePath))
    {
        gUserOut->critical("\nDocument file not found: {}\n", docFilePath.string());
        return false;
    }

    LLMPipelinesNative::ConfigType embedderConfig;
    LLMPipelinesNative::ConfigType vectorDBConfig;
    if (!tryLoadConfigs(configPath, embedderConfig, vectorDBConfig))
    {
        return false;
    }

    GenieLLMInternal::GenieEmbedder embedder{};
    if (!tryInitEmbedder(embedder, embedderConfig))
    {
        return false;
    }

    WritableVectorDB vectorDB{};
    if (!tryInitVectorDB(vectorDB, vectorDBConfig))
    {
        return false;
    }
    if (vectorDB.isLoaded())
    {
        // Init succeeding means either "loaded an existing database" or "ready to build a new one"; only this flag
        // tells the two apart, and building is refused rather than overwriting what is already on disk.
        gUserOut->critical("\nDatabase folder already exists: {}\n", vectorDB.getDbFolderPath().string());
        return false;
    }
    RAGDatabase database{&embedder, &vectorDB};

    gUserOut->info("Building database...");
    const auto buildStart = std::chrono::steady_clock::now();
    // save() below is the only thing that touches the filesystem, so failing part-way through leaves no partial
    // database behind -- the target folder is still absent and the command can simply be re-run.
    if (!database.build(docFilePath, Chunkers::forFile(docFilePath)))
    {
        gUserOut->critical("\nFailed to build database from: {}\n", docFilePath.string());
        return false;
    }
    const double buildSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - buildStart).count();

    if (!vectorDB.save())
    {
        gUserOut->critical("\nFailed to save database to: {}\n", vectorDB.getDbFolderPath().string());
        return false;
    }

    // save chunks debug file - just for debugging, not for loading later
    const auto &chunks = vectorDB.getChunks();
    auto chunksDebugPath = vectorDB.getDbFolderPath() / "chunks_debug.txt";
    LLMP_LOG_VERBOSE(std::format("Writing chunks debug file: {}", chunksDebugPath.string()));
    std::ofstream ofs{chunksDebugPath.string().c_str()};
    for (size_t iChunk = 0; iChunk < chunks.size(); ++iChunk)
    {
        ofs << std::format("CHUNK: index {} (num chunks = {})", iChunk, chunks.size()) << std::endl;
        ofs << std::endl;
        ofs << chunks[iChunk] << std::endl;
        ofs << std::endl;
    }
    ofs.close();

    gUserOut->info("Database built with {} chunks in {:.1f}s", chunks.size(), buildSeconds);
    gUserOut->info("Database saved to: {}\n", vectorDB.getDbFolderPath().string());
    return true;
}

bool queryDatabase(std::filesystem::path configPath, std::string query, unsigned int nResults)
{
    LLMPipelinesNative::ConfigType embedderConfig;
    LLMPipelinesNative::ConfigType vectorDBConfig;
    if (!tryLoadConfigs(configPath, embedderConfig, vectorDBConfig))
    {
        return false;
    }

    GenieLLMInternal::GenieEmbedder embedder{};
    if (!tryInitEmbedder(embedder, embedderConfig))
    {
        return false;
    }

    WritableVectorDB vectorDB{};
    if (!tryInitVectorDB(vectorDB, vectorDBConfig))
    {
        return false;
    }
    if (!vectorDB.isLoaded())
    {
        gUserOut->critical("\nDatabase not found at: {}\n", vectorDB.getDbFolderPath().string());
        return false;
    }
    gUserOut->info("Database loaded from: {}", vectorDB.getDbFolderPath().string());
    RAGDatabase database{&embedder, &vectorDB};

    LLMP_LOG_VERBOSE(std::format("Querying for {} results", nResults));
    std::vector<RAGDatabase::QueryResult> results;
    if (!database.query(query, nResults, results))
    {
        gUserOut->critical("\nQuery failed; see log for details\n");
        return false;
    }
    if (results.size() < nResults)
    {
        gUserOut->warn("Only {} of {} requested results found", results.size(), nResults);
    }
    gUserOut->info("\nTop {} results for \"{}\":\n", results.size(), query);
    for (size_t iResult = 0; iResult < results.size(); ++iResult)
    {
        const auto &result = results[iResult];
        // Chunkers terminate every line with a newline, so chunks always carry trailing whitespace; trim it so the
        // results do not print with blank lines between them.
        const auto chunkText = result.chunk.substr(0, result.chunk.find_last_not_of(" \t\r\n") + 1);
        gUserOut->info("[{}/{}] score {:.1f}%\n{}\n", (iResult + 1), results.size(), result.similarityScore * 100.0f,
                       chunkText);
    }
    return true;
}

void logSink(LLMPipelinesNative::ELogLevel level, std::string_view message, std::string_view categoryName,
             std::string_view context, std::string_view caller)
{
    std::string formatted = std::format("[{}]\t[{}] {}(): {}", categoryName, context, caller, message);
    switch (level)
    {
    case LLMPipelinesNative::ELogLevel::Error:
        spdlog::error(formatted);
        break;

    case LLMPipelinesNative::ELogLevel::Warning:
        spdlog::warn(formatted);
        break;

    // Deliberately demoted: the pipeline's Info and Verbose lines are internal diagnostics, so they land on spdlog's
    // debug/trace levels and stay hidden behind the default threshold rather than competing with user-facing output.
    case LLMPipelinesNative::ELogLevel::Info:
        spdlog::debug(formatted);
        break;

    case LLMPipelinesNative::ELogLevel::Verbose:
        spdlog::trace(formatted);
        break;
    }
}

int main(int argc, char **argv)
{
    // Chunk text and query results are UTF-8; without this the console mangles non-ASCII characters from documents.
    SetConsoleOutputCP(CP_UTF8);

    auto logger = spdlog::stdout_color_mt("rag-database-utility");
    spdlog::set_default_logger(logger);
    spdlog::set_pattern("%^[%Y-%m-%d %H:%M:%S.%e] [%l] %v%$"); // whole log line is colored by level's color
    // Diagnostics are off by default and opened up via the SPDLOG_LEVEL environment variable. Because logSink() maps
    // the pipeline's Info/Verbose onto debug/trace, SPDLOG_LEVEL must reach debug (or trace) to see any of them.
    spdlog::set_level(spdlog::level::err);
    spdlog::cfg::load_env_levels();

    // Separate logger for everything the user is meant to read: bare pattern, and pinned to info so the environment
    // variable above can raise diagnostic verbosity without silencing or reformatting normal output.
    gUserOut = spdlog::stdout_color_mt("output");
    gUserOut->set_pattern("%^%v%$");
    gUserOut->set_level(spdlog::level::info);

    LLMPipelinesNative::setDefaultLogSink(logSink);

    args::ArgumentParser parser{"RAG Database Utility - build and test aspects of RAG databases."};

    args::Group grpCommonArguments{parser, "Common Arguments", args::Group::Validators::DontCare,
                                   args::Options::Global};
    args::HelpFlag argHelp{grpCommonArguments, "help", "Show this help message and exit", {'h', "help"}};
    // Global, so it is accepted either side of the subcommand name. Note that the parser only enforces Required on
    // this group after it has already run the selected subcommand's handler, so the handlers below must cope with an
    // empty config path -- they report their own failure first and the "is required" error follows.
    args::ValueFlag<std::filesystem::path> argConfigPath{
        grpCommonArguments,
        "config-path",
        "Path to a JSON config file with embedding and vector database provider sections",
        {'f', "config_path"},
        args::Options::Required};

    args::Group grpCommands{parser, "Commands", args::Group::Validators::Xor};
    args::Command cmdEmbeddingCheck{
        grpCommands, "check-emb", "Compute similarity between a query and a chunk to check the embedding model used.",
        [&](args::Subparser &subparser) {
            args::ValueFlag<std::string> argQuery{
                subparser, "text", "Query text", {'q', "query"}, args::Options::Required};
            args::ValueFlag<std::string> argChunk{
                subparser, "text", "Chunk text", {'c', "chunk"}, args::Options::Required};

            subparser.Parse();
            g_exitSuccess = checkEmbeddingModel(argConfigPath.Get(), argQuery.Get(), argChunk.Get());
        }};
    args::Command cmdBuildDatabase{grpCommands, "build-db",
                                   "Build a RAG database from a document file and an embedding model.",
                                   [&](args::Subparser &subparser) {
                                       args::ValueFlag<std::filesystem::path> argDocTxtFilePath{
                                           subparser,
                                           "doc-path",
                                           "Path to the document file to chunk into the database; markdown "
                                           "(.md/.markdown) is chunked by heading, everything else falls back to "
                                           "plain-text paragraph chunking",
                                           {'d', "doc_path"},
                                           args::Options::Required};

                                       subparser.Parse();
                                       g_exitSuccess = buildDatabase(argConfigPath.Get(), argDocTxtFilePath.Get());
                                   }};
    args::Command cmdQueryDatabase{
        grpCommands, "query-db", "Query a built RAG database to observe results.", [&](args::Subparser &subparser) {
            args::ValueFlag<std::string> argQuery{
                subparser, "text", "Text to be queried against the database", {'q', "query"}, args::Options::Required};
            args::ValueFlag<unsigned int> argNumResults{
                subparser, "unsigned-int", "Desired number of results from the query", {'n', "num_results"}, 3};

            subparser.Parse();
            g_exitSuccess = queryDatabase(argConfigPath.Get(), argQuery.Get(), argNumResults.Get());
        }};

    try
    {
        // The subcommand handlers run inside ParseCLI, so g_exitSuccess is already set by the time it returns.
        parser.ParseCLI(argc, argv);
    }
    // args::Help derives from args::Error, so this must stay ahead of the handler below; swapping them would turn
    // --help into a failed run.
    catch (args::Help)
    {
        std::ostringstream usage;
        usage << parser;
        gUserOut->info("{}", usage.str());
    }
    catch (args::Error &e)
    {
        gUserOut->critical("\n{}\nRun with --help for usage.\n", e.what());
        g_exitSuccess = false;
    }

    return g_exitSuccess ? 0 : -1;
}
