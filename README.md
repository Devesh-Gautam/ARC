# Adaptive Replacement Cache simulator

This project compares four demand-paging policies on identical 4 KiB block streams. The C++ interface in `policies.hpp` takes a block identifier and reports whether it was resident before the access. Each policy gets its own empty cache at the beginning of each replay.

## Implementation

LRU and MRU share a recency list and a hash index. They choose opposite ends of the list for eviction. LFU tracks frequency during the current residency and breaks ties by evicting the least recently used block at the lowest frequency. Reinsertion starts its count at one.

ARC implements Figure 4 of Megiddo and Modha's FAST 2003 paper. T1 holds recently admitted blocks and T2 holds blocks with demonstrated reuse. B1 and B2 retain identifiers evicted from the respective lists. A returning B1 identifier increases the target size of T1. A returning B2 identifier decreases it. Either return counts as a miss because the block must be fetched again. Hash lookup and list splicing give expected constant time per access. At capacity C, ARC can keep up to C resident blocks and remember up to C additional identifiers. [Original paper](https://static.usenix.org/event/fast03/tech/full_papers/megiddo/megiddo.pdf)

## Reproduce the experiment

From this directory, use a C++14 compiler and Python 3.8 or later. The commands below work in PowerShell with MinGW. The verified inputs from this run are in the session's temporary directory. For another machine, obtain `hm_1.csv.gz` and `mds_0.csv.gz` from the `MSR-Cambridge` directory in `msr-cambridge1.tar` and set `$traceDir` to the directory containing those compressed files. [Public dataset archive](https://s3.amazonaws.com/cache-datasets/index.html#cache_dataset_txt/2008_msr/) · [Trace collection paper by Narayanan, Donnelly, and Rowstron](https://www.usenix.org/legacy/event/fast08/tech/full_papers/narayanan/narayanan.pdf)

```powershell
g++ -std=c++14 -O2 -Wall -Wextra -pedantic benchmark.cpp -o benchmark.exe
g++ -std=c++14 -O2 check.cpp -o check.exe
.\check.exe
$traceDir = Join-Path $env:TEMP 'placement-arc-msr'
python replay.py .\benchmark.exe "$traceDir\hm_1.csv.gz" "$traceDir\mds_0.csv.gz" --limit 25000 --output replay-results.csv
```

Original archive MD5 values for the compressed inputs are `46322a1157bf1577678c7e6e123f423e` for hm_1 and `69d51e6f76724c31d7e81bb137ac69b0` for mds_0.

## What was measured

The replay uses the first 25,000 I/O requests from each volume in file order. It expands each byte range into all 4 KiB blocks touched, in ascending order within each request. Reads and writes both access the cache and allocate on a miss. This yields 138,152 block accesses for hm_1 and 45,963 for mds_0. Results include cold-start misses. The model omits prefetch, dirty write-back costs, disk service times and queueing.

Capacity is the number of resident blocks. All four policies run at 100, 250, 500, 1,000, 2,500 and 5,000 entries. The CSV reports hits divided by block accesses. Timing covers the in-memory replay loop, including policy updates. Each reported time is the median of five whole-replay mean times per access. Parsing, decompression, cache construction and destruction are outside the timer. Absolute timings depend on compiler, machine, and other running processes.

At 5,000 entries on hm_1, ARC served 109,963 hits, LFU 109,821, LRU 103,373 and MRU 80,795. On mds_0 at the same capacity, ARC and LFU tied at 28,371 hits and LRU reached 28,279. For those 92 extra hits over LRU, ARC took about 57 ns per access against LRU's 49 ns on this run. That trade-off offers little evidence by itself about the latency a storage application would see. [All 48 measurements](results.csv)
