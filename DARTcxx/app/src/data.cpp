#include "data.hpp"
#include "networks.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>

bool IsComment(const std::string& Line){
    if(Line.size() == 0) return false;
    if(Line[0] == '#') return true;
    return false;
}

const double Epsilon = 1e-12;

namespace DART {

    SampleData::SampleData(double a, double b, double r) :
        Alpha(a), Beta(b), Rho(r){}

    std::vector<CSVRecord> ReadCSV(std::string FName){
        std::vector<CSVRecord> Records;

        std::ifstream file(FName.c_str());
        if(!file){
            throw std::invalid_argument("cannot open file at " + FName);
        }
        std::string line;
        while(std::getline(file,line)){
            if(IsComment(line)) continue;
            std::istringstream iss(line);
            CSVRecord Record;
            while(iss.good()){
                std::string substr;
                std::getline(iss, substr, ',');
                Record.push_back(substr);
            }
            Records.push_back(Record);
        }
        return Records;
    }

    void WriteCSV(std::vector<CSVRecord> Records, std::string FName){
        std::ofstream File(FName.c_str());
        if(!File){
            throw std::invalid_argument("cannot write to file at " + FName);
        }
        for(const auto& Record : Records){
            if(Record.size() == 0){
                throw std::invalid_argument("cannot write csv with empty record");
            }
            File << Record[0];
            for(size_t i = 1; i < Record.size(); i++){
                File << "," << Record[i];
            }
            File << "\n";
        }
    };

    void WriteString(std::string Data, std::string FName){
        std::ofstream File(FName.c_str());
        if(!File){
            throw std::invalid_argument("cannot write to file at " + FName);
        }
        File << Data;
    }

    size_t CheckExpressionHeader(const DART::CSVRecord& Header){
        if(std::find(Header.begin(), Header.end(), "node") == Header.end()){
            throw std::invalid_argument("expression csv should have a node column");
        }
        if(Header.size() < 3){
            throw std::invalid_argument("expression csv should \
                    have a node column and at least two sample columns");
        }
        return Header.size() - 1;
    }


    NodeTable GetNodesFromExprFile(const std::string& FName){
        NodeTable Nodes{};
        std::vector<CSVRecord> ExprRecords = ReadCSV(FName);
        size_t NumSamples = CheckExpressionHeader(ExprRecords[0]);
        if(ExprRecords.size() <= 1){
            throw std::invalid_argument("expression csv should have data for at least one node");
        }

        std::unordered_map<size_t, std::string> HeaderMap;
        for(size_t i = 0; i < ExprRecords[0].size(); i++)
            HeaderMap.insert({i, ExprRecords[0][i]});
        ExpressionData Expr;

        for(size_t i = 1; i < ExprRecords.size(); i++){
            std::string NodeName;
            for(size_t j = 0; j < ExprRecords[i].size(); j++){
                if(HeaderMap[j] == "node"){
                    NodeName = ExprRecords[i][j];
                    auto InsertOk = Nodes.Insert(NodeName);
                    if(!InsertOk.has_value()){
                        throw std::runtime_error("could not insert to NodeTable");
                    }
                    continue;
                }
            }
        }
        auto LockOk = Nodes.Lock();
        if(!LockOk.has_value()){
            throw std::runtime_error("could not lock NodeTable");
        }
        return Nodes;
    }

    ExpressionData ReadExpressionFile(const std::string& FName,
            const PhenoLabels& PLabels){
        std::vector<CSVRecord> ExprRecords = ReadCSV(FName);
        size_t NumSamples = CheckExpressionHeader(ExprRecords[0]);
        if(ExprRecords.size() <= 1){
            throw std::invalid_argument("expression csv should have data for at least one node");
        }

        std::unordered_map<size_t, std::string> HeaderMap;
        for(size_t i = 0; i < ExprRecords[0].size(); i++)
            HeaderMap.insert({i, ExprRecords[0][i]});
        ExpressionData Expr;

        for(size_t i = 1; i < ExprRecords.size(); i++){
            std::string NodeName;
            std::vector<double> ExprAVec;
            std::vector<double> ExprBVec;
            for(size_t j = 0; j < ExprRecords[i].size(); j++){
                if(HeaderMap[j] == "node"){
                    NodeName = ExprRecords[i][j];
                } else {
                    auto ExprVal = std::stod(ExprRecords[i][j]);
                    std::string SampleName = HeaderMap.at(j);
                    if(PLabels.LabelsA.find(SampleName) != PLabels.LabelsA.end()){
                        ExprAVec.push_back(ExprVal);
                    }
                    if(PLabels.LabelsB.find(SampleName) != PLabels.LabelsB.end()){
                        ExprBVec.push_back(ExprVal);
                    }
                }
            }

            Expr.ExprA.insert({NodeName, ExprAVec});
            Expr.ExprB.insert({NodeName, ExprBVec});

        }
        return Expr;
    }

    void PreprocessExpressionData(
        const ExpressionData &Data,
        ExprData  &ExprA,
        ExprData  &ExprB, 
        NodeTable &Nodes){
        for(const auto& [Node, ExprVec] : Data.ExprA){
            if(Data.ExprB.find(Node) == Data.ExprB.end()){
                throw std::runtime_error("ExprA and ExprB need the same nodes");
            }
            auto InsertOk = Nodes.Insert(Node);
            if(!InsertOk.has_value()){
                throw std::runtime_error("could not insert node");
            }
        }
        auto LockOk = Nodes.Lock();
        if(!LockOk.has_value()) {
            throw std::runtime_error("could not lock NodeTable");
        }
        for(uint32_t i = 0; i < Nodes.ViewNodeNames().size(); i++){
            auto LookupOk = Nodes.LookupById(i);
            if(!LookupOk.has_value()){
                throw std::runtime_error("could not lookup node");
            }
            std::string NodeName = LookupOk.value();
            ExprA.push_back(Data.ExprA.at(NodeName));
            ExprB.push_back(Data.ExprB.at(NodeName));
        }
    }

    PhenoLabels ReadPhenoFile(const std::string &FName){
        PhenoLabels Labels;
        std::vector<CSVRecord> Records = ReadCSV(FName);
        if(Records.size() != 2){
            throw std::invalid_argument("phenotype CSV should have 2 lines");
        }

        for(const auto& Pheno : Records[0]){
            Labels.LabelsA.insert(Pheno);
        }
        for(const auto& Pheno : Records[1]){
            Labels.LabelsB.insert(Pheno);
        }

        return Labels;
    }

    void CheckNetworkHeader(const CSVRecord& Header){
        if(Header.size() != 2){
            throw std::invalid_argument("network file should have the header \"nodeA,nodeB\"");
        }
        if(Header[0] != "nodeA" || Header[1] != "nodeB"){
            throw std::invalid_argument("network file should have the header \"nodeA,nodeB\"");
        }
    }

    Network ReadNetworkFile(const std::string& FName,
                            const NodeTable&   Nodes){
        Network Net;
        std::vector<CSVRecord> Records = ReadCSV(FName);
        if(Records.size() <= 1){
            throw std::invalid_argument("network file should have at least one edge");
        }
        CheckNetworkHeader(Records[0]);

        for(size_t i = 1; i < Records.size(); i++){
            if(Records[i].size() != 2)
                throw std::invalid_argument("each line in the network file should have exactly two nodes");
            std::string NodeAName = Records[i][0];
            std::string NodeBName = Records[i][1];
            uint32_t    NodeAId   = 0;
            uint32_t    NodeBId   = 0;
            auto LookupOk = Nodes.LookupByName(NodeAName);
            if(LookupOk.has_value()){
                NodeAId = LookupOk.value();
            } else {
                continue;
            }
            LookupOk = Nodes.LookupByName(NodeBName);
            if(LookupOk.has_value()){
                NodeBId = LookupOk.value();
            } else {
                continue;
            }
            if(!Net.HasNode(NodeAId))
                Net.AddNode(NodeAId);
            if(!Net.HasNode(NodeBId))
                Net.AddNode(NodeBId);
            if(!Net.HasEdge(NodeAId, NodeBId))
                Net.AddEdge(NodeAId, NodeBId);
        }

        return Net;
    }
}
