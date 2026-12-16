#include "gdApp.hpp"
#include <unordered_map>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <cmath>
#include <sstream>
#include <chrono>
#include <thread>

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

bool FileExists(const std::string& filepath){
    std::ifstream f(filepath.c_str());
    return f.good();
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
    Opt.AddInt("MaxSample", "m", "1000", "maximum sample size for traversal tiebreak");
    Opt.AddInt("BuffSize", "bs", "1000", "maximum size for buffered rpcs in async maps");
    Opt.AddString("DAGdir", "d", "", "if set, use precomputed and cached DAGs at this directory");
    Opt.AddString("DeltasOut", "do", "", "if set, write delta values to this file (CSV)");
    Opt.AddString("EdgeCountsOut", "eco", "", "if set, write edge counts to this file (CSV)");
    Opt.AddString("SamplesOut", "so", "", "if set, write STAN samples to this file (JSON)");
    Opt.AddBool("Permute", "pm", false, "if set, permute expression data after loading");
    Opt.ParseArgs(argc, argv);
    return Opt;
}

GDApp::GDApp(const Options& Opt) :
    m_Opt(Opt),
    m_RNG(Opt.GetInt("seed")){
    auto NanoSeconds = std::chrono::system_clock::now().time_since_epoch().count();
    auto RandNum = m_RNG.RandInt(0,1000);
    NanoSeconds = upcxx::broadcast(NanoSeconds, 0).wait();
    RandNum = upcxx::broadcast(RandNum, 0).wait();
    m_Prefix = std::to_string(RandNum) + std::to_string(NanoSeconds);
}

void GDApp::ReadDataFiles(){
    Log1("Reading phenotype labels from " + m_Opt.GetString("pheno"));
    m_PLabels = DART::ReadPhenoFile(m_Opt.GetString("pheno"));

    Log1("Reading expression data from " + m_Opt.GetString("expr"));
    m_Expr = DART::ReadExpressionFile(m_Opt.GetString("expr"), m_PLabels);

    DART::PreprocessExpressionData(
        m_Expr,
        m_ExprA,
        m_ExprB,
        m_Nodes
    );

    Log1("Reading network data from " + m_Opt.GetString("network"));
    m_Net = DART::ReadNetworkFile(m_Opt.GetString("network"), m_Nodes);

        if(m_Opt.GetBool("Permute")){
        Log1("Permuting expression data");
        DART::PermuteExpr(m_ExprA, m_ExprB, m_RNG);
    }
}

void GDApp::ComputeDeltas(){
    Log1("computing deltas");
    std::vector<std::string> NodesWithExpr;
    for(const auto& [Node, ExprVec] : m_Expr.ExprA){
        NodesWithExpr.push_back(Node);
    }

    m_Deltas = DART::ComputeDeltas(m_ExprA,
                                   m_ExprB,
                                   m_Nodes,
                                   m_LocalSources,
                                   true);

    std::string DeltasOut = m_Opt.GetString("DeltasOut");
    if(DeltasOut != ""){
        DART::WriteMapParallel<DART::Edge, float>(
            DeltasOut,
            m_Deltas,
            [](const DART::Edge& e) { return std::to_string(e.NodeAId) + "|" + std::to_string(e.NodeBId); },
            [](const float& v) { return std::to_string(v); }
        );
        Log1("wrote deltas to file: " + DeltasOut);
    }

    upcxx::barrier();
}

void GDApp::ObserveEdges(){

    //Activate the AsynMap
    //And create a local map
    m_EdgeObs.Activate();
    Log1("observing edges");
    size_t NextTask = 0;
    size_t LastProgress = 0;
    upcxx::barrier();

    auto BuffSize = static_cast<size_t>(m_Opt.GetInt("BuffSize"));
    typedef DART::BufferedIncrementer<DART::Edge, DART::ObsRecord> EdgeBuffInc;
    EdgeBuffInc BuffInc(m_EdgeObs, BuffSize);

    for(const auto& Source : m_LocalSources){
        upcxx::progress();

        if(upcxx::rank_me() == 0){
            double Progress = static_cast<double>(NextTask);
            double Total = static_cast<double>(m_LocalSources.size());
            std::cout << "[PROGRESS]: " << 100.0 * Progress/Total << std::endl;
            LastProgress = NextTask;
        }
        NextTask++;

        DART::DAG PrevDAG;
        if(m_Opt.GetString("DAGdir") != ""){
            auto LookupOk = m_Nodes.LookupById(Source);
            if(!LookupOk.has_value()){
                throw std::runtime_error("could not lookup the node");
            }
            auto SourceName = LookupOk.value();
            std::string DAGPath = m_Opt.GetString("DAGdir") + "/DAG_" + SourceName + ".csv";
            if(FileExists(DAGPath)){
                PrevDAG = ReadCachedDAG(DAGPath);
            } else {
                if(!m_Net.HasNode(Source)) continue;
                PrevDAG = DART::BFS(m_Net, Source);
            }
        } else {
            if(!m_Net.HasNode(Source)) continue;
            PrevDAG = DART::BFS(m_Net, Source);
        }

        for(const auto& [Target, PrevList] : PrevDAG){
            if(Target == Source) continue;
            DART::Edge EndNodes(Source, Target);
            if(m_Deltas.find(EndNodes) == m_Deltas.end()) continue;

            float Delta = m_Deltas.at(EndNodes);
            DART::ObsRecord Update{0, 0};
            if(Delta > m_Tau){
                Update.ChangeCount = 1;
            } else {
                Update.SameCount = 1;
            }
            DART::CountObservations(PrevDAG, Target, Update,
                    m_EdgeObs, BuffInc);
            upcxx::progress();
        }
    }
    BuffInc.FlushAll();
    BuffInc.Wait();
    upcxx::barrier();

    std::string FName = m_Opt.GetString("EdgeCountsOut");
    if(FName != ""){
        using KeyT = DART::Edge;
        using ValT = DART::ObsRecord;
        auto StringifyK = [](const KeyT& e){
            return std::to_string(e.NodeAId) + "|" + std::to_string(e.NodeBId);
        };
        auto StringifyV = [](const ValT& r){
            return std::to_string(r.ChangeCount) + "|" + std::to_string(r.SameCount);
        };
        std::unordered_map<KeyT, ValT> LocalMap = m_EdgeObs.GetLocalMap();
        DART::WriteMapParallel<KeyT, ValT>(FName, LocalMap, StringifyK, StringifyV);
        Log1("wrote edge counts to " + FName);
    }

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
        auto LookupOk = m_Nodes.LookupByName(NodeA);
        if(!LookupOk.has_value()){
            throw std::runtime_error("could not lookup node");
        }
        LookupOk = m_Nodes.LookupByName(NodeB);
        auto NodeAId = LookupOk.value();
        if(!LookupOk.has_value()){
            throw std::runtime_error("could not lookup node");
        }
        auto NodeBId = LookupOk.value();
        if(InputDAG.find(NodeAId) == InputDAG.end())
            InputDAG.insert({NodeAId, std::unordered_set<uint32_t>()});
        if(InputDAG.find(NodeBId) == InputDAG.end())
            InputDAG.insert({NodeBId, std::unordered_set<uint32_t>()});
        InputDAG.at(NodeAId).insert(NodeBId);
    }

    return InputDAG;
}

void GDApp::EstimateTau(){
    Log1("estimating tau");
    size_t NumLocalKeys = m_Deltas.size();
    double SamplePortion = m_Opt.GetDouble("tauSampleSize");
    double SampleSizeD = std::floor(SamplePortion*static_cast<double>(NumLocalKeys));
    size_t SampleSize = static_cast<size_t>(SampleSizeD);

    std::vector<DART::Edge> DeltaKeyVec;
    DeltaKeyVec.reserve(NumLocalKeys);
    for(const auto& [Edge, Delta] : m_Deltas){
        DeltaKeyVec.push_back(Edge);
    }

    double PctThreshold = m_Opt.GetDouble("threshold");
    std::vector<float> Samples;
    DART::AsyncTaskQueue Tasks(0, SampleSize);
    size_t LastProgress = 0;
    while(true){
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= SampleSize) break;
        if(upcxx::rank_me() == 0){
            if(MyTask - LastProgress > 20000){
                double Progress = static_cast<double>(MyTask);
                double Total = static_cast<double>(SampleSize);
                std::cout << "[PROGRESS]: " << 100.0*Progress/Total << std::endl;
                LastProgress = MyTask;
            }
        }
        DART::Edge SampledEndNodes = DeltaKeyVec[m_RNG.RandInt(0, NumLocalKeys - 1)];
        float SampDelta = m_Deltas.at(SampledEndNodes);
        Samples.push_back(SampDelta);
    }
    std::sort(Samples.begin(), Samples.end());
    size_t TargetIDX = static_cast<double>(std::floor((PctThreshold/100.0)*static_cast<double>(Samples.size())));
    if(TargetIDX == Samples.size()){
        TargetIDX -= 1;
    }

    float MyTau = Samples[TargetIDX];
    Tasks.Deactivate();
    upcxx::barrier();

    m_Tau = upcxx::reduce_all(MyTau, upcxx::op_fast_add).wait()/static_cast<float>(upcxx::rank_n());
    Log1("tau = " + std::to_string(m_Tau));
    upcxx::barrier();
}

void GDApp::WriteSamplerInput(){
    if(upcxx::rank_me() != 0)
        return;
    
    Log1("writing sampler input to temporary file");
    std::string OutputFName = "tempChanges-" + m_Prefix + ".json";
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
    File.close();

    std::string SamplesOut = m_Opt.GetString("SamplesOut");
    if(SamplesOut != ""){
        std::filesystem::copy(OutputFName, SamplesOut,
            std::filesystem::copy_options::overwrite_existing);
        Log1("wrote samples to " + SamplesOut);
    }
}

void GDApp::RunSampler(){
    for(int i = 0; i < m_Opt.GetInt("chains"); i++){
        upcxx::barrier();
        std::string CMD = m_Opt.GetString("sampler");
        CMD += " sample num_samples=100 data file=tempChanges-" +
            m_Prefix + ".json num_threads=" +
            std::to_string(m_Opt.GetInt("threads")) +
            " output file=tempSamples-" + m_Prefix + ".csv";
        if(upcxx::rank_me() == 0){
            std::system(CMD.c_str());
            auto BarrierFuture = upcxx::barrier_async();
            BarrierFuture.wait();
        } else {
            //Other ranks will yield so the OS can schedule the sampler
            auto BarrierFuture = upcxx::barrier_async();
            while(!BarrierFuture.ready()){
                upcxx::progress();
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }
        upcxx::barrier();
    

        std::string SamplesFName = "tempSamples-" + m_Prefix + ".csv";
        std::vector<DART::CSVRecord> SampleRecords = DART::ReadCSV(SamplesFName);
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
        oss << EdgeK.NodeAId << ",";
        oss << EdgeK.NodeBId;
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
    std::string ChangesPath = "tempChanges-" +
        m_Prefix + ".json";
    std::string SamplesPath = "tempSamples-" +
        m_Prefix + ".csv";
    std::remove(ChangesPath.c_str());
    std::remove(SamplesPath.c_str());
}
