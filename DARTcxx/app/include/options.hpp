#pragma once
#include <string>
#include <map>

enum OptionType {
    OString,
    OInt,
    ODouble,
    OBool
};

struct Arg {
    std::string Name;
    std::string ShortName;
    std::string StringVal;
    std::string Description;
    OptionType OType;
    bool Required;
    bool IsSet;
};

class Options {
    public:
        void ParseArgs(int argc, char **argv);

        void AddString(const std::string& Name,
                  const std::string& ShortName,
                  const std::string& Default,
                  const std::string& Description = "",
                  bool Required = false);
    
        void AddInt(const std::string& Name,
                   const std::string& ShortName,
                   const std::string& Default,
                   const std::string& Description = "",
                   bool Required = false);
        
        void AddDouble(const std::string& Name,
                      const std::string& ShortName,
                      const std::string& Default,
                      const std::string& Description = "",
                      bool Required = false);
        
        void AddBool(const std::string& Name,
                    const std::string& ShortName,
                    bool Default = false,
                    const std::string& Description = "");
        
        std::string GetString(const std::string& Name) const;
        int GetInt(const std::string& Name) const;
        double GetDouble(const std::string& Name) const;
        bool GetBool(const std::string& Name) const;
        
        std::string AsString() const;
        void PrintHelp() const;
        void ValidateRequired() const;

    private:
        void AddType(const std::string& Name,
                const std::string& ShortName,
                const std::string& Default,
                const std::string& Description,
                const OptionType& OType,
                bool Required);

    private:
        std::map<std::string, Arg> m_Args;
        std::map<std::string, Arg> m_ArgsShort;
        std::string m_ProgramName;
};

