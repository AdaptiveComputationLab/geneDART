#pragma once
#include <iostream>
#include <string>

void inline LogMsg(std::string msg){
    std::cout << "[LOG]: " << msg << std::endl;
}

std::string inline ResultString(bool Result){
    if(Result){
        return "\033[32mOK\033[0m";
    }
    return "\033[31mFAIL\033[0m";
}

void inline ReportResult(const bool& Result, const std::string& TestName){
    std::cout << TestName << "," << ResultString(Result) << std::endl;
}
