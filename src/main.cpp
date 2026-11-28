#include "planner.hpp"
#include <charconv>
#include <cctype>
#include <iostream>

namespace {
struct EndOfInput {};

std::string ask(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) throw EndOfInput{};
    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos) return {};
    return line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
}

int number(const std::string& value) {
    int result = -1;
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    return parsed.ec == std::errc{} && parsed.ptr == end ? result : -1;
}

std::string lower(std::string text) {
    for (char& character : text)
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    return text;
}

const char* status(const Task& task, const std::string& today) {
    if (task.done) return "Done";
    return task.deadline < today ? "Overdue" : "Pending";
}

void show(const Task& task, const std::string& today) {
    std::cout << '#' << task.id << " - " << task.title << " [" << priorityName(task.priority)
              << "]\n     " << task.subject << " | Due " << task.deadline
              << " | " << status(task, today) << '\n';
}

struct Counts {
    std::size_t pending = 0;
    std::size_t done = 0;
    std::size_t overdue = 0;

    void include(const Task& task, const std::string& today) {
        if (task.done) ++done;
        else if (task.deadline < today) ++overdue;
        else ++pending;
    }

    void print() const {
        const auto total = pending + done + overdue;
        const auto percent = total ? 100.0 * static_cast<double>(done) / static_cast<double>(total) : 0.0;
        std::cout << "Total " << total << " | Pending " << pending << " | Done " << done
                  << " | Overdue " << overdue << " | Progress " << std::fixed
                  << std::setprecision(0) << percent << "%\n";
    }
};

void dashboard(const Planner& planner, const std::string& today) {
    std::cout << "\n============================================================\n"
              << "                    C A M P U S F L O W\n"
              << "                    Smart Study Planner\n"
              << "============================================================\n";
    Counts counts;
    for (const auto& task : planner.tasks()) counts.include(task, today);
    counts.print();
    std::cout << "\nNEXT RECOMMENDED TASK\n";
    const int next = planner.nextRecommended();
    if (next) show(planner.task(next), today);
    else std::cout << "No open tasks.\n";
    std::cout << "\n[01] Add Task              [02] View All Tasks\n"
              << "[03] Smart Priority Queue [04] Search Task\n"
              << "[05] Change Task Status   [06] Edit / Delete Task\n"
              << "[07] Undo Last Action     [08] Subject Management\n"
              << "[09] Study Analytics      [10] View Overdue Tasks\n"
              << "[00] Save & Exit\n";
}

void list(const Planner& planner, const std::string& today, bool smart, bool overdue) {
    bool shown = false;
    for (int id : planner.ordered(smart)) {
        const auto& task = planner.task(id);
        if (overdue && (task.done || task.deadline >= today)) continue;
        show(task, today);
        shown = true;
    }
    if (!shown) std::cout << "No matching tasks.\n";
}

void findTask(const Planner& planner, const std::string& today) {
    const int mode = number(ask("[1] Exact ID  [2] Title contains: "));
    if (mode == 1) {
        const int id = number(ask("Task ID: "));
        if (planner.contains(id)) show(planner.task(id), today);
        else std::cout << "Task not found.\n";
    } else if (mode == 2) {
        const auto query = lower(ask("Search title: "));
        if (query.empty()) {
            std::cout << "Enter a search term.\n";
            return;
        }
        bool matched = false;
        for (const auto& task : planner.tasks()) {
            if (lower(task.title).find(query) == std::string::npos) continue;
            show(task, today);
            matched = true;
        }
        if (!matched) std::cout << "No matching tasks.\n";
    } else {
        std::cout << "Invalid search option.\n";
    }
}

void subjects(const Planner& planner) {
    std::cout << "Subjects:";
    for (const auto& name : planner.subjects()) std::cout << " [" << name << ']';
    if (planner.subjects().empty()) std::cout << " none";
    std::cout << '\n';
}

bool readTask(const Planner& planner, Task& draft, bool editing) {
    const auto hint = editing ? " (Enter to keep)" : "";
    const auto title = ask(std::string("Title") + hint + ": ");
    subjects(planner);
    const auto subject = ask(std::string("Subject") + hint + ": ");
    const auto date = ask(std::string("Deadline YYYY-MM-DD") + hint + ": ");
    const auto priority = ask(std::string("Priority 1=Low 2=Medium 3=High") + hint + ": ");
    if (!editing || !title.empty()) draft.title = title;
    if (!editing || !subject.empty()) draft.subject = subject;
    if (!editing || !date.empty()) draft.deadline = date;
    if (!editing || !priority.empty()) {
        const int value = number(priority);
        if (value < 1 || value > 3) {
            std::cout << "Choose a priority from 1 to 3.\n";
            return false;
        }
        draft.priority = static_cast<Priority>(value);
    }
    return true;
}

void manageSubjects(Planner& planner) {
    subjects(planner);
    const int option = number(ask("[1] Add  [2] Rename  [3] Delete  [0] Back: "));
    bool changed = false;
    switch (option) {
    case 0: return;
    case 1: changed = planner.addSubject(ask("New subject: ")); break;
    case 2: {
        const auto name = ask("Current subject: ");
        changed = planner.renameSubject(name, ask("New subject: "));
        break;
    }
    case 3: changed = planner.removeSubject(ask("Unused subject to delete: ")); break;
    default: std::cout << "Invalid option.\n"; return;
    }
    std::cout << (changed ? "Subject updated.\n" : "Could not apply subject change.\n");
}

void changeStatus(Planner& planner) {
    const int id = number(ask("Task ID: "));
    if (!planner.contains(id)) {
        std::cout << "Task not found.\n";
        return;
    }
    const bool complete = !planner.task(id).done;
    const auto prompt = complete ? "Complete this task? [y/N]: " : "Reopen this task? [y/N]: ";
    if (lower(ask(prompt)) != "y") return;
    planner.setCompleted(id, complete);
    std::cout << (complete ? "Task completed.\n" : "Task reopened.\n");
}

void editOrDeleteTask(Planner& planner) {
    const int id = number(ask("Task ID: "));
    if (!planner.contains(id)) {
        std::cout << "Task not found.\n";
        return;
    }
    Task draft = planner.task(id);
    const int option = number(ask("[1] Edit  [2] Delete  [0] Back: "));
    if (option == 0) return;
    if (option == 2) {
        if (lower(ask("Delete this task? [y/N]: ")) == "y") {
            planner.remove(id);
            std::cout << "Task deleted.\n";
        }
        return;
    }
    if (option != 1) {
        std::cout << "Invalid option.\n";
        return;
    }
    if (!readTask(planner, draft, true)) return;
    if (draft.title == planner.task(id).title && draft.subject == planner.task(id).subject
        && draft.deadline == planner.task(id).deadline
        && draft.priority == planner.task(id).priority) {
        std::cout << "No changes.\n";
        return;
    }
    planner.update(std::move(draft));
    std::cout << "Task updated.\n";
}

void analytics(const Planner& planner, const std::string& today) {
    std::unordered_map<std::string, Counts> summary;
    for (const auto& task : planner.tasks()) summary[task.subject].include(task, today);
    if (planner.subjects().empty()) std::cout << "No subjects yet.\n";
    for (const auto& name : planner.subjects()) {
        std::cout << name << '\n';
        summary[name].print();
    }
}

void demo(Planner& planner) {
    using namespace std::chrono;
    const auto today = localToday();
    const auto base = sys_days{year{std::stoi(today.substr(0, 4))}
        / static_cast<unsigned>(std::stoi(today.substr(5, 2)))
        / static_cast<unsigned>(std::stoi(today.substr(8, 2)))};
    const auto date = [&](int offset) {
        const year_month_day day{base + days{offset}};
        std::ostringstream out;
        out << std::setfill('0') << std::setw(4) << int(day.year()) << '-'
            << std::setw(2) << unsigned(day.month()) << '-' << std::setw(2)
            << unsigned(day.day());
        return out.str();
    };
    planner.addSubject("Software Engineering");
    planner.addSubject("Discrete Structures");
    planner.addSubject("Algorithms");
    planner.add({0, "Submit the SE assignment", "Software Engineering", date(5), Priority::High});
    planner.add({0, "Revise Logic", "Discrete Structures", date(-1), Priority::Low});
    planner.add({0, "Solve Heap Sort questions", "Algorithms", date(-1), Priority::High});
    planner.add({0, "Practice C++ OOP", "Software Engineering", date(2), Priority::Medium});
    planner.add({0, "Review Merge Sort", "Algorithms", date(3), Priority::High, true});
    planner.clearHistory();
}
}

int main(int argc, char* argv[]) {
    if (argc > 2 || (argc == 2 && std::string(argv[1]) != "--demo")) {
        std::cerr << "Usage: CampusFlow [--demo]\n";
        return 1;
    }
    const bool demoMode = argc == 2;
    const std::filesystem::path path = "campusflow-data.txt";
    Planner planner;
    try {
        if (demoMode) {
            demo(planner);
            std::cout << "Demo mode. Changes are temporary.\n";
        } else {
            planner.load(path);
        }
        for (;;) {
            const auto today = localToday();
            dashboard(planner, today);
            try {
                switch (number(ask("Select an option: "))) {
                case 0:
                    try {
                        if (!demoMode) planner.save(path);
                        std::cout << (demoMode ? "Demo closed.\n" : "Saved. See you next time.\n");
                        return 0;
                    } catch (const std::exception& error) {
                        std::cerr << "Save failed. " << error.what() << " You can retry.\n";
                    }
                    break;
                case 1: {
                    if (planner.subjects().empty()) {
                        std::cout << "Add a subject under option 08 first.\n";
                        break;
                    }
                    Task draft{};
                    if (readTask(planner, draft, false)) {
                        const int id = planner.add(std::move(draft));
                        std::cout << "Added task #" << id << ".\n";
                    }
                    break;
                }
                case 2: list(planner, today, false, false); break;
                case 3: list(planner, today, true, false); break;
                case 4: findTask(planner, today); break;
                case 5: changeStatus(planner); break;
                case 6: editOrDeleteTask(planner); break;
                case 7: std::cout << (planner.undo() ? "Undone.\n" : "Nothing to undo.\n"); break;
                case 8: manageSubjects(planner); break;
                case 9: analytics(planner, today); break;
                case 10: list(planner, today, false, true); break;
                default: std::cout << "Invalid option.\n"; break;
                }
            } catch (const std::invalid_argument& error) {
                std::cout << error.what() << '\n';
            }
        }
    } catch (const EndOfInput&) {
        try {
            if (!demoMode) planner.save(path);
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Save failed. " << error.what() << '\n';
        }
    } catch (const std::exception& error) {
        std::cerr << "CampusFlow could not continue. " << error.what() << '\n';
    }
    return 1;
}

