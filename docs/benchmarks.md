# ORVEX Benchmarks

## Methodology

The benchmark target `orvex_bench` (`tests/stress/benchmark.cpp`) measures end-to-end ingestion and SQLite persistence performance under concurrent load:

- **Producers:** 8 concurrent threads
- **Total Events:** 50,000 `TelemetryEvent`s (6,250 per machine)
- **Processing Pool:** 4 worker threads, `BoundedQueue` capacity `16,384`
- **Persistence:** Dedicated single SQLite writer thread batching up to 250 rows / 200ms in WAL mode (`PRAGMA synchronous=NORMAL`)

## Running the Benchmark

```bash
cmake -S . -B ~/orvex-build -DCMAKE_BUILD_TYPE=Release
cmake --build ~/orvex-build -j4 --target orvex_bench
~/orvex-build/orvex_bench
```

## Test Environment

- **CPU:** AMD Ryzen 5 3500U with Radeon Vega Mobile Gfx (8 CPUs)
- **RAM:** 2.8 GiB (WSL2)
- **OS:** Ubuntu 26.04 LTS (WSL2)
- **Compiler:** `g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`
- **CMake Build Type:** `Release`

## Recorded Results

Median across 5 consecutive runs:

| Metric | Median Value |
|---|---|
| Processed Events | `50000 / 50000` |
| Dropped Events | `0` |
| Pipeline Throughput | `104910 events/sec` |
| SQLite Persistence Throughput | `98199 rows/sec` |

Observed min–max range across the 5 runs: Pipeline Throughput `96463 – 109450 events/sec`, SQLite Persistence Throughput `91991 – 102072 rows/sec`.
