set -euo pipefail

unset dart_test_flags
if [[ $# -gt 0 ]] ; then
    dart_test_flags="$1"
else
    dart_test_flags=""
fi

upcxx-run -n 8 -- ./build/testing/dart-core-tests $dart_test_flags
