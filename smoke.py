"""Run or re-evaluate a private desktop smoke test. Python 3.10+."""
import argparse
import json
import subprocess
import sys
from pathlib import Path


def evaluate(events):
    frames = [e for e in events if "file" in e]
    title = [e for e in frames if 31000 <= e["ms"] < 34000]
    menu = [e for e in frames if 35500 <= e["ms"] < 38000]
    flight = [e for e in frames if 41000 <= e["ms"] < 49000]
    return {
        "client": {"width": 640, "height": 480} in events,
        "input": [e["posted"] for e in events if "posted" in e]
                 == [[446, 446], [446, 350]],
        "title_palette": any(e["colors"] >= 15 and 20000 < e["black"] < 50000
                             for e in title),
        "menu": len(menu) >= 2 and len({e["hash"] for e in menu}) == 1
                and menu[0]["colors"] >= 15
                and menu[0]["hash"] not in {e["hash"] for e in title},
        "motion": len({e["hash"] for e in flight if e["colors"] >= 14
                       and e["black"] < 50000}) >= 3,
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("out", type=Path)
    parser.add_argument("--run", nargs=4, metavar=("HOST", "OTVDMW", "WINJEEP", "PROFILE"))
    args = parser.parse_args()
    log = args.out / "events.jsonl"
    if args.run:
        if args.out.exists():
            parser.error("use a new run directory")
        command = [*args.run, str(args.out), "50", "34000,446,446", "38000,446,350"]
        result = subprocess.run(command, capture_output=True, timeout=75)
        if args.out.is_dir():
            log.write_bytes(result.stdout)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace").strip())
    events = [json.loads(line) for line in log.read_text().splitlines()]
    checks = evaluate(events)
    passed = all(checks.values())
    print(json.dumps({"passed": passed, "checks": checks, "events": str(log)}))
    return 0 if passed else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError, ValueError, subprocess.TimeoutExpired, KeyError) as exc:
        print(json.dumps({"passed": False, "error": str(exc)}))
        sys.exit(2)
