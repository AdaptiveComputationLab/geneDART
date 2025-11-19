#include <upcxx/upcxx.hpp>
#include <iostream>
#include "options.hpp"
#include "algorithm.hpp"
#include "geneDARTFuncs.hpp"

void Log(std::string msg){
    std::cout << "[LOG]: " << msg <<  std::endl;
}

int main(int argc, char** argv){
    upcxx::init();

    Options Opt = HandleArgs(argc, argv);
    if(upcxx::rank_me() == 0){
        Log(Opt.AsString());
    }

    DART::ExprMap ExprVecs = ReadExpressionFile(Opt.GetString("expr"));

    upcxx::finalize();
    return 0;
}
