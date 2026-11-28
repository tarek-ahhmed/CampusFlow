#pragma once
#include "algorithms.hpp"
#include "task.hpp"
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <stack>
#include <stdexcept>
#include <tuple>

class Planner {
    using Path = std::filesystem::path;
    std::vector<Task> tasks_;
    std::unordered_map<int, std::size_t> index_;
    std::set<std::string> subjects_;
    std::stack<std::function<void()>> history_;
    int nextId_ = 101;
    TaskHeap heap_{[this](int a, int b) { return recommendsBefore(a, b); }};

    bool recommendsBefore(int a, int b) const {
        const auto& first = task(a);
        const auto& second = task(b);
        const int firstPriority = -int(first.priority);
        const int secondPriority = -int(second.priority);
        return std::tie(first.deadline, firstPriority, a)
             < std::tie(second.deadline, secondPriority, b);
    }

    void insert(Task value) {
        const int id = value.id;
        index_.emplace(id, tasks_.size());
        tasks_.push_back(std::move(value));
        if (!task(id).done) heap_.insert(id);
    }

    void erase(int id) {
        heap_.erase(id);
        const auto slot = index_.at(id);
        if (slot != tasks_.size() - 1) {
            tasks_[slot] = std::move(tasks_.back());
            index_.at(tasks_[slot].id) = slot;
        }
        tasks_.pop_back();
        index_.erase(id);
    }

    void replace(Task value) {
        const int id = value.id;
        heap_.erase(id);
        tasks_[index_.at(id)] = std::move(value);
        if (!task(id).done) heap_.insert(id);
    }

public:
    Planner() = default;
    Planner(const Planner&) = delete;
    Planner& operator=(const Planner&) = delete;

    const auto& tasks() const { return tasks_; }
    const auto& subjects() const { return subjects_; }
    bool contains(int id) const { return index_.contains(id); }
    const Task& task(int id) const { return tasks_[index_.at(id)]; }
    int nextRecommended() const { return heap_.top(); }

    std::vector<int> ordered(bool smart = false) const {
        if (smart) return heap_.rankedIds();
        std::vector<int> ids;
        for (const auto& value : tasks_) ids.push_back(value.id);
        mergeSort(ids, [&](int a, int b) {
            return std::tie(task(a).deadline, a) < std::tie(task(b).deadline, b);
        });
        return ids;
    }

    bool addSubject(const std::string& name) {
        if (name.empty() || !subjects_.insert(name).second) return false;
        history_.push([this, name] { subjects_.erase(name); });
        return true;
    }

    bool removeSubject(const std::string& name) {
        for (const auto& value : tasks_)
            if (value.subject == name) return false;
        if (!subjects_.erase(name)) return false;
        history_.push([this, name] { subjects_.insert(name); });
        return true;
    }

    bool renameSubject(const std::string& oldName, const std::string& newName) {
        if (!subjects_.contains(oldName) || newName.empty() || subjects_.contains(newName))
            return false;
        changeSubject(oldName, newName);
        history_.push([this, oldName, newName] { changeSubject(newName, oldName); });
        return true;
    }

    int add(Task value) {
        validateTask(value, subjects_);
        if (nextId_ == std::numeric_limits<int>::max())
            throw std::runtime_error("Task ID limit reached.");
        const int id = nextId_++;
        value.id = id;
        insert(std::move(value));
        history_.push([this, id] { erase(id); });
        return id;
    }

    void update(Task value) {
        validateTask(value, subjects_);
        const Task previous = task(value.id);
        replace(std::move(value));
        history_.push([this, previous] { replace(previous); });
    }

    void setCompleted(int id, bool completed) {
        auto value = task(id);
        if (value.done == completed) return;
        value.done = completed;
        update(std::move(value));
    }

    void remove(int id) {
        const Task previous = task(id);
        erase(id);
        history_.push([this, previous] { insert(previous); });
    }

    void clearHistory() { history_ = {}; }

    bool undo() {
        if (history_.empty()) return false;
        history_.top()();
        history_.pop();
        return true;
    }

    void save(const Path& path) const {
        Path temporary = path;
        temporary += ".tmp";
        std::ofstream out(temporary, std::ios::trunc);
        out << "CampusFlow 1\n" << nextId_ << ' ' << subjects_.size() << ' '
            << tasks_.size() << '\n';
        for (const auto& subject : subjects_) out << std::quoted(subject) << '\n';
        for (const auto& value : tasks_) {
            out << value.id << ' ' << std::quoted(value.title) << ' '
                << std::quoted(value.subject) << ' ' << value.deadline << ' '
                << int(value.priority) << ' ' << value.done << '\n';
        }
        out.close();
        if (!out) throw std::runtime_error("Could not write the save file.");
        std::filesystem::rename(temporary, path);
    }

    void load(const Path& path) {
        if (!std::filesystem::exists(path)) return;
        std::ifstream in(path);
        const auto invalid = [] { throw std::runtime_error("Invalid or unreadable save file."); };
        std::string magic;
        int version = 0;
        int newNextId = 0;
        long long subjectCount = 0;
        long long taskCount = 0;
        if (!(in >> magic >> version >> newNextId >> subjectCount >> taskCount)
            || magic != "CampusFlow" || version != 1 || newNextId < 101
            || subjectCount < 0 || taskCount < 0) invalid();
        std::set<std::string> subjects;
        for (long long i = 0; i < subjectCount; ++i) {
            std::string name;
            if (!(in >> std::quoted(name)) || name.empty() || !subjects.insert(name).second)
                invalid();
        }
        std::vector<Task> tasks;
        std::unordered_map<int, std::size_t> index;
        std::vector<int> pending;
        for (long long i = 0; i < taskCount; ++i) {
            Task value{};
            int priority = 0;
            int done = 0;
            if (!(in >> value.id >> std::quoted(value.title) >> std::quoted(value.subject)
                  >> value.deadline >> priority >> done)
                || value.id < 101 || value.id >= newNextId || done < 0 || done > 1
                || !index.emplace(value.id, tasks.size()).second) invalid();
            value.priority = static_cast<Priority>(priority);
            value.done = done == 1;
            try {
                validateTask(value, subjects);
            } catch (const std::invalid_argument&) {
                invalid();
            }
            if (!value.done) pending.push_back(value.id);
            tasks.push_back(std::move(value));
        }
        in >> std::ws;
        if (in.bad() || !in.eof()) invalid();
        tasks_ = std::move(tasks);
        index_ = std::move(index);
        subjects_ = std::move(subjects);
        nextId_ = newNextId;
        history_ = {};
        heap_.build(std::move(pending));
    }

private:
    static void validateTask(const Task& value, const std::set<std::string>& subjects) {
        if (value.title.find_first_not_of(" \t\r\n\v\f") == std::string::npos)
            throw std::invalid_argument("Enter a task title.");
        if (!subjects.contains(value.subject))
            throw std::invalid_argument("Select an existing subject.");
        if (!validDate(value.deadline))
            throw std::invalid_argument("Enter a valid deadline in YYYY-MM-DD format.");
        if (value.priority < Priority::Low || value.priority > Priority::High)
            throw std::invalid_argument("Choose a priority from 1 to 3.");
    }

    void changeSubject(const std::string& from, const std::string& to) {
        subjects_.insert(to);
        subjects_.erase(from);
        for (auto& value : tasks_)
            if (value.subject == from) value.subject = to;
    }
};

