"""Capture original script entry frames using a temporary Win16 profile."""
import argparse
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile


def master_script(data):
    table, count = struct.unpack_from("<I4xH", data, 12)
    for i in range(count):
        offset, = struct.unpack_from("<H", data, 22 + i * 2)
        name = data[offset:data.index(0, offset)].lower()
        if name == b"master.sct":
            pos, length = struct.unpack_from("<II", data, table + 8 * i)
            lines = data[pos:pos + length].split(b"\r\n")
            total = int(lines[0].split()[0])
            if len(lines) >= total + 5 and lines[5].lower().endswith(b"boot.sct"):
                return pos, length, lines, total
    raise ValueError("Cannot locate the Windows master script")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("host", "otvdmw", "winjeep", "profile", "out"):
        parser.add_argument(key, type=lambda path: Path(path).resolve())
    parser.add_argument("--slots", nargs="+", type=int)
    parser.add_argument("--seconds", type=int, default=4)
    args = parser.parse_args()
    if not 4 <= args.seconds <= 600:
        parser.error("--seconds must be between 4 and 600")
    data = (args.profile / "SYSTEM.BAG").read_bytes()
    pos, length, lines, total = master_script(data)
    args.out.mkdir(parents=True, exist_ok=True)
    failed = []
    seen = set()
    with tempfile.TemporaryDirectory(prefix="jeep-") as scratch:
        profile = Path(scratch)
        for name in ("JEEP.INI", "GOTOMAP.BAG", "GOTOACT.BAG"):
            shutil.copyfile(args.profile / name, profile / name)
        ini = profile / "JEEP.INI"
        ini.write_bytes(ini.read_bytes().replace(b"general_midi", b"none"))
        for i in range(total):
            target = lines[5 + i].split(b":")[-1].strip().lower()
            if not target.endswith(b".sct") or target.endswith((b"gotomap.sct", b"gotoact.sct")) or target in seen:
                continue
            seen.add(target)
            if args.slots and i not in args.slots:
                continue
            out = args.out / str(i)
            if out.exists():
                raise FileExistsError(f"Choose a fresh capture directory for slot {i}")
            reordered = lines.copy()
            reordered[5], reordered[i + 5] = reordered[i + 5], reordered[5]
            (profile / "SYSTEM.BAG").write_bytes(data[:pos] + b"\r\n".join(reordered) + data[pos + length:])
            print(i, target.decode("ascii"), flush=True)
            result = subprocess.run([args.host, args.otvdmw, args.winjeep, profile, out, str(args.seconds)],
                                    capture_output=True, timeout=args.seconds + 16)
            if out.is_dir():
                (out / "capture.jsonl").write_bytes(result.stdout)
            if result.returncode or not any(int(p.stem) >= 2000 for p in out.glob("*.bmp")):
                failed.append(i)
    if failed or not seen:
        raise SystemExit(f"Capture failures {failed}")


if __name__ == "__main__":
    main()
