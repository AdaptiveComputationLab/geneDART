/**
 * This file includes various parallel data structures and
 * algorithms used by DART, primarily driven with UPC++ for
 * multiprocessing.
 */

#pragma once
#include <numeric>
#include <stdexcept>
#include <upcxx/upcxx.hpp>
#include <cmath>
#include <vector>

/**
 * Helpful utility functions for interacting with the upper
 * triangular portion (minus the diagnonal) of a matrix.
 * Practically useful for undirected graphs with no self-edges.
 */

//2D coordinate in a matrix
struct Coord2D{
    int x = 0;
    int y = 0;
};

/**
 * Compute the 2D coordinate of the given index Idx
 * in the upper triangular portion of an N by N matrix
 */
Coord2D inline ToCoord2D(int Idx, int N){

    int MaxIdx = N*(N - 1)/2;
    if(Idx < 0 || Idx >= MaxIdx){
        throw std::out_of_range("Idx is out of range of upper-triangular matrix");
    }

    double ND = static_cast<double>(N);
    double IdxD = static_cast<double>(Idx);
    double A = (ND - 1.0/2.0)*(ND - 1.0/2.0) - 2.0*IdxD;
    double ID = std::floor(ND - 1.0/2.0 - std::sqrt(A));
    int I = static_cast<int>(ID);
    int J = (1 + Idx + (2 - N)*I + (I*(I-1))/2);
    return Coord2D{J, I};
}

/**
 * Compute the 1D index from the given 2D coordinate XY
 * in the upper triangular portion of an N by N matrix
 */
int inline ToIdx(int N, Coord2D XY){
    if(XY.y >= XY.x || XY.x < 1 || XY.x >= N){
        throw std::out_of_range("Coord2D is not within upper-triangular matrix");
    }
    return (XY.y-1 + (N - 2)*XY.x - (XY.x*(XY.x - 1))/2);
}

// Compute the mean of a vector of doubles
double inline VectorMean(const std::vector<double>& A){
    return std::accumulate(A.begin(), A.end(), 0.0) / static_cast<double>(A.size());
}
