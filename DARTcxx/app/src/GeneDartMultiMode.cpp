#include <upcxx/upcxx.hpp>
#include <filesystem>
#include <thread>
#include <ranges>

#include "MultiModeApp.hpp"
#include "options.hpp"

/**
 * compile time handling of gprof so we generate profile information
 * based on: https://github.com/BerkeleyLab/upcxx/blob/develop/bench/put_flood.cpp
 */
#ifndef USE_GPROF
    #define USE_GPROF 0
#endif
#if USE_GPROF
    #include <sys/gmon.h>
    extern char __executable_start;
    extern char __etext;
#endif

//TODO move helpers
void DisplayProgress(double Pct){
    std::cout << "[PROGRESS]: " << Pct << std::endl;
}
bool FileExists(const std::string& filepath){
    std::ifstream f(filepath.c_str());
    return f.good();
}
DART::DAG ReadCachedDAG(std::string FName){
    const std::string DAGFormatError = \
        "DAG file requires the header \"nodeA,nodeB\" and at least one edge";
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
void WriteSampleInput(
        const std::string Prefix,
        const std::unordered_map<DART::ObsRecordMM, int>& RecordCounts,
        uint64_t ModeCount){
    if(upcxx::rank_me() != 0)
        return;
    
    Log1("writing sampler input to temporary file");
    std::string OutputFName = "tempChanges-" + Prefix + ".json";
    std::ofstream File(OutputFName);
    if(!File){
        throw std::invalid_argument(
            "could not open a temporary file to save input for sampler"
        );
    }
    size_t NumRecords = RecordCounts.size();
    std::vector<DART::ObsRecordMM> RecordVec;
    std::vector<int> CountVec;
    RecordVec.reserve(NumRecords);
    CountVec.reserve(NumRecords);
    for(const auto& [Record, Count] : RecordCounts){
        RecordVec.push_back(Record);
        CountVec.push_back(Count);
    }

    File << "{\"c\": " << NumRecords << ",\"k\":" << ModeCount <<
        "\n, \"X\": [";
    for(int i = 0; i < NumRecords-1; i++){
        File << "[";
        for(uint64_t mi = 0; mi < ModeCount - 1; mi++){
            File << RecordVec[i].ChangeCount[mi] << ",";
        }
        File << RecordVec[i].ChangeCount[ModeCount - 1] << "],\n";
    }
    File << "[";
    for(uint64_t mi = 0; mi < ModeCount - 1; mi++){
        File << RecordVec[NumRecords - 1].ChangeCount[mi] << ",";
    }
    File << RecordVec[NumRecords - 1].ChangeCount[ModeCount - 1] << "]\n";

    File << "], \"N\" : [";
    for(int i = 0; i < NumRecords; i++){
        File << RecordVec[i].ChangeCount[0] + RecordVec[i].SameCount[0]; 
        if(i < NumRecords - 1) File << ",";
    }
    File << "],\n \"Y\" : [";
    for(int i = 0; i < NumRecords; i++){
        File << CountVec[i];
        if(i < NumRecords - 1) File << ",";
    }
    File << "]\n}";
    File.close();
}
struct SampleMM {
    float Rho;
    std::vector<float> Alphas;
    std::vector<float> Betas;
};
std::vector<SampleMM> RunSampler(
        uint32_t Chains,
        uint32_t Threads,
        uint64_t ModeCount,
        uint64_t Bayes,
        const std::string& SamplerPath,
        const std::string& Prefix){
    std::vector<SampleMM> Samples;
    for(int i = 0; i < Chains; i++){
        upcxx::barrier();
        std::string CMD = SamplerPath;
        CMD += " sample num_samples=100 data file=tempChanges-" +
            Prefix + ".json num_threads=" +
            std::to_string(Threads) +
            " output file=tempSamples-" + Prefix + ".csv";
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
    
        std::string SamplesFName = "tempSamples-" + Prefix + ".csv";
        auto SampleRecs = DART::ReadCSV(SamplesFName);
        auto Header = SampleRecs[0];
        std::vector<std::string> AlphaKeys;
        std::vector<std::string> BetaKeys;
        auto HeaderMap = GetHeaderMap(Header);
        for(uint64_t mi = 0; mi < ModeCount; mi++){
            AlphaKeys.push_back(
                "rates." +
                std::to_string(mi + 1) +
                ".2"
            );
            BetaKeys.push_back(
                "rates." +
                std::to_string(mi + 1) +
                ".1"
            );
        }
        for(size_t ri = SampleRecs.size() - Bayes; ri < SampleRecs.size(); ri++){
            const auto& Rec = SampleRecs[ri];
            SampleMM Samp;
            Samp.Rho = std::stof(Rec[HeaderMap["rho"]]);
            for(const auto& AKey : AlphaKeys){
                Samp.Alphas.push_back(
                    std::stof(Rec[HeaderMap[AKey]])
                );
            }
            for(const auto& BKey : BetaKeys){
                Samp.Betas.push_back(
                    std::stof(Rec[HeaderMap[BKey]])
                );
            }
            Samples.push_back(Samp);
        }
    }
    upcxx::barrier();
    return Samples;
}

double CalcQMM(const SampleMM& Sample, const DART::ObsRecordMM Rec){
    double LogA = std::log(Sample.Rho);
    double LogB = std::log(1.0 - Sample.Rho);
    for(uint64_t mi = 0; mi < Sample.Alphas.size(); mi++){
        auto Yes = Rec.ChangeCount[mi];
        auto No = Rec.SameCount[mi];
        auto Alpha = Sample.Alphas[mi];
        auto Beta = Sample.Betas[mi];
        LogA += Yes*Alpha + No*(1.0 - Alpha);
        LogB += Yes*Beta + No*(1.0 - Beta);
    }
    double Numerator = 0.0;
    double Denominator = 0.0;
    if( (LogA - LogB) > (LogB - LogA) ){
        Numerator = 1.0;
        Denominator = 1.0 + std::exp(LogB - LogA);
    } else {
        Numerator = std::exp(LogA - LogB);
        Denominator = std::exp(LogA - LogB) + 1.0;
    }
    return Numerator / Denominator;
}

void WriteEdgeProbs(
        const DART::AsyncMap<DART::Edge,DART::ObsRecordMM>& EdgeObs,
        const std::vector<SampleMM>& Samples,
        const std::string OutputPath){
    Log1("Writing edge probs");
    using DistObjString = upcxx::dist_object<std::string>;

    std::unordered_map<DART::Edge, DART::ObsRecordMM> LocalMap = EdgeObs.GetLocalMap();
    std::cout << "[INFO]: Rank " << upcxx::rank_me() << " has " << LocalMap.size() << " edge keys" << std::endl;
    std::ostringstream oss;
    for(const auto& [EdgeK, ORecord] : LocalMap){
        oss << EdgeK.NodeA << ",";
        oss << EdgeK.NodeB;
        for(const auto& Sample : Samples){
            double Q = CalcQMM(Sample,ORecord);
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
        for(size_t i = 0; i < Samples.size(); i++){
            HeaderStream << ",Q_" << std::to_string(i);
        }
        HeaderStream << "\n";
        std::string OutputString = HeaderStream.str() + *DString;
        DART::WriteString(OutputString, OutputPath);
    }
    upcxx::barrier();
}


int main(int argc, char** argv){
    upcxx::init();

    //compile time setup to allow for gprof use
    //based on: https://github.com/BerkeleyLab/upcxx/blob/develop/bench/put_flood.cpp
#if USE_GPROF
    setenv("GMON_OUT_PREFIX", (std::string("gmon.rank-") + std::to_string(upcxx::rank_me())).c_str(), 1);
    monstartup(
        reinterpret_cast<u_long>(&__executable_start),
        reinterpret_cast<u_long>(&__etext)
    );
#endif

    Options Opt = GetOptions(argc, argv);
    
    Log1("reading sample definitions from " +
            Opt.GetString("SampleDefinitions"));

    auto SampleDefs = ReadSampleDefs(
        Opt.GetString("SampleDefinitions")
    );

    auto ExprDataA = ReadExpr(
            Opt.GetInt("ModeCount"),
            Opt.GetString("Expression"),
            Opt.GetString("PhenoA"),
            SampleDefs
    );
    auto ExprDataB = ReadExpr(
            Opt.GetInt("ModeCount"),
            Opt.GetString("Expression"),
            Opt.GetString("PhenoB"),
            SampleDefs
    );

    using ModeToDeltasMap = std::unordered_map<uint64_t,
          std::unordered_map<DART::Edge, float>>;
    std::vector<std::string> NodeVector = ReadNodeVector(
        Opt.GetString("Expression")
    );
    std::vector<std::string> LocalSources;

    ModeToDeltasMap ModeToDeltas;
    for(uint64_t mi = 0; mi < Opt.GetInt("ModeCount"); mi++){
        Log1("computing deltas for mode " + std::to_string(mi));
        ModeToDeltas[mi] = DART::ComputeDeltas(
                ExprDataA.at(mi),
                ExprDataB.at(mi),
                NodeVector,
                LocalSources,
                true
        );
    }

    Log1("observing edges");
    DART::AsyncMap<DART::Edge, DART::ObsRecordMM> EdgeObs;
    EdgeObs.Activate();
    upcxx::barrier();
    size_t NextTask = 0;
    size_t LastProgress = 0;
    upcxx::barrier();

    Log1(
        "reading network data from " + Opt.GetString("network")
    );
    auto Net = DART::ReadNetworkFile(Opt.GetString("network"));

    auto BuffSize = static_cast<size_t>(Opt.GetInt("BuffSize"));
    using EdgeBuffInc = DART::BufferedIncrementer<DART::Edge, DART::ObsRecordMM>;
    EdgeBuffInc BuffInc(EdgeObs, BuffSize);

    for(const auto& Source : LocalSources){
        upcxx::progress();
        if(upcxx::rank_me() == 0){
            double Progress = static_cast<double>(NextTask);
            double Total = static_cast<double>(LocalSources.size());
            DisplayProgress(100.0 * Progress/Total);
            LastProgress = NextTask;
        }
        NextTask++;

        DART::DAG PrevDAG;
        if(Opt.GetString("DAGdir") != ""){
            std::string DAGPath = Opt.GetString("DAGdir") + "/DAG_" + Source + ".csv";
            if(FileExists(DAGPath)){
                PrevDAG = ReadCachedDAG(DAGPath);
            } else {
                if(!Net.HasNode(Source)) continue;
                PrevDAG = DART::BFS(Net, Source);
            }
        } else {
            if(!Net.HasNode(Source)) continue;
            PrevDAG = DART::BFS(Net, Source);
        }

        for(const auto& [Target, PrevList] : PrevDAG){
            if(Target == Source) continue;
            DART::Edge EndNodes(Source, Target);
            bool HasPath = true;
            for(const auto& [ModeIdx, DeltaMap] : ModeToDeltas){
                if(!DeltaMap.contains(EndNodes)) {
                    HasPath = false;
                    break;
                }
            }
            if(!HasPath) continue;

            DART::ObsRecordMM Update;
            Update.SameCount.resize(Opt.GetInt("ModeCount"));
            Update.ChangeCount.resize(Opt.GetInt("ModeCount"));
            std::ranges::fill(Update.ChangeCount, 0);
            std::ranges::fill(Update.SameCount, 0);

            for(uint64_t mi = 0; mi < Opt.GetInt("ModeCount"); mi++){
                auto Delta = ModeToDeltas[mi].at(EndNodes);
                if(Delta > Opt.GetDouble("Tau")){
                    Update.ChangeCount[mi] = 1;
                } else {
                    Update.SameCount[mi] = 1;
                }
            }

            DART::CountObservationsMM(
                PrevDAG,
                Target,
                Update,
                EdgeObs,
                BuffInc
            );
            upcxx::progress();
        }
    }
    BuffInc.FlushAll();
    BuffInc.Wait();
    upcxx::barrier();

    Log1("collecting dist record counts");
    DART::AsyncMap<DART::ObsRecordMM, int> DistRecords;
    DistRecords.Activate();
    //ensure everybody has activated the map
    upcxx::barrier();
    upcxx::future<> RecordFuture = upcxx::make_future();
    for(const auto& [EdgeK, RecordV] : EdgeObs.GetLocalMap()){
        RecordFuture = upcxx::when_all(RecordFuture,
                DistRecords.Inc(RecordV, 1));
    }
    RecordFuture.wait();
    upcxx::barrier();
    Log1("collapsing record counts");
    auto RecordCounts = DistRecords.Collapse();

    RNG Rng(0);
    auto NanoSeconds = std::chrono::system_clock::now()
        .time_since_epoch()
        .count();
    auto RandNum = Rng.RandInt(0,1000);
    NanoSeconds = upcxx::broadcast(NanoSeconds, 0).wait();
    RandNum = upcxx::broadcast(RandNum, 0).wait();
    auto Prefix = std::to_string(RandNum) + std::to_string(NanoSeconds);
    WriteSampleInput(
        Prefix,
        RecordCounts,
        Opt.GetInt("ModeCount")
    );

    auto Samples = RunSampler(
            Opt.GetInt("Chains"),
            Opt.GetInt("Threads"),
            Opt.GetInt("ModeCount"),
            Opt.GetInt("Bayes"),
            Opt.GetString("SamplerPath"),
            Prefix
    );

    WriteEdgeProbs(
        EdgeObs,
        Samples,
        Opt.GetString("EdgeOutPath")
    );

    //cleanup
    if(upcxx::rank_me() == 0){
        std::string ChangesPath = "tempChanges-" +
            Prefix + ".json";
        std::string SamplesPath = "tempSamples-" +
            Prefix + ".csv";
        std::remove(ChangesPath.c_str());
        std::remove(SamplesPath.c_str());
    }

    upcxx::barrier();

// based on https://github.com/BerkeleyLab/upcxx/blob/develop/bench/put_flood.cpp
// to enable gprof profiling
#if USE_GPROF
    _mcleanup();
    fflush(0);
#endif

    upcxx::finalize();
}
