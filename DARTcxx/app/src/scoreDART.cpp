#include <upcxx/upcxx.hpp>
#include <vector>
#include <unordered_map>
#include <sstream>
#include <algorithm>
#include <print>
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

std::expected<std::unordered_map<DART::Edge, std::vector<double>>, DART::Error> ReadEdges(
    std::string FName,
    const DART::NodeTable& NTable){
    std::unordered_map<DART::Edge, std::vector<double>> Result;
    std::vector<DART::CSVRecord> EdgeProbRecords = DART::ReadCSV(FName);
    for(size_t i = 1; i < EdgeProbRecords.size(); i++){
        auto Ok = NTable.LookupByName(EdgeProbRecords[i][0]);
        if(!Ok.has_value()){
            return std::unexpected(Ok.error());
        }
        auto NodeA = Ok.value();
        Ok = NTable.LookupByName(EdgeProbRecords[i][1]);
        if(!Ok.has_value()){
            return std::unexpected(Ok.error());
        }
        auto NodeB = Ok.value();
        DART::Edge EdgeK(NodeA, NodeB);
        std::vector<double> Probs;
        for(size_t j = 2; j < EdgeProbRecords[i].size(); j++){
            Probs.push_back(std::stod(EdgeProbRecords[i][j]));
        }
        Result[EdgeK] = Probs;
    }
    return Result;
}

void Die(DART::Error Err){
    std::string tag = "[UNKNOWN]";
    switch (Err.EType) {
        case DART::ErrorType::DATA:
            tag = "[DATA]";
            break;
        case DART::ErrorType::NODETABLE:
            tag = "[NODETABLE]";
            break;
        default:
            break;
    }
    std::println(stderr, "exiting due to {} error", tag);
    std::exit(1);
}


int main(int argc, char** argv){
    upcxx::init();

    Options Opt;
    Opt.AddString("edgeProbs", "e", "", "path to edge prob CSV file", true);
    Opt.AddString("expr", "ex", "", "path to expr CSV file", true);
    Opt.AddString("net", "n", "", "path to net CSV file", true);
    Opt.AddString("outputFile", "o", "", "path to output node score CSV file", true);
    Opt.AddInt("bayes", "b", "", "number of bayes samples", true);
    Opt.AddInt("seed", "s", "0", "seed for RNG", false);
    Opt.AddInt("BuffSize", "bs", "1000", "buffer size for BufferedIncrementer", false);
    Opt.ParseArgs(argc, argv);

    size_t BuffSize = static_cast<size_t>(Opt.GetInt("BuffSize"));
    uint64_t Seed = static_cast<uint64_t>(Opt.GetInt("seed"));
    RNGSync Rgen(Seed);

    std::vector<DART::CSVRecord> ExprRecs = DART::ReadCSV(Opt.GetString("expr"));
    std::vector<DART::CSVRecord> NetRecs = DART::ReadCSV(Opt.GetString("net"));
    auto OkNodes = DART::BuildNodeTable(ExprRecs, NetRecs);
    if(!OkNodes.has_value()){
        Die(OkNodes.error());
    }
    auto Nodes = OkNodes.value();

    auto OkEdges = ReadEdges(Opt.GetString("edgeProbs"), Nodes);
    if(!OkEdges.has_value()){
        Die(OkEdges.error());
    }
    auto EdgeProbs = OkEdges.value();
    Log1("read " + std::to_string(EdgeProbs.size()) + " edges");
    
    //Compute the centrality of the original network
    DART::AsyncMap<uint32_t, double> OrigCentrMap;
    OrigCentrMap.Activate();
    DART::BufferedIncrementer<uint32_t, double> OrigCentrBuffInc(OrigCentrMap, BuffSize);
    upcxx::barrier();

    Log1("computing original centrality");
    DART::Network G;
    for(const auto& [Edge, Probs] : EdgeProbs){
        G.AddNodeIfMissing(Edge.NodeAId);
        G.AddNodeIfMissing(Edge.NodeBId);
        G.AddEdge(Edge.NodeAId, Edge.NodeBId);
    }
    auto GNodes = G.ViewNodeVector();
    DART::LinearDomain GDomain(GNodes.size());
    auto Start = GDomain.LocalOffset;
    auto End = GDomain.LocalOffset + GDomain.LocalSize;
    for(int i = Start; i < End; i++){
        DART::DAG  Prev;
        std::unordered_map<uint32_t, int> PathsTo;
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
    std::unordered_map<uint32_t, double> OrigCentr = OrigCentrMap.Collapse();

    DART::AsyncMap<uint32_t, double> NodeProbMap;
    DART::AsyncMap<uint32_t, double> NodeCentrMap;
    NodeProbMap.Activate();
    NodeCentrMap.Activate();

    DART::BufferedIncrementer<uint32_t, double> ProbBuffInc(NodeProbMap, BuffSize);
    DART::BufferedIncrementer<uint32_t, double> CentrBuffInc(NodeCentrMap, BuffSize);

    upcxx::barrier();
    DART::NodeSet AllNodes{};
    for(uint i = 0; i < Opt.GetInt("bayes"); i++){
        Log1("bayes sample " + std::to_string(i));
        DART::NodeSet SeenThisSample;
        DART::Network SampledNet;
        for(const auto& [EdgeK, ProbVec] : EdgeProbs){
            upcxx::progress();
            uint32_t NodeA = EdgeK.NodeAId;
            uint32_t NodeB = EdgeK.NodeBId;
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

        auto NodeVector = SampledNet.ViewNodeVector();
        auto EdgeVector = SampledNet.BuildEdgeVector();
        Log1("this sample has " + std::to_string(NodeVector.size()) + " nodes");
        Log1("this sample has " + std::to_string(EdgeVector.size()) + " edges");

        DART::LinearDomain Domain(NodeVector.size());
        for(uint ni = Domain.LocalOffset; ni < Domain.LocalOffset + Domain.LocalSize; ni++){
            DART::DAG Prev;
            std::unordered_map<uint32_t, int> PathsTo;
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

    std::unordered_map<uint32_t, double> RootProb = NodeProbMap.Collapse();
    std::unordered_map<uint32_t, double> RootCentr = NodeCentrMap.Collapse();

    if(upcxx::rank_me() == 0){
        std::vector<DART::CSVRecord> OutputRecords;
        std::vector<uint32_t> NodeVector;
        NodeVector.reserve(AllNodes.size());
        for(const auto& Node : AllNodes){ 
            NodeVector.push_back(Node);
        }

        std::unordered_map<uint32_t, int> OGRanks;
        std::unordered_map<uint32_t, int> NewRanks;
        auto CompareCentr = [&RootCentr](const uint32_t& a, const uint32_t& b) -> bool {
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
        auto CompareOrig = [&OrigCentr](const uint32_t& a, const uint32_t& b) -> bool {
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

        OutputRecords.emplace_back(std::vector<std::string>{"node", "prob", "centr", "centrRank", "originalCentrRank", "improvement"});
        for(const auto& Node : NodeVector){
            double NodeProb = 0.0;
            double NodeCentr = 0.0;
            double NodeCentrRank = static_cast<double>(NewRanks[Node]);
            double NodeOrigCentrRank = static_cast<double>(OGRanks[Node]);
            double NodeCentrImprovement = (NodeOrigCentrRank - NodeCentrRank)/(NodeOrigCentrRank + 1.0);
            if(RootProb.find(Node) != RootProb.end()) NodeProb = RootProb.at(Node);
            if(RootCentr.find(Node) != RootCentr.end()) NodeCentr = RootCentr.at(Node);

            auto LookupOk = Nodes.LookupById(Node);
            if(!LookupOk.has_value()){
                Die(LookupOk.error());
            }
            auto NodeName = LookupOk.value();

            OutputRecords.push_back(std::vector<std::string>{NodeName,
                    GetPrecString(NodeProb, 10), GetPrecString(NodeCentr, 10),
                    GetPrecString(NodeCentrRank, 10), GetPrecString(NodeOrigCentrRank, 10),
                    GetPrecString(NodeCentrImprovement, 10)});
        }

        DART::WriteCSV(OutputRecords, Opt.GetString("outputFile"));
    }
    upcxx::barrier();
    upcxx::finalize();
}
