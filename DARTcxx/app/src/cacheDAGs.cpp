#include <upcxx/upcxx.hpp>
#include "data.hpp"
#include "options.hpp"
#include "parallel.hpp"

bool inline Root(){
    return upcxx::rank_me() == 0;
}

int main(int argc, char** argv){
    upcxx::init();
    Options Opt;
    Opt.AddString("network","n","",
            "path to network file (CSV)",
            true);
    Opt.AddString("expr","e","",
            "path to expr file (CSV)",
            true);
    Opt.AddString("outputDir","o","",
            "path to an output directory to store DAGs",
            true);
    Opt.ParseArgs(argc, argv);

    DART::NodeTable Nodes = DART::GetNodesFromExprFile(Opt.GetString("expr"));

    DART::Network Net = DART::ReadNetworkFile(Opt.GetString("network"), Nodes);
    const std::vector<uint32_t>& NodeVector = Net.ViewNodeVector();
    size_t TaskCount = NodeVector.size();
    size_t LastProgress = 0;
    DART::AsyncTaskQueue Tasks(0, TaskCount);

    upcxx::barrier();
    upcxx::future<> RootFuture = upcxx::make_future();
    while(true){
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= TaskCount) break;
        uint32_t Source = NodeVector[MyTask];
        if(Root()){
            if(MyTask - LastProgress > 100){
                double Progress = static_cast<double>(MyTask);
                double Total = static_cast<double>(TaskCount);
                std::cout << "[PROGRESS]: " << 100.0*Progress/Total << std::endl;
                LastProgress = MyTask;
            }
        }
        DART::DAG PrevDAG = DART::BFS(Net, Source);
        std::vector<DART::CSVRecord> Records;
        Records.push_back(DART::CSVRecord{"nodeA,nodeB"});
        for(const auto& [Node, PrevNodes] : PrevDAG){
            auto LookupOk = Nodes.LookupById(Node);
            if(!LookupOk.has_value()){
                throw std::runtime_error("could not lookup node");
            }
            auto NodeName = LookupOk.value();
            for(const auto& PNode : PrevNodes){
                LookupOk = Nodes.LookupById(PNode);
                if(!LookupOk.has_value()){
                    throw std::runtime_error("could not lookup node");
                }
                auto PNodeName = LookupOk.value();
                Records.push_back(DART::CSVRecord({NodeName, PNodeName}));
            }
        }
        auto LookupOk = Nodes.LookupById(Source);
        if(LookupOk.has_value()){
            throw std::runtime_error("could not lookup node");
        }
        auto SourceName = LookupOk.value();
        DART::WriteCSV(Records, Opt.GetString("outputDir") + "/DAG_" + SourceName + ".csv");
    }

    Tasks.Deactivate();
    upcxx::barrier();
    upcxx::finalize();
    return 0;
}
