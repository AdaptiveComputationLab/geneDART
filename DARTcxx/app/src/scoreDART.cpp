#include <upcxx/upcxx.hpp>
#include <vector>
#include <unordered_map>
#include <sstream>
#include "options.hpp"
#include "data.hpp"
#include "networks.hpp"
#include "parallel.hpp"
#include "rng.hpp"

void Log1(std::string Msg){
    if(upcxx::rank_me() == 0)
        std::cout << "[LOG]: " << Msg << std::endl;
}

std::unordered_map<DART::Edge, std::vector<double>> ReadEdges(std::string FName){
    std::unordered_map<DART::Edge, std::vector<double>> Result;
    std::vector<DART::CSVRecord> EdgeProbRecords = DART::ReadCSV(FName);
    for(size_t i = 1; i < EdgeProbRecords.size(); i++){
        DART::Edge EdgeK(EdgeProbRecords[i][0], EdgeProbRecords[i][1]);
        std::vector<double> Probs;
        for(size_t j = 2; j < EdgeProbRecords[i].size(); j++){
            Probs.push_back(std::stod(EdgeProbRecords[i][j]));
        }
        Result[EdgeK] = Probs;
    }
    return Result;
}

int main(int argc, char** argv){
    upcxx::init();

    Options Opt;
    Opt.AddString("edgeProbs", "e", "", "path to edge prob CSV file", true);
    Opt.AddString("outputFile", "o", "", "path to output node score CSV file", true);
    Opt.AddInt("bayes", "b", "", "number of bayes samples", true);
    Opt.AddInt("seed", "s", "0", "seed for RNG, 0 generates a seed for you", false);
    Opt.ParseArgs(argc, argv);

    uint64_t Seed = static_cast<uint64_t>(Opt.GetInt("seed"));
    if(Seed != 0) Seed += upcxx::rank_me();
    RNG Rgen(Seed);

    std::unordered_map<DART::Edge, std::vector<double>> EdgeProbs = ReadEdges(Opt.GetString("edgeProbs"));

    std::unordered_map<std::string, double> NodeProbMap;
    std::unordered_map<std::string, double> NodeCentrMap;
    std::unordered_set<std::string> AllNodes;
    for(uint i = 0; i < Opt.GetInt("bayes"); i++){
        Log1("bayes sample " + std::to_string(i));
        DART::NodeSet SeenThisSample;
        DART::Network SampledNet;
        for(const auto& [EdgeK, ProbVec] : EdgeProbs){
            std::string NodeA = EdgeK.NodeA;
            std::string NodeB = EdgeK.NodeB;
            AllNodes.insert(NodeA);
            AllNodes.insert(NodeB);
            double QMean = DART::VectorMean(ProbVec);
            if(Rgen.RandDouble(0.0, 1.0) < QMean){
                SampledNet.AddNodeIfMissing(NodeA);
                SampledNet.AddNodeIfMissing(NodeB);
                SampledNet.AddEdge(NodeA, NodeB);
                if(SeenThisSample.find(NodeA) == SeenThisSample.end()){
                    SeenThisSample.insert(NodeA);
                    NodeProbMap[NodeA] += 1.0 / static_cast<double>(Opt.GetInt("bayes"));
                }
                if(SeenThisSample.find(NodeB) == SeenThisSample.end()){
                    SeenThisSample.insert(NodeB);
                    NodeProbMap[NodeB] += 1.0 / static_cast<double>(Opt.GetInt("bayes"));
                }
            }
        }
        
        std::vector<std::string> NodeVector = SampledNet.GetNodeVector();
        std::vector<DART::Edge> EdgeVector = SampledNet.GetEdgeVector();
        Log1("this sample has " + std::to_string(NodeVector.size()) + " nodes");
        Log1("this sample has " + std::to_string(EdgeVector.size()) + " edges");
        for(uint ni = 0; ni < NodeVector.size(); ni++){
            DART::DAG SampleDAG = DART::BFS(SampledNet, NodeVector[ni]);
            for(uint nj = ni + 1; nj < NodeVector.size(); nj++){
                std::unordered_map<std::string, double> CentrTerm = DART::ComputeCentrTerm(SampleDAG,
                        NodeVector[ni], NodeVector[nj]);
                for(const auto& [Node, Centr] : CentrTerm){
                    NodeCentrMap[Node] += Centr / static_cast<double>(Opt.GetInt("bayes"));
                }
            }
        }
    }
    Log1("read " + std::to_string(EdgeProbs.size()) + " edges");
    Log1("read " + std::to_string(AllNodes.size()) + " nodes");

    std::vector<DART::CSVRecord> OutputRecords;
    std::vector<std::string> NodeVector;
    NodeVector.reserve(AllNodes.size());
    for(const auto& Node : AllNodes){ 
        NodeVector.push_back(Node);
    }
    OutputRecords.emplace_back(std::vector<std::string>{"node", "prob", "centr"});
    for(const auto& Node : NodeVector){
        double NodeProb = 0.0;
        double NodeCentr = 0.0;
        if(NodeProbMap.find(Node) != NodeProbMap.end()) NodeProb = NodeProbMap.at(Node);
        if(NodeCentrMap.find(Node) != NodeCentrMap.end()) NodeCentr = NodeCentrMap.at(Node);

        std::ostringstream oss;
        std::ostringstream oss1;
        oss << std::fixed << std::setprecision(10) << NodeProb;
        oss1 << std::fixed << std::setprecision(10) << NodeCentr;
        std::string NodeProbStr = oss.str();
        std::string NodeCentrStr = oss1.str();
        OutputRecords.push_back(std::vector<std::string>{Node, NodeProbStr, NodeCentrStr});
    }

    DART::WriteCSV(OutputRecords, Opt.GetString("outputFile"));

    upcxx::finalize();
}
