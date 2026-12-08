#!/usr/bin/env bash
# Builds the same harness for unmodified drivers and cumulative method ablations.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build out
CXX="${CXX:-c++}"
shasum -a 256 -c SHA256SUMS
for d in stock-2.1.3 pr143-c4e2795; do
  "$CXX" -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined \
    -I harness -I "drivers/$d" -DDRIVER_NAME="\"$d\"" \
    harness/harness.cpp "drivers/$d/Adafruit_Fingerprint.cpp" \
    -o "build/harness-$d" 2> "out/$d-build.log"
  "./build/harness-$d" "out/$d.tsv" "out/$d-scans.tsv" > "out/$d.md"
  echo "$d: out/$d.md"
done
variants=(framing checksum schema gate full)
for i in 0 1 2 3 4; do
  d="method-${variants[$i]}"
  "$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -I harness -I method -I drivers/stock-2.1.3 \
    -DFAILSAFE_TEST_ABLATION -DMETHOD_VARIANT="$i" -DDRIVER_NAME="\"$d\"" \
    harness/harness.cpp method/FailSafeFingerprint.cpp \
    -o "build/harness-$d" 2> "out/$d-build.log"
  "./build/harness-$d" "out/$d.tsv" "out/$d-scans.tsv" > "out/$d.md"
  echo "$d: out/$d.md"
done
"$CXX" -std=c++11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
  -I harness -I method harness/method_checks.cpp method/FailSafeFingerprint.cpp \
  -o build/method-checks 2> out/method-checks-build.log
./build/method-checks > out/method-checks.txt

# Separate production objects for host footprint and full-scan CPU comparisons.
# These figures are neither ESP32 flash/RAM nor isolated validation timings.
for d in stock-2.1.3 pr143-c4e2795 method; do
  args=()
  if [[ "$d" == method ]]; then
    source=method/FailSafeFingerprint.cpp
    args=(-DCOST_METHOD -I method)
  else
    source="drivers/$d/Adafruit_Fingerprint.cpp"
    args=(-I "drivers/$d")
  fi
  "$CXX" -std=c++11 -Os -Wall -Wextra -I harness "${args[@]}" \
    -c "$source" -o "build/cost-$d.o" 2> "out/cost-$d-build.log"
  size "build/cost-$d.o" > "out/cost-$d-size.txt"
  nm -u "build/cost-$d.o" > "out/cost-$d-undefined.txt"
  "$CXX" -std=c++11 -Os -Wall -Wextra -I harness "${args[@]}" \
    harness/cost_probe.cpp "build/cost-$d.o" -o "build/cost-$d" \
    2>> "out/cost-$d-build.log"
  "./build/cost-$d" > "out/cost-$d.tsv"
done
{ "$CXX" --version | head -1; uname -sm; } > out/toolchain.txt
python3 summarize.py
# Fingerprint the complete reproducibility inputs and the archived raw evidence.
shasum -a 256 run.sh summarize.py harness/* method/*.h method/*.cpp > out/INPUT_SHA256SUMS
shasum -a 256 out/*.tsv out/*.md out/*.txt > out/OUTPUT_SHA256SUMS
