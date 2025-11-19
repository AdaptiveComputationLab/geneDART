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

ExpressionData ReadExpressionFile(const std::string& FName,
        const PhenoLabels& PLabels){
    std::vector<DART::CSVRecord> ExprRecords = DART::ReadCSV(FName);
    size_t NumSamples = CheckExpressionHeader(ExprRecords[0]);
    if(ExprRecords.size() <= 1){
        throw std::invalid_argument("expression csv should have data for at least one node");
    }

    std::unordered_map<size_t, std::string> HeaderMap;
    for(size_t i = 0; i < ExprRecords[0].size(); i++)
        HeaderMap.insert({i, ExprRecords[0][i]});
    ExpressionData Expr;

    for(size_t i = 1; i < ExprRecords.size(); i++){
        std::string NodeName;
        std::vector<double> ExprAVec;
        std::vector<double> ExprBVec;
        for(size_t j = 0; j < ExprRecords[i].size(); j++){
            if(HeaderMap[j] == "node"){
                NodeName = ExprRecords[i][j];
            } else {
                double ExprVal = std::stod(ExprRecords[i][j]);
                std::string SampleName = HeaderMap.at(j);
                if(PLabels.LabelsA.find(SampleName) != PLabels.LabelsA.end()){
                    ExprAVec.push_back(ExprVal);
                }
                if(PLabels.LabelsB.find(SampleName) != PLabels.LabelsB.end()){
                    ExprBVec.push_back(ExprVal);
                }
            }
        }

        Expr.ExprA.insert({NodeName, ExprAVec});
        Expr.ExprB.insert({NodeName, ExprBVec});

    }
    return Expr;
}

PhenoLabels ReadPhenoFile(const std::string &FName){
    PhenoLabels Labels;
    std::vector<DART::CSVRecord> Records = DART::ReadCSV(FName);
    if(Records.size() != 2){
        throw std::invalid_argument("phenotype CSV should have 2 lines");
    }

    for(const auto& Pheno : Records[0]){
        Labels.LabelsA.insert(Pheno);
    }
    for(const auto& Pheno : Records[1]){
        Labels.LabelsB.insert(Pheno);
    }

    return Labels;
}

void CheckNetworkHeader(const DART::CSVRecord& Header){
    if(Header.size() != 2){
        throw std::invalid_argument("network file should have the header \"nodeA,nodeB\"");
    }
    if(Header[0] != "nodeA" || Header[1] != "nodeB"){
        throw std::invalid_argument("network file should have the header \"nodeA,nodeB\"");
    }
}

DART::Network ReadNetworkFile(const std::string &FName){
    DART::Network Net;
    std::vector<DART::CSVRecord> Records = DART::ReadCSV(FName);
    if(Records.size() <= 1){
        throw std::invalid_argument("network file should have at least one edge");
    }
    CheckNetworkHeader(Records[0]);

    for(size_t i = 1; i < Records.size(); i++){
        if(Records[i].size() != 2)
            throw std::invalid_argument("each line in the network file should have exactly two nodes");
        if(!Net.HasNode(Records[i][0]))
            Net.AddNode(Records[i][0]);
        if(!Net.HasNode(Records[i][1]))
            Net.AddNode(Records[i][1]);
        Net.AddEdge(Records[i][0], Records[i][1]);
    }

    return Net;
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

GDApp::GDApp(const Options& Opt) :
 m_Opt(Opt) {}

void GDApp::ReadDataFiles(){
    Log1("Reading phenotype labels from " + m_Opt.GetString("pheno"));
    m_PLabels = ReadPhenoFile(m_Opt.GetString("pheno"));

    Log1("Reading expression data from " + m_Opt.GetString("expr"));
    m_Expr = ReadExpressionFile(m_Opt.GetString("expr"), m_PLabels);

    Log1("Reading network data from " + m_Opt.GetString("network"));
    m_Net = ReadNetworkFile(m_Opt.GetString("network"));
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
        DART::DAG PrevDAG = DART::BFS(m_Net, Source);
        for(size_t j = MyTask+1; j < TaskCount; j++){
            std::string Target = NodeVector[j];
            if(Target == Source) continue;
            if(PrevDAG.find(Target) == PrevDAG.end()) continue;
            double Delta = m_Deltas.At(DART::Edge(Target, Source)).wait();
            DART::ObsRecord Update;
            if(Delta > m_Opt.GetDouble("tau")){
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
    upcxx::barrier();
}

void GDApp::Log(std::string msg){
    std::cout << "[LOG]: " << msg <<  std::endl;
}
void GDApp::Log1(std::string msg){
    if(upcxx::rank_me() == 0)
        std::cout << "[LOG]: " << msg <<  std::endl;
}
