# Sensor Data Quality Checker — Software Design

Status: v1.0, final. Matches the submitted code (all milestones done). The changes since v0.1 are listed in §15.
Based on [REQUIREMENTS.md](REQUIREMENTS.md) v1.0 (including its section 9, Decisions).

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
 │ Configuration│      │ Input / Parsing  │  CsvLineSplitter → CsvParser (ColumnLayout)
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

- **`struct`**: plain data with no invariant to protect. All members are public, and it is copyable.
  Used for: `Record`, `SourceLocation`, `Issue`, `ColumnLayout`, `StreamOverride`, `StreamConfig`, `Config`, `CommandLine`, `ParseResult`, `StreamReport`, `QualityReport`, `TextReportOptions`.
- **`class`**: has an invariant or behaviour, so members are private and it exposes a narrow interface.
  Used for: `Stream`, `StreamSet`, `CsvLineSplitter`, `CsvParser`, `ConfigFileParser`, `CliParser`, the checks, `QualityChecker`, the writers, `App`.

---

## 4. Domain model

### 4.1 Value types (`domain/Record.hpp`, `domain/Issue.hpp`)

```cpp
namespace sensorqc {

struct SourceLocation {
    std::string file;        // input file path
    std::size_t line = 0;    // 1-based line number; 0 = unknown
};

struct Record {
    std::string         streamId;
    std::uint64_t       sequence  = 0;
    std::int64_t        timestamp = 0;   // in the configured unit (default ms)
    std::vector<double> values;          // kept as read, never interpreted
    SourceLocation      origin;

    // Same stream, sequence, timestamp and values. origin is ignored, because a
    // duplicate is the same data on another line. Named function rather than
    // operator==, because it deliberately does NOT compare every field.
    [[nodiscard]] bool sameContentAs(const Record& other) const noexcept;
};

enum class IssueType {
    MissingSequence,      // confirmed: a sequence number was never seen
    InferredMissing,      // the timestamps show more missing records than the sequence numbers do
    TimingGap,            // large Δt that confirmed missing sequences already explain
    DuplicateExact,       // same sequence, identical content
    DuplicateConflict,    // same sequence, different timestamp or values
    OutOfOrder,           // sequence lower than the highest seen so far (not a duplicate)
    TimestampRegression,  // sequence increases but the timestamp does not
    MalformedRow,         // row could not be parsed
};

inline constexpr std::array<IssueType, 8> kAllIssueTypes{ /* all values, in report order */ };

[[nodiscard]] std::string_view toString(IssueType) noexcept;  // machine name, e.g. "missing_sequence" (CSV export)
[[nodiscard]] std::string_view label(IssueType) noexcept;     // human text, e.g. "Missing (confirmed by sequence)"

struct Issue {
    IssueType      type = IssueType::MalformedRow;
    std::string    streamId;           // empty if the stream is unknown (unparseable row)
    std::uint64_t  sequenceFrom = 0;   // first sequence affected (a range for MissingSequence)
    std::uint64_t  sequenceTo   = 0;   // last sequence affected
    std::int64_t   timestamp    = 0;   // timestamp where the issue occurs
    std::uint64_t  count        = 1;   // how many samples (missing, estimated, ...)
    SourceLocation location;           // CSV file and line, if the issue belongs to one row
    std::string    detail;             // human-readable explanation
};

} // namespace sensorqc
```

Both `toString` and `label` use a `switch` with **no `default:`**, so `-Wall` (`-Wswitch`) warns if a new `IssueType` is added but not handled.

### 4.2 Stream and StreamSet (`domain/Stream.hpp`): classes with invariants

```cpp
/// Invariant: every record's streamId equals id(). Records are kept in ARRIVAL order.
class Stream {
public:
    explicit Stream(std::string id);
    void add(Record record);   // throws std::invalid_argument if record.streamId != id()
    [[nodiscard]] const std::string&         id()      const noexcept;
    [[nodiscard]] const std::vector<Record>& records() const noexcept;
    [[nodiscard]] std::size_t                size()    const noexcept;
    [[nodiscard]] bool                       empty()   const noexcept;
private:
    std::string         id_;
    std::vector<Record> records_;
};

/// Invariant: exactly one Stream per id; iteration is sorted by id (deterministic output).
class StreamSet {
public:
    using Container      = std::map<std::string, Stream, std::less<>>;   // std::less<>: lookup by string_view
    using const_iterator = Container::const_iterator;

    void add(Record record);                 // routes to its Stream; throws std::invalid_argument on empty id
    void add(std::vector<Record> records);   // convenience for one file's ParseResult
    [[nodiscard]] const Stream* find(std::string_view id) const noexcept;   // nullptr if unknown
    [[nodiscard]] std::size_t   size() const noexcept;
    [[nodiscard]] bool          empty() const noexcept;
    [[nodiscard]] std::size_t   totalRecords() const noexcept;
    [[nodiscard]] const_iterator begin() const noexcept;   // const iteration only
    [[nodiscard]] const_iterator end()   const noexcept;
private:
    Container streams_;
};
```

**Why keep arrival order?** Out-of-order detection only makes sense in the order the data arrived. Each check that needs sorted data makes its own sorted view (§7.1).

**Why `try_emplace`?** `Stream` has no default constructor, so `streams_[id]` would not compile. `try_emplace` creates the `Stream` only when the id is new.

---

## 5. Configuration (`config/`, `common/Errors.hpp`)

```cpp
inline constexpr double kDefaultGapFactor = 1.5;

struct ColumnLayout {                 // makes column names adaptable for real sensors (NFR-05)
    std::string streamColumn    = "stream_id";
    std::string sequenceColumn  = "sequence";
    std::string timestampColumn = "timestamp";
    char        delimiter       = ',';
};

struct StreamOverride {               // what the user set for ONE stream; empty optional = "use the default"
    std::optional<std::int64_t> expectedInterval;
    std::optional<double>       gapFactor;
};

struct StreamConfig {                 // RESOLVED settings handed to the checks
    std::optional<std::int64_t> expectedInterval;   // nullopt → timing checks skipped
    double gapFactor = kDefaultGapFactor;
    [[nodiscard]] std::optional<double> gapThreshold() const noexcept;   // interval × factor
};

struct Config {
    std::vector<std::string>                           inputFiles;
    std::map<std::string, StreamOverride, std::less<>> streams;        // per-stream overrides
    double                                             defaultGapFactor = kDefaultGapFactor;
    ColumnLayout                                       columns;
    std::string                                        timeUnit = "ms";   // display label only
    std::optional<std::string>                         exportPath;        // --export (optional feature)
    bool                                               verbose = false;
    bool                                               color = true;      // --no-color

    [[nodiscard]] StreamConfig forStream(std::string_view id) const;   // merges defaults with the override
    void validate() const;                                              // throws ConfigError
};

class ConfigError : public std::runtime_error { using std::runtime_error::runtime_error; };   // bad CLI/config
class InputError  : public std::runtime_error { using std::runtime_error::runtime_error; };   // unusable input file
class OutputError : public std::runtime_error { using std::runtime_error::runtime_error; };   // export file not writable
```

**Why separate `StreamOverride` and `StreamConfig`?** An override must be able to say "not set". If an interval-only override stored a concrete `gapFactor = 1.5`, a global `--gap-factor 3` would be silently ignored for that stream. `forStream()` resolves each field with `value_or(defaultGapFactor)`. The checks only ever receive a resolved `StreamConfig`, so the type system stops them from seeing unresolved settings.

**Validation rules** live in one place, `Config::validate()`. Both the CLI parser and the config-file parser call it:
- gap factor (global and per stream) between 1 and 1000 (`kMinGapFactor`, `kMaxGapFactor`): a smaller factor would flag every normal sample as a gap, and a huge one makes the threshold infinite
- sampling interval > 0
- the key column names are not empty and are all different

**Reading settings** (`config/ConfigFileParser.hpp`, `config/CliParser.hpp`):

```cpp
/// ONE "key = value" setting. Shared by the file and the command line, so both
/// understand exactly the same keys (DRY). Throws ConfigError.
void applyConfigSetting(Config& config, std::string_view key, std::string_view value);

class ConfigFileParser {               // key = value lines; blank lines and '#' comment lines ignored
public:
    void parseInto(std::istream& in, const std::string& sourceName, Config& config) const;
    void parseFileInto(const std::string& path, Config& config) const;   // ConfigError: "file:line: reason"
};

struct CommandLine { Config config; bool helpRequested = false; };

class CliParser {
public:
    [[nodiscard]] CommandLine parse(const std::vector<std::string>& args) const;  // args without argv[0]
    [[nodiscard]] static std::string_view usage() noexcept;
private:
    ConfigFileParser fileParser_;      // composition: --config is delegated to it
};
```

- `parse` works in two passes: `--config` files are loaded first, then every other option is applied in order. The precedence *defaults < file < command line* therefore holds wherever `--config` appears.
- The command-line options map onto config keys: `--interval S=N` → `interval.S`, `--gap-factor F` → `gap_factor`, and `--set KEY=VALUE` gives access to every key. Only `--export`, `--verbose`, `--no-color` and `--help` are CLI-only.
- Parsing ("is it a number?") and range checks ("is it allowed?") are separate. The range rules live only in `Config::validate()`, which `CliParser::parse` always calls before returning.
- Error messages are layered: `applyConfigSetting` gives the reason, and the file parser adds `file:line:`.
- `--help`/`-h` is checked before anything else, so it works even with a broken command line or config file.
- An option value starting with `-` (except a negative number) is rejected, so `--export -v` does not create a file named `-v`.
- A config file may start with a UTF-8 byte order mark. A directory given as `--config` is rejected.

**CLI**

```
sensorqc [options] <file.csv> [more.csv ...]
  --interval STREAM=N   expected sampling interval of a stream (repeatable)
  --gap-factor F        a gap is a time step > F x interval (default 1.5)
  --config FILE         read settings from a key=value file
  --set KEY=VALUE       any config-file setting, e.g. --set column.sequence=seq
  --export FILE         also write all irregularities to a CSV file
  --verbose, -v         list every finding, not only the counts
  --no-color            plain text output, even in a terminal
  --help, -h            show this help
```

**Config file keys:** `interval.<STREAM>`, `gap_factor`, `gap_factor.<STREAM>`, `column.stream`, `column.sequence`, `column.timestamp`, `delimiter` (one character or `tab`), `time_unit`.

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

## 6. Input / parsing (`input/`, `common/NumberParsing.hpp`)

```cpp
[[nodiscard]] std::string_view trimWhitespace(std::string_view text) noexcept;   // spaces, tabs, CR, LF

class CsvLineSplitter {                // one line -> trimmed fields. No quoting (limitation)
public:
    explicit CsvLineSplitter(char delimiter = ',') noexcept;
    // Views point INTO 'line': the caller must keep it alive. "a,,b," -> {"a","","b",""}
    [[nodiscard]] std::vector<std::string_view> split(std::string_view line) const;
    [[nodiscard]] char delimiter() const noexcept;
};

struct ParseResult {
    std::vector<Record> records;
    std::vector<Issue>  malformed;      // IssueType::MalformedRow with file and line
};

class CsvParser {
public:
    explicit CsvParser(ColumnLayout layout);
    [[nodiscard]] ParseResult parse(std::istream& in, const std::string& sourceName) const;  // tests use istringstream
    [[nodiscard]] ParseResult parseFile(const std::string& path) const;   // throws InputError if it cannot be opened
private:
    struct HeaderIndex { std::size_t stream, sequence, timestamp; };                  // key column positions
    struct RowResult   { std::optional<Record> record; std::string streamId, error; }; // record OR error
    HeaderIndex parseHeader(std::string_view line, const std::string& sourceName) const;   // may throw InputError
    RowResult   parseRow(std::string_view line, const HeaderIndex&, const SourceLocation&) const;  // never throws
    ColumnLayout    layout_;
    CsvLineSplitter splitter_;
};
```

Rules:
- **Header:** the first line that is not blank and not a comment. It must contain each of the three key columns (by their configured names) **exactly once**, in any order. Every other column is a measurement value. A missing or repeated key column, or a file with no header, throws `InputError`, because the whole file is unusable.
- **Skipped lines:** blank lines anywhere, and lines starting with `#` **above the header** (comment lines let the sample datasets document their expected issues). Below the header such a line is parsed as data, so a stream id starting with `#` is never dropped silently; a `# note` there becomes a reported malformed row. Line numbers in reports are always the *physical* line numbers.
- **Robustness:** a UTF-8 byte-order mark before the header is removed (`stripUtf8Bom`, shared with the config parser). Windows line endings (CRLF) work because the splitter trims `\r`. A header line that still contains a `\r` means classic-Mac CR-only line endings, which would turn the whole file into one line; it throws `InputError`.
- **Empty recordings:** a header with no data rows throws `InputError` ("has a header but no data rows"), so an empty file is never reported as clean. A file whose rows are all malformed is not empty: the rows are reported. A directory given as input is rejected before opening.
- **Rows:** each data row needs the key columns plus **at least 1** value. A row may have more values than the header names, so mixed-stream files with different value counts work under one header (decision 8). Values are kept in file order. Their names are not stored, because no check needs them.
- **Strict numbers:** all numbers are parsed by the shared header-only template `parseNumber<T>` (`common/NumberParsing.hpp`, also used by the config parsers), which wraps `std::from_chars`. It is locale-independent, does not throw or allocate, and the **whole** field must be consumed (`"12abc"` is rejected). Sequence numbers are `uint64` (negative values and overflow are rejected), timestamps are `int64`, and values are finite `double`s (`nan`/`inf` are rejected, which also keeps `sameContentAs` correct).
- **Bad rows:** a single bad row (too few fields, empty stream id, invalid number, no values) becomes a `MalformedRow` issue with file, line and a reason. The row is skipped and parsing continues. Data errors are values, never exceptions.

---

## 7. Analysis: the checks (Strategy pattern, `src/checks/`)

```cpp
/// Contract (Liskov): only APPENDS to 'out'; never throws for bad data; stateless (run is const).
class IStreamCheck {
public:
    virtual ~IStreamCheck() = default;   // required: owned via unique_ptr<IStreamCheck>
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
    virtual void run(const Stream& stream, const StreamConfig& config,
                     std::vector<Issue>& out) const = 0;
protected:
    // Copy/move only via derived classes, which prevents slicing (C++ Core Guidelines C.67)
    IStreamCheck() = default;
    IStreamCheck(const IStreamCheck&) = default;
    IStreamCheck& operator=(const IStreamCheck&) = default;
    IStreamCheck(IStreamCheck&&) = default;
    IStreamCheck& operator=(IStreamCheck&&) = default;
};
```

Concrete checks are `final` and mark their overrides `override`. A check that does not need the configuration leaves the parameter unnamed (`const StreamConfig& /*config*/`).

### 7.1 Shared helper (`SortedView.hpp`)

```cpp
/// Records sorted by sequence, ONE per sequence number (the first arrival of a duplicate is kept).
/// Non-owning pointers into the stream: valid only while the stream lives.
[[nodiscard]] std::vector<const Record*> uniqueSortedBySequence(const Stream& stream);
```

`std::stable_sort`, then `std::unique`. `stable_sort` keeps arrival order among equal sequence numbers, so `unique` keeps the first arrival. `SequenceGapCheck` and `TimingGapCheck` both use this helper, so the code is written once (DRY).

### 7.2 The four checks

| Class (`name()`) | Algorithm (n = records in the stream) | Emits |
|---|---|---|
| `SequenceGapCheck` (`sequence-gaps`) | On `uniqueSortedBySequence`: each hole `before+1 … after−1` becomes **one range issue** (`count` = size). `timestamp` = the last record before the gap, `location` = the first record after it. A late record fills its hole (decision 4). Records missing before the first or after the last received record cannot be detected. O(n log n) | `MissingSequence` |
| `DuplicateCheck` (`duplicates`) | One pass in arrival order with `unordered_map<seq, const Record*>` (first occurrence, via `try_emplace`). Every repeat is compared with the **first** occurrence: `DuplicateExact` if `sameContentAs`, otherwise `DuplicateConflict` (the detail names the differing timestamp, or "different measurement values"). The issue points at the repeat, and the detail names the original `file:line`. O(n) | `DuplicateExact`, `DuplicateConflict` |
| `OutOfOrderCheck` (`out-of-order`) | One pass in arrival order with a seen-set and a pointer to the highest record so far. Already-seen sequence → skipped (it is a duplicate, decision 9). `sequence < highest` → `OutOfOrder` (the detail names the higher record). A late record never becomes the new maximum. O(n) | `OutOfOrder` |
| `TimingGapCheck` (`timing`) | Skipped if there is no (positive) interval (decision 7). On `uniqueSortedBySequence`, for each neighbour pair a → b: `Δt = b.ts − a.ts`, `Δseq = b.seq − a.seq`, `T = gapFactor × interval`. **b.ts ≤ a.ts** → `TimestampRegression` (decided by comparison, before any subtraction). Otherwise Δt is computed in `uint64_t`, which cannot overflow even for timestamps at the int64 limits. **Δt > T × Δseq** → `InferredMissing`, with estimate `max(1, round(Δt / interval) − Δseq)`, computed in `double` and clamped to the `uint64` range. Otherwise **Δt > T** → `TimingGap` (explained by the confirmed missing records, `count = Δseq − 1`). The issue covers `sequenceFrom = a.seq` to `sequenceTo = b.seq`. O(n log n) | `InferredMissing`, `TimingGap`, `TimestampRegression` |

**Why sort by sequence for timing?** If a record arrives late, comparing timestamps in arrival order would give a false negative Δt and then a false large gap. Sorting by sequence measures the real sampling timeline. Out-of-order arrival is already reported by `OutOfOrderCheck`, so nothing is lost. For a conflicting duplicate, only the first arrival's timestamp is used.

**Confirmed vs. inferred, the key distinction** (interval 10, factor 1.5, so T = 15):

```
seq: 1   2   3          6   7      → 4,5 never seen             → MissingSequence (confirmed, count 2)
ts:  0  10  20         50  60        3→6: Δt 30 ≤ T×Δseq = 45   → TimingGap (explained)

seq: 1   2   3   4   5
ts:  0  10  20      50               4→5: Δt 30 > T×1 = 15      → InferredMissing (≈2, timestamps only)

seq: 1   2       4
ts:  0  10      60                   3 never seen                → MissingSequence (confirmed, count 1)
                                     2→4: Δt 50 > T×2 = 30      → InferredMissing (≈3 BEYOND the confirmed 1)
```

The `InferredMissing` rule generalises the original "Δseq == 1" rule. It also catches cases where the time gap shows *more* missing records than the sequence numbers do.

### 7.3 QualityChecker (orchestrator, `analysis/QualityChecker.hpp`)

```cpp
class QualityChecker {
public:
    explicit QualityChecker(std::vector<std::unique_ptr<IStreamCheck>> checks);   // null check -> invalid_argument
    [[nodiscard]] QualityReport analyze(const StreamSet& streams, const Config& config) const;
    [[nodiscard]] std::size_t checkCount() const noexcept;
private:
    std::vector<std::unique_ptr<IStreamCheck>> checks_;    // owns them (RAII); class is move-only
};

[[nodiscard]] std::vector<std::unique_ptr<IStreamCheck>> makeDefaultChecks();   // factory function
```

- The checks are passed in through the constructor (**Dependency Injection**). Tests use a `FakeCheck` test double, and adding a check means changing only `makeDefaultChecks()`. That factory is the only code that includes the concrete check headers.
- For each stream (in id order): resolve `config.forStream(id)`, run every check, then `stable_sort` the issues by `(sequenceFrom, type)` for deterministic output.
- `analyze` leaves `fileIssues` and `inputFiles` empty. The caller (`App`) owns parsing and fills them in.
- `analyze` adds a **warning** to `QualityReport::warnings` for every configured stream that does not occur in the data, with a case-insensitive "did you mean" hint or the list of existing streams. Warnings are shown in the report but do not change the exit code.

---

## 8. Results and output (`analysis/QualityReport.hpp`, `output/`)

```cpp
struct StreamReport {
    std::string        streamId;
    std::size_t        recordCount = 0;
    StreamConfig       config;              // the RESOLVED settings the checks actually used
    std::vector<Issue> issues;              // sorted by sequenceFrom, then by type

    [[nodiscard]] bool timingChecked() const noexcept;          // config.expectedInterval.has_value()
    [[nodiscard]] std::size_t   countOf(IssueType) const noexcept;  // number of issues (e.g. 2 ranges)
    [[nodiscard]] std::uint64_t sumOf(IssueType)   const noexcept;  // sum of Issue::count (e.g. 5 records)
};

struct QualityReport {
    std::vector<StreamReport> streams;      // sorted by streamId
    std::vector<Issue>        fileIssues;   // MalformedRow issues from parsing
    std::vector<std::string>  inputFiles;   // shown in the report banner
    [[nodiscard]] std::size_t totalRecords() const noexcept;
    [[nodiscard]] bool hasIssues() const noexcept;
};

class IReportWriter {                       // Strategy, like IStreamCheck; protected copy (no slicing)
public:
    virtual ~IReportWriter() = default;
    virtual void write(const QualityReport& report, std::ostream& out) const = 0;
};

struct TextReportOptions { bool verbose = false; std::string timeUnit = "ms"; std::string title; bool styled = false; };

class TextReportWriter final : public IReportWriter {   // human-readable report
public:
    explicit TextReportWriter(TextReportOptions options);
    void write(const QualityReport&, std::ostream&) const override;
};

class CsvIssueWriter final : public IReportWriter {     // optional export (--export FILE)
public:
    void write(const QualityReport&, std::ostream&) const override;
    // stream,type,sequence_from,sequence_to,timestamp,count,file,line,detail
};
[[nodiscard]] std::string csvField(std::string_view text);   // RFC 4180 quoting
```

Storing the resolved `StreamConfig` in the report means the report shows exactly the settings that were used, and `timingChecked()` is derived from it, so the two cannot disagree.

**Text report layout** (`TextReportWriter`):
1. A banner with the title (`sensorqc <version>`), the input files, and the record and malformed-row counts.
2. A **summary table**: one row per stream with records, interval, confirmed missing, inferred missing (`~`), duplicates, late records and status, plus a legend.
3. **One section per stream**: a header rule with name and status, the settings used, and the checks grouped by question: *Missing data* (confirmed and inferred on **separate lines**, FR-OUT-02), *Timing* (explained gaps, regressions) and *Integrity* (duplicates, out of order). With `--verbose`, a *Findings* list gives each issue with its sequence numbers, `file:line` and detail.
4. **Malformed rows**: the first 20 are always listed, because they tell the user exactly what to fix; the rest only with `--verbose` (a "... and N more" line points to `--verbose`/`--export`).
5. A one-line **RESULT**, plus a hint to use `--verbose`.

Implementation: an internal `ReportPrinter` has one method per section. An internal `Style` class makes **every visual decision** (colour codes, symbols, rules). The printer only states the meaning of a line (`Tone`: Good / Info / Warn / Bad / Muted). Finding severity: ✘ Bad = data lost or wrong (missing, conflicting duplicate, regression, malformed); ▲ Warn = suspicious or estimated (inferred, exact duplicate, out of order); • Info = explained timing gap.

**Plain vs. styled:** `styled` (ANSI colours plus Unicode ✔ ▲ ✘ ━) is enabled only when `stdout` is an interactive terminal (`common/Terminal.hpp`: `isatty`, `NO_COLOR` not set, `TERM` not `dumb`; always plain on Windows) and `--no-color` is not given. Otherwise the output is pure ASCII (`[+] [~] [x] [i]`, `|`, `=`), so files, pipes and tests get clean text. A unit test enforces that plain output is ASCII only. Padding is written by hand (no `std::setw`), so the caller's stream flags are never changed. Text that comes from the data (stream ids, file names, details, warnings) passes through `printable()`, which shows control characters as `\x1b` etc., so a crafted file cannot send escape sequences to the terminal. The summary table's column widths follow the content.

**CSV export** (`CsvIssueWriter`): one row per issue, then the malformed rows. `type` uses the stable machine names from `toString(IssueType)`. Malformed rows leave the sequence cells empty instead of writing a misleading `0`. Text fields are quoted per RFC 4180 (the details contain commas).

---

## 9. Application and error handling (`App.hpp`, `app/main.cpp`)

```cpp
enum class ExitCode : int { Clean = 0, IssuesFound = 1, Error = 2 };

class App {                                    // stateless composition root
public:
    [[nodiscard]] ExitCode run(const std::vector<std::string>& args, std::ostream& out,
                               std::ostream& err, bool styledOutput = false) const;
    [[nodiscard]] static std::string_view version() noexcept;   // SENSORQC_VERSION from CMake
};

// main.cpp
int main(int argc, char* argv[])
{
    const std::vector<std::string> args(argv + 1, argv + argc);
    const bool styled = sensorqc::stdoutIsStyledTerminal();
    return static_cast<int>(sensorqc::App{}.run(args, std::cout, std::cerr, styled));
}
```

`App::run`: parse the command line → `--help` prints the version and usage → refuse an `--export` path that is the same file as an input or `--config` file (`std::filesystem::equivalent`, so every spelling and symlinks are caught) → otherwise parse every input file into one `StreamSet`, run the `QualityChecker`, add the malformed rows and the input files, write the text report to `out`, write the optional CSV export, and return `IssuesFound` or `Clean`. Because output goes to the given streams, the whole program is tested in memory (`tests/test_app.cpp`).

| Situation | Mechanism | Exit code |
|---|---|---|
| Bad CLI or config, or `--export` onto an input or config file | `ConfigError`. Message plus usage on `err` | 2 |
| Export file cannot be opened or fully written (checked after `flush`, e.g. disk full) | `OutputError`. Message on `err` (the report was already printed) | 2 |
| Input file cannot be opened, or header unusable | `InputError`. Message on `err` | 2 |
| Bad data row | **Not an exception.** It becomes a `MalformedRow` issue | 1 |
| Invariant violation (e.g. record added to the wrong `Stream`) | `std::invalid_argument`. Caught as `std::exception`, reported as "internal error" | 2 |

Exceptions are thrown only at the I/O boundaries and for broken invariants, and are caught **in one place** (`App::run`, most specific type first).

---

## 10. How the OOP and C++ principles are applied

| Principle | Where |
|---|---|
| **Encapsulation** | `Stream` and `StreamSet` hide their containers, enforce their invariants in `add()`, and expose const views only |
| **Abstraction** | `IStreamCheck` and `IReportWriter`. Callers depend on interfaces, not implementations |
| **Polymorphism** | Runtime dispatch over the checks and writers |
| **Inheritance** | Interface inheritance only. Composition is used for everything else (no deep hierarchies). Concrete classes are `final`. The interface's copy operations are protected to prevent slicing |
| **S**ingle Responsibility | Splitter / parser / grouping / each check / each writer / CLI are separate classes |
| **O**pen/Closed | A new check or writer is a new class plus one line in a factory |
| **L**iskov | Every check honours the same contract: appends issues, never throws for data errors, `const` |
| **I**nterface Segregation | Interfaces are small, each with one main pure-virtual operation |
| **D**ependency Inversion | `CsvParser::parse` reads any `std::istream`. `QualityChecker` receives its checks. `App` chooses the concrete classes |
| **DRY** | `uniqueSortedBySequence` is shared by the checks that need the sampling order |
| **RAII / Rule of Zero** | `std::unique_ptr`, standard containers, `std::ifstream`. No user-written destructors except virtual `= default` |
| **Const-correctness** | Checks, writers and accessors are `const`. Accessors are `noexcept` and `[[nodiscard]]` |
| **Value semantics** | Domain structs are cheap to move. `std::optional` is used instead of sentinel values. `std::string_view` is used for non-owning text |
| **Type safety** | `enum class`, fixed-width integers (`uint64_t` / `int64_t`), `explicit` constructors, explicit `static_cast` (enforced by `-Wconversion`) |

---

## 11. Project layout

`src/` has one folder per layer, so the folders mirror §2. Headers sit next to their `.cpp` files. sensorqc is an application, not an installed library, so a separate `include/` tree would add nothing. Includes are relative to `src/` and name the layer, e.g. `#include "domain/Record.hpp"`.

```
sensorqc/
├── CMakeLists.txt        → sensorqc_warnings (INTERFACE), sensorqc_core (static lib), sensorqc (exe)
├── app/main.cpp          → executable sensorqc (one-liner: App::run)
├── src/                  → static library sensorqc_core
│   ├── App.hpp/.cpp          composition root: the only class that knows every layer
│   ├── common/               Errors.hpp  NumberParsing.hpp  Terminal.hpp/.cpp
│   ├── domain/               Record  Issue  Stream
│   ├── config/               Config  ConfigFileParser  CliParser
│   ├── input/                CsvLineSplitter  CsvParser
│   ├── checks/               IStreamCheck.hpp  SortedView  SequenceGapCheck  DuplicateCheck
│   │                         OutOfOrderCheck  TimingGapCheck
│   ├── analysis/             QualityChecker  QualityReport
│   └── output/               IReportWriter.hpp  TextReportWriter  CsvIssueWriter
├── tests/                → sensorqc_tests, registered with CTest as "unit_tests"
│   ├── TestHarness.hpp  test_main.cpp
│   ├── test_<unit>.cpp       one file per class / check
│   └── test_datasets.cpp     end-to-end tests on data/ (path from SENSORQC_DATA_DIR)
├── data/                 01_normal.csv  02_missing.csv  03_duplicates_out_of_order.csv  sensorqc.cfg
└── docs/                 REQUIREMENTS.md  DESIGN.md
```

The core is built as a **library** so the tests link against exactly the code the executable uses. All targets share the warning flags `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` through the `sensorqc_warnings` INTERFACE target, and the build produces **zero warnings**. The version is defined once, in `project(... VERSION ...)`, and passed to `sensorqc_core` as `SENSORQC_VERSION`.

**Test harness** (`tests/TestHarness.hpp`): a small self-written header with no external download, which keeps "standard library only".
- `TEST_CASE("name") { ... }` registers itself through a static `Registrar`. The registry is a function-local static, which avoids the static-initialisation-order fiasco. Unique names come from a two-level `TH_CONCAT` with `__LINE__`.
- `CHECK(expr)` records the failure with file and line, and the test continues. `CHECK_THROWS(expr, Type)` and `CHECK_NOTHROW(expr)` are also provided.
- The runner prints `[ PASS ]`/`[ FAIL ]` per test and `N/M tests passed`, catches unexpected exceptions, and returns non-zero on failure (needed by CTest).
- 150 test cases: unit tests for every class, plus end-to-end tests that assert the exact findings per stream on all three datasets.

---

## 12. Requirements traceability

| Requirement | Realised by |
|---|---|
| FR-IN-01/03/05/06/08 | `CsvParser`, `CsvLineSplitter`, `ColumnLayout`, `Record::values`, `parseNumber` |
| FR-IN-02/04 | `StreamSet` (grouping by `stream_id` across files) |
| FR-CFG-01/02/03/04 | `CliParser`, `ConfigFileParser`, `applyConfigSetting`, `Config::forStream`, `Config::validate`, `StreamOverride`, `StreamConfig` |
| FR-VAL-01 | `SequenceGapCheck` |
| FR-VAL-02 | `DuplicateCheck` |
| FR-VAL-03 | `OutOfOrderCheck` |
| FR-VAL-04/05/07 | `TimingGapCheck` |
| FR-VAL-06 | `uniqueSortedBySequence` (used by `SequenceGapCheck` and `TimingGapCheck`), plus decision 9 in `OutOfOrderCheck` |
| FR-OUT-01..04 | `QualityReport`, `TextReportWriter`, sorted `StreamSet` iteration, `stable_sort` in `QualityChecker` |
| FR-OUT-05 | `CsvIssueWriter`, `--export` |
| UR-06 | `SourceLocation` on every issue; `--verbose` findings with `file:line` |
| UR-09 | `ExitCode`, `App::run` |
| NFR-04/05/06/08 | §10, layer folders (§11), `ColumnLayout`, `sensorqc_warnings` in CMake |
| TR-01..06 | `data/` (three documented datasets), `tests/` (unit and end-to-end) |
| D-04 | `README.md` |

---

## 13. Implementation plan and status

| # | Milestone | Status |
|---|---|---|
| 1 | CMake skeleton, walking-skeleton `main`, test harness, `Record`, `Issue`, `Stream`/`StreamSet`, `Config`, `Errors` | done |
| 2 | `CsvLineSplitter` and `CsvParser`; `main` prints record counts; `data/01_normal.csv` | done |
| 3 | `IStreamCheck`, `SortedView` and the four checks | done |
| 4 | `QualityChecker`, `QualityReport`, `TextReportWriter` | done |
| 5 | `ConfigFileParser`, `CliParser`, shared `parseNumber`, `App` with `ExitCode`; `main` becomes one line | done |
| 6 | Datasets 02 and 03, `sensorqc.cfg`, end-to-end tests | done |
| 7 | Optional CSV export (`CsvIssueWriter`, `OutputError`) | done |
| + | `src/` grouped into layer folders (pure move, no behaviour change) | done |
| + | Report redesign: summary table, grouped checks, colours and symbols in terminals, `--no-color` | done |
| 8 | README, final sync of DESIGN.md and REQUIREMENTS.md | done |

Each step was one small commit that built with zero warnings and passed all tests. The program ran on real data after every milestone (walking skeleton).

---

## 14. Known limitations

- No CSV quoting or escaped delimiters inside fields. A trailing empty field (e.g. `IMU,1,0,1.0,`) makes the row malformed.
- No sequence-counter wrap-around or reset handling.
- Records missing **before the first** or **after the last** received record cannot be detected from sequence numbers.
- One corrupt, much too high sequence number (e.g. `1, 2, 9999, 3, 4`) makes every following record count as out of order. This is correct by the rule, but noisy. Outlier detection is out of scope.
- All input files of one run are treated as **one recording**. Different recordings with the same stream ids must be checked in separate runs, otherwise they are reported as duplicates of each other.
- Timestamps must be integers in a single unit (no ISO-8601).
- The whole input is held in memory (fine for the intended file sizes; streaming is future work).
- The interval is not estimated automatically when it is not configured. Timing checks are skipped for that stream.
- `InferredMissing` counts are estimates (rounded), not exact numbers.
- Config files do not support a `#` comment after a value on the same line.
- Colours and Unicode symbols only on Unix-like terminals. Windows always gets plain ASCII.
- Stream ids and column names are case-sensitive (settings for unknown streams produce a warning). All files of one run share one column layout.
- Timing is judged per step, so strong jitter can exceed the gap threshold. A single timestamp spike is reported as an inferred gap plus a regression; a sequence jump without elapsed time is still "confirmed missing"; a wrong interval is not detected; the number of values per stream is not checked for consistency; a stuck sensor is not detected.

---

## 15. Changes since v0.1

| Area | Change | Reason |
|---|---|---|
| Layout | Headers moved next to their `.cpp` files in `src/`. There is no `include/` tree | sensorqc is an application, not an installed library. Simpler includes |
| Naming | `SensorCsvParser` → `CsvParser` | The `sensorqc` namespace already provides the context |
| `Issue` | `seqFrom`/`seqTo` → `sequenceFrom`/`sequenceTo`. `type` has a default. Added `label()` and `kAllIssueTypes` | Clearer names. No uninitialised members. Separate machine names from human text. Loop over all types |
| `Config` | `StreamOverride` (optionals) separated from the resolved `StreamConfig`. Added `validate()`, `gapThreshold()`, `kDefaultGapFactor` | A global `--gap-factor` was silently lost for streams with an interval-only override. Validation in one place |
| `Errors` | `ConfigError`, `InputError` in `Errors.hpp` | Error types shared by the parser, the config and `App` |
| `Stream`/`StreamSet` | `add()` throws `std::invalid_argument` on a wrong or empty id. Added `empty()`, `totalRecords()`, `add(std::vector<Record>)`, typed `const_iterator` | Enforce the invariants. Convenience for the parser output |
| Parsing | `std::from_chars` also for `double` (no `strtod` fallback). Comment lines (`#`), UTF-8 BOM, CRLF. Key columns must appear exactly once. `nan`/`inf` rejected. `trimWhitespace()` and `delimiter()` added to the splitter | GCC ≥ 11 supports it (strict, locale-free). Real-world files. Self-documenting datasets |
| Checks | `IStreamCheck` has protected copy/move. Shared `uniqueSortedBySequence` helper. Concrete checks are `final` | Prevent slicing. DRY |
| `TimingGapCheck` | `InferredMissing` when `Δt > T × Δseq` (instead of only when `Δseq == 1`), estimate `max(1, round(Δt/interval) − Δseq)` | Also detects time gaps larger than the confirmed missing records explain |
| Build / tests | `sensorqc_warnings` INTERFACE target with `-Wshadow -Wconversion`. Version injected by CMake. `CHECK_NOTHROW` added to the harness | Same strict warnings everywhere. Single source of truth for the version |
| Process | Walking-skeleton `main` from milestone 1 | The program runs on real data after every milestone |
| Configuration | One `applyConfigSetting` used by both the file and the CLI. `CliParser::parse` takes `std::vector<std::string>` and returns `CommandLine`. Added `--set` and `--no-color` | DRY. Testable without `argc`/`argv`. Every file setting is available on the CLI |
| Parsing | `parseNumber` moved to `common/NumberParsing.hpp` | Shared by the CSV and config parsers (DRY) |
| Results | `StreamReport` stores the resolved `StreamConfig` (instead of `timingChecked` + `expectedInterval`). `sumOf(IssueType)` replaces `confirmedMissing()`/`inferredMissing()`. `QualityReport` gains `inputFiles` and drops `rowsRead` | Report shows the exact settings used, and the two values cannot disagree. One general function instead of two special ones |
| Application | `App::run(args, out, err, styledOutput)` with a vector of arguments. `OutputError` for the export | Testable in memory. Clear message when the export file cannot be written |
| Optional extension | `CsvIssueWriter` with RFC 4180 quoting | The brief's optional CSV export |
| Layout | `src/` grouped into `common/`, `domain/`, `config/`, `input/`, `checks/`, `analysis/`, `output/` | The folder structure mirrors the architecture |
| Report | Summary table, grouped checks, severity symbols, colours only in a real terminal (`Terminal.hpp`), `TextReportOptions` | Faster to understand, while files and pipes stay plain text |
| Robustness (after a test and review pass) | `--export` onto an input file refused. Empty recordings and CR-only line endings rejected instead of reported clean. Timing check compares before subtracting (no int64 overflow). Warnings for settings of unknown streams. Directories rejected as input or config. Control characters escaped in the report. Option values may not look like options. `--help` checked first. BOM allowed in config files. Export write errors detected. Singular "1 record". Summary columns sized to their content | Found by testing about 100 hostile inputs, with AddressSanitizer and UndefinedBehaviorSanitizer |
| Retest follow-ups | The unknown-stream warning lists at most 10 stream names ("and N more"). The gap factor is limited to 1–1000 | With 100,000 streams the warning was a 789,000-character line; `--gap-factor 1e308` gave "gap if > inf" |
| Round-3 test fixes | `--export` also refuses the `--config` file(s) (`Config::configFiles`). `#` comments only above the header. At most 20 malformed rows without `--verbose` | The config file could be overwritten; rows with a stream id starting with `#` were dropped silently; 1M bad rows gave a 1M-line report |
