#include "options.hpp"

void Options::ParseArgs(int argc, char** argv){
    for(int i = 1; i < argc - 1; i++){
        std::string argument = argv[i];   
        if(m_Args.find(argument) != m_Args.end()){
            m_Args.at(argument) = argv[i+1];
        }
    }
}

void Options::AddString(std::string Name){
    m_Args[Name] = "";
    m_ArgTypes[Name] = OptionType::OString;
}
void Options::AddInt(std::string Name){
    m_Args[Name] = "";
    m_ArgTypes[Name] = OptionType::OInt;
}
void Options::AddDouble(std::string Name){
    m_Args[Name] = "";
    m_ArgTypes[Name] = OptionType::ODouble;
}

std::string Options::GetString(std::string Name) const {
    return m_Args.at(Name);
}
int Options::GetInt(std::string Name) const {
    return std::stoi(m_Args.at(Name));
}
double Options::GetDouble(std::string Name) const {
    return std::stod(m_Args.at(Name));
}
