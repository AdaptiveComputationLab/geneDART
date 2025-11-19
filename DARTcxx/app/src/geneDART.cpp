#include <upcxx/upcxx.hpp>
#include <iostream>
#include "options.hpp"
#include "algorithm.hpp"
#include "geneDARTFuncs.hpp"

void Log(std::string msg){
    std::cout << "[LOG]: " << msg <<  std::endl;
}
void Log1(std::string msg){
    if(upcxx::rank_me() == 0)
        std::cout << "[LOG]: " << msg <<  std::endl;
}

int main(int argc, char** argv){
    upcxx::init();

    Options Opt = HandleArgs(argc, argv);
    Log1(Opt.AsString());
    
    //Read input data
    Log1("Reading phenotype labels from " + Opt.GetString("pheno"));
    PhenoLabels PLabels = ReadPhenoFile(Opt.GetString("pheno"));
    
    Log1("Reading expression data from " + Opt.GetString("expr"));
    ExpressionData Expr = ReadExpressionFile(Opt.GetString("expr"), PLabels);

    Log1("Reading network data from " + Opt.GetString("network"));
    DART::Network Net = ReadNetworkFile(Opt.GetString("network"));

    upcxx::barrier();

    //Run Algorithms
    Log1("Computing deltas");
    Log1("Observing edges");
    Log1("Sampling");
    
    //Process results
    Log1("Scoring");


    upcxx::finalize();
    return 0;
}
