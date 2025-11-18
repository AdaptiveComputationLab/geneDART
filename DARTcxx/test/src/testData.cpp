#include "testing.hpp"
#include "data.hpp"

bool TestReadCSV(){
    std::vector<DART::CSVRecord> Records = DART::ReadCSV("../TestData/testNodeScores.csv");
    if(Records[0][0] != "node"){
        LogMsg("expected Records[0][0] to be node, got " + Records[0][0]);
        return false;
    }
    if(Records[0][1] != "nodeQ"){
        LogMsg("expected Records[0][1] to be nodeQ, got " + Records[0][1]);
        return false;
    }
    if(Records[0][2] != "nodeCentrality"){
        LogMsg("expected Records[0][2] to be nodeCentrality, got " + Records[0][2]);
        return false;
    }
    return true;
}

int main(){
    ReportResult(TestReadCSV(), "TestReadCSV()");
    return 0;
}
