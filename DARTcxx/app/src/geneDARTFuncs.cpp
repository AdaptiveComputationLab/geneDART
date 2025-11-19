#include "geneDARTFuncs.hpp"
#include <unordered_map>

size_t CheckExpressionHeader(const DART::CSVRecord& Header){
    if(std::find(Header.begin(), Header.end(), "node") == Header.end()){
        throw std::invalid_argument("expression csv should have a node column");
    }
    if(Header.size() < 3){
        throw std::invalid_argument("expression csv should have a node column and at least two sample columns");
    }
    return Header.size() - 1;
}

DART::ExprMap ReadExpressionFile(const std::string& FName){
    std::vector<DART::CSVRecord> ExprRecords = DART::ReadCSV(FName);
    size_t NumSamples = CheckExpressionHeader(ExprRecords[0]);
    if(ExprRecords.size() <= 1){
        throw std::invalid_argument("expression csv should have data for at least one node");
    }

    std::unordered_map<std::string, size_t> HeaderMap;
    for(size_t i = 0; i < ExprRecords[0].size(); i++)
        HeaderMap.insert({ExprRecords[0][i], i});

    DART::ExprMap ExprData;

    for(size_t i = 1; i < ExprRecords.size(); i++){
        std::vector<double> ExprVec;
        std::string NodeName;
        ExprVec.reserve(NumSamples);
        for(size_t j = 0; j < ExprRecords[i].size(); j++){
            if(HeaderMap["node"] == j) NodeName = ExprRecords[i][j];
            else ExprVec.push_back(std::stod(ExprRecords[i][j]));
        }
        if(ExprVec.size() != NumSamples){
            throw std::invalid_argument("the expression data should have the same number of samples for all nodes");
        }
        ExprData[NodeName] = ExprVec;
    }
    return ExprData;
}

Options HandleArgs(const int &argc, char **argv){
    Options Opt;
    Opt.AddString("expr", "e", "");
    Opt.AddString("pheno", "p", "");
    Opt.AddString("network", "n", "");
    Opt.AddString("sampler", "s", "");
    Opt.AddString("edgeOut", "eo", "");
    Opt.AddString("nodeOut", "no", "");
    Opt.AddDouble("tau", "t", "1.0");
    Opt.AddInt("bayes", "b", "4");
    Opt.AddInt("threads", "th", "1");
    Opt.AddInt("chains", "c", "4");
    Opt.ParseArgs(argc, argv);
    return Opt;
}

