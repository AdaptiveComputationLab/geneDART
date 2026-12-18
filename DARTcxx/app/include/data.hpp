#pragma once
#include <vector>
#include <string>
#include <unordered_set>
#include "algorithm.hpp"
#include "networks.hpp"
#include "darterror.hpp"

namespace DART {

    using CSVRecord = std::vector<std::string>;
    using CsvElem = std::unordered_map<std::string, std::string>;

    struct PhenoLabels {
        std::unordered_set<std::string> LabelsA;
        std::unordered_set<std::string> LabelsB;
    };
    struct ExpressionData {
        std::unordered_map<std::string, std::vector<double>> ExprA;
        std::unordered_map<std::string, std::vector<double>> ExprB;
    };
    struct SampleData {
        double Alpha;
        double Beta;
        double Rho;
        SampleData(double Alpha, double Beta, double Rho);
    };


    bool FileExists(const std::string& filepath);

    size_t CheckExpressionHeader(const CSVRecord& Header);
    NodeTable GetNodesFromExprFile(const std::string& FName);
    ExpressionData ReadExpressionFile(const std::string& FName,
            const PhenoLabels& PLabels);
    void PreprocessExpressionData(
        const ExpressionData& Data,
        ExprData& ExprA,
        ExprData& ExprB,
        NodeTable& Nodes
    );
    PhenoLabels ReadPhenoFile(const std::string& FName);
    std::expected<Network, Error> ParseNetwork(
        const std::vector<CSVRecord>& NetRecs,
        const NodeTable& Nodes
    );

    /**
     *@brief reads a CSV and stores CSV records
     *@param FName string for path to CSV
     *@return a vector of CSVRecord
     */
    std::vector<CSVRecord> ReadCSV(std::string FName);

    /**
     *@brief writes a CSV to disk
     *@param Records vector of CSVRecord
     */
    void WriteCSV(std::vector<CSVRecord> Records, std::string FName);
    /**
     *@brief writes a std::string to disk
     *@param Data string data
     *@param FName string for path to output file
     */
    void WriteString(std::string Data, std::string FName);

    std::optional<Error> ValidateExprRecs(const std::vector<CSVRecord>& Data);
    std::expected<NodeTable, Error> BuildNodeTable(
        const std::vector<CSVRecord>& ExprRecords,
        const std::vector<CSVRecord>& NetRecords
    );
}
