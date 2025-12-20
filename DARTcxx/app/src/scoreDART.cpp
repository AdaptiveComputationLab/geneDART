#include <upcxx/upcxx.hpp>
#include <vector>
#include <unordered_map>
#include <sstream>
#include <algorithm>
#include "options.hpp"
#include "data.hpp"
#include "networks.hpp"
#include "parallel.hpp"
#include "rng.hpp"

void Log1(std::string Msg){
    if(upcxx::rank_me() == 0)
        std::cout << "[LOG]: " << Msg << std::endl;
}

std::string GetPrecString(double Value, int Prec){
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(Prec) << Value;
    return oss.str();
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
    Opt.AddInt("seed", "s", "0", "seed for RNG", false);
    Opt.AddInt("BuffSize", "bs", "1000", "buffer size for BufferedIncrementer", false);
    Opt.ParseArgs(argc, argv);

    size_t BuffSize = static_cast<size_t>(Opt.GetInt("BuffSize"));
    uint64_t Seed = static_cast<uint64_t>(Opt.GetInt("seed"));
    RNGSync Rgen(Seed);

    std::unordered_map<DART::Edge, std::vector<double>> EdgeProbs = ReadEdges(Opt.GetString("edgeProbs"));
    Log1("read " + std::to_string(EdgeProbs.size()) + " edges");
    
    //Compute the centrality of the original network
    DART::AsyncMap<std::string, double> OrigCentrMap;
    OrigCentrMap.Activate();
    DART::BufferedIncrementer<std::string, double> OrigCentrBuffInc(OrigCentrMap, BuffSize);
    upcxx::barrier();

    Log1("computing original centrality");
    DART::Network G;
    for(const auto& [Edge, Probs] : EdgeProbs){
        G.AddNodeIfMissing(Edge.NodeA);
        G.AddNodeIfMissing(Edge.NodeB);
        G.AddEdge(Edge.NodeA, Edge.NodeB);
    }
    std::vector<std::string> GNodes = G.GetNodeVector();
    DART::LinearDomain GDomain(GNodes.size());
    auto Start = GDomain.LocalOffset;
    auto End = GDomain.LocalOffset + GDomain.LocalSize;
    for(int i = Start; i < End; i++){
        DART::DAG  Prev;
        std::unordered_map<std::string, int> PathsTo;
        DART::BFSCentrality(G, GNodes[i], PathsTo, Prev);
        for(int j = Start+1; j < GNodes.size(); j++){
            if(Prev.at(GNodes[j]).size() == 0){
                continue;
            }
            DART::TravCentr(Prev, GNodes[j], PathsTo,
                    OrigCentrBuffInc);
            upcxx::progress();
        }
    }
    OrigCentrBuffInc.FlushAll();
    OrigCentrBuffInc.Wait();
    upcxx::barrier();
    std::unordered_map<std::string, double> OrigCentr = OrigCentrMap.Collapse();

    DART::AsyncMap<std::string, double> NodeProbMap;
    DART::AsyncMap<std::string, double> NodeCentrMap;
    NodeProbMap.Activate();
    NodeCentrMap.Activate();

    DART::BufferedIncrementer<std::string, double> ProbBuffInc(NodeProbMap, BuffSize);
    DART::BufferedIncrementer<std::string, double> CentrBuffInc(NodeCentrMap, BuffSize);

    upcxx::barrier();
    std::unordered_set<std::string> AllNodes;
    for(uint i = 0; i < Opt.GetInt("bayes"); i++){
        Log1("bayes sample " + std::to_string(i));
        DART::NodeSet SeenThisSample;
        DART::Network SampledNet;
        for(const auto& [EdgeK, ProbVec] : EdgeProbs){
            upcxx::progress();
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
                    double IncValue = 1.0 / (static_cast<double>(Opt.GetInt("bayes") * upcxx::rank_n()));
                    ProbBuffInc.Inc(NodeA, IncValue);
                }
                if(SeenThisSample.find(NodeB) == SeenThisSample.end()){
                    SeenThisSample.insert(NodeB);
                    double IncValue = 1.0 / (static_cast<double>(Opt.GetInt("bayes") * upcxx::rank_n()));
                    ProbBuffInc.Inc(NodeB, IncValue);
                }
            }
        }

        std::vector<std::string> NodeVector = SampledNet.GetNodeVector();
        std::vector<DART::Edge> EdgeVector = SampledNet.GetEdgeVector();
        Log1("this sample has " + std::to_string(NodeVector.size()) + " nodes");
        Log1("this sample has " + std::to_string(EdgeVector.size()) + " edges");

        DART::LinearDomain Domain(NodeVector.size());
        for(uint ni = Domain.LocalOffset; ni < Domain.LocalOffset + Domain.LocalSize; ni++){
            DART::DAG Prev;
            std::unordered_map<std::string, int> PathsTo;
            DART::BFSCentrality(SampledNet, NodeVector[ni], PathsTo, Prev);
            for(int j = ni + 1; j < NodeVector.size(); j++){
                if(Prev.at(NodeVector[j]).size() == 0){
                    continue;
                }
                DART::TravCentr(Prev, NodeVector[j], PathsTo,
                       CentrBuffInc);
                upcxx::progress();
            }
        }
        ProbBuffInc.FlushAll();
        CentrBuffInc.FlushAll();
        ProbBuffInc.Wait();
        CentrBuffInc.Wait();
        upcxx::barrier();
    }
    upcxx::barrier();
    Log1("read " + std::to_string(EdgeProbs.size()) + " edges");
    Log1("read " + std::to_string(AllNodes.size()) + " nodes");

    std::unordered_map<std::string, double> RootProb = NodeProbMap.Collapse();
    std::unordered_map<std::string, double> RootCentr = NodeCentrMap.Collapse();

    if(upcxx::rank_me() == 0){
        std::vector<DART::CSVRecord> OutputRecords;
        std::vector<std::string> NodeVector;
        NodeVector.reserve(AllNodes.size());
        for(const auto& Node : AllNodes){ 
            NodeVector.push_back(Node);
        }

        std::unordered_map<std::string, int> OGRanks;
        std::unordered_map<std::string, int> NewRanks;
        auto CompareCentr = [&RootCentr](const std::string& a, const std::string& b) -> bool {
            double ACentr = 0.0;
            double BCentr = 0.0;
            if(RootCentr.find(a) != RootCentr.end()){
                ACentr = RootCentr.at(a);
            }
            if(RootCentr.find(b) != RootCentr.end()){
                BCentr = RootCentr.at(b);
            }
            return ACentr > BCentr;
        };
        auto CompareOrig = [&OrigCentr](const std::string& a, const std::string& b) -> bool {
            double ACentr = 0.0;
            double BCentr = 0.0;
            if(OrigCentr.find(a) != OrigCentr.end()){
                ACentr = OrigCentr.at(a);
            }
            if(OrigCentr.find(b) != OrigCentr.end()){
                BCentr = OrigCentr.at(b);
            }
            return ACentr > BCentr;
        };
        std::sort(NodeVector.begin(), NodeVector.end(), CompareOrig);
        for(int i = 0; i < NodeVector.size(); i++){
            OGRanks[NodeVector[i]] = i;
        }
        std::sort(NodeVector.begin(), NodeVector.end(), CompareCentr);
        for(int i = 0; i < NodeVector.size(); i++){
            NewRanks[NodeVector[i]] = i;
        }

        auto CompareRanks = [&NewRanks, &OGRanks](const std::string& a, const std::string& b) -> bool {
            double ImprovementA = ( OGRanks.at(a) - NewRanks.at(a) )/ (OGRanks.at(a) + 1.0);
            double ImprovementB = ( OGRanks.at(b) - NewRanks.at(b) )/ (OGRanks.at(b) + 1.0);
            return ImprovementA > ImprovementB;
        };
        std::sort(NodeVector.begin(), NodeVector.end(), CompareRanks);

        OutputRecords.emplace_back(std::vector<std::string>{"node", "prob", "centr", "centrRank", "originalCentrRank", "improvement"});
        for(const auto& Node : NodeVector){
            double NodeProb = 0.0;
            double NodeCentr = 0.0;
            double NodeCentrRank = static_cast<double>(NewRanks[Node]);
            double NodeOrigCentrRank = static_cast<double>(OGRanks[Node]);
            double NodeCentrImprovement = (NodeOrigCentrRank - NodeCentrRank)/(NodeOrigCentrRank + 1.0);
            if(RootProb.find(Node) != RootProb.end()) NodeProb = RootProb.at(Node);
            if(RootCentr.find(Node) != RootCentr.end()) NodeCentr = RootCentr.at(Node);

            OutputRecords.push_back(std::vector<std::string>{Node,
                    GetPrecString(NodeProb, 10), GetPrecString(NodeCentr, 10),
                    GetPrecString(NodeCentrRank, 10), GetPrecString(NodeOrigCentrRank, 10),
                    GetPrecString(NodeCentrImprovement, 10)});
        }

        DART::WriteCSV(OutputRecords, Opt.GetString("outputFile"));
    }
    upcxx::barrier();
    upcxx::finalize();
}
