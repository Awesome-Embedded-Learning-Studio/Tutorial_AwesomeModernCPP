#include <cstddef>
#include <cstdio>
#include <mdspan>

int main() {
    int a[16];
    for (int k = 0; k < 16; ++k)
        a[k] = k;
    using Shape = std::extents<std::size_t, 4, 4>;
    std::mdspan<int, Shape> m(a);
    std::mdspan<int, Shape, std::layout_left> columns(a);
    std::printf("right: (1,3)=%d (3,1)=%d diagonal=%d\n", m[1, 3], m[3, 1], m[2, 2]);
    std::printf("right strides=%zu,%zu left strides=%zu,%zu\n", m.stride(0), m.stride(1),
                columns.stride(0), columns.stride(1));
    std::size_t equal = 0, transposed = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        for (std::size_t j = 0; j < 4; ++j) {
            equal += (m[i, j] == a[i * 4 + j]);
            transposed += (m[i, j] != m[j, i]);
        }
    }
    std::printf("matches=%zu changed_if_swapped=%zu\n", equal, transposed);
    m[1, 3] = 99;
    std::printf("write: a[7]=%d left[3,1]=%d left[1,3]=%d\n", a[7], columns[3, 1], columns[1, 3]);
#ifdef ONE_INDEX
    return m[1];
#endif
}
