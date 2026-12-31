"""Check Mercury alone or run the same case through the StrataDB exporter."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

header = "snapshot\tsymbol\texchange_time\tbid_ticks\n"
rows = "2\tABC\t102\t42\n4\tABC\t102\t43\n6\tABC\t102\t44\n8\tABC\t102\t42\n9\tXYZ\t102\tNA\n"
expected = ("snapshot\tsymbol\tresult\tfill_ticks\n"
            "2\tABC\tbelow_limit\tNA\n4\tABC\tfilled\t43\n6\tABC\tfilled\t44\n"
            "8\tABC\tbelow_limit\tNA\n9\tXYZ\tno_bid\tNA\n")


def check(binary, data):
    result = subprocess.run([binary, "43"], input=data, text=True,
                            capture_output=True, check=True)
    if result.stdout != expected:
        raise AssertionError(result.stdout)
    for bad in (rows, header + rows * 2, header + "1\tABC\t102\t43x\n"):
        result = subprocess.run([binary, "43"], input=bad, text=True, capture_output=True)
        if result.returncode != 1:
            raise AssertionError(bad)


if __name__ == "__main__":
    data = header + rows
    if len(sys.argv) == 3:
        repo = Path(sys.argv[2])
        with TemporaryDirectory() as tmp:
            data = subprocess.check_output(
                ["cargo", "run", "--quiet", "--example", "quotes", "--",
                 str(Path(tmp) / "session.wal"), "--snapshots"],
                cwd=repo, text=True, input=(repo / "examples/quotes/session.tsv").read_text())
    check(sys.argv[1], data)
