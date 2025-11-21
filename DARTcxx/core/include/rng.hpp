#include <random>

class RNG {
    public:
        RNG(uint32_t Seed);
        int RandInt(int Start, int End);
        double RandDouble(double Start, double End);
    private:
        std::mt19937 m_PRNG;
};
