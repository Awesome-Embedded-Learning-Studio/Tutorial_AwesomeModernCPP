#pragma once

#include <string>

#include "clock.h"

class Report {
  public:
    explicit Report(const Clock& clock) : clock_(clock) {}
    std::string stamp() const;

  private:
    const Clock& clock_;
};
