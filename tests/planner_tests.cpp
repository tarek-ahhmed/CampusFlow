#include "planner.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <tuple>

namespace {
using Tasks = std::map<int, Task>;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void verify(const Planner& planner, const Tasks& expected) {
    check(planner.tasks().size() == expected.size(), "Task count differs");
    std::vector<int> ranked;
    for (const auto& [id, value] : expected) {
        check(planner.contains(id), "ID index lost a task");
        const auto fields = [](const Task& task) {
            return std::tie(task.id, task.title, task.subject, task.deadline, task.priority, task.done);
        };
        check(fields(planner.task(id)) == fields(value), "Task fields differ");
        if (!value.done) ranked.push_back(id);
    }
    std::sort(ranked.begin(), ranked.end(), [&](int a, int b) {
        const auto& first = expected.at(a);
        const auto& second = expected.at(b);
        if (first.deadline != second.deadline) return first.deadline < second.deadline;
        if (first.priority != second.priority) return first.priority > second.priority;
        return first.id < second.id;
    });
    std::vector<int> deadlines;
    for (const auto& [id, value] : expected) deadlines.push_back(id);
    std::sort(deadlines.begin(), deadlines.end(), [&](int a, int b) {
        return std::tie(expected.at(a).deadline, a) < std::tie(expected.at(b).deadline, b);
    });
    check(planner.ordered() == deadlines, "Merge sort differs from reference sort");
    check(planner.ordered(true) == ranked, "Heap ranking differs from reference sort");
    check(planner.nextRecommended() == (ranked.empty() ? 0 : ranked.front()),
          "Heap root differs from reference sort");
}

void expectInvalid(const std::function<void()>& action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Invalid task was accepted");
}

void testValidation() {
    Planner planner;
    planner.addSubject("Algorithms");
    const Task valid{101, "Study", "Algorithms", "2028-02-29", Priority::Medium};
    const int id = planner.add(valid);
    check(id == valid.id, "Wrong initial ID");
    planner.clearHistory();

    auto blank = valid;
    blank.title = " \t";
    auto subject = valid;
    subject.subject = "Unknown";
    auto date = valid;
    date.deadline = "2027-02-29";
    auto priority = valid;
    priority.priority = static_cast<Priority>(4);
    for (const auto& invalid : {blank, subject, date, priority}) {
        expectInvalid([&] { planner.add(invalid); });
        expectInvalid([&] { planner.update(invalid); });
    }
    verify(planner, {{id, valid}});
    check(!planner.undo(), "Invalid operations changed undo history");
    check(planner.add(valid) == id + 1, "Invalid add consumed an ID");
}

void testHeapAndUndo() {
    Planner planner;
    Tasks expected;
    std::vector<Tasks> previous;
    std::mt19937 random(421);
    planner.addSubject("Algorithms");
    const auto add = [&](Task value) {
        previous.push_back(expected);
        value.id = planner.add(value);
        expected.emplace(value.id, value);
    };
    for (int i = 0; i < 100; ++i) {
        const auto day = std::to_string(10 + random() % 12);
        const auto priority = static_cast<Priority>(1 + random() % 3);
        add({0, "Task " + std::to_string(i), "Algorithms", "2026-11-" + day, priority});
    }
    verify(planner, expected);

    for (const int id : {125, 187, 101}) {
        previous.push_back(expected);
        auto& edited = expected.at(id);
        edited.deadline = "2026-10-01";
        edited.priority = Priority::High;
        planner.update(edited);
        verify(planner, expected);
    }
    for (const int id : {133, 101, 159}) {
        previous.push_back(expected);
        planner.remove(id);
        expected.erase(id);
        verify(planner, expected);
    }
    for (const bool completed : {true, false}) {
        previous.push_back(expected);
        planner.setCompleted(125, completed);
        planner.setCompleted(125, completed);
        expected.at(125).done = completed;
        verify(planner, expected);
    }
    check(planner.renameSubject("Algorithms", "Data Structures"), "Subject rename failed");
    for (auto& [id, task] : expected) task.subject = "Data Structures";
    verify(planner, expected);
    check(planner.undo() && planner.subjects() == std::set<std::string>{"Algorithms"},
          "Undo did not restore subject");

    while (!previous.empty()) {
        check(planner.undo(), "Undo ended prematurely");
        verify(planner, previous.back());
        previous.pop_back();
    }
    check(planner.undo() && planner.subjects().empty(), "Undo did not restore empty subjects");
    check(!planner.undo(), "Undo added an unexpected history entry");
    planner.addSubject("Algorithms");
    check(planner.add({0, "Fresh task", "Algorithms", "2026-11-11", Priority::Low}) == 201,
          "Undo reused a task ID");
}
struct TemporaryDirectory {
    std::filesystem::path path = std::filesystem::temp_directory_path()
        / ("campusflow-tests-" + std::to_string(std::random_device{}()));

    TemporaryDirectory() {
        check(std::filesystem::create_directory(path), "Could not create test directory");
    }

    ~TemporaryDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

void testPersistence() {
    const TemporaryDirectory directory;
    const auto saveFile = directory.path / "planner.txt";
    const auto corruptFile = directory.path / "corrupt.txt";

    Planner original;
    original.addSubject("Algorithms");
    original.addSubject("Software Engineering");
    Task open{101, "Read \"Heap Sort\"", "Algorithms", "2026-11-20", Priority::High};
    Task complete{102, "Submit assignment", "Software Engineering", "2026-11-25",
                  Priority::Medium, true};
    check(original.add(open) == open.id && original.add(complete) == complete.id,
          "Unexpected fixture IDs");
    original.save(saveFile);

    const int removed = original.add(open);
    original.remove(removed);
    original.save(saveFile);

    Planner loaded;
    loaded.load(saveFile);
    const Tasks expected{{open.id, open}, {complete.id, complete}};
    verify(loaded, expected);
    check(loaded.subjects() == original.subjects(), "Subjects changed after reload");
    check(!loaded.undo(), "Undo history survived reload");
    const int next = loaded.add(open);
    check(next == removed + 1, "Next ID changed after reload");
    auto current = expected;
    open.id = next;
    current.emplace(next, open);

    {
        std::ofstream file(corruptFile);
        file << "CampusFlow 1\n902 1 2\n\"Other\"\n"
             << "900 \"Valid first row\" \"Other\" 2026-11-20 3 0\n"
             << "901 \"Corrupt second row\" \"Other\" 2026-02-30 2 0\n";
        file.close();
        check(static_cast<bool>(file), "Could not write corrupt fixture");
    }
    bool rejected = false;
    try {
        loaded.load(corruptFile);
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    check(rejected, "Corrupt save was accepted");
    verify(loaded, current);
    check(loaded.subjects() == original.subjects(), "Corrupt load changed subjects");
    check(loaded.undo(), "Corrupt load cleared undo history");
    verify(loaded, expected);
    check(loaded.add(open) == next + 1, "Corrupt load changed the next ID");
}
}

int main() {
    try {
        testValidation();
        testHeapAndUndo();
        testPersistence();
        std::cout << "CampusFlow tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
