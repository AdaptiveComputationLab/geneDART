#include <upcxx/upcxx.hpp>
#include "options.hpp"
#include "gdApp.hpp"

int main(int argc, char** argv){
    upcxx::init();
    Options Opt = HandleArgs(argc, argv);
    GDApp App(Opt);

    App.Log1(Opt.AsString());
    
    App.ReadDataFiles();
    
    App.ComputeDeltas();
    App.EstimateTau();
    
    App.ObserveEdges();
    
    App.WriteSamplerInput();
    App.RunSampler();

    App.WriteEdgeProbs();

    if(upcxx::rank_me() == 0){
        App.CleanUp();
    }
    upcxx::barrier();
    upcxx::finalize();
    return 0;
}
