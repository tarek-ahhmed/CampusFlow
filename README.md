# CampusFlow

![CampusFlow project cover](docs/media/cover.png)

A C++20 console planner that recommends the next study task by deadline, priority, and stable task ID. Complete a task and the recommendation moves to the next one. Reopen it or undo the change and it can return to the top.

When several assignments are open, the planner keeps a current recommendation as their status and deadlines change.

![CampusFlow dashboard rendered from captured console output](docs/media/dashboard.png)

[Watch the demo GIF](docs/media/complete-reopen.gif) · [Architecture and complexity](docs/ARCHITECTURE.md)

[Windows downloads and release notes](https://github.com/tarek-ahhmed/CampusFlow/releases)

## Build and run

Use CMake 3.20+ and a C++20 compiler with calendar support, such as GCC 14 or a recent MSVC toolchain with the Desktop development with C++ workload.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On Linux with the default single-config generator, run `./build/CampusFlow --demo`. On Windows with the Visual Studio generator, run `.\build\Release\CampusFlow.exe --demo` in PowerShell. In the Visual Studio CMake interface, select the **CampusFlow** startup target.

If CMake is unavailable on Linux, build directly:

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic src/main.cpp -o CampusFlow
./CampusFlow --demo
```

In demo mode, select **05**, enter **103**, and confirm with **y** to complete the current recommendation. Repeat those inputs to reopen it. The recommendation goes from **#103 → #102 → #103**. Demo changes are temporary.

For regular use, omit `--demo`. Add a subject with **08**, add a task with **01**, and use **00** to save. The save file is stored in the current working directory. Use one planner session per save file.

## Features

- Add, edit, delete, complete, and reopen tasks. Search by ID or a case-insensitive ASCII title substring.
- View tasks ordered by deadline, the outstanding priority queue, overdue tasks, and per-subject progress.
- Add and rename subjects, and remove subjects with no linked tasks.
- Undo changes within the current session. Save and restore tasks, subjects, and the next ID between sessions.

Overdue tasks stay eligible for recommendation. Tasks due today count as pending. Equal deadlines are resolved by High, Medium, then Low priority, followed by ascending ID.

## Architecture and data structures

The console handles input and display. The Planner owns validation, mutations, undo, and persistence. It uses a vector for records, hash tables for task and heap positions, an ordered set for subjects, a custom binary heap for recommendations, and a custom merge sort for the deadline view. See [architecture, engineering decisions, and complexity](docs/ARCHITECTURE.md).

## How the recommendation stays current

The vector owns tasks and a hash table maps stable IDs to their current vector slots. A second hash table maps outstanding IDs to positions in the custom indexed binary heap. When an edit changes a sort key, the planner removes the task from the heap while its old key is still available, updates the record, and reinserts the ID if the task remains open. Undo uses the same private helpers, without recording another history entry.

## Automated tests

The test suite covers heap and merge-sort ordering against reference sorts, validation, status changes and undo, and save/load behavior including corrupt-input rejection. CI is configured to build and test on Linux and Windows and retain the executable after a successful Windows demo smoke test.

## Source map

- `src/task.hpp` defines task data and calendar helpers.
- `src/algorithms.hpp` implements the indexed heap and merge sort.
- `src/planner.hpp` manages state, undo, and persistence.
- `src/main.cpp` handles console I/O and the demo fixture.
- `tests/planner_tests.cpp` exercises the planner and persistence invariants.

## Known limitations

- Single active planner per save file. Concurrent writers are unsupported.
- Undo history lasts for the current session. Title search folds ASCII case.

## License

[MIT](LICENSE).
