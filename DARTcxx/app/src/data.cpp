#include "data.hpp"
#include <fstream>
#include <sstream>

namespace DART {
    std::vector<CSVRecord> ReadCSV(std::string FName){
        std::vector<CSVRecord> Records;

        std::ifstream file(FName.c_str());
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
