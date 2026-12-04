"""Best-effort Linux /proc instrumentation; no subprocesses or extra agents."""
import glob
import os
import re
import threading
import time
from pathlib import Path


class Monitor:
    def __init__(self, proc=Path("/proc"), cache_seconds=5.0):
        self.proc, self.previous, self.lock = proc, None, threading.Lock()
        self.cache_seconds = cache_seconds
        self._cached, self._cached_at = None, float("-inf")

    def snapshot(self):
        with self.lock:
            now = time.monotonic()
            if self._cached is not None and self.cache_seconds > 0 and now - self._cached_at < self.cache_seconds:
                return dict(self._cached)
            sample = self._sample()
            self._cached, self._cached_at = sample, now
            return dict(sample)

    def _sample(self):
        result = {"process_cpu_percent_one_core": None, "process_rss_bytes": None,
            "sampled_at_unix": time.time(), "cpu_interval_seconds": None,
            "system_available_bytes": None, "network": {}, "process_ports": [],
            "video_devices": [], "open_video_descriptors": [], "unavailable": []}
        try:
            status = (self.proc / "self/status").read_text()
            match = re.search(r"^VmRSS:\s+(\d+) kB", status, re.M)
            result["process_rss_bytes"] = int(match[1]) * 1024 if match else None
            stat = (self.proc / "self/stat").read_text().rsplit(")", 1)[1].split()
            ticks, now = int(stat[11]) + int(stat[12]), time.monotonic()
            if self.previous is not None and now > self.previous[0]:
                result["cpu_interval_seconds"] = round(now - self.previous[0], 4)
                result["process_cpu_percent_one_core"] = round(max(0, ticks - self.previous[1]) /
                    os.sysconf("SC_CLK_TCK") / (now - self.previous[0]) * 100, 2)
            self.previous = now, ticks
            available = re.search(r"^MemAvailable:\s+(\d+) kB", (self.proc / "meminfo").read_text(), re.M)
            result["system_available_bytes"] = int(available[1]) * 1024 if available else None
        except (OSError, ValueError, IndexError):
            result["unavailable"].append("cpu/memory")
        try:
            for line in (self.proc / "net/dev").read_text().splitlines()[2:]:
                name, fields = line.split(":", 1)
                values = fields.split()
                result["network"][name.strip()] = {"rx_bytes": int(values[0]), "tx_bytes": int(values[8])}
        except (OSError, ValueError, IndexError):
            result["unavailable"].append("network")
        try:
            inodes = set()
            for descriptor in (self.proc / "self/fd").iterdir():
                try:
                    target = os.readlink(descriptor)
                except OSError:
                    continue
                if target.startswith("socket:["):
                    inodes.add(target[8:-1])
                if target.startswith("/dev/video"):
                    result["open_video_descriptors"].append(target)
            for protocol in ("tcp", "tcp6", "udp", "udp6"):
                for line in (self.proc / f"net/{protocol}").read_text().splitlines()[1:]:
                    fields = line.split()
                    if len(fields) > 9 and fields[9] in inodes:
                        result["process_ports"].append({"protocol": protocol,
                            "local_port": int(fields[1].split(":")[1], 16), "state_hex": fields[3]})
        except (OSError, ValueError, IndexError):
            result["unavailable"].append("ports/peripheral_access")
        result["video_devices"] = [{"path": path, "readable": os.access(path, os.R_OK),
            "writable": os.access(path, os.W_OK)} for path in sorted(glob.glob("/dev/video*"))]
        return result
