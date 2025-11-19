#pragma once
#include "data.hpp"
#include "algorithm.hpp"
#include "options.hpp"
#include "networks.hpp"
#include <string>
#include <unordered_set>

struct PhenoLabels {
    std::unordered_set<std::string> LabelsA;
    std::unordered_set<std::string> LabelsB;
};

struct ExpressionData {
    DART::ExprMap ExprA;
    DART::ExprMap ExprB;
};

Options HandleArgs(const int& argc, char** argv);
size_t CheckExpressionHeader(const DART::CSVRecord& Header);
ExpressionData ReadExpressionFile(const std::string& FName,
        const PhenoLabels& PLabels);
PhenoLabels ReadPhenoFile(const std::string& FName);
DART::Network ReadNetworkFile(const std::string& FName);
