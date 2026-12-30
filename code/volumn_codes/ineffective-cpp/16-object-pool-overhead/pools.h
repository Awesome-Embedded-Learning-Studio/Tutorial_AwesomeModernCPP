#pragma once

#include <memory>
#include <mutex>
#include <vector>

#include "task.h"

struct LockedPool {
    std::mutex m;
    std::vector<std::unique_ptr<Task>> free_list;

    Task* acquire() {
        std::lock_guard<std::mutex> lk(m);
        if (free_list.empty())
            return new Task();
        Task* p = free_list.back().release();
        free_list.pop_back();
        return p;
    }

    void release(Task* p) {
        std::lock_guard<std::mutex> lk(m);
        free_list.emplace_back(p);
    }
};

struct LocalPool {
    static thread_local std::vector<std::unique_ptr<Task>> free_list;

    static Task* acquire() {
        if (free_list.empty())
            return new Task();
        Task* p = free_list.back().release();
        free_list.pop_back();
        return p;
    }

    static void release(Task* p) { free_list.emplace_back(p); }
};
