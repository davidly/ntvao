#!/bin/sh
# Quick smoke test; see tests/smoke.py. Arguments pass through, e.g. ./smoke.sh -k basic
cd "$(dirname "$0")" && exec python3 tests/smoke.py "$@"
