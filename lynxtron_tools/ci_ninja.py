# Copyright 2026 The Lynxtron Authors. All rights reserved.
# Licensed under the Apache License Version 2.0 that can be found in the
# LICENSE file in the root directory of this source tree.
"""Report CI resource usage even when Ninja has no new output."""

import os
import re
import shutil
import subprocess
import sys
import threading
import time


import psutil

MIB = 1024**2


def job_limit(cpus, available_mib):
    # Leave 2 GiB for the runner and other tools, then budget 2 GiB per job.
    return max(1, min(cpus, (available_mib - 2048) // 2048))


def report(directory, progress, cpu):
    step, updated = progress
    mem = psutil.virtual_memory()
    swap = psutil.swap_memory()
    disk = shutil.disk_usage(directory)
    print(
        f"[runner] ninja={step} last_progress={time.monotonic() - updated:.0f}s ago "
        f"cpu={cpu} load1={psutil.getloadavg()[0]:.2f} "
        f"ram_available={mem.available // MIB}/{mem.total // MIB}MiB "
        f"swap_used={swap.used // MIB}/{swap.total // MIB}MiB "
        f"disk_free={disk.free // MIB}/{disk.total // MIB}MiB",
        flush=True,
    )


def report_processes():
    # Only log process names. Command lines can contain credentials.
    names = ("ninja", "clang", "ld.lld", "lld", "cc1", "rustc", "mksnapshot", "link.exe")
    builds = []
    for proc in psutil.process_iter(["name"]):
        name = proc.info["name"] or ""
        if not name.lower().startswith(names):
            continue
        try:
            cpu = proc.cpu_times()
            elapsed = max(0.01, time.time() - proc.create_time())
            usage = 100 * (cpu.user + cpu.system) / elapsed
            builds.append((proc.memory_info().rss, proc.pid, name, usage, elapsed))
        except psutil.Error:
            continue  # Short-lived compiler subprocess.
    for rss, pid, name, usage, elapsed in sorted(builds, reverse=True)[:5]:
        print(f"[runner] pid={pid} {name} cpu={usage:.1f}% "
              f"rss={rss // MIB}MiB elapsed={elapsed:.0f}s", flush=True)


def run(directory, target, interval=60):
    cpus = (os.process_cpu_count() if sys.version_info >= (3, 13) else os.cpu_count()) or 1
    jobs = job_limit(cpus, psutil.virtual_memory().available // MIB)
    print(f"[runner] cpus={cpus} ninja -j{jobs} {target}", flush=True)
    progress = ("starting", time.monotonic())
    report(directory, progress, "sampling")
    done = threading.Event()

    def monitor():
        psutil.cpu_percent()  # Start measuring on the sampling thread.
        while True:
            finished = done.wait(interval)
            try:
                report(directory, progress, f"{psutil.cpu_percent():.1f}%")
                if not finished:
                    report_processes()
            except (OSError, psutil.Error) as error:
                print(f"[runner] sample unavailable: {error}", flush=True)
            if finished:
                return

    thread = threading.Thread(target=monitor, daemon=True)
    with subprocess.Popen(
        ["ninja", "-C", directory, f"-j{jobs}", target],
        env={**os.environ, "NINJA_STATUS": "[%f/%t] "},
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace",
    ) as ninja:
        thread.start()
        try:
            for line in ninja.stdout:
                match = re.match(r"^\[(\d+/\d+)\] ", line)
                if match:
                    progress = (match[1], time.monotonic())
                print(line, end="", flush=True)
            status = ninja.wait()
        finally:
            done.set()
            thread.join()
    print(f"[runner] {target} ninja_exit={status}", flush=True)
    return status


if __name__ == "__main__":
    sys.exit(run(*sys.argv[1:]))
