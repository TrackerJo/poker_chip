"""Start the LVGL puck and its local companion transport on macOS."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, default=ROOT/'build'/'klippy-demo',
                        help='private directory for this simulated owner')
    parser.add_argument('--fail-write', action='store_true', help='simulate tag write failure')
    parser.add_argument('--ble', action='store_true', help='advertise the Mac as a BLE peripheral')
    args = parser.parse_args()
    subprocess.run(['cmake', '-S', '.', '-B', 'build'], cwd=ROOT, check=True)
    subprocess.run(['cmake', '--build', 'build', '--target', 'main'], cwd=ROOT, check=True)
    data = args.data.resolve()
    data.mkdir(mode=0o700, parents=True, exist_ok=True)
    env = dict(os.environ, KLIPPY_DATA_DIR=str(data), KLIPPY_PUCK='1')
    if args.fail_write:
        env['KLIPPY_FAIL_WRITE'] = '1'
    adapter = (['swift', 'tools/KlippyPeripheral.swift'] if args.ble else
               [sys.executable, 'tools/klippy_puck.py'])
    processes = []
    try:
        processes.append(subprocess.Popen(adapter, cwd=ROOT, env=env))
        processes.append(subprocess.Popen([str(ROOT/'bin'/'main')], cwd=data, env=env))
        print('Select your puck in Klippy. Confirm ownership in this terminal. Press Ctrl+C to stop.', flush=True)
        while True:
            for process in processes:
                try:
                    return process.wait(timeout=0.25)
                except subprocess.TimeoutExpired:
                    pass
    except KeyboardInterrupt:
        return 0
    finally:
        for process in processes:
            if process.poll() is None:
                process.terminate()
        for process in processes:
            try:
                process.wait(timeout=4)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


if __name__ == '__main__':
    sys.exit(main())
