#include <upcxx/upcxx.hpp>
#include <iostream>
#include "options.hpp"

void Log(std::string msg){
    std::cout << "[LOG]: " << msg <<  std::endl;
}

void LogArgs(const Options& Opt){
    Log("--expr = " + Opt.GetString("--expr"));
    Log("--pheno = " + Opt.GetString("--pheno"));
    Log("--network = " + Opt.GetString("--network"));
    Log("--sampler = " + Opt.GetString("--sampler"));
    Log("--edgeOut = " + Opt.GetString("--edgeOut"));
    Log("--nodeOut = " + Opt.GetString("--nodeOut"));
    Log("--tau = " + std::to_string(Opt.GetDouble("--tau")));
    Log("--bayes = " + std::to_string(Opt.GetInt("--bayes")));
    Log("--threads = " + std::to_string(Opt.GetInt("--threads")));
    Log("--chains = " + std::to_string(Opt.GetInt("--chains")));
}

int main(int argc, char** argv){
    upcxx::init();

    Options Opt;
    Opt.AddString("--expr");
    Opt.AddString("--pheno");
    Opt.AddString("--network");
    Opt.AddString("--sampler");
    Opt.AddString("--edgeOut");
    Opt.AddString("--nodeOut");
    Opt.AddDouble("--tau");
    Opt.AddInt("--bayes");
    Opt.AddInt("--threads");
    Opt.AddInt("--chains");
    Opt.ParseArgs(argc, argv);

    if(upcxx::rank_me()){
        LogArgs(Opt);
    }

    upcxx::finalize();
    return 0;
}
