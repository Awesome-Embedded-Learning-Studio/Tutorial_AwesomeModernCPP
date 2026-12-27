# A starter contains ONE local, compilable mistake. All tests and all other files
# are shared verbatim with the solution for this step, not with a later release.
function(replace_region first after substitute)
    file(READ "${solution}/${path}" text)
    string(FIND "${text}" "${first}" start)
    string(FIND "${text}" "${first}" last REVERSE)
    if(start LESS 0 OR NOT start EQUAL last)
        message(FATAL_ERROR "CP${id}: expected exactly one '${first}' in ${path}")
    endif()
    string(SUBSTRING "${text}" 0 ${start} before)
    string(SUBSTRING "${text}" ${start} -1 tail)
    string(FIND "${tail}" "${after}" stop)
    if(stop LESS 1)
        message(FATAL_ERROR "CP${id}: end marker missing in ${path}")
    endif()
    string(SUBSTRING "${tail}" 0 ${stop} removed)
    string(SUBSTRING "${tail}" ${stop} -1 rest)
    string(REGEX MATCH "^ +" indent "${removed}")
    string(REGEX MATCHALL "\n" breaks "${removed}")
    list(LENGTH breaks count)
    math(EXPR count "${count} + 1")
    if(count GREATER 16)
        message(FATAL_ERROR "CP${id}: exercise grew to ${count} lines. Check the anchors.")
    endif()
    file(WRITE "${practice}/${path}" "${before}${indent}// TODO CP${id}: ${title}\n${substitute}${rest}")
    set(span ${count} PARENT_SCOPE)
endfunction()

function(make_exercise)
    if(id EQUAL 1)
        replace_region("    return std::format(\"通道" "\n"
            [=[    return std::format("通道  {}/{}", total, visible);]=])
    elseif(id EQUAL 2)
        replace_region("    constexpr int kLimit = std::numeric_limits<int>::max();" "\n}"
            [=[    constexpr int kLimit = std::numeric_limits<int>::max();
    return std::cmp_greater(text.size(), kLimit) ? kLimit : static_cast<int>(text.size());]=])
    elseif(id EQUAL 3)
        replace_region("    if (cells_[offset].columns == 0)" "\n    if (cells_[offset].columns == kWideColumns)"
            "    if (cells_[offset].columns == 0) {\n        return;\n    }")
    elseif(id EQUAL 4)
        replace_region("            if (cell.columns == 0 ||" "\n            if (column != cursor)"
            "            if (cell.columns == 0) {\n                continue;\n            }")
    elseif(id EQUAL 5)
        replace_region("            const auto     kTopBit" "\n            canvas.write("
            [=[            const auto     kTopBit    = (pixels_[kTop] & kMask) != 0U ? kUpper : 0U;
            const auto     kBottomBit = (pixels_[kTop] & kMask) != 0U ? kLower : 0U;]=])
    elseif(id EQUAL 6)
        replace_region("        value_ = (value_ << kPayloadBits)" "\n    }"
            "        return std::nullopt;")
    elseif(id EQUAL 7)
        replace_region("    --position.column;" "\n    const auto kAction" "    // Terminal positions are one-based.")
    elseif(id EQUAL 8)
        replace_region("    if (!event) {" "\n}"
            "    return event.has_value() && std::holds_alternative<TextInput>(*event);")
    elseif(id EQUAL 9)
        replace_region("        size_ = {.columns = dimension" "\n"
            "        size_ = {.columns = dimension(args[3]), .rows = dimension(args[2])};")
    elseif(id EQUAL 10)
        replace_region("    if (origin_) {" "\n}" "    origin_.reset();")
    elseif(id EQUAL 11)
        replace_region("        enabled_[focus_] = !enabled_[focus_];" "\n"
            "        enabled_[focus_] = true;")
    elseif(id EQUAL 12)
        replace_region("    this->text(std::max(0," "\n}" "    this->text(0, row, text, style);")
    elseif(id EQUAL 13)
        replace_region("            count = static_cast<int>((extra * child.length.weight)" "\n"
            "            count = static_cast<int>(extra / weight);")
    elseif(id EQUAL 14)
        replace_region("        if (!original_) {" "\n    case Key::kLeft:"
            "        original_.reset();\n        break;")
    elseif(id EQUAL 15)
        replace_region("    const auto kStep = backwards ?" "\n}"
            [=[    const auto kStep = backwards ? 0U : 1U;
    root_focus_      = kOrder[(kIndex + kStep) % kOrder.size()];]=])
    elseif(id EQUAL 16)
        replace_region("        if (window->modal() ||" "\n"
            "        if (window->bounds().contains(point)) {")
    elseif(id EQUAL 17)
        replace_region("    const auto kBegin  = slots_[std::min(anchor_, caret_)]" "\n    auto       changed"
            [=[    const auto kBegin  = slots_[caret_].byte;
    const auto kEnd    = kBegin;]=])
    elseif(id EQUAL 18)
        replace_region("    const int kPage = std::max(1, capacity());" "\n}" "    first_ = 0;")
    elseif(id EQUAL 19)
        replace_region("    if (running_) {" "\n}" "    frame_ = 0;")
    elseif(id EQUAL 20)
        replace_region("    if (desktop_.focused() == generate_)" "\n}" "    desktop_.focus(*inspect_);")
    elseif(id EQUAL 21)
        replace_region("    const auto kRow    = static_cast<std::size_t>(dot.row" "\n}"
            [=[    const auto kRow    = static_cast<std::size_t>(dot.row / kDotRows);
    const auto kOffset = (kRow * cells_.columns) + (dot.column / kDotColumns);
    masks_[kOffset]    = kDotMasks[dot.row % kDotRows][dot.column % kDotColumns];]=])
    elseif(id EQUAL 22)
        replace_region("    const auto kCount    = (static_cast<std::size_t>(kDuration)" "\n"
            "    const auto kCount    = static_cast<std::size_t>(kDuration) * kSampleRate;")
    elseif(id EQUAL 23)
        replace_region("    const auto kSamples = probe.recent(seconds);" "\n"
            "    const auto kSamples = probe.recent(kWindows.back());")
    elseif(id EQUAL 24)
        replace_region("    return paused_ ? std::chrono::milliseconds::zero()" "\n}" "    return kPeriod;")
    else()
        message(FATAL_ERROR "Unknown exercise: ${id}")
    endif()
    set(span ${span} PARENT_SCOPE)
endfunction()
