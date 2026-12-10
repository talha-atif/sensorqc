# sensorqc — Sensor Data Quality Checker

A small, self-contained C++17 command-line tool that reads sensor recordings from CSV
files and reports data-quality problems **per sensor stream**:

- **missing records**, keeping two cases apart: *confirmed* (sequence numbers that never
  arrived) and *inferred* (gaps that only the timestamps reveal)
- **duplicated records**, either exact copies or conflicting ones (same sequence number, different data)
- **out-of-order records**
- **unusually large timing gaps** and timestamps that go backwards
- **malformed CSV rows**, which are skipped and reported with file and line

It needs no hardware, network or app. It uses only the C++ standard library.

```
+----------------------------------------------------------------------------+
| SENSOR DATA QUALITY REPORT                                  sensorqc 1.0.0 |
+----------------------------------------------------------------------------+
  Input    data/02_missing.csv
  Records  23 in 2 streams | 0 malformed rows

  SUMMARY
  Stream    Records  Interval  Missing  Inferred  Duplicates  Late  Status
  ------------------------------------------------------------------------
  ACOUSTIC        5     50 ms        1        ~2           0     0  [x] 3 issues
  IMU            18     10 ms        2        ~3           0     0  [x] 3 issues
  Missing  = confirmed by sequence numbers   Late = out of order
  Inferred = estimated from timestamps only

== IMU ========================================================== [x] 3 issues
  18 records | expected every 10 ms | gap if > 15 ms

  Missing data
    [x]  Confirmed by sequence      2 records in 1 range
    [~]  Inferred from timestamps   ~3 records in 1 gap (estimate)
  Timing
    [i]  Gaps explained by missing  1
    [+]  Timestamp regressions      none
  Integrity
    [+]  Duplicates                 none
    [+]  Out-of-order records       none
  ...
==============================================================================
[x] RESULT: 6 issues in 2 of 2 streams
```

In an interactive terminal the same report uses colours and Unicode symbols (✔ ▲ ✘).
When it is redirected to a file or pipe it stays plain ASCII, as shown above.

---

## 1. Build and run

**Requirements:** CMake ≥ 3.16 and a C++17 compiler with `std::from_chars` for
floating-point numbers (e.g. GCC ≥ 11 or a recent Clang). Nothing else is needed.
Tested on Fedora Linux with CMake 4.3 and **both GCC 16.2 and Clang 23.1** (libstdc++):
zero warnings, all tests pass, and both builds produce identical reports.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure        # 150 unit and end-to-end tests
```

Run it on the sample datasets (the intervals come from `data/sensorqc.cfg`):

```bash
./build/sensorqc --config data/sensorqc.cfg data/01_normal.csv
./build/sensorqc --config data/sensorqc.cfg data/02_missing.csv
./build/sensorqc --config data/sensorqc.cfg --verbose data/03_duplicates_out_of_order.csv
./build/sensorqc --config data/sensorqc.cfg --export issues.csv data/02_missing.csv
```

**Building with Clang instead of GCC.** Use a separate build folder, so both builds can
exist side by side:

```bash
cmake -S . -B build-clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-clang
ctest --test-dir build-clang --output-on-failure
./build-clang/sensorqc --config data/sensorqc.cfg data/02_missing.csv
```

`CMAKE_CXX_COMPILER` is only read when a build folder is created. To switch the compiler of
an existing folder, delete it first (`rm -rf build-clang`).

For every option with examples, see the usage guide in §2.

## 2. Usage guide

```
sensorqc [options] <file.csv> [more.csv ...]
```

The CSV files are the only required arguments. Options can appear anywhere on the line, before
or after the files. `./build/sensorqc --help` prints a short version of this guide, even if
the rest of the command line contains mistakes. An option's value may not start with `-`
(except a negative number), so a forgotten value such as `--export -v` is reported instead of
creating a file named `-v`.

### Checking files

**One file:**
```bash
./build/sensorqc recording.csv
```
Without an interval, the tool checks sequence numbers, duplicates and the order of the records.
The timing checks are listed as *skipped (no interval)*.

**Several files of the same recording** (for example one file per sensor):
```bash
./build/sensorqc imu.csv acoustic.csv
```
Rows from all files are grouped by `stream_id` and checked together. For *different*
recordings, use one run each (see the limitations in §9).

### `--interval STREAM=N`: expected sampling interval of one stream
Turns on the timing checks for that stream. `N` is a whole number in the same unit as the
timestamps. Repeat the option once per stream.
```bash
./build/sensorqc --interval IMU=10 --interval ACOUSTIC=50 data/02_missing.csv
```
The stream header then shows the settings used: `expected every 10 ms | gap if > 15 ms`.
A stream that is not given an interval is still checked, but without timing.
Stream names are case-sensitive. If a name does not match any stream in the data (a typo, or
`imu` instead of `IMU`), the report shows a **WARNINGS** section such as
`settings for stream 'imu' are not used: the data has no such stream (did you mean 'IMU'?)`.

### `--gap-factor F`: how large a time step must be to count as a gap
A step counts as a gap when it is larger than **F × interval** (default 1.5). Raise it for
sensors with a lot of jitter, lower it (down to 1) to be stricter. Allowed range: 1 to 1000.
```bash
./build/sensorqc --config data/sensorqc.cfg --gap-factor 4 data/02_missing.csv
```
With a factor of 4, the IMU threshold becomes 40 ms, so the 40 ms jump in this dataset no longer
counts as a gap: the inferred-missing findings disappear and only the 2 confirmed gaps remain.
To set a factor for one stream only, use `--set gap_factor.IMU=2` (or a config file).

### `--config FILE`: read settings from a file
Keeps long command lines short and makes runs repeatable. The format is `key = value`, one
setting per line (see §4 for every key).
```bash
./build/sensorqc --config data/sensorqc.cfg data/02_missing.csv
```
Options on the command line **override** the file, wherever they appear:
```bash
./build/sensorqc --config data/sensorqc.cfg --interval IMU=20 data/01_normal.csv
```
Here IMU uses 20 ms and ACOUSTIC keeps 50 ms from the file.

### `--set KEY=VALUE`: any config-file setting on the command line
Useful for one-off runs where writing a config file is not worth it, for example a file with
other column names and semicolons (see §5):
```bash
./build/sensorqc --set column.stream=sensor --set column.sequence=seq \
                 --set column.timestamp=time_ms --set delimiter=';' \
                 --interval IMU=10 export_from_device.csv
```

### `--verbose`, `-v`: list every single finding
By default each stream shows only counts. `--verbose` adds a *Findings* list with the sequence
numbers, the CSV file and line, and an explanation for every issue:
```bash
./build/sensorqc --config data/sensorqc.cfg -v data/03_duplicates_out_of_order.csv
```
```
  Findings
    > Duplicate (conflicting data) | seq 12 | data/03_duplicates_out_of_order.csv:31
      conflicts with data/03_duplicates_out_of_order.csv:30 (different measurement values)
```
The first 20 malformed rows are always listed, with or without `--verbose`; `--verbose` and
`--export` show all of them.

### `--export FILE`: save all findings as CSV
Writes one row per irregularity, for spreadsheets or further scripts. The text report is still
printed.
```bash
./build/sensorqc --config data/sensorqc.cfg --export issues.csv data/02_missing.csv
```
```csv
stream,type,sequence_from,sequence_to,timestamp,count,file,line,detail
IMU,missing_sequence,6,7,40,2,data/02_missing.csv,21,sequences 6-7 never received (2 records)
IMU,inferred_missing,14,15,130,3,data/02_missing.csv,29,time gap 40 between sequence 14 and 15 ...
```
`type` is one of `missing_sequence`, `inferred_missing`, `timing_gap`, `duplicate_exact`,
`duplicate_conflict`, `out_of_order`, `timestamp_regression`, `malformed_row`.
An existing export file is overwritten, but never an input or configuration file:
`--export data.csv data.csv` or `--config my.cfg --export my.cfg ...` (under any spelling of the
path, or via a link) is refused with exit code 2 before anything is read.
If the export cannot be written completely, e.g. because the disk is full, the run ends with
exit code 2.

### `--no-color`: plain text in a terminal
In a terminal the report uses colours and symbols (✔ ▲ ✘). `--no-color` switches to plain ASCII,
for example for copying the report into an e-mail. Redirected output (`> report.txt`, pipes)
is always plain; setting the environment variable `NO_COLOR` has the same effect.

### `--help`, `-h`
Prints the version, all options and the exit codes.

### Reading the result
| Symbol (terminal / plain) | Meaning |
|---|---|
| ✔ / `[+]` | Check passed |
| ▲ / `[~]` | Suspicious or estimated: inferred missing data, an exact duplicate (retransmission), a late record |
| ✘ / `[x]` | Data lost or wrong: confirmed missing records, conflicting duplicates, time going backwards, malformed rows |
| • / `[i]` | Information: a time gap already explained by confirmed missing records |
| – / `[-]` | Check skipped (no interval configured) |

### Exit codes, for scripts and CI
| Code | Meaning |
|---|---|
| `0` | All files read, no irregularities |
| `1` | Irregularities or malformed rows found (the report says which) |
| `2` | Could not check: bad option or setting, unreadable input file, or the export file could not be written. The reason is printed on stderr |

```bash
if ./build/sensorqc --config sensors.cfg today.csv > report.txt; then
    echo "recording OK"
else
    echo "check report.txt (exit code $?)"
fi
```

---

## 3. Expected CSV structure

```csv
stream_id,sequence,timestamp,v1,v2,v3,v4,v5,v6
IMU,1,0,0.000,0.005,9.810,0.000,0.050,-0.020
ACOUSTIC,1,0,52.4,410
IMU,2,10,0.011,0.003,9.833,0.039,0.038,-0.008
```

| Column | Meaning | Rules |
|---|---|---|
| `stream_id` | Which sensor stream the row belongs to (e.g. `IMU`, `ACOUSTIC`) | Not empty |
| `sequence` | The sensor's record counter | Whole number, 0 … 2⁶⁴−1 |
| `timestamp` | Time of the measurement | Whole number in one unit (ms in the samples) |
| every other column | Measurement values (e.g. acc X/Y/Z, gyro X/Y/Z) | At least one per row. Finite decimal numbers, kept as read and never interpreted |

- **Header:** the first line that is not blank and not a comment is the header. The three key
  columns can be in **any order**. Their names are configurable (see §5).
- **Multiple values per row** are supported. A row may have **more values than the header
  names**, so streams with different numbers of values can share one file
  (6 IMU values and 2 acoustic values in the samples).
- **Streams:** either all in one interleaved file, or one file per stream, or a mix. Rows from
  all given files are grouped by `stream_id`. *Arrival order* is the order of the files on
  the command line, then the line order inside each file.
- **Skipped lines:** blank lines anywhere, and comment lines starting with `#` **above the
  header**. Below the header a line starting with `#` is read as data (e.g. a stream id `#IMU`),
  so no data row can disappear silently.
- **Accepted formats:** a UTF-8 byte-order mark and Windows line endings (CRLF).
- **Bad rows:** a row with too few fields, an empty stream id or an invalid number is
  reported as a *malformed row* with file and line. It is skipped and processing continues.
  A file without a usable header (for example a key column missing or repeated), a file with a
  header but **no data rows**, a file with classic-Mac (CR-only) line endings and a directory
  are rejected with exit code 2. An empty recording is never reported as "no irregularities".
- **Control characters** in the data (e.g. an escape sequence in a stream id) are shown as
  `\x1b` in the report instead of being sent to the terminal.

---

## 4. Configuring the sampling interval

Each stream has its own **expected interval**, in the same unit as its timestamps.
A time step counts as a gap when it is larger than **gap factor × interval**
(the default gap factor is 1.5, so 10 ms → gap if > 15 ms).

**On the command line:**
```bash
./build/sensorqc --interval IMU=10 --interval ACOUSTIC=50 --gap-factor 2 recording.csv
```

**In a config file** (`--config FILE`, format `key = value`, `#` starts a comment):
```ini
# expected interval per stream, in the timestamps' unit
interval.IMU      = 10
interval.ACOUSTIC = 50
# global gap factor, and a per-stream override
gap_factor        = 1.5
gap_factor.IMU    = 2.0
# label used in the report
time_unit         = ms
```
Comments must be on their own line (`#` at the start); a `#` after a value is not supported.

Precedence: built-in defaults < config file < command-line options, regardless of their
order on the command line.

All settings (in a config file, or on the command line with `--set KEY=VALUE`):

| Key | Example | Meaning |
|---|---|---|
| `interval.<STREAM>` | `interval.IMU = 10` | Expected sampling interval of one stream (whole number > 0) |
| `gap_factor` | `gap_factor = 1.5` | Global gap factor (1 to 1000) |
| `gap_factor.<STREAM>` | `gap_factor.IMU = 2.0` | Gap factor for one stream only |
| `column.stream` | `column.stream = sensor` | Name of the stream-id column |
| `column.sequence` | `column.sequence = seq` | Name of the sequence-number column |
| `column.timestamp` | `column.timestamp = time_us` | Name of the timestamp column |
| `delimiter` | `delimiter = ;` | Field separator: one character, or `tab` |
| `time_unit` | `time_unit = us` | Unit label shown in the report |

An unknown key or an invalid value stops the run with exit code 2 and names the file and line,
e.g. `sensorqc.cfg:3: unknown setting 'intervall.IMU'`.

A stream **without** a configured interval is still checked for missing sequence numbers,
duplicates and out-of-order records. Its timing checks are **skipped**, and the report
says so explicitly ("skipped (no interval)") instead of showing a misleading "0".

---

## 5. Adapting to recordings from physical sensors

Real sensor exports will rarely match the sample column names. Settings adapt the tool to
them without any code change:

| Situation | Setting |
|---|---|
| Different column names, e.g. `sensor;seq;time_us;ax;ay;az` | `column.stream = sensor`, `column.sequence = seq`, `column.timestamp = time_us` |
| Semicolon or tab separated | `delimiter = ;` or `delimiter = tab` |
| Microseconds instead of milliseconds | Give the intervals in µs and set `time_unit = us` |
| Different sensors or rates | One `interval.<STREAM>` line per stream id |
| Extra measurement columns | Nothing to do: every non-key column is kept as a value |

Example config for such a file:
```ini
column.stream    = sensor
column.sequence  = seq
column.timestamp = time_us
delimiter        = ;
time_unit        = us
interval.IMU     = 10000
```

**Extending the code** for formats the settings cannot express:
- *Another timestamp format* (e.g. ISO-8601 or floating-point seconds): convert it in
  `CsvParser::parseRow` (`src/input/CsvParser.cpp`), the only place timestamps are parsed.
  Nothing downstream changes, because the checks only see integer timestamps.
- *Another file format* (JSON, binary logs): write a new parser that produces the same
  `Record` objects. Grouping, checks and reports work unchanged.
- *A new check:* implement `IStreamCheck` and add one line to `makeDefaultChecks()`.
- *A new output format:* implement `IReportWriter`, as `CsvIssueWriter` does.

---

## 6. Approach

```
 CSV files ──▶ CsvParser ──▶ StreamSet ──▶ QualityChecker ──▶ QualityReport ──▶ TextReportWriter
 (+ config)    rows→Records   group by     runs 4 checks        per-stream       └─▶ CsvIssueWriter
                              stream_id    per stream           results              (--export)
```

The four checks each implement the same small interface (`IStreamCheck`, Strategy pattern)
and look at one stream at a time:

| Check | What it finds | How |
|---|---|---|
| `SequenceGapCheck` | **Confirmed missing:** sequence numbers that never arrived | Sort the unique sequence numbers and report every hole as one range |
| `DuplicateCheck` | **Duplicates**, exact or conflicting | Compare each repeat of a sequence number with its *first* occurrence |
| `OutOfOrderCheck` | **Late records** | A record whose sequence number is lower than the highest seen so far (in arrival order) |
| `TimingGapCheck` | **Inferred missing**, explained gaps, timestamp regressions | Compare neighbours in *sequence* order: Δt against gap factor × interval × Δseq |

**Confirmed vs. inferred.** This is the central distinction the task asks for:

```
interval 10, gap factor 1.5
seq 1,2,5   ts 0,10,40  → 3,4 never arrived → Missing CONFIRMED (2); the 30 ms gap is explained
seq 1,2,3   ts 0,10,40  → sequence complete, but 30 ms passed → Missing INFERRED (~2, estimate)
seq 1,2,4   ts 0,10,60  → 3 never arrived (confirmed 1), and the time gap shows ~3 MORE → inferred 3
```

Design choices that avoid false alarms:
- **A late record fills its slot.** It is reported once as out of order, not also as missing.
- **Timing is measured in sequence order, not arrival order.** One late record does not
  create a fake "time went backwards" plus a fake big gap.
- **A repeated sequence number is a duplicate, not also out of order.**
- Gaps that the confirmed missing records already explain are shown as information,
  not as new missing data.

**Code structure** (`src/`, one folder per layer; see [docs/DESIGN.md](docs/DESIGN.md)):

| Folder | Contents |
|---|---|
| `domain/` | `Record`, `Issue`, `Stream`/`StreamSet`: the core data model |
| `input/` | `CsvLineSplitter`, `CsvParser`: CSV text → records |
| `config/` | `Config`, `ConfigFileParser`, `CliParser`: settings from file and command line |
| `checks/` | `IStreamCheck` and the four checks |
| `analysis/` | `QualityChecker` (runs the checks), `QualityReport` (results) |
| `output/` | `IReportWriter`, `TextReportWriter`, `CsvIssueWriter` |
| `common/` | Shared helpers: error types, strict number parsing, terminal detection |
| `App` | Wires everything together, the only place exceptions are caught, and sets the exit code |

The code is modern C++17 with the standard library only. It follows RAII and the Rule of Zero
(no raw `new`/`delete`), small interfaces with dependency injection, and const-correctness.
It builds with `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` and **zero warnings**.

---

## 7. Sample datasets and tests

Each dataset documents its planted problems and the expected result in its `#` header lines.

| File | Contents | Expected result |
|---|---|---|
| `data/01_normal.csv` | IMU (6 values, every 10 ms) and ACOUSTIC (2 values, every 50 ms), interleaved | No irregularities, exit code 0 |
| `data/02_missing.csv` | Missing sequence numbers and timestamp-only gaps in both streams | IMU: 2 confirmed + ~3 inferred; ACOUSTIC: 1 confirmed + ~2 inferred; exit code 1 |
| `data/03_duplicates_out_of_order.csv` | Exact and conflicting duplicates, late records | IMU: 1 exact, 1 conflicting, 2 out of order; ACOUSTIC: 1 exact, 1 out of order; exit code 1 |
| `data/sensorqc.cfg` | Intervals for the sample streams | |

**Tests** (`tests/`, 150 test cases, run with `ctest`):
- **Unit tests** cover every class: parser edge cases, each check, the configuration, and the report writers.
- **End-to-end tests** (`tests/test_datasets.cpp`) run the real pipeline on the three datasets
  and assert the **exact** counts per stream and the exit code. This demonstrates that
  the checks find exactly the planted issues and nothing else.
- The test harness (`tests/TestHarness.hpp`) is a small self-written header, so the project has
  no external dependencies.

---

## 8. Assumptions

- Timestamps are **integers in one unit** per run. The unit only labels the report.
- Sequence numbers **increase by 1** per record within a stream. They are unsigned 64-bit.
- Each stream has a **constant expected interval**. Small jitter below the gap factor is normal.
- All files given in one run belong to **one recording**. Rows with the same `stream_id` are merged.
- Missing data can only be detected **between** the first and last received record.

## 9. Known limitations

- **No CSV quoting:** a delimiter inside a field is not supported. A trailing empty field
  makes a row malformed.
- **No sequence wrap-around or counter reset handling.** A counter that restarts at 0 shows
  up as many out-of-order and duplicate records.
- **One corrupt, much too high sequence number** (e.g. `1, 2, 9999, 3, 4`) makes every
  following record count as out of order. This is correct by the rule, but noisy. Outlier detection is out of scope.
- **Different recordings must be checked in separate runs.** Two files of different
  recordings with the same stream ids would be reported as duplicates of each other.
- **Inferred counts are estimates** (rounded from Δt / interval), marked with `~`.
- **No automatic interval detection:** without a configured interval, timing checks are skipped.
- **Only integer timestamps.** ISO-8601 and floating-point seconds need a small parser change (see §5).
- **The whole input is held in memory.** Measured on the development machine, a file with
  1 million IMU rows (47 MB) is checked in about 0.7 s using about 300 MB of RAM. True streaming
  would be future work.
- **Colours and Unicode only on Unix-like terminals.** On Windows the report is always plain ASCII.
- **Case-sensitive names and one layout per run.** Stream ids and column names must match exactly
  (a warning points out settings for streams that do not exist), and all files of one run use
  the same column layout.
- **Timing is judged step by step.** Strong jitter (e.g. ±3 ms at a 10 ms interval) can exceed the
  gap threshold and be reported as inferred missing data; raise `--gap-factor` for such sensors.
- **Some patterns are not recognised as such:** one wrong timestamp (a spike) shows up as a large
  inferred gap plus a regression; a sequence jump without matching elapsed time is still reported
  as confirmed missing; a wrongly configured interval produces many inferred gaps instead of a
  hint; a different number of values within one stream is not flagged; a stuck sensor (constant
  values) is not detected, because values are not interpreted.

## 10. Possible next steps

Automatic interval estimation (median Δt), sequence-counter wrap-around handling, quoted-CSV
support, ISO-8601 timestamps, and a JSON report for automated pipelines.

---

Documentation: [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) (requirements and decisions),
[docs/DESIGN.md](docs/DESIGN.md) (architecture, classes and design decisions).
