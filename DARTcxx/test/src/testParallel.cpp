#include "parallel.hpp"
#include "testing.hpp"
#include <stdexcept>
#include <string>
#include <upcxx/backend_fwd.hpp>
#include <upcxx/upcxx.hpp>

bool TestCoord2D(){

    int N = 4;
    int MaxIdx = N*(N - 1)/2;
    for(int i = 0; i < MaxIdx; i++){
        auto C = DART::ToCoord2D(i, N);
        auto TestIdx = ToIdx(N,C);
        LogMsg("i = " + std::to_string(i) +
                ", coord = (" +
                std::to_string(C.x) + "," +
                std::to_string(C.y) + ")," +
                " TestIdx = " + std::to_string(TestIdx));
    }

    int Idx = 3;
    DART::Coord2D Coord = DART::ToCoord2D(Idx, N);
    int TestIdx = ToIdx(N, Coord);
    if(TestIdx != Idx){
        LogMsg("Expected TestIdx = " +
                std::to_string(Idx) +
                " but got TestIdx = " +
                std::to_string(TestIdx));
        return false;
    }

    bool RangeFail = false;
    Idx = MaxIdx;
    try {
        Coord = DART::ToCoord2D(Idx, N);
    } catch (const std::out_of_range &e){
        LogMsg("correctly throws exception when Idx is out of bounds");
        RangeFail = true;
    }
    if (!RangeFail) {
        LogMsg("out of range conversion did not throw an expection");
        return false;
    }
    Idx = -1;
    try {
        Coord = DART::ToCoord2D(Idx, N);
    } catch (const std::out_of_range &e){
        LogMsg("correctly throws exception when Idx is out of bounds");
        RangeFail = true;
    }
    if (!RangeFail) {
        LogMsg("out of range conversion did not throw an expection");
        return false;
    }

    return true;
}

bool TestVectorMean(){
    std::vector<double> TestVector;
    TestVector.reserve(10);
    for(auto i = 0; i < TestVector.size(); i++){
        TestVector[i] = 4.0;
    }
    double mean = DART::VectorMean(TestVector);
    double eps = 1e-15;
    if(4.0 - mean > eps){
        LogMsg("expected vector mean to be 4.0, but got " + std::to_string(mean));
        return false;
    }
    return true;
}

bool TestAsyncMap(){
    DART::AsyncMap<std::string, int> StringCounts;
    StringCounts.Activate();
    upcxx::intrank_t Me = upcxx::rank_me();
    switch (Me) {
        case 0:
            StringCounts.Insert("A", 1).wait();
            break;
        case 1:
            StringCounts.Insert("B", 2).wait();
            break;
        case 2:
            StringCounts.Insert("C", 3).wait();
            break;
        case 3:
            StringCounts.Insert("D", 4).wait();
            break;
        default:
            break;
    }
    upcxx::barrier();
    if(Me == 0){
        auto ACount = StringCounts.At("A").wait();
        auto BCount = StringCounts.At("B").wait();
        auto CCount = StringCounts.At("C").wait();
        auto DCount = StringCounts.At("D").wait();
        if(ACount != 1){
            LogMsg("expected StringCounts.At(\"A\") to be 1, but got " +
                    std::to_string(ACount));
            return false;
        }
        if(BCount != 2){
            LogMsg("expected StringCounts.At(\"B\") to be 2, but got " +
                    std::to_string(BCount));
            return false;
        }
        if(CCount != 3){
            LogMsg("expected StringCounts.At(\"C\") to be 3, but got " +
                    std::to_string(CCount));
            return false;
        }
        if(DCount != 4){
            LogMsg("expected StringCounts.At(\"D\") to be 4, but got " +
                    std::to_string(DCount));
            return false;
        }
    }
    //NOTE: this syncs, but also lets ranks do user-level progress
    upcxx::barrier();

    if(Me == 1){
        StringCounts.Inc("C", 1).wait();
        StringCounts.Inc("D", 5).wait();
    }
    upcxx::barrier();
    if(Me == 0){
        auto CCount = StringCounts.At("C").wait();
        auto DCount = StringCounts.At("D").wait();
        if(CCount != 4){
            LogMsg("expected StringCounts.At(\"C\") to be 4, but got " +
                    std::to_string(CCount));
            return false;
        }
        if(DCount != 9){
            LogMsg("expected StringCounts.At(\"D\") to be 9, but got " +
                    std::to_string(DCount));
            return false;
        }
    }
    upcxx::barrier();
    return true;
}

bool TestAsyncTaskQueue(){
    upcxx::intrank_t Master = 0;
    upcxx::intrank_t Me = upcxx::rank_me();
    size_t TaskCount = 5;
    DART::AsyncTaskQueue Tasks(Master, TaskCount);
    DART::AsyncMap<size_t, int> TaskCounts;
    TaskCounts.Activate();
    upcxx::barrier();

    upcxx::future<> RootFuture = upcxx::make_future();
    while(true){
        size_t MyTask = Tasks.RequestNext().wait();
        if(MyTask >= TaskCount) break;
        LogMsg("Rank " + std::to_string(Me) +
                " working on task " + std::to_string(MyTask));
        auto Fut = TaskCounts.Insert(MyTask, 1);
        RootFuture = upcxx::when_all(RootFuture, Fut);
        upcxx::progress();
    }
    RootFuture.wait();
    upcxx::barrier();

    if(Me == 0){
        for(size_t TaskIdx = 0; TaskIdx < TaskCount; TaskIdx++){
            if(TaskCounts.At(TaskIdx).wait() != 1){
                LogMsg("task " + std::to_string(TaskIdx) + " was not completed");
                return false;
            }
        }
    }

    upcxx::barrier();
    return true;
}

auto TestBufferedIncrementer() -> bool {

    DART::AsyncMap<int, int> Map;
    Map.Activate();

    DART::BufferedIncrementer<int, int> BuffInc(Map, 10);

    upcxx::barrier();
    
    std::unordered_map<int, int> GroundTruth;
    for(auto i = 0; i < 1000; i++){
        auto Key = static_cast<int>(i);
        GroundTruth[Key] = 24*Key;
    }

    size_t DomainSize = 1000;
    DART::LinearDomain Split(DomainSize);
    auto Start = Split.LocalOffset;
    auto End = Split.LocalOffset + Split.LocalSize;
    for(auto i = Start; i < End; i++){
        auto Key = static_cast<int>(i);
        BuffInc.Inc(Key, 24*Key);
    }
    BuffInc.FlushAll();
    BuffInc.Wait();
    upcxx::barrier();

    auto ResultMap = Map.Collapse();
    bool Result = true;
    if(upcxx::rank_me() == 0){
        for(const auto& [Key, Val] : ResultMap){
            if(Val != GroundTruth[Key]){
                Result = false;
                break;
            }
        }
    }
    Result = upcxx::broadcast(Result, 0).wait();
    upcxx::barrier();
    return Result;
}

int main(int argc, char** argv){
    upcxx::init();
    bool Result;
    
    //serial tests
    if(upcxx::rank_me() == 0){
        ReportResult(TestCoord2D(), "TestCoord2D()");
        ReportResult(TestVectorMean(), "TestVectorMean()");
    }
    upcxx::barrier();
    //parallel tests
    Result = TestAsyncMap();
    //Intentionally printing results in rank order for test readability
    for(upcxx::intrank_t RankIdx = 0; RankIdx < upcxx::rank_n(); RankIdx++){
        if(RankIdx == upcxx::rank_me()){
            ReportResult(Result, "TestAsyncMap()_" + std::to_string(RankIdx));
        }
        upcxx::barrier();
    }

    upcxx::barrier();
    Result = TestAsyncTaskQueue();
    for(upcxx::intrank_t RankIdx = 0; RankIdx < upcxx::rank_n(); RankIdx++){
        if(RankIdx == upcxx::rank_me()){
            ReportResult(Result, "TestAsyncTaskQueue()_" + std::to_string(RankIdx));
        }
        upcxx::barrier();
    }
    
    upcxx::barrier();
    Result = TestBufferedIncrementer();
    for(upcxx::intrank_t RankIdx = 0; RankIdx < upcxx::rank_n(); RankIdx++){
        if(RankIdx == upcxx::rank_me()){
            ReportResult(Result, "TestBufferedIncrementer()_" + std::to_string(RankIdx));
        }
        upcxx::barrier();
    }

    upcxx::finalize();
    return 0;
}
