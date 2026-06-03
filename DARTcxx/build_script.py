import argparse
import subprocess
from pathlib import Path
import shutil
import os

def InfoMsg(Msg : str):
    print("[INFO]: {}".format(Msg))

def MakeAndResetDir(DirPath):
    os.system(f"rm -rf {DirPath.absolute()}/*")
    DirPath.mkdir(parents=True, exist_ok=True)

def main():
    InfoMsg("starting DARTcxx build process")
    Parser = argparse.ArgumentParser(prog = "build_script",
                                     description = "builds binaries for DARTcxx")
    Parser.add_argument("SourceDir", type = str,
                        help="the root of the DARTcxx source" + 
                        "directory (likely <path-to-DART>/DART/DARTcxx)")
    Parser.add_argument("-C", "--CC",
                        type = str,
                        help = "the C++ compiler to use in the build." +
                               "It should be the compiler used to compile UPC++.",
                        default="/usr/bin/g++")
    Parser.add_argument("-T", "--RunTests", action="store_true",
                        help="if this flag is provided, the build script will run compiled tests.")
    Parser.add_argument("-D", "--Debug", action="store_true",
                        help="if this flag is provided, the build script will build in debug mode.")
    Parser.add_argument("-Th", "--Threads", type = int,
                        help="if this flag is provided, cmake will try to use this many threads.",
                        default=1)
    Parser.add_argument("--Binary", type = str,
                        help = "build only a specific binary target")
    Args = Parser.parse_args()

    BuildThreads = Args.Threads

    SourceDir = Path(Args.SourceDir)
    BuildPath = Path("./build/")
    BinPath = Path("./bin/")
    CCPath = Path(Args.CC)

    InfoMsg("setting up build directory at ./build")
    MakeAndResetDir(BuildPath)

    InfoMsg("invoking cmake")

    CMakeCMD = ["cmake",
                 SourceDir.absolute(),
                 f"-DCMAKE_CXX_COMPILER={CCPath.absolute()}"]
    if Args.Debug:
        CMakeCMD.append("-DCMAKE_BUILD_TYPE=Debug")
        CMakeCMD.append("--debug-find")

    subprocess.run(CMakeCMD,
                   cwd = BuildPath.absolute())
    
    InfoMsg("building")
    BuildCmd = ["cmake",
                "--build",
                ".",
                "-j",
                str(BuildThreads)]
    if(Args.Binary is not None):
        BuildCmd.append("--target")
        BuildCmd.append(Args.Binary)
    subprocess.run(BuildCmd,
                   cwd = BuildPath.absolute())

    InfoMsg("installing binaries to bin dir")
    MakeAndResetDir(BinPath)

    Targets = ["app/src/geneDART",
               "app/src/cacheDAGs",
               "app/src/scoreDART",
               "app/src/GeneDartMultiMode",
               "test/src/testParallel",
               "test/src/testNetworks",
               "test/src/testAlgorithm",
               "test/src/testData"]
    Parallel = [True, True, True, True, True, False, True, False]
    for Tgt in Targets:
        BinName = Tgt.split("/")[-1]
        if Args.Binary is not None:
            if BinName != Args.Binary:
                continue
        shutil.move(f"{BuildPath.absolute()}/{Tgt}", f"{BinPath.absolute()}/{BinName}")

    if(Args.RunTests):
        os.environ["GASNET_BACKTRACE"] = "1"
        InfoMsg("running DARTcxx tests")
        for TgtIdx in range(len(Targets)):
            Tgt = Targets[TgtIdx]
            Par = Parallel[TgtIdx]
            BinName = Tgt.split("/")[-1]
            if "test" in BinName:
                if Par:
                    subprocess.run(["upcxx-run", "-n", "4", f"{BinPath.absolute()}/{BinName}"])
                else:
                    subprocess.run([f"{BinPath.absolute()}/{BinName}"])

if __name__ == "__main__":
    main()
