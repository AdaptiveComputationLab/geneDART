#include "data.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace DART {
    std::vector<CSVRecord> ReadCSV(std::string FName){
        std::vector<CSVRecord> Records;

        std::ifstream file(FName.c_str());
        if(!file){
            throw std::invalid_argument("cannot open file at " + FName);
        }
        std::string line;
        while(std::getline(file,line)){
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
}
