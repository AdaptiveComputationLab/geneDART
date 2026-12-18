#include <algorithm>
#include <ranges>

#include "MultiModeApp.hpp"
#include "options.hpp"
#include "data.hpp"
#include "algorithm.hpp"


Options GetOptions(const int& argc, char** argv){
    Options Opt;

    Opt.AddString("SampleDefinitions",
            "s",
            "",
            "path to sample definition (CSV)",
            true);
    Opt.AddString("Expression",
            "e",
            "",
            "path to expression data (CSV)",
            true);
    Opt.AddString("PhenoA",
            "pa",
            "",
            "name of phenotype A",
            true);
    Opt.AddString("PhenoB",
            "pb",
            "",
            "name of phenotype B",
            true);
    Opt.AddString("network",
            "n",
            "",
            "path to network file",
            true);
    Opt.AddString("DAGdir",
            "d",
            "",
            "path to cached DAGs");
    Opt.AddInt("ModeCount",
            "m",
            "",
            "number of observational modes (>1)",
            true);
    Opt.AddInt("Bayes",
            "b",
            "1",
            "number of samples to take from STAN results, per chain",
            false);
    Opt.AddInt("BuffSize",
            "bs",
            "1000",
            "size for buffered incrementers (default = 1000)");
    Opt.AddDouble("Tau", 
            "t", 
            "0.9",
            "threshold for delta cutoff");
    Opt.AddString("SamplerPath",
            "sp",
            "",
            "path to STAN sampler",
            true);
    Opt.AddInt("Chains",
            "c",
            "1",
            "number of STAN chains");
    Opt.AddInt("Threads",
            "th",
            "1",
            "number of STAN threads");
    Opt.AddString("EdgeOutPath",
           "eo",
          "",
          "path to save output edge scores",
          true);

    Opt.ParseArgs(argc, argv);
    return Opt;
}

void Log(const std::string& msg){
    std::cout << "[LOG]: " << msg << std::endl;
}
void Log1(const std::string& msg){
    if(upcxx::rank_me() == 0) Log(msg);
}

std::string SampleInfo::AsString() const {
    return "Name: " + Name + "\n" +
        "PhenotypeName: " + PhenotypeName + "\n" +
        "ModeIdx: " + std::to_string(ModeIdx);
}

void CheckSampDefValid(const std::vector<DART::CSVRecord>& Recs) {
    if(Recs.size() < 3){
        throw std::runtime_error(
            "sample definitions file must have a header and at least two samples"
        );
    }
    DART::CSVRecord Header = Recs[0];
    std::unordered_set<std::string> Expected = {
        "SampleName",
        "PhenotypeName",
        "ModeIdx"
    };
    for(const auto& ExpKey : Expected){
        if(std::find(Header.begin(),
                   Header.end(),
                   ExpKey) == Header.end()){
            throw std::runtime_error(
                "expected sample definitions file to have key " + ExpKey
            );
        }
    }
}
DART::CsvElem SampleElemFromRec(const DART::CSVRecord& Rec,
        const std::unordered_map<std::string,size_t> HeaderMap){
    DART::CsvElem SampElem;
    std::unordered_set<std::string> Expected = {
        "SampleName",
        "PhenotypeName",
        "ModeIdx"
    };
    for(const auto& ExpKey : Expected){
        size_t ExpIdx = HeaderMap.at(ExpKey);
        if(Rec.size() <= ExpIdx){
            throw std::runtime_error(
                "malformed sample definition"
            );
        }
        SampElem.insert({ExpKey, Rec[ExpIdx]});
    }
    return SampElem;
}

std::unordered_map<std::string, size_t> GetHeaderMap(DART::CSVRecord Header){
    std::unordered_map<std::string, size_t> HeaderMap;
    for(size_t i = 0; i < Header.size(); i++){
        HeaderMap.insert({Header[i], i});
    }
    return HeaderMap;
}

std::unordered_map<std::string,SampleInfo> ReadSampleDefs(std::string Input){
    std::unordered_map<std::string,SampleInfo> SampleDefs;
    std::vector<DART::CSVRecord> Recs = DART::ReadCSV(Input);
    CheckSampDefValid(Recs);
    auto HeaderMap = GetHeaderMap(Recs[0]);
    for(const DART::CSVRecord& Rec : Recs | std::views::drop(1)){
        DART::CsvElem SampleElem = SampleElemFromRec(
                Rec,
                HeaderMap
        );
        SampleInfo Sample = {
            SampleElem.at("SampleName"),
            SampleElem.at("PhenotypeName"),
            static_cast<size_t>(std::stoi(SampleElem.at("ModeIdx")))
        };
        SampleDefs[Sample.Name] = Sample;
    }
    return SampleDefs;
}

void CheckExprValid(
        const std::vector<DART::CSVRecord>& Recs,
        const std::unordered_map<std::string,SampleInfo>& SampDefs){
    if(Recs.size() < 2){
        throw std::runtime_error(
            "expression csv should have a header and at least two nodes"
        );
    }
    auto Header = Recs[0];
    for(const auto& [SName, SDef]:SampDefs){
        if(std::find(Header.begin(),
                    Header.end(),
                    SName) == Header.end()){
            throw std::runtime_error(
                "expression csv header is missing sample " + SName
            );
        }
    }
    if(std::find(Header.begin(),
                Header.end(),
                "node") == Header.end()){
        throw std::runtime_error(
            "expression csv requires a node column"
        );
    }
}

std::expected<ModeToExprData, DART::Error> ParseExpr(
        uint64_t ModeCount,
        const DART::NodeTable& Nodes,
        const std::vector<DART::CSVRecord>& ExprRecs,
        const std::string& PhenotypeName,
        const std::unordered_map<std::string,SampleInfo>& SampleDefs){
    ModeToExprData Result{};
    for(uint64_t mi = 0; mi < ModeCount; mi++){
        Result[mi] = DART::ExprData{};
        for(auto ni = 0; ni < Nodes.ViewNodeNames().size(); ni++){
            Result.at(mi).push_back(std::vector<double>{});
        }
    }
    
    auto Err = DART::ValidateExprRecs(ExprRecs);
    if(Err.has_value()){
        return std::unexpected(Err.value());
    }

    auto HeaderMap = GetHeaderMap(ExprRecs[0]);
    auto NodeIdx = HeaderMap["node"];
    for(const auto& Rec : ExprRecs | std::views::drop(1)){
        auto NodeName = Rec[NodeIdx];
        for(const auto& [SName,SInfo]:SampleDefs){
            if(SInfo.PhenotypeName != PhenotypeName) continue;
            size_t idx = HeaderMap[SName];
            auto ExprVal = std::stof(Rec[idx]);
            auto ModeIdx = SInfo.ModeIdx;
            auto Ok = Nodes.LookupByName(NodeName);
            if(!Ok.has_value()){
                return std::unexpected(Ok.error());
            }
            auto NodeIdx = Ok.value();
            Result.at(ModeIdx)[NodeIdx].push_back(ExprVal);
        }
    }
    return Result;
}

std::vector<std::string> ReadNodeVector(const std::string &Input){
    std::vector<std::string> Nodes;
    std::vector<DART::CSVRecord> Recs = DART::ReadCSV(Input);
    auto HeaderMap = GetHeaderMap(Recs[0]);
    if(!HeaderMap.contains("node")) {
        throw std::runtime_error("expression csv requires node column");
    }
    size_t NodeIdx = HeaderMap["node"];
    for(const auto& Rec:Recs | std::views::drop(1)){
        if(NodeIdx >= Rec.size()){
            throw std::runtime_error("malformed expression csv");
        }
        Nodes.push_back(Rec[NodeIdx]);
    }
    return Nodes;
}

