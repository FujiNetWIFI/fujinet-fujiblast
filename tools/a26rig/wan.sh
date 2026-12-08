#!/usr/bin/env bash
# wan.sh OUTDIR [SECS] -- rig.sh with the server across an internet: netem
# DELAY ("40ms 5ms") on port 9910 both ways, and tools/rigs/burstproxy.py in
# front of it (BURST ms, 100), so the stream comes in bursts and a READ comes
# back full. The client reaches the server through the proxy (:9911); the
# bots go straight to :9910 (delayed too). Env otherwise as rig.sh.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DELAY=${DELAY:-40ms 5ms}
BURST=${BURST:-100}
export ROOM="tcp://127.0.0.1:9911/?table=${TABLE:-dev1}"
export EXTRA="tc qdisc add dev lo root handle 1: prio \
 && tc qdisc add dev lo parent 1:3 handle 30: netem delay $DELAY \
 && tc filter add dev lo parent 1: protocol ip prio 1 u32 match ip dport 9910 0xffff flowid 1:3 \
 && tc filter add dev lo parent 1: protocol ip prio 1 u32 match ip sport 9910 0xffff flowid 1:3; \
 exec python3 -I $HERE/tools/rigs/burstproxy.py 9911 9910 $BURST"
exec "$HERE/tools/a26rig/rig.sh" "$@"
