#!/usr/bin/env bash
set -euo pipefail

BIN="./ipk-rdt"
PORT_BASE=19000
TMP_DIR="$(mktemp -d)"
TEST_ID=0
PASSED=0
SERVER_PID=""

cleanup() {
    if [ "${SERVER_PID:-}" != "" ]; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi

    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

next_port() {
    TEST_ID=$((TEST_ID + 1))
    echo $((PORT_BASE + TEST_ID))
}

pass() {
    PASSED=$((PASSED + 1))
    printf "  [PASS] %s\n" "$1"
}

fail() {
    printf "  [FAIL] %s\n" "$1"
    exit 1
}

run_server_to_file() {
    local port="$1"
    local output="$2"

    "$BIN" -s -p "$port" -o "$output" 2>"$TMP_DIR/server_$port.err" &
    SERVER_PID=$!
    sleep 0.2
}

run_server_to_stdout() {
    local port="$1"
    local output="$2"

    "$BIN" -s -p "$port" > "$output" 2>"$TMP_DIR/server_$port.err" &
    SERVER_PID=$!
    sleep 0.2
}

wait_for_server() {
    wait "$SERVER_PID"
    SERVER_PID=""
}

assert_files_equal() {
    local expected="$1"
    local actual="$2"
    local name="$3"

    if cmp -s "$expected" "$actual"; then
        pass "$name"
    else
        echo "Expected: $expected"
        echo "Actual:   $actual"
        fail "$name"
    fi
}

test_file_to_file_text() {
    local name="file to file text transfer"
    local port
    port="$(next_port)"

    printf "hello IPK\nsecond line\n" > "$TMP_DIR/input.txt"

    run_server_to_file "$port" "$TMP_DIR/output.txt"
    "$BIN" -c -a 127.0.0.1 -p "$port" -i "$TMP_DIR/input.txt" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/input.txt" "$TMP_DIR/output.txt" "$name"
}

test_stdin_to_file() {
    local name="stdin to file transfer"
    local port
    port="$(next_port)"

    printf "stdin payload\nwith multiple lines\n" > "$TMP_DIR/stdin.txt"

    run_server_to_file "$port" "$TMP_DIR/stdin.out"
    cat "$TMP_DIR/stdin.txt" | "$BIN" -c -a 127.0.0.1 -p "$port" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/stdin.txt" "$TMP_DIR/stdin.out" "$name"
}

test_file_to_stdout() {
    local name="file to stdout transfer"
    local port
    port="$(next_port)"

    printf "server stdout payload\n" > "$TMP_DIR/file_stdout.txt"

    run_server_to_stdout "$port" "$TMP_DIR/server_stdout.out"
    "$BIN" -c -a 127.0.0.1 -p "$port" -i "$TMP_DIR/file_stdout.txt" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/file_stdout.txt" "$TMP_DIR/server_stdout.out" "$name"
}

test_stdin_to_stdout() {
    local name="stdin to stdout transfer"
    local port
    port="$(next_port)"

    printf "stdin stdout payload\n" > "$TMP_DIR/stdin_stdout.txt"

    run_server_to_stdout "$port" "$TMP_DIR/stdin_stdout.out"
    cat "$TMP_DIR/stdin_stdout.txt" | "$BIN" -c -a 127.0.0.1 -p "$port" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/stdin_stdout.txt" "$TMP_DIR/stdin_stdout.out" "$name"
}

test_empty_file() {
    local name="empty file transfer"
    local port
    port="$(next_port)"

    : > "$TMP_DIR/empty.bin"

    run_server_to_file "$port" "$TMP_DIR/empty.out"
    "$BIN" -c -a 127.0.0.1 -p "$port" -i "$TMP_DIR/empty.bin" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/empty.bin" "$TMP_DIR/empty.out" "$name"
}

test_tiny_file() {
    local name="single byte transfer"
    local port
    port="$(next_port)"

    printf "x" > "$TMP_DIR/tiny.bin"

    run_server_to_file "$port" "$TMP_DIR/tiny.out"
    "$BIN" -c -a 127.0.0.1 -p "$port" -i "$TMP_DIR/tiny.bin" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/tiny.bin" "$TMP_DIR/tiny.out" "$name"
}

test_random_binary_64k() {
    local name="random binary 64 KiB transfer"
    local port
    port="$(next_port)"

    dd if=/dev/urandom of="$TMP_DIR/random_64k.bin" bs=1024 count=64 status=none

    run_server_to_file "$port" "$TMP_DIR/random_64k.out"
    "$BIN" -c -a 127.0.0.1 -p "$port" -i "$TMP_DIR/random_64k.bin" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/random_64k.bin" "$TMP_DIR/random_64k.out" "$name"
}

test_large_binary_1m() {
    local name="large binary 1 MiB transfer"
    local port
    port="$(next_port)"

    dd if=/dev/urandom of="$TMP_DIR/large_1m.bin" bs=1024 count=1024 status=none

    run_server_to_file "$port" "$TMP_DIR/large_1m.out"
    "$BIN" -c -a 127.0.0.1 -p "$port" -i "$TMP_DIR/large_1m.bin" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/large_1m.bin" "$TMP_DIR/large_1m.out" "$name"
}

test_ipv6_loopback() {
    local name="IPv6 loopback transfer"
    local port
    port="$(next_port)"

    printf "ipv6 payload\n" > "$TMP_DIR/ipv6.txt"

    run_server_to_file "$port" "$TMP_DIR/ipv6.out"

    if "$BIN" -c -a ::1 -p "$port" -i "$TMP_DIR/ipv6.txt" 2>"$TMP_DIR/client_$port.err"; then
        wait_for_server
        assert_files_equal "$TMP_DIR/ipv6.txt" "$TMP_DIR/ipv6.out" "$name"
    else
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
        SERVER_PID=""
        printf "  [SKIP] %s - IPv6 loopback unavailable\n" "$name"
    fi
}

test_invalid_arguments() {
    local name="invalid arguments return non-zero"

    if "$BIN" -c -p 9000 >/dev/null 2>/dev/null; then
        fail "$name"
    fi

    pass "$name"
}

test_repeated_transfer() {
    local name="repeated file transfer"
    local port1
    local port2

    port1="$(next_port)"
    port2="$(next_port)"

    printf "repeated transfer payload\n" > "$TMP_DIR/repeated.bin"

    run_server_to_file "$port1" "$TMP_DIR/repeated_1.out"
    "$BIN" -c -a 127.0.0.1 -p "$port1" -i "$TMP_DIR/repeated.bin" 2>"$TMP_DIR/client_$port1.err"
    wait_for_server

    run_server_to_file "$port2" "$TMP_DIR/repeated_2.out"
    "$BIN" -c -a 127.0.0.1 -p "$port2" -i "$TMP_DIR/repeated.bin" 2>"$TMP_DIR/client_$port2.err"
    wait_for_server

    if cmp -s "$TMP_DIR/repeated.bin" "$TMP_DIR/repeated_1.out" &&
       cmp -s "$TMP_DIR/repeated.bin" "$TMP_DIR/repeated_2.out"; then
        pass "$name"
    else
        fail "$name"
    fi
}

test_large_binary_5m() {
    local name="large binary 5 MiB transfer"
    local port
    port="$(next_port)"

    dd if=/dev/urandom of="$TMP_DIR/large_5m.bin" bs=1024 count=5120 status=none

    run_server_to_file "$port" "$TMP_DIR/large_5m.out"
    "$BIN" -c -a 127.0.0.1 -p "$port" -i "$TMP_DIR/large_5m.bin" 2>"$TMP_DIR/client_$port.err"
    wait_for_server

    assert_files_equal "$TMP_DIR/large_5m.bin" "$TMP_DIR/large_5m.out" "$name"
}

test_sigterm_server() {
    local name="SIGTERM server clean exit"
    local port
    port="$(next_port)"

    "$BIN" -s -p "$port" -o "$TMP_DIR/sigterm.out" 2>"$TMP_DIR/server_sigterm.err" &
    local pid=$!

    sleep 0.3
    kill -TERM "$pid"

    if wait "$pid"; then
        pass "$name"
    else
        local code=$?
        if [ "$code" -eq 143 ]; then
            pass "$name"
        else
            fail "$name"
        fi
    fi
}

test_unreachable_server_timeout() {
    local name="client timeout when server is unreachable"
    local port
    port="$(next_port)"

    printf "timeout payload\n" > "$TMP_DIR/timeout_input.txt"

    if "$BIN" -c -a 127.0.0.1 -p "$port" -w 1 -i "$TMP_DIR/timeout_input.txt" >/dev/null 2>"$TMP_DIR/client_timeout.err"; then
        fail "$name"
    else
        pass "$name"
    fi
}


printf "Running IPK-RDT automated tests\n"
printf "Binary: %s\n\n" "$BIN"

test_file_to_file_text
test_stdin_to_file
test_file_to_stdout
test_stdin_to_stdout
test_empty_file
test_tiny_file
test_random_binary_64k
test_large_binary_1m
test_large_binary_5m
test_ipv6_loopback
test_repeated_transfer
test_sigterm_server
test_unreachable_server_timeout
test_invalid_arguments

printf "\nAll custom tests passed (%d tests).\n" "$PASSED"
