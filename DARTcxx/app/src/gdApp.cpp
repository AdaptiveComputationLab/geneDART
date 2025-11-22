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
    Opt.AddString("nodeOut", "no", "", "path to output node scores (CSV)", true);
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
    CheckArgs();
 }

void GDApp::CheckArgs(){
    bool Pass = true;
    if(m_Opt.GetString("expr") == ""){
        Log1("please provide an expression file (-e or --expr)");
        Pass = false;
    }
    if(m_Opt.GetString("pheno") == ""){
        Log1("please provide a pheno file (-p or --pheno)");
        Pass = false;
    }
    if(m_Opt.GetString("network") == ""){
        Log1("please provide a network file (-n or --network)");
        Pass = false;
    }
    if(m_Opt.GetString("sampler") == ""){
        Log1("please provide a sampler file (-s or --sampler)");
        Pass = false;
    }
    if(m_Opt.GetString("edgeOut") == ""){
        Log1("please provide an output edge file (-eo or --edgeOut)");
        Pass = false;
    }
    if(m_Opt.GetString("nodeOut") == ""){
        Log1("please provide an output node file (-no or --nodeOut)");
        Pass = false;
    }
    if(!Pass){
        exit(0);
    }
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

    m_EdgeObs.Activate();

    Log1("observing edges");
    const std::vector<std::string>& NodeVector = m_Net.GetNodeVector();
    size_t TaskCount = NodeVector.size();
    DART::AsyncTaskQueue Tasks(0, TaskCount);
    size_t LastProgress = 0;

    upcxx::barrier();
    upcxx::future<> RootFuture = upcxx::make_future();
    while(true){
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= TaskCount) break;
        std::string Source = NodeVector[MyTask];
        if(upcxx::rank_me() == 0){
            if(MyTask - LastProgress > 100){
                double Progress = static_cast<double>(MyTask);
                double Total = static_cast<double>(TaskCount);
                std::cout << "[PROGRESS]: " << 100.0*Progress/Total << std::endl;
                LastProgress = MyTask;
            }
        }
        DART::DAG PrevDAG;
        if(m_Opt.GetString("DAGdir") != ""){
            std::string DAGPath = m_Opt.GetString("DAGdir") + "/DAG_" + Source + ".csv";
            PrevDAG = ReadCachedDAG(DAGPath);
        } else {
            PrevDAG = DART::BFS(m_Net, Source);
        }
        for(size_t j = MyTask+1; j < TaskCount; j++){
            std::string Target = NodeVector[j];
            if(Target == Source) continue;
            if(PrevDAG.find(Target) == PrevDAG.end()) continue;
            if(!m_Deltas.Contains(DART::Edge(Target, Source)).wait()) continue;
            double Delta = m_Deltas.At(DART::Edge(Target, Source)).wait();
            DART::ObsRecord Update;
            if(Delta > m_Tau){
                Update.ChangeCount = 1;
                Update.SameCount = 0;
            } else {
                Update.ChangeCount = 0;
                Update.SameCount = 1;
            }
            auto Work = DART::CountObservations(PrevDAG, Target, Update, m_EdgeObs);
            RootFuture = upcxx::when_all(RootFuture, Work);
            upcxx::progress();
        }
    }
    RootFuture.wait();
    Tasks.Deactivate();
    upcxx::barrier();

    Log1("collapsing record counts");
    RootFuture = upcxx::make_future();
    if(upcxx::rank_me() == 0){
        for(size_t i = 0; i < NodeVector.size(); i++){
            for(size_t j = i+1; j < NodeVector.size(); j++){
                if(!m_Net.HasEdge(NodeVector[i],NodeVector[j])) continue;
                DART::Edge EdgeK(NodeVector[i], NodeVector[j]);
                if(!m_EdgeObs.Contains(EdgeK).wait()) continue;
                auto Future = m_EdgeObs.At(EdgeK).then(
                    [this](DART::ObsRecord RecordVal){
                        this->m_RecordCounts[RecordVal]++;
                    });
                RootFuture = upcxx::when_all(RootFuture, Future);
            }
        }
    }
    RootFuture.wait();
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
            if(MyTask - LastProgress > 500){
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
    upcxx::barrier();
    if(upcxx::rank_me() != 0)
        return;
    for(int i = 0; i < m_Opt.GetInt("chains"); i++){
        std::string CMD = m_Opt.GetString("sampler");
        CMD += " sample data file=tempChanges.json num_threads=" +
            std::to_string(m_Opt.GetInt("threads")) +
            " output file=tempSamples.csv";
        int Result = std::system(CMD.c_str());
        if(Result != 0) throw std::runtime_error("received bad error code from STAN");

        std::vector<DART::CSVRecord> SampleRecords = DART::ReadCSV("tempSamples.csv");
        std::unordered_map<std::string, size_t> SampleHeaderMap;
        for(size_t hi = 0; hi < SampleRecords[0].size(); hi++){
            std::string Name = SampleRecords[0][hi];
            if(Name == "rho") SampleHeaderMap["rho"] = hi;
            if(Name == "rates.1") SampleHeaderMap["beta"] = hi;
            if(Name == "rates.2") SampleHeaderMap["alpha"] = hi;
        }

        for(size_t ri = 1; ri < SampleRecords.size(); ri++){
            double rho = std::stod(SampleRecords[ri][SampleHeaderMap.at("rho")]);
            double alpha = std::stod(SampleRecords[ri][SampleHeaderMap.at("alpha")]);
            double beta = std::stod(SampleRecords[ri][SampleHeaderMap.at("beta")]);
            m_Samples.emplace_back(alpha, beta, rho);
        }
    }
}

void GDApp::ComputeScores(){
    Log1("computing scores");
    upcxx::barrier();
    std::vector<std::string> NodeVector = m_Net.GetNodeVector();
    std::vector<DART::Edge> EdgeVec;
    for(int i = 0; i < NodeVector.size(); i++){
        for(int j = i+1; j < NodeVector.size(); j++){
            DART::Edge EdgeK(NodeVector[i], NodeVector[j]);
            bool InNet = m_Net.HasEdge(NodeVector[i], NodeVector[j]);
            bool HasRec = m_EdgeObs.Contains({NodeVector[i], NodeVector[j]}).wait();
            if(InNet && HasRec){
                EdgeVec.emplace_back(NodeVector[i], NodeVector[j]);
            }
        }
    }
    upcxx::barrier();

    //score maps
    std::unordered_map<std::string, double> NodeExistMap;
    std::unordered_map<DART::Edge, double> EdgeExistMap;
    std::unordered_map<std::string, double> NodeCentrMap;

    for(int i = 0; i < m_Opt.GetInt("bayes"); i++){
        Log1("bayes sample " + std::to_string(i) + " of " + std::to_string(m_Opt.GetInt("bayes")));
        std::vector<size_t> EdgeIndeces;
        if(upcxx::rank_me() == 0){
            DART::NodeSet SeenThisSample;
            DART::SampleData Sample = m_Samples[m_RNG.RandInt(0, m_Samples.size()-1)];
            size_t EdgeIdx = 0;
            for(const auto& Edge : EdgeVec){
                DART::ObsRecord Rec = m_EdgeObs.At(Edge).wait();
                double Q = CalcQ(Sample.Rho,
                        Sample.Alpha,
                        Sample.Beta,
                        Rec.ChangeCount,
                        Rec.SameCount);
                if(m_RNG.RandDouble(0.0, 1.0) < Q){
                    EdgeIndeces.push_back(EdgeIdx);
                    if(SeenThisSample.find(Edge.NodeA) == SeenThisSample.end()){
                        NodeExistMap[Edge.NodeA] += 1.0;
                        SeenThisSample.insert(Edge.NodeA);
                    }
                    if(SeenThisSample.find(Edge.NodeB) == SeenThisSample.end()){
                        NodeExistMap[Edge.NodeB] += 1.0;
                        SeenThisSample.insert(Edge.NodeB);
                    }
                    EdgeExistMap[Edge] += Q;
                }
                EdgeIdx++;
            }
        }

        size_t SampledEdges = 0;
        if(upcxx::rank_me() == 0) SampledEdges = EdgeIndeces.size();
        SampledEdges = upcxx::broadcast(SampledEdges, 0).wait();
        EdgeIndeces.resize(SampledEdges);
        upcxx::broadcast(EdgeIndeces.data(), SampledEdges, 0).wait();

        DART::Network SampledNet;
        for(size_t ei = 0; ei < EdgeIndeces.size(); ei++){
            std::string NodeA = EdgeVec[EdgeIndeces[ei]].NodeA;
            std::string NodeB = EdgeVec[EdgeIndeces[ei]].NodeB;
            if(!SampledNet.HasNode(NodeA)) SampledNet.AddNode(NodeA);
            if(!SampledNet.HasNode(NodeB)) SampledNet.AddNode(NodeB);
            SampledNet.AddEdge(NodeA ,NodeB);
        }

        //Centrality scores
        DART::AsyncMap<std::string, double> Centrality;
        Centrality.Activate();
        std::vector<std::string> SampledNodes = SampledNet.GetNodeVector();
        upcxx::barrier();
        DART::AsyncTaskQueue Tasks(0, SampledNodes.size());
        upcxx::future<> CentrFuture = upcxx::make_future();
        while(true){
            size_t MyTask = Tasks.RequestNext().wait();
            if(MyTask >= SampledNodes.size()) break;

            std::string Source = SampledNodes[MyTask];
            DART::DAG Prev = DART::BFS(SampledNet, Source);
            for(int ti = MyTask + 1; ti < SampledNodes.size(); ti++){
                std::string Target = SampledNodes[ti];
                if(Target == Source) continue;
                if(Prev.find(Target) == Prev.end()) continue;
                std::unordered_map<std::string, double> CentrTerm =
                    DART::ComputeCentrTerm(Prev, Source, Target);
                for(const auto& [Node, Centr] : CentrTerm){
                    CentrFuture = upcxx::when_all(CentrFuture, Centrality.Inc(Node, Centr));
                }
                upcxx::progress();
            }
        }
        CentrFuture.wait();
        Tasks.Deactivate();
        upcxx::barrier();
        auto Collapsed = Centrality.Collapse();
        for(const auto& [Key, Value] : Collapsed){
            NodeCentrMap[Key] += Value;
        }
        upcxx::barrier();
    }

    //write scores to CSVs
    std::vector<DART::CSVRecord> EdgeRecords;
    if(upcxx::rank_me() == 0){
        DART::CSVRecord EdgeHeader = {"nodeA","nodeB","Q"};
        EdgeRecords.push_back(EdgeHeader);
        for(const auto& Edge : EdgeVec){
            double Q = 0.0;
            if(EdgeExistMap.find(Edge) != EdgeExistMap.end())
                Q = EdgeExistMap.at(Edge) / static_cast<double>(m_Opt.GetInt("bayes"));
            std::ostringstream oss;
            oss.precision(15);
            oss << std::fixed << Q;
            auto QString = oss.str();
            EdgeRecords.push_back({Edge.NodeA, Edge.NodeB, QString});
        }
        DART::WriteCSV(EdgeRecords, m_Opt.GetString("edgeOut"));
    }

    std::vector<DART::CSVRecord> NodeRecords;
    if(upcxx::rank_me() == 0){
        DART::CSVRecord NodeHeader = {"node", "gdCentrality", "nodeQ"};
        NodeRecords.push_back(NodeHeader);
        for(const auto& Node : NodeVector){
            double Cent = 0.0;
            double NodeQ = 0.0;
            if(NodeCentrMap.find(Node) != NodeCentrMap.end()){
                Cent = NodeCentrMap.at(Node);
            }
            if(NodeExistMap.find(Node) != NodeExistMap.end()){
                NodeQ = NodeExistMap.at(Node) / static_cast<double>(m_Opt.GetInt("bayes"));
            }
            std::ostringstream oss;
            oss.precision(15);
            oss << std::fixed << Cent;
            auto CentrString = oss.str();

            oss = std::ostringstream();
            oss << std::fixed << NodeQ;
            auto NodeQString = oss.str();
            NodeRecords.push_back({Node, CentrString, NodeQString});
        }
        DART::WriteCSV(NodeRecords, m_Opt.GetString("nodeOut"));
    }
    upcxx::barrier();
}

void GDApp::CleanUp(){
    std::remove("tempChanges.json");
    std::remove("tempSamples.csv");
}
