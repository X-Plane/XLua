#!/bin/sh
# Builds xlua_tests with Clang source-based coverage, runs all tests, and writes a line coverage report
# for src/ and SDK/XLua_glue/. The report does not change a test result.
#
# Usage: tests/coverage.sh <build dir>
# Needs Clang and llvm-profdata and llvm-cov. On macOS the script finds them with xcrun.
# The full report is <build dir>/coverage.txt. The HTML report is in <build dir>/coverage_html/.
set -e

build=${1:?usage: tests/coverage.sh <build dir>}
repo=$(cd "$(dirname "$0")/.." && pwd)
# ctest runs the tests in a subfolder of the build folder, so the profile path must be absolute.
mkdir -p "$build"
build=$(cd "$build" && pwd)

if command -v xcrun >/dev/null 2>&1; then
	profdata="xcrun llvm-profdata"
	cov="xcrun llvm-cov"
else
	profdata=llvm-profdata
	cov=llvm-cov
fi

flags="-fprofile-instr-generate -fcoverage-mapping"
cmake -S "$repo" -B "$build" -DCMAKE_BUILD_TYPE=Debug -DXLUA_BUILD_TESTS=ON \
	-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
	"-DCMAKE_CXX_FLAGS=$flags" "-DCMAKE_EXE_LINKER_FLAGS=-fprofile-instr-generate" >/dev/null
cmake --build "$build" --target xlua_tests -j8

rm -rf "$build/profiles"
mkdir -p "$build/profiles"
# One profile file for each test process.
LLVM_PROFILE_FILE="$build/profiles/%p.profraw" ctest --test-dir "$build" -j8 || true
$profdata merge -sparse "$build"/profiles/*.profraw -o "$build/xlua_tests.profdata"

bin="$build/tests/xlua_tests"
$cov report "$bin" -instr-profile="$build/xlua_tests.profdata" "$repo/src" "$repo/SDK/XLua_glue" >"$build/coverage.txt"
$cov show "$bin" -instr-profile="$build/xlua_tests.profdata" -format=html -output-dir="$build/coverage_html" \
	"$repo/src" "$repo/SDK/XLua_glue"

# Line coverage of each folder: the sums of the "Lines" and "Missed Lines" columns.
for dir in src SDK/XLua_glue; do
	grep "^$dir/" "$build/coverage.txt" | awk -v d="$dir" \
		'{ lines += $8; missed += $9 } END { printf "%-14s %6d lines, %6d covered, %5.1f%%\n", d, lines, lines - missed, 100 * (lines - missed) / lines }'
done
