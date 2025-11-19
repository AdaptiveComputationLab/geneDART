#pragma once
#include "data.hpp"
#include "algorithm.hpp"
#include "options.hpp"
#include <string>

Options HandleArgs(const int& argc, char** argv);
size_t CheckExpressionHeader(const DART::CSVRecord& Header);
DART::ExprMap ReadExpressionFile(const std::string& FName);
