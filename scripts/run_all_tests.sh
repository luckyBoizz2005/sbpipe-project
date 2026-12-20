
#!/usr/bin/env bash

set -Eeuo pipefail

MODULE="${1:-/home/student/sbpipe.ko}"
TEST_DIR="${2:-/home/student}"
LOG_DIR="${3:-/home/student/final-results}"

PASSED=0
FAILED=0
LOADED=0

# Only run inside the ARM64 QEMU guest.
if [[ "$(uname -m)" != "aarch64" ||
      "$(hostname)" != "sbpipe-arm64" ||
      "$(id -u)" != "0" ]]; then
    echo "ERROR: Run as root inside sbpipe-arm64"
    exit 1
fi

if [[ -d /sys/module/sbpipe ]]; then
    echo "ERROR: sbpipe is already loaded"
    exit 1
fi

mkdir -p "$LOG_DIR"

exec > >(tee "$LOG_DIR/all-tests.log") 2>&1

cleanup() {
    local rc=$?

    trap - EXIT

    if (( LOADED == 1 )); then
        if ! rmmod sbpipe; then
            echo "FAIL: module cleanup"
            rc=1
        fi
    fi

    if ! dmesg > "$LOG_DIR/dmesg.log"; then
        rc=1
    fi

    exit "$rc"
}

trap cleanup EXIT

load_module() {
    insmod "$MODULE" "$@"
    LOADED=1
}

unload_module() {
    rmmod sbpipe
    LOADED=0

    test ! -e /dev/sbpipe0
    test ! -e /dev/sbpipe1
}

run_test() {
    local name="$1"
    local limit="$2"
    shift 2

    echo
    echo "===== TEST: $name ====="

    if timeout -k 5s "$limit" "$@"; then
        echo "PASS: $name"
        PASSED=$((PASSED + 1))
    else
        echo "FAIL: $name"
        FAILED=$((FAILED + 1))
    fi
}

echo "===== ENVIRONMENT ====="
uname -a
nproc
free -h

echo "===== MODULE CHECKSUM ====="
sha256sum "$MODULE"

echo "===== START TEST SUITE ====="

# Default capacity and device registration.
load_module

run_test "default_capacity" 5s bash -c '
    test "$(cat /sys/module/sbpipe/parameters/capacity)" = 4096 &&
    test -c /dev/sbpipe0 &&
    test -c /dev/sbpipe1 &&
    grep -q "sbpipe" /proc/devices
'

# Module must not unload while a device is open.
run_test "module_lifecycle" 5s bash -c '
    exec 3<>/dev/sbpipe0
    if rmmod sbpipe; then
        exit 1
    fi
    test -d /sys/module/sbpipe
'

unload_module

# Invalid capacity.
echo "===== TEST: invalid_capacity ====="

if insmod "$MODULE" capacity=32; then
    LOADED=1
    echo "FAIL: invalid_capacity"
    FAILED=$((FAILED + 1))
    unload_module
else
    echo "PASS: invalid_capacity"
    PASSED=$((PASSED + 1))
fi

# Repeated load and unload.
echo "===== TEST: repeated_load_unload ====="

for i in $(seq 1 20); do
    load_module capacity=128
    unload_module
done

echo "PASS: repeated_load_unload"
PASSED=$((PASSED + 1))

# Functional tests with capacity 128.
load_module capacity=128

run_test "custom_capacity" 5s bash -c '
    test "$(cat /sys/module/sbpipe/parameters/capacity)" = 128
'

run_test "fifo" 5s bash -c '
    printf "HelloWorld" > /dev/sbpipe0 &&
    test "$(head -c 5 /dev/sbpipe0)" = "Hello" &&
    test "$(head -c 5 /dev/sbpipe0)" = "World" &&
    test -z "$(cat /dev/sbpipe0)"
'

run_test "independent_devices" 5s bash -c '
    printf "DEVICE0" > /dev/sbpipe0 &&
    printf "DEVICE1" > /dev/sbpipe1 &&
    test "$(cat /dev/sbpipe0)" = "DEVICE0" &&
    test "$(cat /dev/sbpipe1)" = "DEVICE1"
'

unload_module

# FIFO wrap-around.
load_module capacity=128

run_test "fifo_wraparound" 10s bash -e -o pipefail -c '
    printf "%0120d" 0 > /dev/sbpipe0

    test "$(head -c 112 /dev/sbpipe0)" = "$(printf "%0112d" 0)"

    printf "ABCDEFGHIJKLMNOP" > /dev/sbpipe0

    test "$(cat /dev/sbpipe0)" = "00000000ABCDEFGHIJKLMNOP"
'

unload_module

# Blocking read.
load_module capacity=128

run_test "blocking_read" 10s bash -e -c '
    exec 3>/dev/sbpipe0

    (
        exec 3>&-
        cat /dev/sbpipe0
    ) > /tmp/sbpipe-read-result &

    reader_pid=$!

    sleep 1
    kill -0 "$reader_pid"

    printf "HelloBlocking" >&3
    exec 3>&-

    wait "$reader_pid"

    test "$(cat /tmp/sbpipe-read-result)" = "HelloBlocking"
    rm -f /tmp/sbpipe-read-result
'

unload_module

# Blocking write.
load_module capacity=128

run_test "blocking_write" 10s bash -e -o pipefail -c '
    printf "%0128d" 0 > /dev/sbpipe0

    printf "HELLO" > /dev/sbpipe0 &
    writer_pid=$!

    sleep 1
    kill -0 "$writer_pid"

    test "$(head -c 64 /dev/sbpipe0 | wc -c)" -eq 64

    wait "$writer_pid"

    test "$(cat /dev/sbpipe0)" = "$(printf "%064d" 0)HELLO"
'

unload_module

# Blocking atomic write.
load_module capacity=128

run_test "blocking_atomic_write" 15s bash -e -o pipefail -c '
    printf "%0100d" 0 > /dev/sbpipe0

    printf "%064d" 1 > /dev/sbpipe0 &
    writer_pid=$!

    sleep 1
    kill -0 "$writer_pid"

    test "$(head -c 20 /dev/sbpipe0 | wc -c)" -eq 20

    sleep 1
    kill -0 "$writer_pid"

    test "$(head -c 16 /dev/sbpipe0 | wc -c)" -eq 16

    wait "$writer_pid"

    test "$(cat /dev/sbpipe0)" = \
        "$(printf "%064d" 0)$(printf "%064d" 1)"
'

unload_module

# Run each test with a fresh ring buffer.
for name in nonblock signal eof poll efault stream zero; do
    load_module capacity=128

    run_test "$name" 20s "$TEST_DIR/test_$name"

    unload_module
done

# Concurrent writer and reader tests.
for name in atomic readers; do
    load_module capacity=4096

    run_test "$name" 20s "$TEST_DIR/test_$name"

    unload_module
done

# Full stress test.
load_module capacity=4096

run_test "stress_60_seconds" 120s "$TEST_DIR/test_stress"

unload_module

echo
echo "===== KERNEL LOG CHECK ====="

dmesg > "$LOG_DIR/dmesg.log"

if grep -Ei \
    'Oops:|BUG:|WARNING:|Call trace:|KASAN:|KCSAN:|deadlock' \
    "$LOG_DIR/dmesg.log"; then

    echo "FAIL: kernel log"
    FAILED=$((FAILED + 1))
else
    echo "PASS: kernel log"
    PASSED=$((PASSED + 1))
fi

echo
echo "===== TEST SUMMARY ====="
echo "Passed: $PASSED"
echo "Failed: $FAILED"
echo "Total:  $((PASSED + FAILED))"

if (( FAILED != 0 )); then
    echo "===== TEST SUITE FAILED ====="
    exit 1
fi

echo "===== ALL TESTS PASS ====="
exit 0
