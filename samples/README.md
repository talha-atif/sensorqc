# Sample datasets

Two streams per file: `imu` (6 values, every 20 ms) and `acoustic`
(3 values, every 50 ms). Intervals are in `intervals.cfg`.

## 01_normal.csv
No issues. IMU seq 3 and 5 are 1 ms off schedule (clock jitter);
this must **not** be reported.

## 02_missing.csv
| Stream | Issue | Where | Kind |
|---|---|---|---|
| imu | missing sequence numbers | seq 5–6 (2 records) | confirmed |
| imu | timing gap | between seq 10 (1180 ms) and 11 (1260 ms): 80 ms instead of 20 | inferred |
| acoustic | missing sequence number | seq 3 (1 record) | confirmed |

The IMU gap between seq 10 and 11 has contiguous sequence numbers, so the
loss is only visible in the timestamps. The gap around seq 5–6 is fully
explained by the missing numbers and must **not** also be reported as a
timing gap.

## 03_duplicates_out_of_order.csv
| Stream | Issue | Where |
|---|---|---|
| imu | duplicate, identical | seq 4 |
| imu | duplicate, content differs | seq 7 (`acc_x` 0.00 vs 0.35) |
| imu | out of order | seq 9 arrives after seq 10 |
| acoustic | out of order | seq 2 arrives after seq 3 |
| acoustic | duplicate, identical | seq 5 |

A late record must not also be reported as missing.