# Sensor Data Quality Checker — Software Design

Status: Draft v0.1. Based on [REQUIREMENTS.md](REQUIREMENTS.md) v0.2 (including its section 9, Decisions).

---

## 1. Design goals

1. **Small and verifiable.** Every class has one job and can be unit-tested alone.
2. **Open for extension.** A new check or output format is a new class. Existing code is not edited (Open/Closed).
3. **Data in, data out.** The core logic does no I/O. It turns `Record`s into `Issue`s, so tests need no files.
4. **Modern C++17, standard library only.** RAII, value semantics, Rule of Zero, no raw `new`/`delete`.

---

## 2. Architecture: a pipeline in layers

```
 CLI args / cfg file        CSV files
        │                       │
        ▼                       ▼
 ┌──────────────┐      ┌──────────────────┐
 │ Configuration│      │ Input / Parsing  │  CsvLineSplitter → SensorCsvParser (ColumnLayout)
 │ CliParser    │      └────────┬─────────┘
 │ ConfigFile   │               │ Records (+ malformed-row Issues)
 └──────┬───────┘               ▼
        │              ┌──────────────────┐
        │              │ Domain           │  StreamSet ─ groups by stream_id → Stream
        │              └────────┬─────────┘
        │  Config               │
        ▼                       ▼
 ┌──────────────────────────────────────────┐
 │ Analysis   QualityChecker                │  runs every IStreamCheck on every Stream
 │            ├─ SequenceGapCheck           │
 │            ├─ DuplicateCheck             │
 │            ├─ OutOfOrderCheck            │
 │            └─ TimingGapCheck             │
 └────────────────────┬─────────────────────┘
                      │ QualityReport
                      ▼
 ┌──────────────────────────────────────────┐
 │ Output     IReportWriter                 │
 │            ├─ TextReportWriter  (stdout) │
 │            └─ CsvIssueWriter    (export) │
 └──────────────────────────────────────────┘
                      ▲
          Application (App) wires it all together; main() just calls App::run()
```

Dependencies point **downward only**. The Domain layer depends on nothing, and nothing in the core depends on `App` or `main`.

---

## 3. Structs vs. classes (C++ Core Guidelines C.2 / C.8)

- **`struct`**: plain data with no invariant to protect. All members are public, and it is copyable and comparable.
  Used for: `Record`, `SourceLocation`, `Issue`, `StreamConfig`, `ColumnLayout`, `Config`, `StreamReport`, `QualityReport`.
- **`class`**: has an invariant or behaviour, so members are private and it exposes a narrow interface.
  Used for: `Stream`, `StreamSet`, `SensorCsvParser`, the checks, `QualityChecker`, the writers, the config parsers, `App`.

---

## 4. Domain model

### 4.1 Value types

```cpp
namespace sensorqc {

struct SourceLocation {
    std::string file;        // input file path
    std::size_t line = 0;    // 1-based line number in that file
};

struct Record {
    std::string         streamId;
    std::uint64_t       sequence  = 0;
    std::int64_t        timestamp = 0;   // in the configured unit (default ms)
    std::vector<double> values;          // kept as read, never interpreted
    SourceLocation      origin;

    // Same content means same stream, seq, timestamp and values (origin is ignored).
    bool sameContentAs(const Record& other) const noexcept;
};

enum class IssueType {
    MissingSequence,      // confirmed: a sequence number was never seen
    InferredMissing,      // timestamp gap while the sequence numbers are contiguous
    TimingGap,            // large Δt that confirmed missing sequences already explain
    DuplicateExact,       // same seq, identical content
    DuplicateConflict,    // same seq, different timestamp/values
    OutOfOrder,           // seq lower than the highest seen so far (not a duplicate)
    TimestampRegression,  // seq increases but the timestamp goes back or stays the same (Could)
    MalformedRow          // row could not be parsed
};

std::string_view toString(IssueType) noexcept;

struct Issue {
    IssueType      type;
    std::string    streamId;       // empty for MalformedRow when the stream is unknown
    std::uint64_t  seqFrom = 0;    // a range for MissingSequence, otherwise one seq
    std::uint64_t  seqTo   = 0;
    std::int64_t   timestamp = 0;
    std::uint64_t  count   = 1;    // e.g. number of missing samples (confirmed or estimated)
    SourceLocation location;
    std::string    detail;         // human-readable explanation
};

} // namespace sensorqc
```

### 4.2 Stream and StreamSet (classes with invariants)

```cpp
class Stream {
public:
    explicit Stream(std::string id);
    void add(Record record);                     // invariant: record.streamId == id()
    const std::string&          id()      const noexcept;
    const std::vector<Record>&  records() const noexcept;   // in ARRIVAL order
    std::size_t                 size()    const noexcept;
private:
    std::string         id_;
    std::vector<Record> records_;
};

class StreamSet {
public:
    void add(Record record);                     // sends the record to its Stream (creates it if needed)
    const Stream* find(std::string_view id) const noexcept;
    std::size_t   size() const noexcept;
    auto begin() const { return streams_.begin(); }  // iterates sorted by id, so output is deterministic
    auto end()   const { return streams_.end(); }
private:
    std::map<std::string, Stream, std::less<>> streams_;
};
```

**Why keep arrival order?** Out-of-order detection only makes sense in the order the data arrived. Each check that needs sorted data makes its own sorted view.

---

## 5. Configuration

```cpp
struct ColumnLayout {                 // makes column names adaptable for real sensors (NFR-05)
    std::string streamColumn    = "stream_id";
    std::string sequenceColumn  = "sequence";
    std::string timestampColumn = "timestamp";
    char        delimiter       = ',';
};

struct StreamOverride {               // what the user set for one stream; unset fields fall back
    std::optional<std::int64_t> expectedInterval;
    std::optional<double>       gapFactor;
};

struct StreamConfig {                 // RESOLVED settings handed to the checks
    std::optional<std::int64_t> expectedInterval;   // nullopt → timing checks skipped
    double gapFactor = 1.5;
};

struct Config {
    std::vector<std::string>                                inputFiles;
    std::map<std::string, StreamOverride, std::less<>>      streams;     // per-stream overrides
    double                              defaultGapFactor = 1.5;
    ColumnLayout                        columns;
    std::string                         timeUnit = "ms";   // display label only
    std::optional<std::string>          exportPath;       // --export (optional feature)
    bool                                verbose = false;

    StreamConfig forStream(std::string_view id) const;    // merges defaults with the override
};

class ConfigFileParser {               // key=value format, '#' starts a comment
public:
    void parseInto(std::istream& in, Config& cfg) const;   // throws ConfigError
};

class CliParser {
public:
    Config parse(int argc, const char* const argv[]) const; // throws ConfigError; loads --config first
};
```

**CLI**

```
sensorqc [options] <file.csv> [more.csv ...]
  --interval STREAM=N     expected sampling interval (repeatable)
  --gap-factor F          global gap factor (default 1.5)
  --config FILE           key=value configuration file
  --export FILE           write the irregularities to a CSV file
  --verbose               list each finding, not just the counts
  --help
```

**Config file** (`sensorqc.cfg`)

```ini
interval.IMU      = 10
interval.ACOUSTIC = 50
gap_factor        = 1.5
gap_factor.IMU    = 2.0
column.stream     = stream_id
column.sequence   = sequence
column.timestamp  = timestamp
time_unit         = ms
```

Precedence: built-in defaults < config file < CLI arguments.

---

## 6. Input / parsing

```cpp
class CsvLineSplitter {                // splits one line into fields and trims whitespace. No quoting (limitation)
public:
    explicit CsvLineSplitter(char delimiter);
    std::vector<std::string_view> split(std::string_view line) const;
};

struct ParseResult {
    std::vector<Record> records;
    std::vector<Issue>  malformed;      // IssueType::MalformedRow with file and line
};

class SensorCsvParser {
public:
    explicit SensorCsvParser(ColumnLayout layout);
    ParseResult parse(std::istream& in, const std::string& sourceName) const;
    ParseResult parseFile(const std::string& path) const;   // throws InputError if it cannot be opened
};
```

Rules:
- The first non-empty line is the **header**. It must contain the three key columns (by their configured names) in any order. Every other column is a measurement value. If a key column is missing, `InputError` is thrown, because the whole file is unusable.
- Each data row needs the key columns plus at least 1 value. Values beyond the header get generic names (decision 8).
- Errors in a single row (non-numeric value, negative sequence, too few fields) become a `MalformedRow` issue. The row is skipped and parsing continues.
- Numbers are parsed with `std::from_chars` for integers (fast, no locale, strict). Doubles use `std::strtod` because GCC < 11 lacks `from_chars` for doubles.

---

## 7. Analysis: the checks (Strategy pattern)

```cpp
class IStreamCheck {
public:
    virtual ~IStreamCheck() = default;
    virtual std::string_view name() const noexcept = 0;
    virtual void run(const Stream& stream,
                     const StreamConfig& cfg,
                     std::vector<Issue>& out) const = 0;
};
```

Every check is **stateless** (`run` is `const`), so a single instance can be used for every stream.

| Class | Algorithm (n = records in the stream) | Emits |
|---|---|---|
| `SequenceGapCheck` | Sort the **unique** sequence numbers. Each hole `prev+1 … next-1` becomes one range issue. A late record fills its hole (decision 4). Time O(n log n) | `MissingSequence` |
| `DuplicateCheck` | `unordered_map<seq, const Record*>` holding the first occurrence. A repeat is `DuplicateExact` if `sameContentAs`, otherwise `DuplicateConflict`. Time O(n) | `Duplicate*` |
| `OutOfOrderCheck` | Walk in arrival order, keeping `maxSeq` and a seen-set. A record with `seq < maxSeq` that was not seen before is out of order (duplicates take precedence, decision 9). Time O(n) | `OutOfOrder` |
| `TimingGapCheck` | Skipped if there is no interval, with a note in the report. Otherwise take the unique records **sorted by seq** and look at each consecutive pair (a, b): `Δt = b.ts − a.ts`, `Δseq = b.seq − a.seq`, threshold `T = gapFactor × interval`. If **Δt ≤ 0**, emit `TimestampRegression`. If **Δt > T and Δseq == 1**, emit `InferredMissing` with estimate `round(Δt / interval) − 1`. If **Δt > T and Δseq > 1**, emit `TimingGap` (already explained by confirmed missing). Time O(n log n) | `InferredMissing`, `TimingGap`, `TimestampRegression` |

**Why sort by sequence for timing?** If a record arrives late, comparing timestamps in arrival order would give a false negative Δt and then a false large gap. Sorting by sequence measures the real sampling timeline. Out-of-order arrival is already reported by `OutOfOrderCheck`, so nothing is lost.

**Confirmed vs. inferred, the key distinction:**

```
seq:  1    2    3         6    7       → 4,5 never seen        → MissingSequence (confirmed, count 2)
ts:   0   10   20        50   60        Δt=30 > 15, Δseq=3     → TimingGap (explained)

seq:  1    2    3    4    5
ts:   0   10   20        50             Δt=30 > 15, Δseq=1     → InferredMissing (≈2 samples, timestamp only)
```

### 7.1 QualityChecker (orchestrator)

```cpp
class QualityChecker {
public:
    explicit QualityChecker(std::vector<std::unique_ptr<IStreamCheck>> checks);
    QualityReport analyze(const StreamSet& streams, const Config& cfg) const;
private:
    std::vector<std::unique_ptr<IStreamCheck>> checks_;    // owns them (RAII)
};

std::vector<std::unique_ptr<IStreamCheck>> makeDefaultChecks();   // factory function
```

The checks are passed in through the constructor (**Dependency Injection**). Tests can run a single check alone, and adding a check means changing only `makeDefaultChecks()`.

---

## 8. Results and output

```cpp
struct StreamReport {
    std::string        streamId;
    std::size_t        recordCount   = 0;
    bool               timingChecked = false;   // false when there is no interval
    std::optional<std::int64_t> expectedInterval;
    std::vector<Issue> issues;                   // sorted by seq, then by type

    std::size_t countOf(IssueType) const;
    std::uint64_t confirmedMissing() const;      // sum of count over MissingSequence
    std::uint64_t inferredMissing()  const;      // sum of count over InferredMissing
};

struct QualityReport {
    std::vector<StreamReport> streams;           // sorted by streamId
    std::vector<Issue>        fileIssues;        // MalformedRow
    std::size_t               rowsRead = 0;
    bool hasIssues() const noexcept;
};

class IReportWriter {
public:
    virtual ~IReportWriter() = default;
    virtual void write(const QualityReport& report, std::ostream& out) const = 0;
};

class TextReportWriter final : public IReportWriter {   // human-readable summary
public:
    explicit TextReportWriter(bool verbose, std::string timeUnit);
    void write(const QualityReport&, std::ostream&) const override;
};

class CsvIssueWriter final : public IReportWriter {     // optional export
public:
    void write(const QualityReport&, std::ostream&) const override;
    // columns: stream,type,seq_from,seq_to,timestamp,count,file,line,detail
};
```

Writers take a `std::ostream&`, so tests write to a `std::ostringstream` and compare the text.

Example text output:

```
=== Stream: IMU (interval 10 ms, gap > 15 ms) ===
Records processed          : 120
Duplicates (exact/conflict): 1 / 0
Out-of-order records       : 2
Missing — CONFIRMED (seq)  : 3 in 2 ranges   [41-42], [77]
Missing — INFERRED (time)  : ~2 samples in 1 gap   after seq 90 (Δt 30 ms)
Timing gaps (explained)    : 2
```

---

## 9. Application and error handling

```cpp
enum class ExitCode : int { Clean = 0, IssuesFound = 1, Error = 2 };

class App {
public:
    int run(int argc, const char* const argv[], std::ostream& out, std::ostream& err);
};
// main.cpp:  int main(int c, char** v) { return sensorqc::App{}.run(c, v, std::cout, std::cerr); }
```

| Situation | Mechanism |
|---|---|
| Bad CLI or config | `ConfigError : std::runtime_error`. `App` prints the usage text and returns `Error` |
| File cannot be opened, or header unusable | `InputError : std::runtime_error`. `App` reports it and returns `Error` |
| Bad data row | **Not an exception.** It is data quality, so it becomes a `MalformedRow` issue |
| Programming errors | `assert` |

Exceptions are thrown only at the I/O boundaries and caught in a single place (`App::run`).

---

## 10. How the OOP and C++ principles are applied

| Principle | Where |
|---|---|
| **Encapsulation** | `Stream` and `StreamSet` hide their containers and expose const views only |
| **Abstraction** | `IStreamCheck` and `IReportWriter`. Callers depend on interfaces, not implementations |
| **Polymorphism** | Runtime dispatch over the checks and writers |
| **Inheritance** | Interface inheritance only. Composition is used for everything else (no deep hierarchies) |
| **S**ingle Responsibility | Splitter / parser / grouping / each check / each writer / CLI are separate classes |
| **O**pen/Closed | A new check or writer is a new class plus one line in a factory |
| **L**iskov | Every check honours the same contract: appends issues, never throws for data errors, `const` |
| **I**nterface Segregation | Interfaces are small, each with one pure-virtual operation |
| **D**ependency Inversion | `QualityChecker` receives its checks. `App` chooses the concrete classes |
| **RAII / Rule of Zero** | `std::unique_ptr`, standard containers, `std::ifstream`. No user-written destructors except virtual `= default` |
| **Const-correctness** | Checks and writers are `const`. Accessors are `const noexcept` |
| **Value semantics** | Domain structs are cheap to move and compare. `std::optional` is used instead of sentinel values |

---

## 11. Project layout

```
sensorqc/
├── CMakeLists.txt
├── include/sensorqc/
│   ├── Record.hpp  Issue.hpp  Stream.hpp  Config.hpp
│   ├── CsvLineSplitter.hpp  SensorCsvParser.hpp
│   ├── checks/  IStreamCheck.hpp  SequenceGapCheck.hpp  DuplicateCheck.hpp
│   │            OutOfOrderCheck.hpp  TimingGapCheck.hpp
│   ├── QualityChecker.hpp  QualityReport.hpp
│   ├── output/  IReportWriter.hpp  TextReportWriter.hpp  CsvIssueWriter.hpp
│   ├── CliParser.hpp  ConfigFileParser.hpp  Errors.hpp  App.hpp
├── src/              (matching .cpp files)            → static library  sensorqc_core
├── app/main.cpp                                       → executable      sensorqc
├── tests/            minimal test harness + unit tests + end-to-end tests  → CTest
├── data/             01_normal.csv  02_missing.csv  03_duplicates_out_of_order.csv  sensorqc.cfg
└── docs/             REQUIREMENTS.md  DESIGN.md
```

The core is built as a **library** so the tests link against exactly the code the executable uses.

**Test harness:** a single small header (`tests/TestHarness.hpp`, about 40 lines, with `TEST_CASE` and `CHECK` macros). It needs no external download and keeps "standard library only".

---

## 12. Requirements traceability

| Requirement | Realised by |
|---|---|
| FR-IN-01/03/05/06/08 | `SensorCsvParser`, `ColumnLayout`, `Record::values` |
| FR-IN-02/04 | `StreamSet` (grouping by `stream_id` across files) |
| FR-CFG-01/02/03/04 | `CliParser`, `ConfigFileParser`, `Config::forStream`, `StreamConfig` |
| FR-VAL-01 | `SequenceGapCheck` |
| FR-VAL-02 | `DuplicateCheck` |
| FR-VAL-03 | `OutOfOrderCheck` |
| FR-VAL-04/05/07 | `TimingGapCheck` |
| FR-VAL-06 | Unique and sorted views in `SequenceGapCheck` and `TimingGapCheck`, plus decision 9 |
| FR-OUT-01..04 | `QualityReport`, `TextReportWriter` |
| FR-OUT-05 | `CsvIssueWriter` |
| UR-09 | `ExitCode`, `App::run` |
| NFR-04/05/06/08 | Section 10, `ColumnLayout`, `-Wall -Wextra -Wpedantic` in CMake |
| TR-01..06 | `data/`, `tests/` |

---

## 13. Implementation plan (fits the 6–8 h budget)

| # | Milestone | Est. |
|---|---|---|
| 1 | CMake skeleton, domain types, test harness | 0.75 h |
| 2 | `CsvLineSplitter` and `SensorCsvParser` with unit tests | 1.25 h |
| 3 | `StreamSet` and the four checks with unit tests | 2.0 h |
| 4 | `QualityChecker`, `TextReportWriter` | 1.0 h |
| 5 | `CliParser`, `ConfigFileParser`, `App`, `main` | 1.0 h |
| 6 | Three datasets and end-to-end tests | 0.75 h |
| 7 | README, plus `CsvIssueWriter` if time allows | 0.75 h |
| | **Total** | **≈ 7.5 h** |

---

## 14. Known limitations (initial list for the README)

- No CSV quoting or escaped delimiters inside fields.
- No sequence-counter wrap-around or reset handling.
- Timestamps must be integers in a single unit (no ISO-8601).
- The whole file is loaded into memory (fine for the intended file sizes; streaming is future work).
- The interval is not estimated automatically when it is not configured.
