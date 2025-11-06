#!/bin/bash

### Builds a STAN binary from STAN src code
start_time=$(date +%s)
SOURCE_PATH=$1

if [[ -z "$STAN_INSTALL" ]]; then
    echo "Please set the STAN_INSTALL environment variable!"
    exit
else
    echo "STAN_INSTALL set to $STAN_INSTALL"
fi

if [ -d "./bin" ]; then
    echo "Cleaning old bin directory..."
    rm -rf ./bin
fi
echo "Creating bin..."
mkdir bin

## from project dir
WORKING_DIR=`pwd`
echo "cd $STAN_INSTALL"
cd $STAN_INSTALL

echo "make $SOURCE_PATH"
make $SOURCE_PATH

echo "Installing STAN binary to $WORKING_DIR/bin"
mv $SOURCE_PATH $WORKING_DIR/bin/.

end_time=$(date +%s)
elapsed_time=$((end_time - start_time))

echo "STAN build finished in $elapsed_time seconds!"
