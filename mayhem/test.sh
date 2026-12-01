#!/usr/bin/env bash
#
# mayhem/test.sh — functional oracle for librw (upstream ships no test suite).
# Runs the tools mayhem/build.sh built with the project's normal flags (build/test) and diffs their
# output against golden files in mayhem/test/golden:
#   * rwinfo dff/tga/bmp: what librw's DFF, TGA and BMP readers decoded (counts, colours, pixel hash)
#   (upstream dumprwtree is not used: it never initialises the engine and crashes on every file)
#   * ska2anm (upstream tool): ANM -> SKA -> ANM round trip must reproduce the input bytes
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

B=build/test
for t in "$B/rwinfo" "$B/tools/ska2anm/ska2anm"; do
  [ -x "$t" ] || { echo "missing $t — mayhem/build.sh did not build the test tools" >&2; emit_ctrf golden-diff 0 1; exit 1; }
done
G=mayhem/test/golden
work=$(mktemp -d "${TMPDIR:-/tmp}/librw-test.XXXXXX")
trap 'rm -rf "$work"' EXIT
pass=0 fail=0

check() {  # check <name> <cmd...>: stdout must equal $G/<name>.out
  local name="$1"; shift
  if "$@" > "$work/$name.out" 2>/dev/null && diff -u "$G/$name.out" "$work/$name.out"; then
    pass=$((pass+1)); echo "PASS $name"
  else
    fail=$((fail+1)); echo "FAIL $name"
  fi
}

check dff_checker       "$B/rwinfo" dff tools/lights/checker.dff
check dff_teapot        "$B/rwinfo" dff tools/playground/files/teapot.dff
check dff_camera        "$B/rwinfo" dff tools/camera/files/clump.dff
check dff_subrast       "$B/rwinfo" dff tools/subrast/files/clump.dff
check tga_foobar        "$B/rwinfo" tga tools/playground/files/foobar.tga
check tga_maze          "$B/rwinfo" tga tools/playground/files/maze.tga
check tga_vga8          "$B/rwinfo" tga tools/playground/files/Bm437_IBM_VGA8.tga
check bmp_rgb24         "$B/rwinfo" bmp mayhem/bmp/testsuite/rgb24.bmp
check bmp_pal8          "$B/rwinfo" bmp mayhem/bmp/testsuite/pal8.bmp
check bmp_rgba32        "$B/rwinfo" bmp mayhem/bmp/testsuite/rgba32.bmp

# ska2anm round trip: anm -> ska -> anm must give back the original bytes.
if "$B/tools/ska2anm/ska2anm" mayhem/anim/testsuite/walk.anm "$work/walk.ska" >/dev/null 2>&1 \
   && "$B/tools/ska2anm/ska2anm" "$work/walk.ska" "$work/walk.anm" >/dev/null 2>&1 \
   && cmp -s mayhem/anim/testsuite/walk.anm "$work/walk.anm" && [ -s "$work/walk.ska" ]; then
  pass=$((pass+1)); echo "PASS anim_roundtrip"
else
  fail=$((fail+1)); echo "FAIL anim_roundtrip"
fi

emit_ctrf golden-diff "$pass" "$fail"
