#pragma once
#include <string>
#include <unordered_map>

enum OptionType {
    OString,
    OInt,
    ODouble
};

struct Arg {
    OptionType OType;
    std::string Name;
    std::string ShortName;
    std::string StringVal;
};

class Options {
    public:
        void ParseArgs(int argc, char **argv);

        void AddString(const std::string& Name,
                const std::string& ShortName,
                const std::string& Default);
        
        void AddInt(std::string Name,
                const std::string& ShortName,
                const std::string& Default);
        
        void AddDouble(std::string Name,
                const std::string& ShortName,
                const std::string& Default);
        
        std::string GetString(const std::string& Name) const;
        int GetInt(const std::string& Name) const;
        double GetDouble(const std::string& Name) const;
    
        std::string AsString() const;

    private:
        void AddType(const std::string& Name,
                const std::string& ShortName,
                const std::string& Default,
                const OptionType& OType);

    private:
        std::unordered_map<std::string, Arg> m_Args;
        std::unordered_map<std::string, Arg> m_ArgsShort;
};

