#include "rng.hpp"
#include <chrono>
#include <algorithm>

RNG::RNG(uint32_t Seed){
    if(Seed == 0){
        std::random_device Dev;
        if(Dev.entropy() == 0){
            auto Duration = std::chrono::high_resolution_clock::now()
                - std::chrono::high_resolution_clock::time_point::min();
            Seed = Duration.count();
        } else {
        std::uniform_int_distribution<uint32_t> Dist(
                std::numeric_limits<uint32_t>::min(),
                std::numeric_limits<uint32_t>::max());
        Seed = Dist(Dev);
        }
    }
    m_PRNG.seed(Seed);
}

int RNG::RandInt(int Start, int End){
    std::uniform_int_distribution<int> Dist(Start, End);
    return Dist(m_PRNG);
}

double RNG::RandDouble(double Start, double End){
    std::uniform_real_distribution<double> Dist(Start, End);
    return Dist(m_PRNG);
}

std::vector<std::string> RNG::NodeSample(std::unordered_set<std::string> NodeSet, size_t SampleSize){
    std::vector<std::string> Sample;
    std::sample(NodeSet.begin(), NodeSet.end(), std::back_inserter(Sample), SampleSize, m_PRNG);
    return Sample;
}

RNGSync::RNGSync(uint32_t Seed){
    m_PRNG.seed(Seed);
}

int RNGSync::RandInt(int Start, int End){
    std::uniform_int_distribution<int> Dist(Start, End);
    return Dist(m_PRNG);
}

double RNGSync::RandDouble(double Start, double End){
    std::uniform_real_distribution<double> Dist(Start, End);
    return Dist(m_PRNG);
}

std::vector<std::string> RNGSync::NodeSample(std::unordered_set<std::string> NodeSet, size_t SampleSize){
    std::vector<std::string> Sample;
    std::sample(NodeSet.begin(), NodeSet.end(), std::back_inserter(Sample), SampleSize, m_PRNG);
    return Sample;
}
