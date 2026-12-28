#!/usr/bin/env bash
set -eu
printf '通道  3/4\n'
./tui
./tui | od -An -tx1
