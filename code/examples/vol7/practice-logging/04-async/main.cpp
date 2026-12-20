#include <spdlog/async.h>
#include <spdlog/async_logger.h>
#include <spdlog/details/thread_pool.h>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

#include <yaml-cpp/yaml.h>

#include <chrono>
#include <condition_variable>
#include <fstream>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

// 一只带闸门的实验 sink。日志消息到了不马上写，闸门打开才写。
// entered_ 记后台线程接手了几条，written_ 记真写出去几条，
// 主线程靠条件变量等这两个数，不用睡眠去猜后台做到了哪一步。
class GateSink : public spdlog::sinks::base_sink<std::mutex> {
  public:
    explicit GateSink(std::ostream& out) : out_(out) {}

    void open_gate() {
        {
            std::lock_guard<std::mutex> lock(gate_mutex_);
            gate_open_ = true;
        }
        gate_cv_.notify_all();
    }

    void wait_entered(size_t n) {
        std::unique_lock<std::mutex> lock(count_mutex_);
        count_cv_.wait(lock, [&] { return entered_ >= n; });
    }

    void wait_written(size_t n) {
        std::unique_lock<std::mutex> lock(count_mutex_);
        count_cv_.wait(lock, [&] { return written_ >= n; });
    }

  protected:
    void sink_it_(const spdlog::details::log_msg& msg) override {
        {
            std::lock_guard<std::mutex> lock(count_mutex_);
            ++entered_;
        }
        count_cv_.notify_all();

        // 闸门关着就在这里停下，后台线程卡住，队列那边随策略各自表现。
        std::unique_lock<std::mutex> lock(gate_mutex_);
        gate_cv_.wait(lock, [&] { return gate_open_; });
        lock.unlock();

        spdlog::memory_buf_t formatted;
        formatter_->format(msg, formatted);
        out_.write(formatted.data(), static_cast<std::streamsize>(formatted.size()));

        {
            std::lock_guard<std::mutex> lock2(count_mutex_);
            ++written_;
        }
        count_cv_.notify_all();
    }

    void flush_() override {
        if (auto* file = dynamic_cast<std::ofstream*>(&out_)) {
            file->flush();
        }
    }

  private:
    std::ostream& out_;
    std::mutex gate_mutex_;
    std::condition_variable gate_cv_;
    bool gate_open_{false};
    std::mutex count_mutex_;
    std::condition_variable count_cv_;
    size_t entered_{0};
    size_t written_{0};
};

std::shared_ptr<spdlog::logger> make_gate_logger(const std::string& name,
                                                 std::shared_ptr<GateSink> sink,
                                                 std::shared_ptr<spdlog::details::thread_pool> pool,
                                                 spdlog::async_overflow_policy policy) {
    auto logger = std::make_shared<spdlog::async_logger>(name, std::move(sink), pool, policy);
    logger->set_pattern("[%l] %v");
    logger->set_level(spdlog::level::info);
    return logger;
}

// 实验 1：证明 info() 的返回和后台写出是两个时刻。
// 闸门从关着开始，主线程交完消息就返回了，后台线程拿到消息却卡在闸口。
int run_moments() {
    auto pool = std::make_shared<spdlog::details::thread_pool>(4, 1);
    auto sink = std::make_shared<GateSink>(std::cout);
    auto logger = make_gate_logger("gate", sink, pool, spdlog::async_overflow_policy::block);

    std::cout << "[主线程] info() 交一条消息进队列\n";
    logger->info("你好，这条消息走的是后台线程");
    std::cout << "[主线程] info() 已经返回，此刻后台线程还没写出任何字\n";
    sink->wait_entered(1);
    std::cout << "[主线程] 后台线程从队列取走了消息，卡在实验闸口\n";
    sink->open_gate();
    sink->wait_written(1);
    std::cout << "[主线程] 闸口打开，后台把消息写出去了，实验结束\n";
    return 0;
}

// 实验 2：队列只装 4 条，后台线程被第一条卡在闸口，生产者接着灌 10 条，
// 看队列满时三种策略各自的表现。每一步都由条件变量或 promise 作保：
// 第 5 条返回、第 6 条发出前生产者通知主线程，此刻 2 到 5 恰好占满队列，
// 主线程在这一个确定的时刻说明策略的含义，再开闸放行。
int run_overflow(const std::string& policy_name) {
    spdlog::async_overflow_policy policy = spdlog::async_overflow_policy::block;
    if (policy_name == "overrun") {
        policy = spdlog::async_overflow_policy::overrun_oldest;
    } else if (policy_name == "discard") {
        policy = spdlog::async_overflow_policy::discard_new;
    }

    auto pool = std::make_shared<spdlog::details::thread_pool>(4, 1);
    auto sink = std::make_shared<GateSink>(std::cout);
    auto logger = make_gate_logger("gate", sink, pool, policy);

    std::promise<void> first_posted;
    std::promise<void> go;
    std::promise<void> fifth_returned;
    std::promise<void> finished;
    auto first_posted_future = first_posted.get_future();
    auto go_future = go.get_future();
    auto fifth_returned_future = fifth_returned.get_future();
    auto finished_future = finished.get_future();

    std::thread producer([&] {
        logger->info("第 1 条，生产者发出");
        first_posted.set_value();
        go_future.wait();
        for (int i = 2; i <= 10; ++i) {
            if (i == 6) {
                // 第 5 条的 info() 已经返回，第 6 条还没发出，此刻队列满着。
                fifth_returned.set_value();
            }
            logger->info("第 {} 条，生产者发出", i);
        }
        finished.set_value();
    });

    first_posted_future.get();
    sink->wait_entered(1);
    go.set_value();

    if (policy_name == "block") {
        fifth_returned_future.get();
        std::cout << "[主线程] 第 5 条已返回，2 到 5 占满了队列的 4 个位置，队列满了\n";
        std::cout << "[主线程] block 策略下，第 6 条的 info() 要停在入队调用上等空位\n";
        sink->open_gate();
        producer.join();
        sink->wait_written(10);
        std::cout << "[主线程] 等到空位再入队，10 条一条没丢\n";
    } else {
        finished_future.get();
        std::cout << "[主线程] 10 条 info() 全部返回，生产者一条都没等\n";
        sink->open_gate();
        producer.join();
        sink->wait_written(5);
        if (policy_name == "overrun") {
            std::cout << "[主线程] 队列满了以后新的把最旧的顶出去，丢了 " << pool->overrun_counter()
                      << " 条\n";
        } else {
            std::cout << "[主线程] 队列满了以后新的直接不要，丢了 " << pool->discard_counter()
                      << " 条\n";
        }
    }
    return 0;
}

// 实验 3：同样 8000 条消息，同步是一口气交齐写齐，异步量出提交用时和排空用时。
int run_timing() {
    const int count = 8000;
    std::ofstream sync_file("greet-sync.log", std::ios::trunc);
    std::ofstream async_file("greet-async.log", std::ios::trunc);
    if (!sync_file || !async_file) {
        std::cerr << "计时用的日志文件打不开\n";
        return 1;
    }

    {
        auto sink = std::make_shared<GateSink>(sync_file);
        sink->open_gate();
        spdlog::logger logger("sync", sink);
        logger.set_pattern("[%l] %v");
        logger.set_level(spdlog::level::info);
        auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < count; ++i) {
            logger.info("greet 日志第 {} 条", i);
        }
        sink->wait_written(count);
        auto sync_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - begin)
                           .count();
        std::cout << "同步：交齐加写齐 " << count << " 条，用了 " << sync_ms << " 毫秒\n";
    }

    {
        auto sink = std::make_shared<GateSink>(async_file);
        sink->open_gate();
        auto pool = std::make_shared<spdlog::details::thread_pool>(8192, 1);
        auto logger = make_gate_logger("async", sink, pool, spdlog::async_overflow_policy::block);
        auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < count; ++i) {
            logger->info("greet 日志第 {} 条", i);
        }
        auto submitted_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now() - begin)
                                .count();
        sink->wait_written(count);
        auto drained_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - begin)
                              .count();
        std::cout << "异步提交：" << count << " 条 info() 全部返回，用了 " << submitted_ms
                  << " 毫秒\n";
        std::cout << "异步排空：等后台把队列写完，同一只表走到 " << drained_ms << " 毫秒\n";
    }
    return 0;
}

// 正常路径：读配置打问候，日志交给异步队列，收尾全靠析构排空。
int run_greet(const std::string& name) {
    spdlog::init_thread_pool(64, 1);
    auto logger = spdlog::basic_logger_mt<spdlog::async_factory>("greet", "greet.log", true);
    logger->set_pattern("[%l] %v");
    logger->set_level(spdlog::level::debug);

    logger->debug("正在读配置 greet.yaml");

    YAML::Node config;
    try {
        config = YAML::LoadFile("greet.yaml");
        if (!config["greeting"] || !config["greeting"].IsScalar()) {
            logger->error("greet.yaml: 缺少必填项 greeting");
            return 1;
        }
        const std::string greeting = config["greeting"].as<std::string>();
        int repeat = 1;
        if (config["repeat"]) {
            repeat = config["repeat"].as<int>();
        }
        if (greeting.empty()) {
            logger->error("greet.yaml: greeting 不能为空");
            return 1;
        }
        if (repeat < 1 || repeat > 10) {
            logger->error("greet.yaml: repeat 要在 1 到 10 之间");
            return 1;
        }
        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
        logger->info("问候 {} 次完成", repeat);
    } catch (const YAML::Exception& e) {
        logger->error("读 greet.yaml 失败：{}", e.what());
        return 1;
    }

    std::cout << "[主线程] 日志全交给了后台队列，main 就要返回，收尾交给析构\n";
    return 0;
}

void print_usage() {
    std::cerr << "用法：greet <名字>       读配置，日志走后台线程\n"
              << "      greet moments      证明调用返回和后台写出是两个时刻\n"
              << "      greet timing       比一比同步与异步的提交和排空\n"
              << "      greet block        队列满时调用方等着\n"
              << "      greet overrun      队列满时丢最旧\n"
              << "      greet discard      队列满时丢最新\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        print_usage();
        return 1;
    }
    const std::string arg = argv[1];
    if (arg == "moments") {
        return run_moments();
    }
    if (arg == "timing") {
        return run_timing();
    }
    if (arg == "block" || arg == "overrun" || arg == "discard") {
        return run_overflow(arg);
    }
    if (argc == 3) {
        print_usage();
        return 1;
    }
    return run_greet(arg);
}
