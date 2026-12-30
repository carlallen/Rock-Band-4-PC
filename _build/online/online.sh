#!/bin/sh
# The launcher's Online switch on Linux (online.cmd on Windows).
# It runs on Node.js: this package's own (node/), else the system's.
cd "$(dirname "$0")" || exit 1
node=./node/node
[ -x "$node" ] || node=$(command -v node)
if [ -z "$node" ] || ! "$node" -e 'process.exit(Number(process.versions.node.split(".")[0]) >= 24 ? 0 : 1)' > /dev/null 2>&1; then
    echo "Online play needs Node.js 24, and online/node/node does not run here. Unpack the release again."
    exit 1
fi
exec "$node" client/online.mjs
