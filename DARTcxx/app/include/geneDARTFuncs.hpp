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

class GDApp {
    public:
        GDApp(const Options& Opt);
        void ReadDataFiles();
        void ComputeDeltas();
        void ObserveEdges();
        void Log(std::string Msg);
        void Log1(std::string Msg);
    private:
        Options m_Opt;
        ExpressionData m_Expr;
        PhenoLabels m_PLabels;
        DART::Network m_Net;
        DART::AsyncMap<DART::Edge, double> m_Deltas;
        DART::AsyncMap<DART::Edge, DART::ObsRecord> m_EdgeObs;
};

Options HandleArgs(const int& argc, char** argv);
size_t CheckExpressionHeader(const DART::CSVRecord& Header);
ExpressionData ReadExpressionFile(const std::string& FName,
        const PhenoLabels& PLabels);
PhenoLabels ReadPhenoFile(const std::string& FName);
DART::Network ReadNetworkFile(const std::string& FName);
