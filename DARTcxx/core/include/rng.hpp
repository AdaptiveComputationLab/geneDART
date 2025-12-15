#pragma once
#include <random>
#include <unordered_set>
#include <vector>

class RNG {
    public:
        RNG(uint32_t Seed);
        int RandInt(int Start, int End);
        double RandDouble(double Start, double End);
        std::vector<std::string> NodeSample(std::unordered_set<std::string> NodeSet, size_t SampleSize);
    private:
        std::mt19937 m_PRNG;
};

class RNGSync {
    public:
        RNGSync(uint32_t Seed);
        int RandInt(int Start, int End);
        double RandDouble(double Start, double End);
        std::vector<std::string> NodeSample(std::unordered_set<std::string> NodeSet, size_t SampleSize);
    private:
        std::mt19937 m_PRNG;
};
