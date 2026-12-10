# Sensor Data Quality Checker — Requirements Specification

Source: *Phase 2 Technical Application Task* (deadline **11 Dec 2026**, budget **6–8 h**).
Status: v1.0, final. All Must and Should requirements are implemented, and so is the optional CSV export (C). The only exception is NFR-02: builds were verified on Linux with GCC 16 and Clang 23, but not on macOS or Windows. Items marked **[A]** are our assumptions, not stated in the brief. They were resolved as listed in §9.

Priority: **M** = Must (stated in the brief), **S** = Should (implied by the evaluation criteria), **C** = Could (optional).

---

## 1. Stakeholders & context

| Stakeholder | Interest |
|---|---|
| Data engineer / researcher (primary user) | Checks raw sensor recordings before analysing behaviour |
| Reviewer at the company (evaluator) | Builds, runs, reads and judges the solution |
| Future maintainer | Adapts the tool to real sensor formats |

Context: a wearable sensor system for horses records IMU (accelerometer and gyroscope) and acoustic data. The tool runs **offline and on its own**. It has no app, hardware or Faird dependency.

---

## 2. User requirements (what the user needs to do)

| ID | Requirement | Pri |
|---|---|---|
| UR-01 | As a user, I can run a command-line tool on one or more CSV recordings | M |
| UR-02 | I can check recordings that contain several independent sensor streams (e.g. IMU and acoustic) | M |
| UR-03 | I can tell the tool the expected sampling interval of each stream | M |
| UR-04 | I get a readable summary for each stream: records processed and the irregularities found | M |
| UR-05 | I can see which missing records are *certain* (from sequence numbers) and which are only *suspected* (from timestamps) | M |
| UR-06 | I can find exactly where problems occur (sequence number, timestamp, CSV line) | S |
| UR-07 | I can export the irregularities to a CSV file for further analysis | C |
| UR-08 | I can build and run the tool by following the README, using only free tools | M |
| UR-09 | I can see from the exit code whether the data was clean, had issues, or could not be processed (useful in scripts) | S **[A]** |

---

## 3. System requirements — functional

### 3.1 Input / parsing (FR-IN)

| ID | Requirement | Pri |
|---|---|---|
| FR-IN-01 | Read CSV files with the columns `stream_id, sequence, timestamp, value_1 … value_n` (n ≥ 1) | M |
| FR-IN-02 | Support at least **two independent streams**. Each stream is checked separately | M |
| FR-IN-03 | Support **multiple numeric values per record** (e.g. acc X/Y/Z and gyro X/Y/Z) and preserve them without interpreting them | M |
| FR-IN-04 | Allow streams to be interleaved in one file and/or split across several files **[A: support both]** | S |
| FR-IN-05 | Use a header row to name the measurement columns. Different streams may have different numbers of measurement columns | S **[A]** |
| FR-IN-06 | Handle malformed rows (wrong field count, non-numeric values, empty lines) without crashing. Report them with line numbers, skip them and count them | S |
| FR-IN-07 | Report missing or unreadable input files clearly and return a non-zero exit code | S |
| FR-IN-08 | Timestamp format: integer (e.g. milliseconds or microseconds since start) **[A]**, with a configurable unit | S **[A]** |

### 3.2 Configuration (FR-CFG)

| ID | Requirement | Pri |
|---|---|---|
| FR-CFG-01 | Configure the **expected sampling interval for each stream** with a CLI argument (e.g. `--interval IMU=10`) and/or a simple config file | M |
| FR-CFG-02 | Configure the gap threshold: a gap counts as "unusually large" when Δt > `factor × expected interval`. Default factor is 1.5 **[A]** | S |
| FR-CFG-03 | If a stream has no configured interval: warn, and either estimate the interval (median Δt) or skip the timing checks **[A: decide]** | S |
| FR-CFG-04 | Provide `--help` with usage information | S |

### 3.3 Validation checks (FR-VAL), applied to each stream

| ID | Check | Definition | Pri |
|---|---|---|---|
| FR-VAL-01 | **Missing sequence numbers (confirmed)** | The sequence jumps from *s* to *s+k* with k > 1, so *s+1 … s+k−1* are missing. Report each range and the count | M |
| FR-VAL-02 | **Duplicated records** | The same sequence number appears more than once. Tell *exact duplicates* (identical rows) apart from *conflicting duplicates* (same sequence number, different data) | M |
| FR-VAL-03 | **Out-of-order records** | A record's sequence number (and/or timestamp) is lower than the highest one seen so far in that stream | M |
| FR-VAL-04 | **Unusually large timing gaps** | Δt between consecutive records > threshold (FR-CFG-02) | M |
| FR-VAL-05 | **Inferred missing data (timestamp only)** | A large timing gap where the sequence numbers are contiguous. Estimated missing samples ≈ Δt / interval − 1. Report this **separately** from FR-VAL-01 | M |
| FR-VAL-06 | Out-of-order and duplicate records must not create false "missing" or "gap" reports (e.g. a late record later fills its hole) | S |
| FR-VAL-07 | Optional extras: non-increasing or identical timestamps, negative Δt | C |

### 3.4 Output (FR-OUT)

| ID | Requirement | Pri |
|---|---|---|
| FR-OUT-01 | Print a readable summary **for each stream**: records read, valid, skipped, and the count of each irregularity type | M |
| FR-OUT-02 | Show confirmed and inferred missing data in **separate, clearly labelled sections** | M |
| FR-OUT-03 | List the details (sequence or range, timestamp, line number) for each finding, possibly limited by a `--verbose` flag | S |
| FR-OUT-04 | Make the output deterministic, so the same input always gives the same output (needed for reproducible tests) | S |
| FR-OUT-05 | *Optional:* write the irregularities to a CSV file (`--export issues.csv`) with the columns `stream, type, seq_from, seq_to, timestamp, line, detail` | C |

---

## 4. System requirements — non-functional

| ID | Requirement | Pri |
|---|---|---|
| NFR-01 | **Language:** Modern C++ (C++17) **[A]**, standard library only, with no third-party runtime dependencies | M/S |
| NFR-02 | **Build:** CMake, builds with GCC or Clang on Linux (ideally also macOS and Windows) | S |
| NFR-03 | **Portability:** runs on its own, with no network, hardware or app access | M |
| NFR-04 | **Maintainability:** clear OOP design that follows SOLID. Parsing, checking, reporting and configuration are separate concerns. New checks and new output formats can be added without changing existing code (Open/Closed) | S |
| NFR-05 | **Extensibility:** column mapping and timestamp format are kept separate, so real sensor formats can be supported later (README must explain how) | M (doc) |
| NFR-06 | **Robustness:** RAII and no raw `new`/`delete`. Errors are handled with exceptions or result types. Bad input must not cause undefined behaviour | S |
| NFR-07 | **Performance:** single pass, O(n log n) or better. Small files are the target, but files with about 10⁶ rows should still run in reasonable time | S |
| NFR-08 | **Code quality:** const-correctness, compiler warnings enabled (`-Wall -Wextra -Wpedantic`), consistent formatting | S |
| NFR-09 | **Simplicity:** a small, verifiable solution is preferred over a feature-rich one (stated in the evaluation criteria) | M |

---

## 5. Testing requirements (TR)

| ID | Requirement | Pri |
|---|---|---|
| TR-01 | Dataset 1: **normal** measurements with no issues expected | M |
| TR-02 | Dataset 2: **missing data**, covering both confirmed sequence gaps and timestamp-only gaps | M |
| TR-03 | Dataset 3: **duplicated and out-of-order** data | M |
| TR-04 | At least one dataset has **multiple numeric measurement columns** (6-axis IMU), and the datasets cover **≥ 2 streams** | M |
| TR-05 | Document the expected findings for each dataset, and show that the tool reports exactly those findings | M |
| TR-06 | Automated unit tests for each checker plus end-to-end tests over the datasets, run via CTest **[A: lightweight, no external framework, or a single-header one]** | S |

---

## 6. Deliverables (D)

| ID | Deliverable | Pri |
|---|---|---|
| D-01 | C++ source code | M |
| D-02 | Build and run instructions | M |
| D-03 | Three example CSV datasets | M |
| D-04 | README covering: approach, assumptions, known limitations, CSV column structure, how to configure the sampling interval, and how to adapt column names and formats for physical sensors | M |
| D-05 | Delivery as a ZIP file or Git repository link | M |

---

## 7. Out of scope (explicitly not required)

Bluetooth, GUI, physical sensor or hardware, behaviour classification, Faird integration, physical interpretation of the values, presentation or video, production-grade hardening.

---

## 8. Constraints

- Total effort is about **6–8 hours**. If something runs over, document it as a limitation instead of spending much more time.
- Use only free tools, with no access to real data.
- Deadline: **11 December 2026**.

---

## 9. Decisions (open questions resolved)

| # | Question | Decision |
|---|---|---|
| 1 | Timestamp format | Integer. Timestamps and intervals use the **same unit** (ms by default). The unit is only a display label |
| 2 | File layout | **Both** layouts work. Rows from all input files are grouped by `stream_id`. "Arrival order" means file order on the command line, then line order |
| 3 | Sequence wrap-around | Not handled. Documented as a known limitation |
| 4 | Late (out-of-order) records | A late record **fills** its slot. "Missing" means the sequence number was never seen |
| 5 | Gap threshold | Global default factor of 1.5, which each stream can override |
| 6 | Config mechanism | CLI arguments **plus** an optional `key=value` config file. CLI values override the file |
| 7 | Stream with no interval | Timing checks are **skipped for that stream**, with a visible warning (estimating the interval is listed as future work) |
| 8 | Mixed-stream file, different value counts | A row may have **any number (≥ 1)** of values, even more than the header names. Values are kept in file order; their names are not needed by any check and are not stored |
| 9 | Duplicate vs. out-of-order precedence | If a sequence number was already seen, the record is a **duplicate** and is not also counted as out-of-order |
| 10 | Comments in CSV files | Lines starting with `#` above the header are skipped, so the sample datasets can document their expected results. Below the header they are data, so nothing is dropped silently |
| 11 | Several input files in one run | They are treated as **one recording**: rows with the same `stream_id` are merged. Different recordings are checked in separate runs |
| 12 | Inferred missing when sequence numbers also jump | Inferred when Δt > gap factor × interval × Δseq, i.e. when the time gap is larger than the confirmed missing records explain |
| 13 | Report appearance | Colours and Unicode symbols only in an interactive terminal (`--no-color` and `NO_COLOR` turn them off). Files and pipes get plain ASCII |
