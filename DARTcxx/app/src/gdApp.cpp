#include "gdApp.hpp"
#include <unordered_map>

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
    Opt.AddString("DAGdir", "d", "");
    Opt.ParseArgs(argc, argv);
    return Opt;
}

GDApp::GDApp(const Options& Opt) :
 m_Opt(Opt) {}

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
    Tasks.Deactivate();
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

