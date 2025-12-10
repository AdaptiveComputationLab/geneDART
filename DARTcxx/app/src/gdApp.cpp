#include "gdApp.hpp"
#include <unordered_map>
#include <algorithm>
#include <fstream>
#include <cmath>
#include <sstream>

double CalcQ(double Rho,
        double Alpha,
        double Beta,
        uint Yes,
        uint No){
    double YesD = static_cast<double>(Yes);
    double NoD = static_cast<double>(No);
    double LogA = std::log(Rho) + YesD*std::log(Alpha) + NoD*std::log(1.0 - Alpha);
    double LogB = std::log(1.0 - Rho) + YesD*std::log(Beta) + NoD*std::log(1.0 - Beta);
    double Numerator = 0.0;
    double Denominator = 1.0;
    if( (LogA - LogB) > (LogB - LogA) ){
        Numerator = 1.0;
        Denominator = 1.0 + std::exp(LogB - LogA);
    } else {
        Numerator = std::exp(LogA - LogB);
        Denominator = std::exp(LogA - LogB) + 1.0;
    }
    return Numerator / Denominator;
}

Options HandleArgs(const int &argc, char **argv){
    Options Opt;
    Opt.AddString("expr", "e", "", "path to expression file (CSV)", true);
    Opt.AddString("pheno", "p", "", "path to phenotype label file (CSV)", true);
    Opt.AddString("network", "n", "", "path to network file (CSV)", true);
    Opt.AddString("sampler", "s", "", "path to sampler to use (executable)", true);
    Opt.AddString("edgeOut", "eo", "", "path to output edge scores (CSV)", true);
    Opt.AddDouble("threshold", "t", "99.0", "pct cutoff to determine changed paths");
    Opt.AddDouble("tauSampleSize", "ts", "0.1", "fraction of node pairs to use to estimate tau");
    Opt.AddInt("bayes", "b", "4", "number of bayes samples to estimate functions");
    Opt.AddInt("threads", "th", "1", "threads to use in the sampler");
    Opt.AddInt("chains", "c", "4", "chains to run with the sampler");
    Opt.AddInt("seed", "sd", "0", "rng seed. 0 generates one automatically");
    Opt.AddString("DAGdir", "d", "", "if set, use precomputed and cached DAGs at this directory");
    Opt.ParseArgs(argc, argv);
    return Opt;
}

GDApp::GDApp(const Options& Opt) :
    m_Opt(Opt),
    m_RNG(Opt.GetInt("seed")) {
 }

void GDApp::ReadDataFiles(){
    Log1("Reading phenotype labels from " + m_Opt.GetString("pheno"));
    m_PLabels = DART::ReadPhenoFile(m_Opt.GetString("pheno"));

    Log1("Reading expression data from " + m_Opt.GetString("expr"));
    m_Expr = DART::ReadExpressionFile(m_Opt.GetString("expr"), m_PLabels);

    Log1("Reading network data from " + m_Opt.GetString("network"));
    m_Net = DART::ReadNetworkFile(m_Opt.GetString("network"));
}

void GDApp::ComputeDeltas(){
    Log1("computing deltas");
    std::vector<std::string> NodesWithExpr;
   for(const auto& [Node, ExprVec] : m_Expr.ExprA){
        NodesWithExpr.push_back(Node);
    }

    m_Deltas.Activate();
    DART::ComputeDeltas(m_Deltas,
            m_Expr.ExprA,
            m_Expr.ExprB,
            NodesWithExpr,
            true);

    upcxx::barrier();
}

void GDApp::ObserveEdges(){

    //Activate the AsynMap
    //And create a local map
    m_EdgeObs.Activate();

    Log1("observing edges");
    const std::vector<std::string>& NodeVector = m_Net.GetNodeVector();
    size_t TaskCount = NodeVector.size();
    DART::AsyncTaskQueue Tasks(0, TaskCount);
    size_t LastProgress = 0;

    upcxx::barrier();
    upcxx::future<> RootFuture = upcxx::make_future();
    upcxx::future<> DeltaFuture = upcxx::make_future();
    std::unordered_map<DART::Edge, double> RequestedDeltas;
    std::unordered_map<DART::Edge, std::vector<DART::Edge>> TraversedEdges;
    while(true){
        upcxx::progress();
        
        //if we have more than 1 rank, we will let the root
        //rank simply hand out tasks, so that nobody is waiting for
        //the root rank to finish a task
        //TODO: This introduces the problem that running with 1 rank
        // produces no output during this loop ~ KL(2025/11/24)
        if(upcxx::rank_me() == 0 && upcxx::rank_n() > 1){
            size_t NextTask = Tasks.MasterCheck();
            if(NextTask >= TaskCount) break;
            if(NextTask - LastProgress > 100){
                double Progress = static_cast<double>(NextTask);
                double Total = static_cast<double>(TaskCount);
                std::cout << "[PROGRESS]: " << 100.0*Progress/Total << std::endl;
                LastProgress = NextTask;
            }
            continue;
        }

        //Workers grab tasks and do work
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= TaskCount) break;
        std::string Source = NodeVector[MyTask];
        
        //Either read the DAG from file
        //or generate it with BFS
        DART::DAG PrevDAG;
        if(m_Opt.GetString("DAGdir") != ""){
            std::string DAGPath = m_Opt.GetString("DAGdir") + "/DAG_" + Source + ".csv";
            PrevDAG = ReadCachedDAG(DAGPath);
        } else {
            PrevDAG = DART::BFS(m_Net, Source);
        }

        //iterate over target nodes
        //(starting from MyTask + 1 because the network is undirected)
        for(size_t j = MyTask+1; j < TaskCount; j++){
            std::string Target = NodeVector[j];
            if(Target == Source) continue;
            if(PrevDAG.find(Target) == PrevDAG.end()) continue;

            DART::Edge EndNodes(Target, Source);
            std::vector<DART::Edge> TravEdges = DART::TraverseAll(PrevDAG, Target);
            TraversedEdges.insert({EndNodes, TravEdges});

            auto Consume = [this, EndNodes, &TraversedEdges, &RootFuture](double Delta){
                if(Delta < 0.0) return;
                DART::ObsRecord Update = {0, 1};
                if(Delta > m_Tau){
                    Update.ChangeCount = 1;
                    Update.SameCount = 0;
                }
                else{
                    Update.ChangeCount = 0;
                    Update.SameCount = 1;
                }
                for(const auto& TraversedEdge : TraversedEdges.at(EndNodes)){
                    auto ObsFuture = m_EdgeObs.Inc(TraversedEdge, Update);
                    RootFuture = upcxx::when_all(RootFuture, ObsFuture);
                }
                //reclaim some memory
                TraversedEdges.erase(EndNodes);
            };
            auto SubFuture = m_Deltas.AtDef(EndNodes, -1.0).then(Consume);
            DeltaFuture = upcxx::when_all(DeltaFuture, SubFuture);
        }
        while(TraversedEdges.size() > 10){
            upcxx::progress();
        }
    }
    DeltaFuture.wait();
    RootFuture.wait();
    Tasks.Deactivate();
    upcxx::barrier();

    Log1("collecting dist record counts");
    DART::AsyncMap<DART::ObsRecord, int> DistRecords;
    DistRecords.Activate();
    //ensure everybody has activated the map
    upcxx::barrier();
    upcxx::future<> RecordFuture = upcxx::make_future();
    for(const auto& [EdgeK, RecordV] : m_EdgeObs.GetLocalMap()){
        RecordFuture = upcxx::when_all(RecordFuture,
                DistRecords.Inc(RecordV, 1));
    }
    RecordFuture.wait();
    upcxx::barrier();
    Log1("collapsing record counts");
    m_RecordCounts = DistRecords.Collapse();
    upcxx::barrier();
}

void GDApp::Log(std::string msg){
    std::cout << "[LOG]: " << msg <<  std::endl;
}
void GDApp::Log1(std::string msg){
    if(upcxx::rank_me() == 0)
        std::cout << "[LOG]: " << msg <<  std::endl;
}

DART::DAG GDApp::ReadCachedDAG(std::string FName){
    const std::string DAGFormatError = "DAG file requires the header \
                                        \"nodeA,nodeB\" and at least one edge";
    DART::DAG InputDAG;
    std::vector<DART::CSVRecord> Records = DART::ReadCSV(FName);
    if(Records.size() <= 1)
        throw std::invalid_argument(DAGFormatError);
    if(Records[0].size() != 2)
        throw std::invalid_argument(DAGFormatError);
    if(Records[0][0] != "nodeA" ||
            Records[0][1] != "nodeB")
        throw std::invalid_argument(DAGFormatError);

    for(const auto& Record : Records){
        std::string NodeA = Record[0];
        std::string NodeB = Record[1];
        if(InputDAG.find(NodeA) == InputDAG.end())
            InputDAG.insert({NodeA, std::unordered_set<std::string>()});
        if(InputDAG.find(NodeB) == InputDAG.end())
            InputDAG.insert({NodeB, std::unordered_set<std::string>()});
        InputDAG.at(NodeA).insert(NodeB);
    }

    return InputDAG;
}

void GDApp::EstimateTau(){
    Log1("estimating tau");
    size_t NumNodes = m_Expr.ExprA.size();
    size_t NumNodePairs = NumNodes*(NumNodes - 1)/2;
    double SamplePortion = m_Opt.GetDouble("tauSampleSize");
    double SampleSizeD = std::floor(SamplePortion*static_cast<double>(NumNodePairs));
    size_t SampleSize = static_cast<size_t>(SampleSizeD);

    std::vector<std::string> NodeVec;
    NodeVec.reserve(NumNodes);
    for(const auto& [Node, NodeExpr] : m_Expr.ExprA){
        NodeVec.push_back(Node);
    }

    double PctThreshold = m_Opt.GetDouble("threshold");
    std::vector<double> Samples;
    DART::AsyncTaskQueue Tasks(0, SampleSize);
    size_t LastProgress = 0;
    upcxx::future<> RootFuture = upcxx::make_future();
    while(true){
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= SampleSize) break;
        if(upcxx::rank_me() == 0){
            if(MyTask - LastProgress > 2000){
                double Progress = static_cast<double>(MyTask);
                double Total = static_cast<double>(SampleSize);
                std::cout << "[PROGRESS]: " << 100.0*Progress/Total << std::endl;
                LastProgress = MyTask;
            }
        }
        std::string NodeA = NodeVec[m_RNG.RandInt( 0, NumNodes - 1)];
        std::string NodeB = NodeVec[m_RNG.RandInt(0, NumNodes - 1)];
        while(NodeB == NodeA) NodeB = NodeVec[m_RNG.RandInt(0, NumNodes - 1)];

        auto Future = m_Deltas.At(DART::Edge(NodeA, NodeB)).then(
            [&Samples](double value){
                Samples.push_back(value);
            });
        RootFuture = upcxx::when_all(RootFuture, Future);
        upcxx::progress();
    }
    RootFuture.wait();
    std::sort(Samples.begin(), Samples.end());
    size_t TargetIDX = static_cast<double>(std::floor((PctThreshold/100.0)*static_cast<double>(Samples.size())));
    if(TargetIDX == Samples.size()){
        TargetIDX -= 1;
    }

    double MyTau = Samples[TargetIDX];
    Tasks.Deactivate();
    upcxx::barrier();

    m_Tau = upcxx::reduce_all(MyTau, upcxx::op_fast_add).wait()/static_cast<double>(upcxx::rank_n());
    Log1("tau = " + std::to_string(m_Tau));
    upcxx::barrier();
}

void GDApp::WriteSamplerInput(){
    if(upcxx::rank_me() != 0)
        return;
    
    Log1("writing sampler input to temporary file");

    std::string OutputFName = "tempChanges.json";
    std::ofstream File(OutputFName);
    if(!File) throw std::invalid_argument("could not open a temporary file to save input for sampler");
    
    size_t NumRecords = m_RecordCounts.size();
    std::vector<DART::ObsRecord> RecordVec;
    std::vector<int> CountVec;
    RecordVec.reserve(NumRecords);
    CountVec.reserve(NumRecords);
    for(const auto& [Record, Count] : m_RecordCounts){
        RecordVec.push_back(Record);
        CountVec.push_back(Count);
    }

    File << "{\"c\": " << NumRecords << ", \"X\": [";
    for(int i = 0; i < NumRecords; i++){
        File << RecordVec[i].ChangeCount;
        if(i < NumRecords - 1) File << ",";
    }
    File << "], \"N\" : [";
    for(int i = 0; i < NumRecords; i++){
        File << RecordVec[i].ChangeCount + RecordVec[i].SameCount; 
        if(i < NumRecords - 1) File << ",";
    }
    File << "], \"Y\" : [";
    for(int i = 0; i < NumRecords; i++){
        File << CountVec[i];
        if(i < NumRecords - 1) File << ",";
    }
    File << "]}";
}

void GDApp::RunSampler(){
    for(int i = 0; i < m_Opt.GetInt("chains"); i++){
        upcxx::barrier();
        std::string CMD = m_Opt.GetString("sampler");
        CMD += " sample data file=tempChanges.json num_threads=" +
            std::to_string(m_Opt.GetInt("threads")) +
            " output file=tempSamples.csv";
        if(upcxx::rank_me() == 0){
            std::system(CMD.c_str());
        }
        upcxx::barrier();
        std::vector<DART::CSVRecord> SampleRecords = DART::ReadCSV("tempSamples.csv");
        std::unordered_map<std::string, size_t> SampleHeaderMap;
        for(size_t hi = 0; hi < SampleRecords[0].size(); hi++){
            std::string Name = SampleRecords[0][hi];
            if(Name == "rho") SampleHeaderMap["rho"] = hi;
            if(Name == "rates.1") SampleHeaderMap["beta"] = hi;
            if(Name == "rates.2") SampleHeaderMap["alpha"] = hi;
        }

        for(size_t ri = SampleRecords.size() - m_Opt.GetInt("bayes"); ri < SampleRecords.size(); ri++){
            double rho = std::stod(SampleRecords[ri][SampleHeaderMap.at("rho")]);
            double alpha = std::stod(SampleRecords[ri][SampleHeaderMap.at("alpha")]);
            double beta = std::stod(SampleRecords[ri][SampleHeaderMap.at("beta")]);
            m_Samples.emplace_back(alpha, beta, rho);
        }
    }
    upcxx::barrier();
}

void GDApp::WriteEdgeProbs(){
    Log1("Writing edge probs");

    typedef upcxx::dist_object<std::string> DistObjString;

    std::unordered_map<DART::Edge, DART::ObsRecord> LocalMap = m_EdgeObs.GetLocalMap();
    std::cout << "[INFO]: Rank " << upcxx::rank_me() << " has " << LocalMap.size() << " edge keys" << std::endl;
    std::ostringstream oss;
    for(const auto& [EdgeK, ORecord] : LocalMap){
        oss << EdgeK.NodeA << ",";
        oss << EdgeK.NodeB;
        for(const auto& Sample : m_Samples){
            double Q = CalcQ(Sample.Rho,
                    Sample.Alpha,
                    Sample.Beta,
                    ORecord.ChangeCount,
                    ORecord.SameCount);
            oss << "," << std::fixed << std::setprecision(10) << Q;
        }
        oss << "\n";
    }
    DistObjString DString({oss.str()});
    
    int RankN = upcxx::rank_n();
    double Ranks = static_cast<double>(RankN);
    int Rounds = static_cast<int>(ceil(log2(Ranks)));
    int Me = upcxx::rank_me();
    int Div = 2;
    int Offset = 1;
    for(int i = 0; i < Rounds; i++){
        upcxx::barrier();
        auto Work = [](const DistObjString& r_DString) -> std::string {
            return *r_DString;
        };
        if(Me % Div == 0 && Me + Offset < RankN){
            if(Me == 0){
                std::cout << "[INFO]: Rank " << Me <<
                " Got Data From " <<
                Me + Offset << std::endl;
            }
            std::string Other = upcxx::rpc(Me + Offset, Work, DString).wait();
            *DString += Other;
        }
        Div *= 2;
        Offset *= 2;
    }
    upcxx::barrier();

    if(upcxx::rank_me() == 0){
        std::stringstream HeaderStream;
        HeaderStream << "nodeA,nodeB";
        for(size_t i = 0; i < m_Samples.size(); i++){
            HeaderStream << ",Q_" << std::to_string(i);
        }
        HeaderStream << "\n";
        std::string OutputString = HeaderStream.str() + *DString;
        DART::WriteString(OutputString, m_Opt.GetString("edgeOut"));
    }
    upcxx::barrier();
}

void GDApp::CleanUp(){
    std::remove("tempChanges.json");
    std::remove("tempSamples.csv");
}
