#pragma once

class Clock {
  public:
    virtual ~Clock() = default;
    virtual int now() const = 0;
};
