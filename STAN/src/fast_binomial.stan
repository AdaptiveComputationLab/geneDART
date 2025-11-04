functions {
    real partial_sum(array[] int x_slice, int start, int end, real rho, vector rates, array[] int N, array[] int Y){
        real psum = 0.0;
        for (i in start:end){
            real a = 0.0;
            real b = 0.0;
            a = bernoulli_lpmf(1 | rho) + binomial_lpmf(x_slice[i - start + 1] | N[i], rates[2]);
            b = bernoulli_lpmf(0 | rho) + binomial_lpmf(x_slice[i - start + 1] | N[i], rates[1]);
            
            psum += Y[i]*log_sum_exp(a, b);
        }
        return psum;
    }
}
data {
    int<lower=1> c; // number of classes
    array[c] int<lower=0> X; //X[i] = the number of observations of class i being in type 0
    array[c] int<lower=0> N; //N[i] = total observations of class i
    array[c] int<lower=0> Y; //Y[i] = the number of edges in class i
}
parameters {
    positive_ordered[2] rates; //rates[1] = beta, rates[2] = alpha
    real<lower=0, upper=1> rho;
}

model {
    //priors
    rates[1] ~ beta(0.5,2.0); //prior knowledge suggests rates are not in the middle
    rates[2] ~ beta(2.0,0.5);
    rho ~ beta(0.5,2.0); //we think there are more edges of type 1, according to prior knowledge

    target += reduce_sum( partial_sum, X, 1, rho, rates, N, Y );
}
