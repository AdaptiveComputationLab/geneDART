#pragma once
#include <string>
#include <unordered_map>

enum OptionType {
    OString,
    OInt,
    ODouble
};

class Options {
    public:
        void ParseArgs(int argc, char **argv);
        void AddString(std::string Name);
        void AddInt(std::string Name);
        void AddDouble(std::string Name);
        std::string GetString(std::string Name) const;
        int GetInt(std::string Name) const;
        double GetDouble(std::string Name) const;
    private:
        std::unordered_map<std::string, std::string> m_Args;
        std::unordered_map<std::string, OptionType> m_ArgTypes;
};

