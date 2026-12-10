#pragma once

namespace sensorqc {

/// True if standard output is an interactive terminal that should get colours and
/// Unicode symbols: it is a TTY, NO_COLOR is not set (https://no-color.org) and
/// TERM is not "dumb". Output redirected to a file or pipe stays plain text.
/// On Windows this returns false (plain output), to avoid console encoding issues.
[[nodiscard]] bool stdoutIsStyledTerminal() noexcept;

}  // namespace sensorqc
