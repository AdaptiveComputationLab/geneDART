#include "options.hpp"
#include <cassert>
#include <stdexcept>
#include <iostream>

const std::string Indicator = "--";
const std::string ShortIndicator = "-";

bool StartsWithIndicator(const std::string& Test){
    if(Test.find(Indicator) != std::string::npos) return true;
    if(Test.find(ShortIndicator) != std::string::npos) return true;
    return false;
}

std::string GetName(const std::string& Argument){
    assert(StartsWithIndicator(Argument));
    if(Argument.find(Indicator) != std::string::npos){
        auto Pos = Argument.find(Indicator);
        return Argument.substr(Pos + 2, Argument.length());
    }
    return Argument.substr(1, Argument.length());
}

void Options::ParseArgs(int argc, char** argv){
    for(int i = 1; i < argc - 1; i++){
        std::string Argument = argv[i];
        if(StartsWithIndicator(Argument)){
            std::string Name = GetName(Argument);
            if(m_Args.find(Name) != m_Args.end()){
                m_Args.at(Name).StringVal = argv[i + 1];
            } else if(m_ArgsShort.find(Name) != m_ArgsShort.end()){
                Name = m_ArgsShort.at(Name).Name;
                m_Args.at(Name).StringVal = argv[i + 1];
            }
        }
    }
}
void Options::AddType(const std::string& Name,
        const std::string& ShortName,
        const std::string& Default,
        const OptionType& OType){
    Arg A;
    A.StringVal = Default;
    A.ShortName = ShortName;
    A.Name = Name;
    A.OType = OType;
    m_Args.insert({Name, A});
    m_ArgsShort.insert({ShortName, A});
}
void Options::AddString(const std::string& Name,
        const std::string& ShortName,
        const std::string& Default){
    AddType(Name, ShortName, Default, OptionType::OString);
}

void Options::AddInt(std::string Name,
        const std::string& ShortName,
        const std::string& Default){
    AddType(Name, ShortName, Default, OptionType::OInt);
}

void Options::AddDouble(std::string Name,
        const std::string& ShortName,
        const std::string& Default){
    AddType(Name, ShortName, Default, OptionType::ODouble);
}

std::string Options::GetString(const std::string& Name) const{
    if(m_Args.find(Name) == m_Args.end()){
        throw std::invalid_argument("there is no arg named " + Name);
    }
    if(m_Args.at(Name).OType != OptionType::OString){
        throw std::invalid_argument(Name + " is not a string option");
    }
    return m_Args.at(Name).StringVal;
}
int Options::GetInt(const std::string& Name) const{
    if(m_Args.find(Name) == m_Args.end()){
        throw std::invalid_argument("there is no arg named " + Name);
    }
    if(m_Args.at(Name).OType != OptionType::OInt){
        throw std::invalid_argument(Name + " is not an int option");
    }
    return std::stoi(m_Args.at(Name).StringVal);
}
double Options::GetDouble(const std::string& Name) const{
    if(m_Args.find(Name) == m_Args.end()){
        throw std::invalid_argument("there is no arg named " + Name);
    }
    if(m_Args.at(Name).OType != OptionType::ODouble){
        throw std::invalid_argument(Name + " is not a double option");
    }
    return std::stod(m_Args.at(Name).StringVal);
}

std::string Options::AsString() const {
    std::string result = "# Args: \n";
    for(const auto& [Name, Args] : m_Args ){
        result += "# " + Name + " = " + Args.StringVal + "\n";
    }
    return result;
}

