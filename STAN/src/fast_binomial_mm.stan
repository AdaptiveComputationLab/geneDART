functions {
  real partial_sum(array[] int y_slice, int start, int end, int num_modes, real rho, array[] vector rates, array [] int N, array[,] int X){
    real psum = 0.0;
    for (i in start:end){
      real mode_sum = 0.0;
      for (mi in 1:num_modes){
        real a = 0.0;
        real b = 0.0;
        a += bernoulli_lpmf(1|rho)+binomial_lpmf(X[i][mi]|N[i],rates[mi][2]);
        b += bernoulli_lpmf(0|rho)+binomial_lpmf(X[i][mi]|N[i],rates[mi][1]);
        mode_sum += log_sum_exp(a, b);
      }
      psum += y_slice[i-start+1]*mode_sum;
    }
    return psum;
  }
}
data {
  int<lower=1> c; //number of classes
  int<lower=1> k; //number of modes
  array[c, k] int<lower=0> X; //X[i, j] = yes count for class i in mode j
  array[c] int<lower=0> N; //N[i] = max obs possible in obs class i
  array[c] int<lower=0> Y; //Y[i] = count of edges in obs class i
}
parameters {
  array[k] positive_ordered[2] rates;
  real<lower=0, upper=1> rho;
}
model {
  for (i in 1:k){
    rates[i][1] ~ beta(0.5, 2.0);
    rates[i][2] ~ beta(2.0, 0.5);
  }
  rho ~ beta(0.5, 2.0);
  target += reduce_sum(partial_sum, Y, 1, k, rho, rates, N, X);
}
