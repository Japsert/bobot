#!/bin/bash

set -euo pipefail

echo -n "Recording... "
stty -f /dev/cu.usbmodem101 raw -echo
gtimeout 3 cat /dev/cu.usbmodem101 > audio.raw || true
sox --bits 32 --channels 1 --rate 16k --encoding signed-integer audio.raw audio.wav
echo "done, saved as audio.wav"