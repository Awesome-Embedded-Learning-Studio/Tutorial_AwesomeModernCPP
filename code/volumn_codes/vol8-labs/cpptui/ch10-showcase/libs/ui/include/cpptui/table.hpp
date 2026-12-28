#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

struct Column {
    std::string title;
    int         width{};  ///< Zero shares spare columns with the other flexible tracks.
};

using Row = std::vector<std::string>;

/// The selection is an index into the data, independent of the viewport's top row.
class Table : public Widget {
public:
    Table(std::vector<Column> columns, std::vector<Row> rows);
    void                      replace(std::vector<Row> rows);
    [[nodiscard]] std::size_t selected() const;
    [[nodiscard]] std::size_t first_visible() const;
    [[nodiscard]] const Row*  selection() const;
    void                      select(std::size_t index);
    void                      arrange(Rect bounds) override;
    bool                      input(const Event& event) override;

private:
    struct Scrollbar {
        int thumb{};
        int travel{};
        int offset{};
    };

    [[nodiscard]] int       header_rows() const;
    [[nodiscard]] int       capacity() const;
    [[nodiscard]] int       last_top() const;
    [[nodiscard]] Scrollbar scrollbar() const;
    void                    reveal();
    bool                    pointer(Pointer event);
    bool                    key(Key key);
    void                    paint(Painter& painter, const Look& look) const override;
    void paint_row(Painter& painter, int row, const Row& fields, Style style) const;

    Row                headings_;
    std::vector<int>   widths_;
    std::vector<Row>   rows_;
    int                current_{};
    int                first_{};
    std::optional<int> grab_;
};

class ListView final : public Table {
public:
    explicit ListView(std::vector<std::string> items);
    [[nodiscard]] std::string_view value() const;
};

}  // namespace cpptui
