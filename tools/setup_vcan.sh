#!/bin/sh
# Create a virtual CAN interface. Needs root.
#
#   sudo tools/setup_vcan.sh          # vcan0
#   sudo tools/setup_vcan.sh vcan1

set -e

IFACE="${1:-vcan0}"

if [ "$(id -u)" -ne 0 ]; then
    echo "run as root: sudo $0 $IFACE" >&2
    exit 1
fi

modprobe vcan

if ! ip link show "$IFACE" >/dev/null 2>&1; then
    ip link add dev "$IFACE" type vcan
fi
ip link set up "$IFACE"

ip -details link show "$IFACE"
