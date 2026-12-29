# Copyright 2026 The Lynxtron Authors. All rights reserved.
# Licensed under the Apache License Version 2.0 that can be found in the
# LICENSE file in the root directory of this source tree.
"""Report Linux CI resource usage even when Ninja has no new output."""

import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import threading
import time


def memory_mib():
    fields = {}
    for line in Path("/proc/meminfo").read_text().splitlines():
        key, value = line.split(":", 1)
        if key in ("MemTotal", "MemAvailable", "SwapTotal", "SwapFree"):
            fields[key] = int(value.split()[0]) // 1024
    return fields


def job_limit(cpus, available_mib):
    # Leave 2 GiB for the runner and other tools, then budget 2 GiB per job.
    return max(1, min(cpus, (available_mib - 2048) // 2048))


def cpu_ticks():
    # Exclude guest time, which is already included in user and nice.
    with open("/proc/stat") as stats:
        ticks = list(map(int, stats.readline().split()[1:9]))
    return sum(ticks), ticks[3] + ticks[4]  # total, idle + I/O wait


def report(directory, progress, cpu):
    step, updated = progress
    mem = memory_mib()
    disk = shutil.disk_usage(directory)
    print(
        f"[runner] ninja={step} last_progress={time.monotonic() - updated:.0f}s ago "
        f"cpu={cpu} load1={os.getloadavg()[0]:.2f} "
        f"ram_available={mem['MemAvailable']}/{mem['MemTotal']}MiB "
        f"swap_used={mem['SwapTotal'] - mem['SwapFree']}/{mem['SwapTotal']}MiB "
        f"disk_free={disk.free // 2**20}/{disk.total // 2**20}MiB",
        flush=True,
    )


def report_processes():
    # Only log process names. Command lines can contain credentials.
    processes = subprocess.check_output(
        ["ps", "-eo", "pid,comm,pcpu,rss,etime", "--sort=-rss"],
        text=True, errors="replace", timeout=5,
    ).splitlines()
    names = ("ninja", "clang", "ld.lld", "lld", "cc1", "rustc", "mksnapshot")
    builds = [line for line in processes[1:] if line.split()[1].startswith(names)]
    if builds:
        print("\n".join([processes[0], *builds[:5]]), flush=True)


def run(directory, target, interval=60):
    cpus = int(subprocess.check_output(["nproc"]))
    jobs = job_limit(cpus, memory_mib()["MemAvailable"])
    print(f"[runner] cpus={cpus} ninja -j{jobs} {target}", flush=True)
    progress = ("starting", time.monotonic())
    report(directory, progress, "sampling")
    done = threading.Event()

    def monitor():
        previous, idle = cpu_ticks()
        while True:
            finished = done.wait(interval)
            total, new_idle = cpu_ticks()
            elapsed = total - previous
            busy = 100 * (1 - (new_idle - idle) / elapsed) if elapsed else 0
            previous, idle = total, new_idle
            report(directory, progress, f"{busy:.1f}%")
            if finished:
                return
            try:
                report_processes()
            except (OSError, subprocess.SubprocessError) as error:
                print(f"[runner] ps unavailable: {error}", flush=True)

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
