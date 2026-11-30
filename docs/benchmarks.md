# ORVEX Benchmarks

## Methodology

The benchmark target `forgewatch_bench` (`tests/stress/benchmark.cpp`) measures end-to-end ingestion and SQLite persistence performance under concurrent load:

- **Producers:** 8 concurrent threads
- **Total Events:** 50,000 `TelemetryEvent`s (6,250 per machine)
- **Processing Pool:** 4 worker threads, `BoundedQueue` capacity `16,384`
- **Persistence:** Dedicated single SQLite writer thread batching up to 250 rows / 200ms in WAL mode (`PRAGMA synchronous=NORMAL`)

## Running the Benchmark

```bash
cmake -S . -B ~/forgewatch-build -DCMAKE_BUILD_TYPE=Release
cmake --build ~/forgewatch-build -j4 --target forgewatch_bench
~/forgewatch-build/forgewatch_bench
```

## Recorded Results

*(Run `forgewatch_bench` on your target machine and record the printed values below.)*

| Metric | Measured Value |
|---|---|
| Processed Events | `50000 / 50000` (expected) |
| Dropped Events | `0` (expected) |
| Pipeline Throughput | `_TBD_ events/sec` |
| Avg Processing Latency | `_TBD_ us` |
| Max Processing Latency | `_TBD_ us` |
| SQLite Persistence Throughput | `_TBD_ rows/sec` |
