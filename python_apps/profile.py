import argparse
import subprocess
import time
import glob
import shutil

from pathlib import Path

desc_str = '''
runs gprof enabled upc++ programs and stores the resulting analysis in a specified directory
'''

def main():
    parser = argparse.ArgumentParser(description=desc_str)
    parser.add_argument("binary", type = str, help = "path to executable to profile")
    parser.add_argument("results_dir", type = str, help = "path to directory to store results (creates if missing)")
    parser.add_argument(
        "-n",
        type = int,
        required = False,
        help = "number of upcxx ranks",
        default= 2
    )
    parser.add_argument(
        "-a",
        "--prog_args",
        type = str,
        help = "program args",
        required=True
    )

    args         = parser.parse_args()
    binary_path  = Path(args.binary)
    results_path = Path(args.results_dir)
    num_ranks    = int(args.n)
    prog_args    = str(args.prog_args).split(" ")

    cmd = ["upcxx-run", "-n", str(num_ranks), "--", str(binary_path)]
    for parg in prog_args:
        cmd.append(parg)

    start_time = time.time()
    subprocess.run(cmd)
    end_time   = time.time()
    total_time = end_time - start_time

    results_path.mkdir(parents = True, exist_ok = True)

    gprof_files = glob.glob("./gmon*")
    for gf in gprof_files:
        p = Path(gf)
        new_path = results_path / gf
        shutil.move(p, new_path)
        gprof_cmd = ["gprof", str(binary_path), str(new_path)]
        gprof_run = subprocess.run(gprof_cmd, capture_output=True, text=True)

        to_dot_cmd = ["gprof2dot", "-s"]
        to_dot_run = subprocess.run(to_dot_cmd, input=gprof_run.stdout, text=True, capture_output=True)

        dot_out_name = f"{str(gf)}.png"
        dot_out_path = results_path / dot_out_name
        dot_cmd   = ["dot", "-Tpng", "-o", str(dot_out_path)]
        dot_run   = subprocess.run(dot_cmd, input=to_dot_run.stdout, text=True)
        # gprof ../geneDART-mm gmon.rank-0.30945 | gprof2dot -s | dot -Tpng -o rank-0-graph.png

    with open(results_path / "runtime.txt", "w") as fp:
        fp.write(f"total time: {total_time} seconds")

if __name__ == "__main__":
    main()
