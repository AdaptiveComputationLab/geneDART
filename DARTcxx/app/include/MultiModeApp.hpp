#pragma once

#include "options.hpp"
#include "data.hpp"

using ModeToExprData = std::unordered_map<uint64_t, DART::ExprData>;

Options GetOptions(const int& argc, char** argv);
void Log(const std::string& msg);
void Log1(const std::string& msg);

struct SampleInfo {
    std::string Name;
    std::string PhenotypeName;
    uint64_t ModeIdx;

    std::string AsString() const;
};

void CheckSampDefValid(const std::vector<DART::CSVRecord>& Recs);
DART::CsvElem SampleElemFromRec(const DART::CSVRecord& Rec,
        const std::unordered_map<std::string,size_t> HeaderMap);
std::unordered_map<std::string, size_t> GetHeaderMap(DART::CSVRecord Header);
std::unordered_map<std::string,SampleInfo> ReadSampleDefs(std::string Input);

std::expected<ModeToExprData, DART::Error> ParseExpr(
    uint64_t ModeCount,
    const DART::NodeTable& Nodes,
    const std::vector<DART::CSVRecord>& ExprRecs,
    const std::string& PhenotypeName,
    const std::unordered_map<std::string,SampleInfo>& SampleDefs
);

std::vector<std::string> ReadNodeVector(const std::string& Input);
