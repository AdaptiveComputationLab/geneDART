# Build stage
FROM ubuntu:24.04 AS builder

# Useful arguments
ARG CMDSTANVER=2.36.0
ARG UPCXXVER=2025.10.0
ARG NETWORK=smp

# Set up OS depnedencies
RUN apt-get update && \
    apt-get install -y \
    dpkg-dev build-essential \
    python3 python3-pip \
    wget \
    cmake

# Set up working directory
ENV WORKING_DIR=/opt/geneDART
RUN mkdir -p ${WORKING_DIR}
WORKDIR /opt/geneDART

# Install CMDSTAN
RUN wget https://github.com/stan-dev/cmdstan/releases/download/v${CMDSTANVER}/cmdstan-${CMDSTANVER}.tar.gz
RUN tar xvzf cmdstan-${CMDSTANVER}.tar.gz

WORKDIR /opt/geneDART

# Install UPC++
RUN wget https://bitbucket.org/berkeleylab/upcxx/downloads/upcxx-${UPCXXVER}.tar.gz
RUN tar xvzf upcxx-${UPCXXVER}.tar.gz
RUN mkdir -p ${WORKING_DIR}/UpcxxInstall
RUN cd upcxx-${UPCXXVER} && \
    ./configure \
    --prefix=${WORKING_DIR}/UpcxxInstall \
    --with-default-network=${NETWORK} \
    --with-cc=gcc \
    --with-cxx=g++ && \
    make && \
    make install
ENV UPCXX_INSTALL="${WORKING_DIR}/UpcxxInstall"
ENV PATH="${UPCXX_INSTALL}/bin:${PATH}"

WORKDIR /opt/geneDART

COPY DARTcxx DARTcxx
COPY STAN DARTStan
COPY LocalData LocalData

# Buld Fast Binomial STAN code
RUN cd ${WORKING_DIR}/cmdstan-${CMDSTANVER} && \
    make STAN_THREADS=true ${WORKING_DIR}/DARTStan/src/fast_binomial && \
    mv ${WORKING_DIR}/DARTStan/src/fast_binomial ${WORKING_DIR}/DARTStan/bin
WORKDIR /opt/geneDART

# Build DARTcxx bins
RUN cd ${WORKING_DIR}/DARTcxx && \
    python3 ./build_script.py -T -Th 1 .
WORKDIR /opt/geneDART

# Runtime stage
FROM ubuntu:24.04

# Useful arguments (needed for COPY --from)
ARG CMDSTANVER=2.36.0

# Install only runtime dependencies
RUN apt-get update && \
    apt-get install -y \
    python3 \
    libgomp1 && \
    rm -rf /var/lib/apt/lists/*

# Set up working directory
ENV WORKING_DIR=/opt/geneDART
RUN mkdir -p ${WORKING_DIR}
WORKDIR /opt/geneDART

# Copy built artifacts from builder stage
COPY --from=builder /opt/geneDART/UpcxxInstall /opt/geneDART/UpcxxInstall
COPY --from=builder /opt/geneDART/cmdstan-${CMDSTANVER} /opt/geneDART/cmdstan-${CMDSTANVER}
COPY --from=builder /opt/geneDART/DARTcxx /opt/geneDART/DARTcxx
COPY --from=builder /opt/geneDART/DARTStan /opt/geneDART/DARTStan
COPY --from=builder /opt/geneDART/LocalData /opt/geneDART/LocalData

# Set up environment variables
ENV UPCXX_INSTALL="${WORKING_DIR}/UpcxxInstall"
ENV PATH="${UPCXX_INSTALL}/bin:${PATH}"

# Create runtime directories
RUN mkdir InputData && \
    mkdir OutputData

