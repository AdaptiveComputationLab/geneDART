#pragma once
#include <vector>
#include <string>

namespace DART {
    typedef std::vector<std::string> CSVRecord;

    /**
     *@brief reads a CSV and stores CSV records
     *@param FName string for path to CSV
     *@return a vector of CSVRecord
     */
    std::vector<CSVRecord> ReadCSV(std::string FName);
}

