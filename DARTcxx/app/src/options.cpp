#include "options.hpp"
#include <cassert>
#include <stdexcept>
#include <iostream>
#include <upcxx/upcxx.hpp>

const std::string Indicator = "--";
const std::string ShortIndicator = "-";


bool StartsWithIndicator(const std::string& Test){
    if(Test.find(Indicator) == 0) return true;
    if(Test.find(ShortIndicator) == 0 && Test.length() > 1) return true;
    return false;
}

std::string GetName(const std::string& Argument){
    assert(StartsWithIndicator(Argument));
    if(Argument.find(Indicator) == 0){
        return Argument.substr(2);
    }
    return Argument.substr(1);
}

void Options::ParseArgs(int argc, char** argv){
    if(argc > 0) m_ProgramName = argv[0];
    
    for(int i = 1; i < argc; i++){
        std::string Argument = argv[i];
        
        if(StartsWithIndicator(Argument)){
            std::string Name = GetName(Argument);
            
            // Check for help flag
            if(Name == "help" || Name == "h"){
                PrintHelp();
                exit(0);
            }
            
            // Check if this is a known argument
            bool found = false;
            if(m_Args.find(Name) != m_Args.end()){
                found = true;
            } else if(m_ArgsShort.find(Name) != m_ArgsShort.end()){
                Name = m_ArgsShort.at(Name).Name;
                found = true;
            }
            
            if(!found){
                std::cerr << "Unknown option: " << Argument << std::endl;
                PrintHelp();
                exit(1);
            }
            
            // Handle boolean flags
            if(m_Args.at(Name).OType == OptionType::OBool){
                m_Args.at(Name).StringVal = "true";
                m_Args.at(Name).IsSet = true;
            } else {
                // Need a value for non-boolean options
                bool NextIsArg = false;
                if(i + 1 < argc) NextIsArg = StartsWithIndicator(argv[i+1]);
                if(i + 1 >= argc || NextIsArg){
                    std::cerr << "Option " << Argument << " requires a value" << std::endl;
                    exit(1);
                }
                m_Args.at(Name).StringVal = argv[i + 1];
                m_Args.at(Name).IsSet = true;
                i++; // Skip the next argument since we consumed it
            }
        }
    }
    
    // Validate that all required arguments are present
    ValidateRequired();
}

void Options::AddType(const std::string& Name,
        const std::string& ShortName,
        const std::string& Default,
        const std::string& Description,
        const OptionType& OType,
        bool Required){
    Arg A;
    A.StringVal = Default;
    A.ShortName = ShortName;
    A.Name = Name;
    A.Description = Description;
    A.OType = OType;
    A.Required = Required;
    A.IsSet = false;
    m_Args.insert({Name, A});
    if(!ShortName.empty()){
        m_ArgsShort.insert({ShortName, A});
    }
}

void Options::AddString(const std::string& Name,
        const std::string& ShortName,
        const std::string& Default,
        const std::string& Description,
        bool Required){
    AddType(Name, ShortName, Default, Description, OptionType::OString, Required);
}

void Options::AddInt(const std::string& Name,
        const std::string& ShortName,
        const std::string& Default,
        const std::string& Description,
        bool Required){
    AddType(Name, ShortName, Default, Description, OptionType::OInt, Required);
}

void Options::AddDouble(const std::string& Name,
        const std::string& ShortName,
        const std::string& Default,
        const std::string& Description,
        bool Required){
    AddType(Name, ShortName, Default, Description, OptionType::ODouble, Required);
}

void Options::AddBool(const std::string& Name,
        const std::string& ShortName,
        bool Default,
        const std::string& Description){
    AddType(Name, ShortName, Default ? "true" : "false", Description, OptionType::OBool, false);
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

bool Options::GetBool(const std::string& Name) const{
    if(m_Args.find(Name) == m_Args.end()){
        throw std::invalid_argument("there is no arg named " + Name);
    }
    if(m_Args.at(Name).OType != OptionType::OBool){
        throw std::invalid_argument(Name + " is not a bool option");
    }
    return m_Args.at(Name).StringVal == "true";
}

std::string Options::AsString() const {
    std::string result = "# Args: \n";
    for(const auto& [Name, Args] : m_Args ){
        result += "# " + Name + " = " + Args.StringVal + "\n";
    }
    return result;
}

void Options::PrintHelp() const {

    if(upcxx::rank_me() != 0) return;

    std::cout << "Usage: " << m_ProgramName << " [OPTIONS]" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    
    for(const auto& [Name, Arg] : m_Args){
        std::string line = "  --" + Name;
        if(!Arg.ShortName.empty()){
            line += ", -" + Arg.ShortName;
        }
        
        // Add type indicator
        if(Arg.OType != OptionType::OBool){
            switch(Arg.OType){
                case OptionType::OString:
                    line += " <string>";
                    break;
                case OptionType::OInt:
                    line += " <int>";
                    break;
                case OptionType::ODouble:
                    line += " <double>";
                    break;
                default:
                    break;
            }
        }
        
        std::cout << line << std::endl;
        
        if(!Arg.Description.empty()){
            std::cout << "      " << Arg.Description << std::endl;
        }
        
        if(Arg.Required){
            std::cout << "      (Required)" << std::endl;
        } else {
            std::cout << "      (Default: " << Arg.StringVal << ")" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    std::cout << "  --help, -h" << std::endl;
    std::cout << "      Display this help message" << std::endl;
}

void Options::ValidateRequired() const {
    for(const auto& [Name, Arg] : m_Args){
        if(Arg.Required && !Arg.IsSet){
            if(upcxx::rank_me() == 0)
                std::cerr << "Error: Required option --" <<
                    Name << " was not provided" << std::endl;
            PrintHelp();
            exit(1);
        }
    }
}
