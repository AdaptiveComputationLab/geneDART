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
    Opt.AddString("network","n","");
    Opt.AddString("outputDir","o","");
    Opt.ParseArgs(argc, argv);

    if(Opt.GetString("network").size() == 0){
        if(Root())    
            std::cout << "must provide a path to a network file" << std::endl;
        exit(0);
    }
    if(Opt.GetString("outputDir").size() == 0){
        if(Root())
            std::cout << "must provide a path to an output directory" << std::endl;
        exit(0);
    }

    DART::Network Net = DART::ReadNetworkFile(Opt.GetString("network"));
    const std::vector<std::string>& NodeVector = Net.GetNodeVector();
    size_t TaskCount = NodeVector.size();
    size_t LastProgress = 0;
    DART::AsyncTaskQueue Tasks(0, TaskCount);

    upcxx::barrier();
    upcxx::future<> RootFuture = upcxx::make_future();
    while(true){
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= TaskCount) break;
        std::string Source = NodeVector[MyTask];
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
            for(const auto& PNode : PrevNodes){
                Records.push_back(DART::CSVRecord({Node, PNode}));
            }
        }
        DART::WriteCSV(Records, Opt.GetString("outputDir") + "/DAG_" + Source + ".csv");
    }

    Tasks.Deactivate();
    upcxx::barrier();
    upcxx::finalize();
    return 0;
}
