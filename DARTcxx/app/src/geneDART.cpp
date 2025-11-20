#include <upcxx/upcxx.hpp>
#include "options.hpp"
#include "gdApp.hpp"

int main(int argc, char** argv){
    upcxx::init();
    Options Opt = HandleArgs(argc, argv);
    GDApp App(Opt);

    App.Log1(Opt.AsString());
    
    //Read input data
    App.ReadDataFiles();
    App.ComputeDeltas();
    App.ObserveEdges();

    //TODO: Sampling
    //TODO: Scoring

    upcxx::finalize();
    return 0;
}
