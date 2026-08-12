# Figure reproduction

This subdirectory contains the python scripts and data to regenerate the figures in the paper (publication pending).

Each python script describes its inputs when provided a help argument.
For example:
```bash
python ./in-and-out/plot-in-and-out.py
```

All of the required input data is available in the `data` directory, aside from the STRING-db links and info files.
Those can be downloaded [here](https://string-db.org/cgi/download).
The required STRING files are `protein.links.v12.0.txt` and `protein.info.v12.0.txt`, they must be extracted from their gzip archives.

### Prerequisites
Your python environment must have access to the dartutils package, which is part of this repository.
It can be installed as a user to your environment:
```bash
source <path-to-python-env>/bin/activate
pip install -e <path-to-this-repo>/python_apps/dartutils
```

You will also need the following packages:
```bash
pip install numpy pandas matplotlib scipy networkx pydeseq2 gseapy
```
