/* C17，运行 sh run.sh。WRONG_READ 只做编译检查，解引用会触发未定义行为。
 * 参见 C 草案 N1570 6.5 和 7.22.3.5：https://www.sigbus.info/n1570
 */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    void* data;
    size_t elem_size;
    size_t size;
    size_t cap;
} Vec;

void vec_init(Vec* v, size_t elem_size) {
    *v = (Vec){.elem_size = elem_size};
}

void vec_free(Vec* v) {
    free(v->data);
    vec_init(v, v->elem_size);
}

static size_t next_capacity(size_t cap, size_t elem_size) {
    if (elem_size == 0 || cap > SIZE_MAX / 2) {
        return 0;
    }
    size_t next = cap ? cap * 2 : 4;
    return next > SIZE_MAX / elem_size ? 0 : next;
}

/* elem 必须指向容器外的完整元素。扩容成功后，原数组里的地址不再有效。 */
static bool push_with(Vec* v, const void* elem, void* (*resize)(void*, size_t)) {
    if (!elem) {
        return false;
    }
    if (v->size == v->cap) {
        size_t next = next_capacity(v->cap, v->elem_size);
        if (!next) {
            return false;
        }
        void* p = resize(v->data, next * v->elem_size);
        if (!p) {
            return false;
        }
        v->data = p;
        v->cap = next;
    }
    memcpy((char*)v->data + v->size * v->elem_size, elem, v->elem_size);
    ++v->size;
    return true;
}

bool vec_push(Vec* v, const void* elem) {
    return push_with(v, elem, realloc);
}

void* vec_get(Vec* v, size_t i) {
    return i < v->size ? (char*)v->data + i * v->elem_size : NULL;
}

static void* refuse_resize(void* old, size_t bytes) {
    assert(old != NULL && bytes == 8 * sizeof(int));
    return NULL;
}

int main(void) {
    assert(next_capacity(0, 0) == 0);
    assert(next_capacity(SIZE_MAX / 2 + 2, 1) == 0);
    assert(next_capacity(0, SIZE_MAX / 4 + 1) == 0);
    Vec v;
    vec_init(&v, sizeof(int));
    for (int i = 0; i < 5; ++i) {
        if (i == 4) {
            void* old = v.data;
            bool ok = push_with(&v, &i, refuse_resize);
            assert(!ok && v.data == old && v.size == 4 && v.cap == 4);
            for (size_t j = 0; j < v.size; ++j) {
                assert(*(int*)vec_get(&v, j) == (int)j);
            }
            printf("resize refused: size=%zu cap=%zu\n", v.size, v.cap);
        }
        if (!vec_push(&v, &i)) {
            vec_free(&v);
            return EXIT_FAILURE;
        }
    }
    assert(v.size == 5 && v.cap == 8 && vec_get(&v, 5) == NULL);
    for (size_t i = 0; i < v.size; ++i) {
        int value = *(int*)vec_get(&v, i);
        assert(value == (int)i);
        printf("%d%c", value, i + 1 == v.size ? '\n' : ' ');
    }
    vec_free(&v);

    Vec w;
    vec_init(&w, sizeof(double));
    double d = 1.5;
    if (!vec_push(&w, &d)) {
        vec_free(&w);
        return EXIT_FAILURE;
    }
#ifdef WRONG_READ
    int wrong = *(int*)vec_get(&w, 0); /* 只检查编译器的诊断，不运行 */
    printf("wrong read: %d\n", wrong);
#else
    double value = *(double*)vec_get(&w, 0);
    assert(value == d);
    printf("double: %.1f\n", value);
#endif
    vec_free(&w);
    return EXIT_SUCCESS;
}
