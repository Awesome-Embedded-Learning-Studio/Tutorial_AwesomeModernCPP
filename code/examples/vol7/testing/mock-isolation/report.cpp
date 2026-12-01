#include "report.h"

std::string Report::stamp() const {
    return "at " + std::to_string(clock_.now());
}
