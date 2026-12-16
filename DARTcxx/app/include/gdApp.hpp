#pragma once
#include "data.hpp"
#include "algorithm.hpp"
#include "options.hpp"
#include "networks.hpp"
#include "rng.hpp"
#include <string>

/**
 * Handles the geneDART pipeline by
 * loading input expression data and processing
 * it using the DART algorithm, ultimately producing
 * scores for nodes and edges
 */
class GDApp {
    public:
        /**
         *@brief constructor for GDApp
         *@param Opt an Options object containing parameter values
         */
        GDApp(const Options& Opt);

        /**
         *@brief reads expression CSVs
         * a phenotype file, and
         * a network file
         */
        void ReadDataFiles();

        /**
         *@brief computes a delta value for each node pair
         */
        void ComputeDeltas();

        /**
         *@brief estimates tau
         * given a threshold percentage
         */
        void EstimateTau();

        /**
         *@brief counts edge observations based on delta values
         */
        void ObserveEdges();

        /**
         *@brief writes the sampler input file (JSON)
         */
        void WriteSamplerInput();

        /**
         *@brief runs the STAN sampler binary
         */
        void RunSampler();

        /**
         * @brief cleans temporary generated files
         */
        void CleanUp();

        /**
         *@brief writes the edge probs to disk
         */
        void WriteEdgeProbs();
        /**
         *@brief logs a message on each rank
         */
        void Log(std::string Msg);

        /**
         *@brief logs a message on rank 0
         */
        void Log1(std::string Msg);
    
    private:
        DART::DAG ReadCachedDAG(std::string FName);
    private:
        Options m_Opt;
        DART::ExpressionData m_Expr;
        DART::ExprData m_ExprA;
        DART::ExprData m_ExprB;
        DART::NodeTable m_Nodes;
        DART::PhenoLabels m_PLabels;
        DART::Network m_Net;
        std::unordered_map<DART::Edge, float> m_Deltas;
        std::vector<uint32_t> m_LocalSources;
        DART::AsyncMap<DART::Edge, DART::ObsRecord> m_EdgeObs;
        std::unordered_map<DART::ObsRecord, int> m_RecordCounts;
        float m_Tau;
        RNG m_RNG;
        std::vector<DART::SampleData> m_Samples;
        std::string m_Prefix;
};

Options HandleArgs(const int& argc, char** argv);
