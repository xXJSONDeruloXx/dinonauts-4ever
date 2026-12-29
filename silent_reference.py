"""Run the Windows 3.1 original on a private desktop with host audio disabled."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from capture_scenes import master_script


CONFIG = r"""[sdl]
fullscreen=false
output=surface
autolock=false
waitonerror=false
[dosbox]
machine=svga_s3
memsize=32
[render]
aspect=true
scaler=none
[cpu]
cycles=auto
[mixer]
nosound=true
[midi]
mididevice=none
[sblaster]
sbtype=sb16
irq=7
[autoexec]
mount c guest
imgmount d disc.iso -t cdrom
c:
path=C:\;z:\;c:\windows\
cd dinonaut
win runexit d:\winjeep.exe
exit
"""


def select_entry(data, slot):
    pos, length, lines, total = master_script(data)
    if slot < 0 or slot >= total:
        raise ValueError(f"Slot outside 0..{total-1}")
    name = lines[5+slot].split(b":")[-1].strip()
    if slot:
        # Use the same fixed-width bootstrap for activities as for the
        # reference captures. Preserve indices, including relative jumps.
        if len(name) <= len(lines[5]):
            lines[5] = name.ljust(len(lines[5]))
        else:
            lines[5], lines[5+slot] = lines[5+slot], lines[5]
    replacement = b"\r\n".join(lines)
    if len(replacement) != length:
        raise ValueError("Unexpected master script length")
    return name.decode("ascii"), data[:pos] + replacement + data[pos+length:]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("host", "dosbox", "guest", "iso", "out"):
        parser.add_argument(arg, type=lambda path: Path(path).resolve())
    parser.add_argument("--slot", type=int, default=0)
    parser.add_argument("--seconds", type=int, default=20)
    parser.add_argument("--period", type=int, default=500)
    parser.add_argument("--click", action="append", default=[])
    args = parser.parse_args()
    if args.out.exists() or args.out.is_relative_to(args.guest):
        parser.error("Choose a fresh output directory outside the guest")
    if not 4 <= args.seconds <= 600 or not 50 <= args.period <= 10000:
        parser.error("Duration must be 4..600 seconds and period 50..10000 ms")
    source = args.guest / "DINONAUT" / "SYSTEM.BAG"
    name, data = select_entry(source.read_bytes(), args.slot)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="jeep-", dir=args.out.parent) as tmp:
        root = Path(tmp)
        def ignore_cd(folder, files):
            return [f for f in files if f.lower() == "cd" and Path(folder) == args.guest]
        shutil.copytree(args.guest, root / "guest", ignore=ignore_cd)
        shutil.copyfile(args.iso, root / "disc.iso")
        master = root / "guest" / "DINONAUT" / "SYSTEM.BAG"
        master.chmod(0o600)
        master.write_bytes(data)
        cfg = root / "silent.conf"
        cfg.write_text(CONFIG, encoding="ascii")
        run = subprocess.run([args.host, args.dosbox, cfg, root, args.out, str(args.seconds), *args.click],
                             env=dict(os.environ, JEEP_CAPTURE_MS=str(args.period), JEEP_MUTE="1"),
                             stdout=subprocess.PIPE, timeout=args.seconds+30)
        if args.out.is_dir():
            (args.out / "capture.jsonl").write_bytes(run.stdout)
        run.check_returncode()
    frames = [json.loads(line) for line in run.stdout.splitlines()]
    print(json.dumps(dict(slot=args.slot, entry=name, captures=sum("file" in f for f in frames),
                          posted=sum("posted" in f for f in frames), period=args.period)))


if __name__ == "__main__":
    main()
