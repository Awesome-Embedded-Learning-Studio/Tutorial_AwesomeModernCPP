#pragma once
// Ineffective C++ 39 的修法 - 用类型表达状态，错的顺序编不过
//
// connect 返回 Connected(一个只能通过 connect 得到的类型)，send 只接受 Connected&。
// 先 send 后 connect 编不过，close 之后 Connected 被消耗，再 send 也编不过。
#include <cstdio>
#include <string>

class Connection;

class Connected {
  public:
    Connected(Connected&&) = default;
    Connected(const Connected&) = delete;
    Connected& operator=(Connected&&) = default;
    bool send(const std::string& msg);
    bool close();

  private:
    friend class Connection;
    explicit Connected(Connection& c) : c_(c) {}
    Connection& c_;
};

class Connection {
  public:
    Connected connect(const std::string& addr);
    bool send_impl(const std::string& msg);
    bool close_impl();

  private:
    bool connected_ = false;
    std::string addr_;
};

inline Connected Connection::connect(const std::string& addr) {
    addr_ = addr;
    connected_ = true;
    std::printf("connected to %s\n", addr.c_str());
    return Connected(*this);
}
inline bool Connection::send_impl(const std::string& msg) {
    if (!connected_)
        return false;
    std::printf("sent %s\n", msg.c_str());
    return true;
}
inline bool Connection::close_impl() {
    connected_ = false;
    std::printf("closed\n");
    return true;
}
inline bool Connected::send(const std::string& msg) {
    return c_.send_impl(msg);
}
inline bool Connected::close() {
    return c_.close_impl();
}
