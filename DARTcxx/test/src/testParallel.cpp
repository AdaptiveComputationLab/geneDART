#include "parallel.hpp"
#include "testing.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

bool TestCoord2D(){

    int N = 4;
    int MaxIdx = N*(N - 1)/2;
    for(int i = 0; i < MaxIdx; i++){
        auto C = ToCoord2D(i, N);
        auto TestIdx = ToIdx(N,C);
        LogMsg("i = " + std::to_string(i) +
                ", coord = (" +
                std::to_string(C.x) + "," +
                std::to_string(C.y) + ")," +
                " TestIdx = " + std::to_string(TestIdx));
    }

    int Idx = 3;
    Coord2D Coord = ToCoord2D(Idx, N);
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
        Coord = ToCoord2D(Idx, N);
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
        Coord = ToCoord2D(Idx, N);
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
    double mean = VectorMean(TestVector);
    double eps = 1e-15;
    if(4.0 - mean > eps){
        LogMsg("expected vector mean to be 4.0, but got " + std::to_string(mean));
        return false;
    }
    return true;
}

int main(int argc, char** argv){
    auto Result = TestCoord2D();
    std::cout << "TestCoord2D() Result = " << ResultString(Result) << std::endl;
    Result = TestVectorMean();
    std::cout << "TestVectorMean() Result = " << ResultString(Result) << std::endl;
    return 0;
}
