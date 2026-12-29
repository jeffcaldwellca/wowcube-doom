#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Send commands to a hidden simulator run: simctl.py <run_info.json> <command> ... ("sleep <ms>" waits here)."""
import json, socket, sys, time
def main():
    end = time.time() + 30
    port = None
    while not port and time.time() < end:
        try: port = json.load(open(sys.argv[1])).get("mcp_port")
        except (OSError, ValueError): pass
        if not port: time.sleep(0.25)
    if not port: sys.exit("no port: did the simulator start?")
    f = socket.create_connection(("127.0.0.1", int(port)), timeout=60).makefile("rw")
    bad = 0
    for c in sys.argv[2:]:
        if c.startswith("sleep "): time.sleep(int(c[6:]) / 1000); continue
        f.write(c + "\n"); f.flush(); r = f.readline().strip(); print(f"{c}: {r[:200]}"); bad |= r.startswith("err")
    return bad
if __name__ == "__main__": sys.exit(main())
