#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p film/stills film/verification
./build/perth 7680 4320 32 0 960 film/stills 180 --still | tee film/verification/stills.log
./build/perth 7680 4320 32 432 432 film/stills 1 --still | tee -a film/verification/stills.log
./build/perth 7680 4320 32 959 959 film/stills 1 --still | tee -a film/verification/stills.log
